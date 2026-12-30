/*
SOUND_MANAGER.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "memory/data.h"
#include "math/real_math.h"
#include "math/random_math.h"
#include "tag_files/tag_groups.h"
#include "cache/xbox_sound_cache.h"
#include "camera/observer.h"
#include "effects/player_effects.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/platform_sound.h"
#include "sound/sound_preferences.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define THIS_FILE "c:\\halo\\SOURCE\\sound\\sound_manager.c"

/* ---------- constants */

enum
{
	MAXIMUM_SOUNDS = 512,
	MAXIMUM_LOOPING_SOUNDS = 128,
	MAXIMUM_SOUND_CALLBACK_DATA = 48,
	NUMBER_OF_PLATFORM_DEFINITIONS = 2
};

enum
{
	_sound_impulse = 0,
	_sound_looping_start,
	_sound_looping_loop,
	_sound_looping_stop,
	_sound_looping_finishing
};

enum
{
	_sound_delayed_bit = 0,
	_sound_cached_bit,
	_sound_inaudible_bit,
	_sound_definition_changed_bit
};

enum
{
	_sound_fade_mode_linear = 0,
	_sound_fade_mode_crossfade
};

/* ---------- macros */

#define sound_get(index) DATUM_GET(sound_data, index, struct sound_datum)
#define looping_sound_get(index) DATUM_GET(looping_sound_data, index, struct looping_sound_datum)

#define SOUND_GET_PERMUTATION(sound) \
	TAG_BLOCK_GET_ELEMENT( \
		&TAG_BLOCK_GET_ELEMENT(&sound_definition_get((sound)->definition_index)->pitch_ranges, (sound)->pitch_range_index, struct sound_pitch_range)->permutations, \
		(sound)->permutation_index, struct sound_permutation)

#define SOUND_CLASS_IS_SCRIPTED_DIALOG(class_index) \
	((class_index) == _sound_class_scripted_dialog_to_player \
		|| (class_index) == _sound_class_scripted_dialog_to_other \
		|| (class_index) == _sound_class_scripted_dialog_force_unspatialized)

/* ---------- types */

struct sound_datum
{
	short identifier;
	short type;
	unsigned short flags;
	short listener_index;
	long definition_index;
	long source_identifier;
	sound_track_proc track_proc;
	struct sound_source source;
	byte track_data[MAXIMUM_SOUND_CALLBACK_DATA];
	long start_time;
	real pitch;
	short playing_channel_index;
	short pitch_range_index;
	short permutation_index;
	short fade_mode;
	short loop_track_index;
	long next_definition_index;
	real fade_interpolation_start;
	real fade_interpolation_end;
	long fade_start_time;
	long fade_stop_time;
};

struct looping_sound_datum
{
	short identifier;
	long definition_index;
	long loop_identifier;
	struct sound_source source;
	boolean flip_flop;
	boolean alternate;
	boolean ordered_permutations_finished;
	short component_sound_count;
	short state;
	long detail_sound_times[MAXIMUM_DETAIL_SOUNDS_PER_LOOPING_SOUND];
	long track_sound_indices[MAXIMUM_TRACKS_PER_LOOPING_SOUND];
};

struct sound_channel
{
	long sound_index;
	short type_flags;
	real elapsed_ticks;
	real pitch;
	struct sound_permutation *playing_permutation;
	struct sound_permutation *queued_permutation;
};

struct sound_channel_summary
{
	short like_definition_count;
	short like_definition_channel_indices[MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION];
	short maximum_instance_count;
	short like_source_count;
	short like_source_channel_indices[MAXIMUM_SOUND_INSTANCES_PER_DEFINITION];
	short maximum_source_instance_count;
};

struct sound_listener
{
	boolean valid;
	boolean underwater;
	real_matrix4x3 matrix;
	real_vector3d translational_velocity;
};

/* ---------- prototypes */

extern struct platform_sound_manager_definition platform_sound_dsound;

static struct platform_sound_manager_definition *current_platform_definition(void);
static void sound_update_time(void);
static real sound_scale_value(real value, real lower_bound, real upper_bound, real scale);
static boolean sound_definition_is_playable(long definition_index);
static struct sound_channel *channel_get(short channel_index);
static struct sound_listener *listener_get(short listener_index);
static short sound_definition_promote(long definition_index);
static real sound_manager_master_gain(short class_index);
static void sound_delete(long sound_index);
static long sound_travel_milliseconds(real distance);
static boolean refresh_sound(long sound_index);
static void sound_channel_summary_build(struct sound_channel_summary *summary, long sound_index);
static void channel_queue_sound(short channel_index, struct sound_permutation *permutation);
static void channel_set_properties(short channel_index, struct platform_sound_channel_properties *properties, boolean update);
static short channel_get_state(short channel_index);
static void channel_stop(short channel_index);
static boolean track_loop_track_sound(long looping_sound_index, void const *track_data, struct sound_source *source);
static boolean track_loop_impulse_sound(long looping_sound_index, void const *track_data, struct sound_source *source);
static void sound_set_definition_begin(long sound_index, long definition_index);
static real sound_calculate_fade(long sound_index);
static long looping_sound_find(long loop_identifier);
static real limit_pitch(real pitch, real previous_pitch, real maximum_bend);
static void render_debug_sound(long sound_index);
static void render_debug_looping_sound(long definition_index, struct sound_source const *source);
static real sound_scale_random_value(real lower_bound, real upper_bound, real lower_scale, real upper_scale, real scale);
static void sound_start_fade(short mode, real seconds, long fade_in_sound_index, long fade_out_sound_index);
static void sound_stop(long sound_index);
static real source_distance_squared(short listener_index, struct sound_source *source);
static real source_distance(short listener_index, struct sound_source *source);
static short sound_find_like_channel(long sound_index, short const *channel_indices, short count);
static boolean sound_preempts_sound(long challenger_sound_index, long champion_sound_index, real champion_distance);
static void update_channel_for_impulse_sound(short channel_index, real gain);
static long looping_sound_new(long definition_index, long loop_identifier, struct sound_source const *source);
static void sound_set_definition_end(long sound_index);
static void detail_sound_random_offset(struct looping_sound_detail const *detail, real_vector3d *offset);
static short source_audible(struct sound_source *source, real maximum_distance);
static void refresh_sounds(void);
static short sound_find_best_channel(long sound_index);
static long looping_sound_new_sound(long definition_index, long looping_sound_index, short track_index, short type);
static void update_channel_for_looping_sound(short channel_index, real gain);
static void refresh_listener(void);
static short sound_find_channel(long sound_index);
static void update_channels(void);
static void process_looping_sounds(void);
static void prioritize_sounds(void);

/* ---------- globals */

boolean debug_sound_channels;
boolean debug_looping_sound;
boolean debug_sound;
boolean loud_dialog_hack;
struct sound_channel sound_channels[MAXIMUM_SOUND_CHANNELS];
struct data_array *looping_sound_data;
struct data_array *sound_data;

real sound_gain_under_dialog = 0.8f;

struct platform_sound_manager_definition *platform_definitions[NUMBER_OF_PLATFORM_DEFINITIONS] =
{
	&platform_sound_dsound,
	NULL
};

real sound_fade_exponent = 2.5f;

static real const sound_track_crossfade_seconds = 0.5f;
static real const sound_inaudible_fade_out_seconds = 2.0f;
static real const sound_audible_fade_in_seconds = 0.5f;
static real const sound_dialog_fade_out_seconds = 0.3f;
static real const sound_travel_milliseconds_per_world_unit = 3.048f * 1000.0f / 340.0f;

static struct
{
	boolean initialized;
	boolean enabled;
	boolean paused;
	boolean idling;
	long scripted_dialog_time;
	struct platform_sound_manager_definition *platform;
	long render_time;
	real ticks_elapsed;
	boolean flip_flop;
	struct sound_listener listeners[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	struct sound_environment sound_environment;
	real nondialog_gain;
	short channel_count;
} sound_manager_globals;

/* ---------- private code */

__inline boolean sound_valid_for_channel(
	short compression,
	short encoding,
	short sample_rate,
	short spatialization_mode,
	short type_flags)
{
	boolean result = TRUE;

	if (!TEST_FLAG(type_flags, _sound_channel_compressed_bit) != !compression)
	{
		result = FALSE;
	}
	if (!TEST_FLAG(type_flags, _sound_channel_stereo_bit) != !encoding)
	{
		result = FALSE;
	}
	if (TEST_FLAG(type_flags, _sound_channel_44k_bit) != sample_rate)
	{
		result = FALSE;
	}
	if (!TEST_FLAG(type_flags, _sound_channel_stereo_bit)
		&& !TEST_FLAG(type_flags, _sound_channel_3d_bit) != !spatialization_mode)
	{
		result = FALSE;
	}

	return result;
}

static struct platform_sound_manager_definition *current_platform_definition(
	void)
{
	return sound_manager_globals.platform;
}

/* ---------- public code */

void sound_initialize_for_new_map(
	void)
{
	return;
}

void sound_dispose(
	void)
{
	if (sound_manager_globals.initialized)
	{
		current_platform_definition()->dispose();
		data_make_invalid(sound_data);
		data_make_invalid(looping_sound_data);
		sound_manager_globals.initialized = FALSE;
	}

	if (sound_data)
	{
		data_dispose(sound_data);
	}
	if (looping_sound_data)
	{
		data_dispose(looping_sound_data);
	}

	sound_cache_delete();

	return;
}

boolean sound_is_active(
	void)
{
	return sound_manager_globals.initialized && sound_manager_globals.enabled;
}

void sound_pause(
	boolean paused)
{
	if (paused != sound_manager_globals.paused)
	{
		sound_manager_globals.paused = paused;
		current_platform_definition()->set_pause(paused);
		if (!paused)
		{
			sound_manager_globals.render_time = system_milliseconds();
		}
	}

	return;
}

long sound_render_time(
	void)
{
	return sound_manager_globals.render_time;
}

void sound_reconnect_to_structure_bsp(
	void)
{
	if (sound_is_active())
	{
		long sound_index;

		for (sound_index = data_next_index(sound_data, NONE); sound_index != NONE; sound_index = data_next_index(sound_data, sound_index))
		{
			struct sound_datum *sound = sound_get(sound_index);

			if (sound->source.spatialization_mode == _sound_spatialization_mode_absolute)
			{
				scenario_location_from_point(&sound->source.location.game_location, &sound->source.location.position);
			}
		}
	}

	return;
}

boolean sound_try_and_get(
	long sound_index)
{
	return datum_try_and_get(sound_data, sound_index) != NULL;
}

void sound_enable(
	boolean enable)
{
	sound_manager_globals.enabled = enable;

	return;
}

boolean sound_scripted_dialog_is_playing(
	void)
{
	return game_time_get() < sound_manager_globals.scripted_dialog_time;
}

void sound_manager_set_sound_environment(
	struct sound_environment const *environment)
{
	sound_manager_globals.sound_environment = *environment;

	return;
}

/* ---------- private code */

static void sound_update_time(
	void)
{
	long milliseconds = system_milliseconds();

	sound_manager_globals.ticks_elapsed = ((real)milliseconds - (real)sound_manager_globals.render_time) * 0.03f;
	sound_manager_globals.render_time = milliseconds;

	return;
}

static real sound_scale_value(
	real value,
	real lower_bound,
	real upper_bound,
	real scale)
{
	return ((upper_bound - lower_bound) * scale + lower_bound) * value;
}

static boolean sound_definition_is_playable(
	long definition_index)
{
	struct sound_definition *definition = sound_definition_get(definition_index);

	return definition->pitch_ranges.count
		&& TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, 0, struct sound_pitch_range)->permutations.count
		&& !sound_class_get(definition->class_index)->disabled;
}

static struct sound_channel *channel_get(
	short index)
{
	match_assert(THIS_FILE, 1061, index>=0 && index<sound_manager_globals.channel_count);

	return &sound_channels[index];
}

static struct sound_listener *listener_get(
	short index)
{
	match_assert(THIS_FILE, 1069, index>=0 && index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	return &sound_manager_globals.listeners[index];
}

static short sound_definition_promote(
	long definition_index)
{
	short result = 0;
	struct sound_definition *definition = sound_definition_get(definition_index);

	if (definition->promotion_count)
	{
		definition->runtime_promotion_counter += definition->runtime_promotion_time - sound_manager_globals.render_time;
		definition->runtime_promotion_counter = FLOOR(definition->runtime_promotion_counter, 0);
		definition->runtime_promotion_time = sound_manager_globals.render_time;
		definition->runtime_promotion_counter += definition->runtime_maximum_play_time;
		if (definition->runtime_promotion_counter > definition->promotion_count * definition->runtime_maximum_play_time)
		{
			if (definition->promotion_sound.index != NONE)
			{
				definition->runtime_promotion_counter = 0;
				result = 1;
			}
			else
			{
				definition->runtime_promotion_counter -= definition->runtime_maximum_play_time;
				result = 2;
			}
		}
	}

	return result;
}

static real sound_manager_master_gain(
	short class_index)
{
	real gain = sound_class_get_gain(class_index);

	if (!SOUND_CLASS_IS_SCRIPTED_DIALOG(class_index))
	{
		gain *= sound_manager_globals.nondialog_gain;
	}

	return gain;
}

static void sound_delete(
	long sound_index)
{
	match_assert(THIS_FILE, 1228, sound_get(sound_index)->playing_channel_index==NONE);

	datum_delete(sound_data, sound_index);

	return;
}

static long sound_travel_milliseconds(
	real distance)
{
	return (long)(distance * sound_travel_milliseconds_per_world_unit);
}

static boolean refresh_sound(
	long sound_index)
{
	struct sound_datum *sound = sound_get(sound_index);

	match_assert(THIS_FILE, 1436, sound->playing_channel_index==NONE || channel_get(sound->playing_channel_index)->sound_index==sound_index);

	if (!TEST_FLAG(sound->flags, _sound_delayed_bit)
		&& sound->track_proc
		&& sound->start_time < sound_manager_globals.render_time)
	{
		if (!sound->track_proc(sound->source_identifier, sound->track_data, &sound->source))
		{
			if (sound->type == _sound_impulse
				&& !sound_class_get(sound_definition_get(sound->definition_index)->class_index)->speech)
			{
				sound->track_proc = NULL;
			}
			else
			{
				return FALSE;
			}
		}
	}

	return TRUE;
}

static void sound_channel_summary_build(
	struct sound_channel_summary *summary,
	long sound_index)
{
	struct sound_datum *sound = sound_get(sound_index);
	struct sound_definition *definition = sound_definition_get(sound->definition_index);
	short channel_index;

	summary->like_definition_count = 0;
	summary->like_source_count = 0;
	summary->maximum_instance_count = sound_class_get(definition->class_index)->maximum_number_per_definition;
	summary->maximum_source_instance_count = sound_class_get(definition->class_index)->maximum_number_per_object;

	match_assert(THIS_FILE, 1697, summary->maximum_source_instance_count<=MAXIMUM_SOUND_INSTANCES_PER_DEFINITION);
	match_assert(THIS_FILE, 1698, summary->maximum_instance_count<=MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION);

	for (channel_index = 0; channel_index < sound_manager_globals.channel_count; ++channel_index)
	{
		struct sound_channel *channel = channel_get(channel_index);

		if (channel->sound_index != NONE && channel->sound_index != sound_index)
		{
			struct sound_datum *other_sound = sound_get(channel->sound_index);

			if (sound_valid_for_channel(definition->compression, definition->encoding, definition->sample_rate, sound->source.spatialization_mode, channel->type_flags)
				&& sound->definition_index == other_sound->definition_index)
			{
				match_assert(THIS_FILE, 1714, summary->like_definition_count<summary->maximum_instance_count);
				summary->like_definition_channel_indices[summary->like_definition_count++] = channel_index;

				if (sound->source_identifier != NONE && sound->source_identifier == other_sound->source_identifier)
				{
					match_assert(THIS_FILE, 1720, summary->like_source_count<summary->maximum_source_instance_count);
					summary->like_source_channel_indices[summary->like_source_count++] = channel_index;
				}
			}
		}
	}

	return;
}

static void channel_queue_sound(
	short channel_index,
	struct sound_permutation *permutation)
{
	struct sound_channel *channel = channel_get(channel_index);

	if (channel->queued_permutation)
	{
		sound_cache_sound_finished(channel->queued_permutation);
	}

	current_platform_definition()->queue_sound_to_channel(channel_index, permutation);

	if (channel->playing_permutation)
	{
		channel->queued_permutation = permutation;
	}
	else
	{
		channel->playing_permutation = permutation;
		channel->elapsed_ticks = 0.0f;
	}

	return;
}

static void channel_set_properties(
	short channel_index,
	struct platform_sound_channel_properties *properties,
	boolean update)
{
	struct sound_channel *channel = channel_get(channel_index);

	if (!update)
	{
		match_assert(THIS_FILE, 2117, properties->pitch>0.f);
		channel->pitch = properties->pitch;
	}

	current_platform_definition()->set_channel_properties(channel_index, properties, update);

	return;
}

static short channel_get_state(
	short channel_index)
{
	struct sound_channel *channel = channel_get(channel_index);
	short state = current_platform_definition()->get_channel_state(channel_index);

	if (channel->queued_permutation && state < 2)
	{
		sound_cache_sound_finished(channel->playing_permutation);
		channel->playing_permutation = channel->queued_permutation;
		channel->queued_permutation = NULL;
		channel->elapsed_ticks = 0.0f;
		if (!_sound_cache_sound_request(channel->playing_permutation, FALSE, FALSE, FALSE))
		{
			state = 0;
		}
	}
	if (channel->playing_permutation && state < 1)
	{
		match_assert(THIS_FILE, 2149, !channel->queued_permutation);
		sound_cache_sound_finished(channel->playing_permutation);
		channel->playing_permutation = NULL;
	}

	channel->elapsed_ticks += sound_manager_globals.ticks_elapsed * channel->pitch;

	return state;
}

static void channel_stop(
	short channel_index)
{
	struct sound_channel *channel = channel_get(channel_index);

	if (channel->queued_permutation)
	{
		sound_cache_sound_finished(channel->queued_permutation);
		channel->queued_permutation = NULL;
	}
	if (channel->playing_permutation)
	{
		sound_cache_sound_finished(channel->playing_permutation);
		channel->playing_permutation = NULL;
	}

	current_platform_definition()->stop_channel(channel_index);

	return;
}

static boolean track_loop_track_sound(
	long looping_sound_index,
	void const *track_data,
	struct sound_source *source)
{
	struct looping_sound_datum *looping_sound = (struct looping_sound_datum *)datum_try_and_get(looping_sound_data, looping_sound_index);

	if (looping_sound)
	{
		*source = looping_sound->source;
		return TRUE;
	}

	return FALSE;
}

static boolean track_loop_impulse_sound(
	long looping_sound_index,
	void const *track_data,
	struct sound_source *source)
{
	struct looping_sound_datum *looping_sound = (struct looping_sound_datum *)datum_try_and_get(looping_sound_data, looping_sound_index);
	boolean result = FALSE;

	if (looping_sound)
	{
		source->obstruction = looping_sound->source.obstruction;
		source->occlusion = looping_sound->source.occlusion;
		if (looping_sound->source.spatialization_mode != _sound_spatialization_mode_none)
		{
			source->location.translational_velocity = looping_sound->source.location.translational_velocity;
			source->location.forward = looping_sound->source.location.forward;
			source->location.game_location = looping_sound->source.location.game_location;
		}
		else
		{
			source->location.forward = *global_forward3d;
			source->location.translational_velocity = *global_zero_vector3d;
		}

		source->location.position = *(real_point3d const *)track_data;
		if (source->spatialization_mode == _sound_spatialization_mode_absolute)
		{
			source->location.position.x += looping_sound->source.location.position.x;
			source->location.position.y += looping_sound->source.location.position.y;
			source->location.position.z += looping_sound->source.location.position.z;
		}
		result = TRUE;
	}

	return result;
}

static void sound_set_definition_begin(
	long sound_index,
	long definition_index)
{
	struct sound_datum *sound = sound_get(sound_index);

	if (sound->definition_index != definition_index)
	{
		sound->next_definition_index = definition_index;
	}

	return;
}

static real sound_calculate_fade(
	long sound_index)
{
	struct sound_datum *sound = sound_get(sound_index);
	real result = 1.0f;

	if (sound->fade_start_time != sound->fade_stop_time)
	{
		real fade = ((real)sound_manager_globals.render_time - sound->fade_start_time) / (sound->fade_stop_time - sound->fade_start_time);

		fade = PIN(fade, 0.0f, 1.0f);

		switch (sound->fade_mode)
		{
		case _sound_fade_mode_linear:
			break;

		case _sound_fade_mode_crossfade:
			if (sound->fade_interpolation_end > sound->fade_interpolation_start)
			{
				fade = (real)pow(fade, 1.0f / sound_fade_exponent);
			}
			else
			{
				fade = (real)(1.0 - pow(1.0f - fade, 1.0f / sound_fade_exponent));
			}
			break;

		default:
			match_halt(THIS_FILE, 2675);
		}

		if (fade == 1.0f)
		{
			sound->fade_stop_time = 0;
			sound->fade_start_time = 0;
		}

		result = sound->fade_interpolation_start + (sound->fade_interpolation_end - sound->fade_interpolation_start) * fade;
	}

	return result;
}

static long looping_sound_find(
	long loop_identifier)
{
	long looping_sound_index;

	for (looping_sound_index = data_next_index(looping_sound_data, NONE); looping_sound_index != NONE; looping_sound_index = data_next_index(looping_sound_data, looping_sound_index))
	{
		if (looping_sound_get(looping_sound_index)->loop_identifier == loop_identifier)
		{
			return looping_sound_index;
		}
	}

	return NONE;
}

static real limit_pitch(
	real pitch,
	real previous_pitch,
	real maximum_bend)
{
	return (maximum_bend != 0.0f && pitch != previous_pitch) ? (pitch > previous_pitch ? MIN(pitch, previous_pitch * maximum_bend) : MAX(pitch, previous_pitch / maximum_bend)) : pitch;
}

static void render_debug_sound(
	long sound_index)
{
	if (debug_sound)
	{
		struct sound_datum *sound = sound_get(sound_index);
		struct sound_definition *definition = sound_definition_get(sound->definition_index);
		char string[512];

		render_debug_sphere(FALSE, &sound->source.location.position, sound_definition_get_maximum_distance(sound->definition_index), global_real_argb_yellow);
		render_debug_sphere(FALSE, &sound->source.location.position, sound_definition_get_minimum_distance(sound->definition_index), global_real_argb_red);
		sprintf(string, "%s|n%f %f", tag_get_name(sound->definition_index), sound->source.obstruction, sound->source.occlusion);
		render_debug_string_at_point(FALSE, &sound->source.location.position, string, global_real_argb_white);
	}

	return;
}

static void render_debug_looping_sound(
	long definition_index,
	struct sound_source const *source)
{
	if (debug_looping_sound && source->spatialization_mode == _sound_spatialization_mode_absolute)
	{
		struct looping_sound_definition *definition = looping_sound_definition_get(definition_index);
		real minimum_distance = 0.0f;
		real maximum_distance = 0.0f;
		short index;

		for (index = 0; index < definition->tracks.count; ++index)
		{
			struct looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&definition->tracks, 0, struct looping_sound_track);

			if (track->loop_sound.index != NONE)
			{
				struct sound_definition *sound = sound_definition_get(track->loop_sound.index);

				minimum_distance = sound_definition_get_minimum_distance(track->loop_sound.index);
				maximum_distance = sound_definition_get_maximum_distance(track->loop_sound.index);
				break;
			}
		}
		if (minimum_distance == 0.0f)
		{
			for (index = 0; index < definition->details.count; ++index)
			{
				struct looping_sound_detail *detail = TAG_BLOCK_GET_ELEMENT(&definition->details, 0, struct looping_sound_detail);

				if (detail->sound.index != NONE)
				{
					struct sound_definition *sound = sound_definition_get(detail->sound.index);

					minimum_distance = sound_definition_get_minimum_distance(detail->sound.index);
					maximum_distance = sound_definition_get_maximum_distance(detail->sound.index);
					break;
				}
			}
		}

		render_debug_string_at_point(FALSE, &source->location.position, tag_get_name(definition_index), global_real_argb_white);
		render_debug_sphere(FALSE, &source->location.position, maximum_distance, global_real_argb_cyan);
		render_debug_sphere(FALSE, &source->location.position, minimum_distance, global_real_argb_blue);
	}

	return;
}

/* ---------- public code */

void sound_initialize(
	void)
{
	struct sound_preferences *preferences;

	sound_manager_globals.initialized = FALSE;
	sound_manager_globals.enabled = TRUE;
	read_sound_preferences(&preferences);
	sound_cache_new();
	sound_manager_globals.sound_environment = default_sound_environment;
	sound_manager_globals.nondialog_gain = 1.0f;

	if (preferences->platform_code >= 0 && preferences->platform_code < NUMBER_OF_PLATFORM_DEFINITIONS)
	{
		struct platform_sound_manager_definition *platform = platform_definitions[preferences->platform_code];

		if (platform && platform->platform_code == preferences->platform_code)
		{
			sound_manager_globals.platform = platform;
			sound_data = data_new("sounds", MAXIMUM_SOUNDS, sizeof(struct sound_datum));
			if (sound_data)
			{
				looping_sound_data = data_new("looping sounds", MAXIMUM_LOOPING_SOUNDS, sizeof(struct looping_sound_datum));
				if (looping_sound_data && current_platform_definition()->initialize(preferences))
				{
					short channel_index = 0;
					short channel_type;

					data_make_valid(sound_data);
					data_make_valid(looping_sound_data);

					for (channel_type = 0; channel_type < NUMBER_OF_SOUND_CHANNEL_TYPES; ++channel_type)
					{
						short index;

						sound_manager_globals.channel_count += preferences->virtual_channel_counts[channel_type];
						match_assert(THIS_FILE, 360, sound_manager_globals.channel_count<=MAXIMUM_SOUND_CHANNELS);

						for (index = 0; index < preferences->virtual_channel_counts[channel_type]; ++index)
						{
							struct sound_channel *channel = channel_get(channel_index++);

							channel->sound_index = NONE;
							channel->type_flags = sound_channel_type_flags[channel_type];
							channel->playing_permutation = NULL;
							channel->queued_permutation = NULL;
						}
					}

					sound_manager_globals.initialized = TRUE;
				}
			}
		}
	}

	return;
}

/* ---------- private code */

static real sound_scale_random_value(
	real lower_bound,
	real upper_bound,
	real lower_scale,
	real upper_scale,
	real scale)
{
	return sound_scale_value(real_local_random_range(lower_bound, upper_bound), lower_scale, upper_scale, scale);
}

static void sound_start_fade(
	short mode,
	real seconds,
	long fade_in_sound_index,
	long fade_out_sound_index)
{
	long start_time;
	long stop_time;

	match_assert(THIS_FILE, 1084, mode==_sound_fade_mode_linear || mode==_sound_fade_mode_crossfade);
	match_assert(THIS_FILE, 1085, seconds>=0.f);
	match_assert(THIS_FILE, 1086, fade_in_sound_index!=NONE || fade_out_sound_index!=NONE);

	start_time = sound_manager_globals.render_time - 1;
	stop_time = (long)(seconds * 1000.0f + start_time);
	stop_time = MAX(stop_time, sound_manager_globals.render_time);

	if (fade_in_sound_index != NONE)
	{
		struct sound_datum *sound = sound_get(fade_in_sound_index);

		if (sound->fade_start_time != sound->fade_stop_time)
		{
			sound->fade_interpolation_start = sound_calculate_fade(fade_in_sound_index);
		}
		else
		{
			sound->fade_interpolation_start = 0.0f;
		}
		sound->fade_interpolation_end = 1.0f;
		sound->fade_mode = mode;
		sound->fade_start_time = start_time;
		sound->fade_stop_time = stop_time;
	}

	if (fade_out_sound_index != NONE)
	{
		struct sound_datum *sound = sound_get(fade_out_sound_index);

		sound->fade_interpolation_start = sound_calculate_fade(fade_out_sound_index);
		sound->fade_interpolation_end = 0.0f;
		sound->fade_mode = mode;
		sound->fade_start_time = start_time;
		sound->fade_stop_time = stop_time;
	}

	return;
}

static void sound_stop(
	long sound_index)
{
	struct sound_datum *sound = sound_get(sound_index);
	struct sound_definition *definition = sound_definition_get(sound->definition_index);

	if (sound->playing_channel_index != NONE)
	{
		channel_get(sound->playing_channel_index)->sound_index = NONE;
		channel_stop(sound->playing_channel_index);
		sound->playing_channel_index = NONE;
	}
	else if (TEST_FLAG(sound->flags, _sound_cached_bit))
	{
		sound_cache_sound_finished(SOUND_GET_PERMUTATION(sound));
	}

	if (sound->type != _sound_impulse)
	{
		struct looping_sound_datum *looping_sound = (struct looping_sound_datum *)datum_try_and_get(looping_sound_data, sound->source_identifier);

		if (looping_sound)
		{
			--looping_sound->component_sound_count;
			if (looping_sound->track_sound_indices[sound->loop_track_index] == sound_index)
			{
				looping_sound->track_sound_indices[sound->loop_track_index] = NONE;
			}
		}
	}

	if (definition->runtime_scripting_sound_index == sound_index)
	{
		definition->runtime_scripting_sound_index = NONE;
	}

	sound_delete(sound_index);

	return;
}

static real source_distance_squared(
	short listener_index,
	struct sound_source *source)
{
	real distance;

	switch (source->spatialization_mode)
	{
	case _sound_spatialization_mode_none:
		distance = 0.0f;
		break;

	case _sound_spatialization_mode_absolute:
		distance = distance_squared3d(&source->location.position, &listener_get(listener_index)->matrix.position);
		match_assert(THIS_FILE, 1393, listener_get(listener_index)->valid);
		break;

	case _sound_spatialization_mode_relative:
		distance = magnitude_squared3d((real_vector3d const *)&source->location.position);
		break;

	default:
		match_halt(THIS_FILE, 1399);
	}

	return distance;
}

static real source_distance(
	short listener_index,
	struct sound_source *source)
{
	real distance;

	switch (source->spatialization_mode)
	{
	case _sound_spatialization_mode_none:
		distance = 0.0f;
		break;

	case _sound_spatialization_mode_absolute:
		distance = distance3d(&source->location.position, &listener_get(listener_index)->matrix.position);
		match_assert(THIS_FILE, 1418, listener_get(listener_index)->valid);
		break;

	case _sound_spatialization_mode_relative:
		distance = magnitude3d((real_vector3d const *)&source->location.position);
		break;

	default:
		match_halt(THIS_FILE, 1424);
	}

	return distance;
}

static short sound_find_like_channel(
	long sound_index,
	short const *channel_indices,
	short count)
{
	struct sound_datum *sound = sound_get(sound_index);
	struct sound_definition *definition = sound_definition_get(sound->definition_index);
	real distance = source_distance_squared(sound->listener_index, &sound->source);
	short index;

	for (index = 0; index < count; ++index)
	{
		short channel_index = channel_indices[index];
		struct sound_datum *other_sound = sound_get(channel_get(channel_index)->sound_index);

		if (sound_manager_globals.render_time - other_sound->start_time >= sound_class_get(definition->class_index)->preemption_time
			&& distance - source_distance_squared(other_sound->listener_index, &other_sound->source) < 1.0f)
		{
			return channel_index;
		}
	}

	return NONE;
}

static boolean sound_preempts_sound(
	long challenger_sound_index,
	long champion_sound_index,
	real champion_distance)
{
	struct sound_datum *challenger_sound = sound_get(challenger_sound_index);
	struct sound_definition *challenger_definition = sound_definition_get(challenger_sound->definition_index);
	struct sound_datum *champion_sound = sound_get(champion_sound_index);
	struct sound_definition *champion_definition = sound_definition_get(champion_sound->definition_index);

	match_assert(THIS_FILE, 1888, challenger_sound_index!=champion_sound_index);

	return sound_class_get(challenger_definition->class_index)->priority > sound_class_get(champion_definition->class_index)->priority
		|| (sound_class_get(challenger_definition->class_index)->priority == sound_class_get(champion_definition->class_index)->priority
			&& source_distance_squared(champion_sound->listener_index, &champion_sound->source) > champion_distance);
}

static void update_channel_for_impulse_sound(
	short channel_index,
	real gain)
{
	struct sound_channel *channel = channel_get(channel_index);
	struct sound_datum *sound = sound_get(channel->sound_index);
	struct sound_definition *definition = sound_definition_get(sound->definition_index);
	real scale = sound->source.scale;

	{
		real master_gain = sound_manager_master_gain(definition->class_index);

		gain = sound_scale_value(sound->source.gain, definition->scale_lower_bound.gain, definition->scale_upper_bound.gain, scale) * master_gain * gain;
	}

	if (sound->playing_channel_index == NONE)
	{
		struct sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, struct sound_pitch_range);
		struct sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&pitch_range->permutations, sound->permutation_index, struct sound_permutation);
		struct platform_sound_channel_properties properties;

		properties.gain = permutation->gain * definition->gain * gain;
		properties.pitch = sound->pitch * pitch_range->runtime_oo_natural_pitch;
		properties.minimum_distance = sound_definition_get_minimum_distance(sound->definition_index);
		properties.maximum_distance = REAL_MAX;
		properties.inner_cone_angle = definition->inner_cone_angle;
		properties.outer_cone_angle = definition->outer_cone_angle;
		properties.outer_cone_gain = definition->outer_cone_gain;
		properties.reverb_damping_factor = sound_class_get(definition->class_index)->reverb_damping_factor;

		match_assert(THIS_FILE, 1943, sound_cache_sound_loaded(permutation));

		channel_set_properties(channel_index, &properties, FALSE);
		channel_queue_sound(channel_index, permutation);
		sound->playing_channel_index = channel_index;
	}
	else
	{
		struct platform_sound_channel_properties properties;

		properties.gain = channel->playing_permutation->gain * definition->gain * gain;
		channel_set_properties(channel_index, &properties, TRUE);
	}

	current_platform_definition()->update_channel(channel_index);

	return;
}

static long looping_sound_new(
	long definition_index,
	long loop_identifier,
	struct sound_source const *source)
{
	long looping_sound_index = NONE;

	if (sound_is_active())
	{
		looping_sound_index = datum_new(looping_sound_data);
		if (looping_sound_index != NONE)
		{
			struct looping_sound_datum *looping_sound = looping_sound_get(looping_sound_index);
			struct looping_sound_definition *definition = looping_sound_definition_get(definition_index);
			short detail_index;

			looping_sound->definition_index = definition_index;
			looping_sound->loop_identifier = loop_identifier;
			looping_sound->component_sound_count = 0;
			looping_sound->ordered_permutations_finished = FALSE;

			for (detail_index = 0; detail_index < definition->details.count; ++detail_index)
			{
				struct looping_sound_detail *detail = TAG_BLOCK_GET_ELEMENT(&definition->details, detail_index, struct looping_sound_detail);
				struct sound_definition *sound = sound_definition_get(detail->sound.index);

				looping_sound->detail_sound_times[detail_index] = (long)(
					sound_scale_random_value(detail->period_lower_bound, detail->period_upper_bound,
						definition->scale_lower_bound.detail_period, definition->scale_upper_bound.detail_period, source->scale)
					* 1000.0f + sound_manager_globals.render_time);
			}
		}
	}

	return looping_sound_index;
}

static void sound_set_definition_end(
	long sound_index)
{
	struct sound_datum *sound = sound_get(sound_index);
	struct sound_definition *definition = sound_definition_get(sound->next_definition_index);

	SET_FLAG(sound->flags, _sound_definition_changed_bit, TRUE);
	sound->definition_index = sound->next_definition_index;
	sound->next_definition_index = NONE;
	sound->pitch_range_index = sound_definition_find_pitch_range_by_pitch(definition, sound->pitch, sound->pitch_range_index);
	sound->permutation_index = sound_definition_next_permutation(definition, sound->pitch_range_index, NONE);

	if (sound->playing_channel_index != NONE)
	{
		struct sound_channel_summary summary;
		short channel_index;

		sound_channel_summary_build(&summary, sound_index);

		if (summary.like_source_count >= summary.maximum_source_instance_count)
		{
			channel_index = sound_find_like_channel(sound_index, summary.like_source_channel_indices, summary.like_source_count);
			if (channel_index != NONE)
			{
				sound_stop(channel_get(channel_index)->sound_index);
			}
			else
			{
				sound_stop(sound_index);
			}
		}
		else if (summary.like_definition_count >= summary.maximum_instance_count)
		{
			channel_index = sound_find_like_channel(sound_index, summary.like_definition_channel_indices, summary.like_definition_count);
			if (channel_index != NONE)
			{
				sound_stop(channel_get(channel_index)->sound_index);
			}
			else
			{
				sound_stop(sound_index);
			}
		}
	}

	return;
}

static void detail_sound_random_offset(
	struct looping_sound_detail const *detail,
	real_vector3d *offset)
{
	real distance = real_local_random_range(detail->distance_lower_bound, detail->distance_upper_bound);

	if (distance != 0.0f)
	{
		real_euler_angles2d angles;

		angles.pitch = real_local_random_range(detail->phi_lower_bound, detail->phi_upper_bound);
		angles.yaw = real_local_random_range(detail->theta_lower_bound, detail->theta_upper_bound);
		vector3d_from_euler_angles2d(offset, &angles);
		scale_vector3d(offset, distance, offset);
	}
	else
	{
		*offset = *global_zero_vector3d;
	}

	return;
}

/* ---------- public code */

void sound_stop_impulse(
	long sound_index)
{
	if (datum_try_and_get(sound_data, sound_index))
	{
		match_assert(THIS_FILE, 705, sound_get(sound_index)->type==_sound_impulse);
		sound_start_fade(_sound_fade_mode_linear, 0.3f, NONE, sound_index);
	}

	return;
}

void sound_stop_impulse_by_source_and_definition(
	long source_identifier,
	long definition_index)
{
	long sound_index;

	for (sound_index = data_next_index(sound_data, NONE); sound_index != NONE; sound_index = data_next_index(sound_data, sound_index))
	{
		struct sound_datum *sound = sound_get(sound_index);

		if (sound->type == _sound_impulse
			&& sound->source_identifier == source_identifier
			&& sound->definition_index == definition_index)
		{
			sound_stop_impulse(sound_index);
			break;
		}
	}

	return;
}

void sound_stop_all(
	void)
{
	if (sound_manager_globals.initialized)
	{
		long sound_index;

		for (sound_index = data_next_index(sound_data, NONE); sound_index != NONE; sound_index = data_next_index(sound_data, sound_index))
		{
			sound_stop(sound_index);
		}
		data_delete_all(looping_sound_data);
		current_platform_definition()->flush();
	}

	sound_manager_globals.scripted_dialog_time = 0;

	return;
}

/* ---------- private code */

static short source_audible(
	struct sound_source *source,
	real maximum_distance)
{
	short result = NONE;

	if (source->spatialization_mode == _sound_spatialization_mode_none)
	{
		result = 0;
	}
	else if (source->spatialization_mode == _sound_spatialization_mode_relative)
	{
		if (source_distance_squared(NONE, source) < maximum_distance)
		{
			result = 0;
		}
	}
	else
	{
		real best_distance = REAL_MAX;
		short listener_index;

		for (listener_index = 0; listener_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; ++listener_index)
		{
			if (listener_get(listener_index)->valid)
			{
				real distance = source_distance_squared(listener_index, source);

				if (distance < best_distance)
				{
					best_distance = distance;
					result = listener_index;
				}
			}
		}

		if (result != NONE)
		{
			compute_sound_obstruction(result, source, square_root(best_distance));
		}

		if (maximum_distance * maximum_distance < best_distance || source->occlusion == 1.0f)
		{
			result = NONE;
		}
	}

	return result;
}

static void refresh_sounds(
	void)
{
	boolean players_dead = players_are_all_dead();
	boolean scripted_dialog_playing = FALSE;
	long sound_index;

	for (sound_index = data_next_index(sound_data, NONE); sound_index != NONE; sound_index = data_next_index(sound_data, sound_index))
	{
		struct sound_datum *sound = sound_get(sound_index);
		struct sound_definition *definition = sound_definition_get(sound->definition_index);

		if ((sound->playing_channel_index == NONE
				|| channel_get_state(sound->playing_channel_index) != 0
				|| sound->type == _sound_looping_loop
				|| sound->type == _sound_looping_stop)
			&& refresh_sound(sound_index))
		{
			short listener_index = source_audible(&sound->source, sound_definition_get_maximum_distance(sound->definition_index));

			render_debug_sound(sound_index);

			if (SOUND_CLASS_IS_SCRIPTED_DIALOG(definition->class_index))
			{
				scripted_dialog_playing = TRUE;
			}

			if (listener_index == NONE)
			{
				if (!TEST_FLAG(sound->flags, _sound_inaudible_bit))
				{
					sound_start_fade(_sound_fade_mode_linear, sound_inaudible_fade_out_seconds, NONE, sound_index);
					SET_FLAG(sound->flags, _sound_inaudible_bit, TRUE);
				}
			}
			else
			{
				sound->listener_index = listener_index;
				if (TEST_FLAG(sound->flags, _sound_inaudible_bit))
				{
					sound_start_fade(_sound_fade_mode_linear, sound_audible_fade_in_seconds, sound_index, NONE);
					SET_FLAG(sound->flags, _sound_inaudible_bit, FALSE);
				}
			}

			if (players_dead)
			{
				if (definition->class_index == _sound_class_scripted_dialog_to_player)
				{
					if (sound->playing_channel_index != NONE)
					{
						sound_start_fade(_sound_fade_mode_linear, sound_dialog_fade_out_seconds, NONE, sound_index);
					}
					else
					{
						sound_stop(sound_index);
					}
				}
				else if (definition->class_index == _sound_class_scripted_dialog_to_other)
				{
					if (sound->playing_channel_index == NONE)
					{
						sound_stop(sound_index);
					}
				}
			}
		}
		else
		{
			sound_stop(sound_index);
		}
	}

	if (scripted_dialog_playing)
	{
		real maximum_change = sound_manager_globals.ticks_elapsed * 0.03f;
		real change = sound_gain_under_dialog - sound_manager_globals.nondialog_gain;

		sound_manager_globals.nondialog_gain += PIN(change, -maximum_change, maximum_change);
	}
	else
	{
		real maximum_change = sound_manager_globals.ticks_elapsed * 0.007f;
		real change = 1.0f - sound_manager_globals.nondialog_gain;

		sound_manager_globals.nondialog_gain += PIN(change, -maximum_change, maximum_change);
	}

	return;
}

static short sound_find_best_channel(
	long sound_index)
{
	short best_channel_index = NONE;
	struct sound_datum *sound = sound_get(sound_index);
	struct sound_definition *definition = sound_definition_get(sound->definition_index);
	long best_sound_index = NONE;
	real distance = source_distance_squared(sound->listener_index, &sound->source);
	real best_distance;
	short channel_index;

	for (channel_index = 0; channel_index < sound_manager_globals.channel_count; ++channel_index)
	{
		struct sound_channel *channel = channel_get(channel_index);

		if (sound_valid_for_channel(definition->compression, definition->encoding, definition->sample_rate, sound->source.spatialization_mode, channel->type_flags))
		{
			if (channel->sound_index == NONE)
			{
				return channel_index;
			}

			if (sound_preempts_sound(sound_index, channel->sound_index, distance)
				&& (best_channel_index == NONE || sound_preempts_sound(best_sound_index, channel->sound_index, best_distance)))
			{
				struct sound_datum *other_sound = sound_get(channel->sound_index);

				best_channel_index = channel_index;
				best_sound_index = channel->sound_index;
				best_distance = source_distance_squared(other_sound->listener_index, &other_sound->source);
			}
		}
	}

	return best_channel_index;
}

static long looping_sound_new_sound(
	long definition_index,
	long looping_sound_index,
	short track_index,
	short type)
{
	long sound_index = NONE;
	struct looping_sound_datum *looping_sound = looping_sound_get(looping_sound_index);
	real scale = looping_sound->source.scale;

	if (sound_definition_is_playable(definition_index))
	{
		struct sound_definition *definition = sound_definition_get(definition_index);
		real maximum_distance = sound_definition_get_maximum_distance(definition_index);
		struct sound_source *source = &looping_sound->source;
		short listener_index = source_audible(source, maximum_distance);

		if (listener_index != NONE)
		{
			sound_index = datum_new(sound_data);
			if (sound_index != NONE)
			{
				struct sound_datum *sound = sound_get(sound_index);

				sound->listener_index = listener_index;
				sound->definition_index = definition_index;
				sound->playing_channel_index = NONE;
				sound->flags = 0;
				sound->pitch = real_local_random_range(definition->pitch_lower_bound, definition->pitch_upper_bound);
				sound->source_identifier = looping_sound_index;
				sound->source = *source;
				sound->type = type;
				sound->start_time = sound_manager_globals.render_time;
				sound->loop_track_index = track_index;
				sound->track_proc = track_loop_track_sound;
				sound->fade_stop_time = 0;
				sound->fade_start_time = 0;
				sound->next_definition_index = NONE;
				sound->pitch_range_index = sound_definition_find_pitch_range_by_pitch(definition,
					sound_scale_value(sound->pitch, definition->scale_lower_bound.pitch, definition->scale_upper_bound.pitch, scale), NONE);
				sound->permutation_index = sound_definition_next_permutation(definition, sound->pitch_range_index, NONE);
				_sound_cache_sound_request(SOUND_GET_PERMUTATION(sound), FALSE, TRUE, FALSE);
				++looping_sound->component_sound_count;
			}
		}
	}

	return sound_index;
}

static void update_channel_for_looping_sound(
	short channel_index,
	real gain)
{
	struct sound_channel *channel = channel_get(channel_index);
	struct sound_datum *sound = sound_get(channel->sound_index);
	struct sound_definition *definition = sound_definition_get(sound->definition_index);
	struct looping_sound_datum *looping_sound = looping_sound_get(sound->source_identifier);
	long *track_sound_index = &looping_sound->track_sound_indices[sound->loop_track_index];
	struct looping_sound_definition *looping_definition = looping_sound_definition_get(looping_sound->definition_index);
	struct looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&looping_definition->tracks, sound->loop_track_index, struct looping_sound_track);
	real scale = sound->source.scale;
	real pitch = sound_scale_value(sound->pitch, definition->scale_lower_bound.pitch, definition->scale_upper_bound.pitch, scale);
	struct platform_sound_channel_properties properties;

	match_assert(THIS_FILE, 2497, sound->type!=_sound_impulse);

	properties.minimum_distance = sound_definition_get_minimum_distance(sound->definition_index);
	properties.maximum_distance = REAL_MAX;
	properties.inner_cone_angle = definition->inner_cone_angle;
	properties.outer_cone_angle = definition->outer_cone_angle;
	properties.outer_cone_gain = definition->outer_cone_gain;
	properties.reverb_damping_factor = sound_class_get(definition->class_index)->reverb_damping_factor;
	{
		real master_gain = sound_manager_master_gain(definition->class_index);

		properties.gain = sound_scale_value(track->gain, definition->scale_lower_bound.gain, definition->scale_upper_bound.gain, scale)
			* definition->gain
			* sound->source.gain
			* master_gain
			* gain;
	}

	if (sound->playing_channel_index == NONE)
	{
		struct sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, struct sound_pitch_range);
		struct sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&pitch_range->permutations, sound->permutation_index, struct sound_permutation);

		properties.gain *= permutation->gain;
		properties.pitch = pitch * pitch_range->runtime_oo_natural_pitch;

		match_assert(THIS_FILE, 2519, sound_cache_sound_loaded(permutation));

		channel_set_properties(channel_index, &properties, FALSE);
		channel_queue_sound(channel_index, permutation);
		sound->playing_channel_index = channel_index;
	}
	else
	{
		struct sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, struct sound_pitch_range);

		pitch = limit_pitch(pitch, channel_get(sound->playing_channel_index)->pitch * pitch_range->natural_pitch, definition->maximum_bend);
		properties.pitch = pitch * pitch_range->runtime_oo_natural_pitch;

		if (sound->type == _sound_looping_loop
			&& (sound->fade_start_time == sound->fade_stop_time || sound->fade_interpolation_end != 0.0f)
			&& sound_definition_find_pitch_range_by_pitch(definition, pitch, sound->pitch_range_index) != sound->pitch_range_index
			&& channel->sound_index == *track_sound_index
			&& !sound_manager_globals.idling)
		{
			long new_sound_index = looping_sound_new_sound(sound->definition_index, sound->source_identifier, sound->loop_track_index, _sound_looping_loop);

			if (new_sound_index != NONE)
			{
				sound_start_fade(_sound_fade_mode_crossfade, sound_track_crossfade_seconds, new_sound_index, channel->sound_index);
				*track_sound_index = new_sound_index;
			}
		}

		if (sound->type != _sound_looping_finishing
			&& (sound->type != _sound_looping_start || !TEST_FLAG(track->flags, 0)))
		{
			short state = channel_get_state(sound->playing_channel_index);

			if (state != 2
				|| TEST_FLAG(sound->flags, _sound_definition_changed_bit)
				|| (channel->playing_permutation->next_permutation_index == NONE && sound->next_definition_index != NONE))
			{
				struct sound_permutation *permutation;

				if (sound->next_definition_index != NONE
					&& (!channel->playing_permutation || channel->playing_permutation->next_permutation_index == NONE))
				{
					sound_set_definition_end(channel->sound_index);
					{
						struct sound_definition *next_definition = sound_definition_get(sound->definition_index);

						pitch_range = TAG_BLOCK_GET_ELEMENT(&next_definition->pitch_ranges, sound->pitch_range_index, struct sound_pitch_range);
					}
				}
				else if (!TEST_FLAG(sound->flags, _sound_definition_changed_bit))
				{
					short permutation_index = sound_definition_next_permutation(definition, sound->pitch_range_index, sound->permutation_index);

					if (permutation_index == NONE)
					{
						match_assert(THIS_FILE, 2585, TEST_FLAG(definition->flags, _sound_definition_linked_permutations_bit));

						if (!TEST_FLAG(looping_definition->flags, _looping_sound_fake_impulse_sound_bit))
						{
							permutation_index = sound_definition_next_permutation(definition, sound->pitch_range_index, NONE);
							if (permutation_index != NONE)
							{
								SET_FLAG(sound->flags, _sound_definition_changed_bit, TRUE);
								sound->permutation_index = permutation_index;
							}
						}
						else
						{
							sound->type = _sound_looping_finishing;
							looping_sound->ordered_permutations_finished = TRUE;
						}
					}
					else
					{
						SET_FLAG(sound->flags, _sound_definition_changed_bit, TRUE);
						sound->permutation_index = permutation_index;
					}
				}

				permutation = TAG_BLOCK_GET_ELEMENT(&pitch_range->permutations, sound->permutation_index, struct sound_permutation);

				if (sound->type != _sound_looping_finishing
					&& _sound_cache_sound_request(permutation, FALSE, TRUE, TRUE))
				{
					SET_FLAG(sound->flags, _sound_definition_changed_bit, FALSE);
					channel_queue_sound(channel_index, permutation);

					if (sound->next_definition_index == NONE && permutation->next_permutation_index == NONE)
					{
						if (sound->type == _sound_looping_start)
						{
							sound->type = _sound_looping_loop;
						}
						else if (sound->type == _sound_looping_stop)
						{
							sound->type = _sound_looping_finishing;
						}
					}
				}
			}
		}

		properties.gain *= TAG_BLOCK_GET_ELEMENT(&pitch_range->permutations, sound->permutation_index, struct sound_permutation)->gain;
		channel_set_properties(channel_index, &properties, FALSE);
	}

	current_platform_definition()->update_channel(channel_index);

	return;
}

/* ---------- public code */

long sound_new_impulse(
	long definition_index,
	struct sound_source *source,
	long source_identifier,
	sound_track_proc track_proc,
	void const *track_data,
	short track_data_size)
{
	long sound_index = NONE;
	struct sound_definition *definition = sound_definition_get(definition_index);
	real scale = source->scale;

	match_assert(THIS_FILE, 576, track_data_size<=MAXIMUM_SOUND_CALLBACK_DATA);
	match_assert(THIS_FILE, 578, source->spatialization_mode==_sound_spatialization_mode_none || valid_real_normal3d(&source->location.forward));

	if (SOUND_CLASS_IS_SCRIPTED_DIALOG(definition->class_index))
	{
		long time = game_time_get() + definition->runtime_maximum_play_time * TICKS_PER_SECOND / 1000 + 10;

		if (time > sound_manager_globals.scripted_dialog_time)
		{
			sound_manager_globals.scripted_dialog_time = time;
		}

		if (loud_dialog_hack)
		{
			source->spatialization_mode = _sound_spatialization_mode_none;
		}
	}

	if (definition->class_index == _sound_class_scripted_dialog_force_unspatialized)
	{
		source->spatialization_mode = _sound_spatialization_mode_none;
	}

	if (sound_is_active())
	{
		if (definition->compression == 1
			&& ((definition->encoding == _sound_encoding_mono && definition->sample_rate == _sound_sample_rate_22k)
				|| definition->encoding == _sound_encoding_stereo))
		{
			if ((source->scale != 0.0f || definition->scale_lower_bound.gain != 0.0f)
				&& real_local_random() > sound_scale_value(definition->skip_fraction, definition->scale_lower_bound.skip_fraction, definition->scale_upper_bound.skip_fraction, scale))
			{
				real maximum_distance = sound_definition_get_maximum_distance(definition_index);

				if (sound_definition_is_playable(definition_index))
				{
					short listener_index = source_audible(source, maximum_distance);

					if (listener_index != NONE)
					{
						short promotion = sound_definition_promote(definition_index);

						if (promotion == 0)
						{
							sound_index = datum_new(sound_data);
							if (sound_index != NONE)
							{
								struct sound_datum *sound = sound_get(sound_index);
								long travel_time = sound_travel_milliseconds(source_distance(listener_index, source));

								sound->definition_index = definition_index;
								sound->playing_channel_index = NONE;
								sound->listener_index = listener_index;
								sound->type = _sound_impulse;
								sound->pitch = sound_scale_random_value(definition->pitch_lower_bound, definition->pitch_upper_bound,
									definition->scale_lower_bound.pitch, definition->scale_upper_bound.pitch, source->scale);
								sound->flags = 0;
								sound->source_identifier = source_identifier;
								sound->source = *source;
								sound->track_proc = track_proc;
								if (track_proc)
								{
									match_assert(THIS_FILE, 654, sound->track_data);
									csmemcpy(sound->track_data, track_data, track_data_size);
								}
								sound->pitch_range_index = sound_definition_find_pitch_range_by_pitch(definition, sound->pitch, NONE);
								sound->permutation_index = sound_definition_next_permutation(definition, sound->pitch_range_index, NONE);
								sound->fade_stop_time = 0;
								sound->fade_start_time = 0;
								sound->loop_track_index = NONE;
								_sound_cache_sound_request(SOUND_GET_PERMUTATION(sound), FALSE, TRUE, FALSE);

								if (travel_time > 250)
								{
									sound->start_time = sound_manager_globals.render_time + travel_time;
									SET_FLAG(sound->flags, _sound_delayed_bit, TRUE);
								}
								else
								{
									sound->start_time = sound_manager_globals.render_time;
								}
							}
						}
						else if (promotion == 1)
						{
							sound_index = sound_new_impulse(definition->promotion_sound.index, source, source_identifier, track_proc, track_data, track_data_size);
						}
						else
						{
							sound_index = NONE;
						}
					}
				}
			}
		}
		else
		{
			error(_error_silent, "attempt to play a sound that was not a mono 22k compressed sound or a stereo 22k or 44k compressed sound.");
		}
	}

	return sound_index;
}

boolean sound_refresh_looping(
	long definition_index,
	long loop_identifier,
	struct sound_source *source,
	short state,
	boolean alternate,
	real scale)
{
	boolean result = state == _looping_sound_refresh_stop;

	match_assert(THIS_FILE, 753, source->spatialization_mode==_sound_spatialization_mode_none || valid_real_normal3d(&source->location.forward));

	render_debug_looping_sound(definition_index, source);

	if (sound_is_active())
	{
		long looping_sound_index = looping_sound_find(loop_identifier);
		boolean new_loop = FALSE;

		result = TRUE;
		if (looping_sound_index == NONE && state != _looping_sound_refresh_stop)
		{
			looping_sound_index = looping_sound_new(definition_index, loop_identifier, source);
			new_loop = TRUE;
		}

		if (looping_sound_index != NONE)
		{
			struct looping_sound_datum *loop = looping_sound_get(looping_sound_index);
			struct looping_sound_definition *definition = looping_sound_definition_get(definition_index);

			match_assert(THIS_FILE, 779, loop->definition_index==definition_index);

			loop->source = *source;
			loop->flip_flop = sound_manager_globals.flip_flop;

			if ((state == _looping_sound_refresh_stop || loop->ordered_permutations_finished)
				&& loop->component_sound_count == 0)
			{
				datum_delete(looping_sound_data, looping_sound_index);
				result = TRUE;
			}
			else
			{
				short track_index;

				result = FALSE;
				if (definition->continuous_damage_effect.index != NONE)
				{
					player_effect_continuous_refresh(definition->continuous_damage_effect.index, &source->location.position);
				}

				for (track_index = 0; track_index < definition->tracks.count; ++track_index)
				{
					struct looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&definition->tracks, track_index, struct looping_sound_track);

					if (new_loop)
					{
						loop->track_sound_indices[track_index] = NONE;
					}

					if (state == _looping_sound_refresh_start)
					{
						if (track->start_sound.index != NONE)
						{
							loop->track_sound_indices[track_index] = looping_sound_new_sound(track->start_sound.index, looping_sound_index, track_index, _sound_looping_start);
						}
					}

					if (state != _looping_sound_refresh_stop && !loop->ordered_permutations_finished)
					{
						long loop_definition_index = track->loop_sound.index;

						if (alternate && track->alternate_loop_sound.index != NONE)
						{
							loop_definition_index = track->alternate_loop_sound.index;
						}

						if (loop_definition_index != NONE)
						{
							if (loop->track_sound_indices[track_index] != NONE
								&& !(state == _looping_sound_refresh_start && TEST_FLAG(track->flags, 0)))
							{
								struct sound_datum *sound = sound_get(loop->track_sound_indices[track_index]);

								if (alternate != loop->alternate && TEST_FLAG(track->flags, 2))
								{
									long sound_index = looping_sound_new_sound(loop_definition_index, looping_sound_index, track_index, _sound_looping_loop);

									if (sound_index != NONE)
									{
										sound_start_fade(_sound_fade_mode_linear, track->fade_out_duration, sound_index, loop->track_sound_indices[track_index]);
										loop->track_sound_indices[track_index] = sound_index;
									}
								}
								else if (!new_loop)
								{
									sound_set_definition_begin(loop->track_sound_indices[track_index], loop_definition_index);
								}
							}
							else
							{
								long sound_index = looping_sound_new_sound(loop_definition_index, looping_sound_index, track_index, _sound_looping_loop);

								if (sound_index != NONE)
								{
									struct sound_datum *sound = sound_get(sound_index);

									if (state == _looping_sound_refresh_start)
									{
										if (TEST_FLAG(track->flags, 0))
										{
											sound_start_fade(_sound_fade_mode_linear, track->fade_in_duration, sound_index, NONE);
										}
									}
									else
									{
										sound_start_fade(_sound_fade_mode_linear, sound_inaudible_fade_out_seconds, sound_index, NONE);
									}
									loop->track_sound_indices[track_index] = sound_index;
								}
							}
						}
					}
					else if (loop->state != _looping_sound_refresh_stop)
					{
						if (scale != 0.0f)
						{
							sound_start_fade(_sound_fade_mode_linear, scale, NONE, loop->track_sound_indices[track_index]);
						}
						else
						{
							long sound_index = loop->track_sound_indices[track_index];
							long stop_definition_index;

							if (sound_index != NONE)
							{
								if (TEST_FLAG(track->flags, 1)
									|| (track->stop_sound.index == NONE && !TEST_FLAG(definition->flags, _looping_sound_fake_impulse_sound_bit)))
								{
									sound_start_fade(_sound_fade_mode_linear, track->fade_out_duration, NONE, sound_index);
								}
							}

							if (track->stop_sound.index != NONE)
							{
								stop_definition_index = track->stop_sound.index;
								if (alternate && track->alternate_stop_sound.index != NONE)
								{
									stop_definition_index = track->alternate_stop_sound.index;
								}

								if (TEST_FLAG(track->flags, 1))
								{
									looping_sound_new_sound(stop_definition_index, looping_sound_index, track_index, _sound_looping_finishing);
								}
								else
								{
									long playing_sound_index = loop->track_sound_indices[track_index];

									if (playing_sound_index != NONE)
									{
										struct sound_datum *sound = sound_get(playing_sound_index);

										if (sound->playing_channel_index != NONE)
										{
											sound_set_definition_begin(loop->track_sound_indices[track_index], stop_definition_index);
											sound->type = _sound_looping_stop;
										}
									}
								}
							}
						}
					}
				}

				if (loop->component_sound_count == 0
					&& source_audible(source, definition->runtime_maximum_distance) == NONE)
				{
					datum_delete(looping_sound_data, looping_sound_index);
				}

				loop->alternate = alternate;
				loop->state = state;
			}
		}
		else if (state != _looping_sound_refresh_stop)
		{
			result = FALSE;
		}
	}

	return result;
}

/* ---------- private code */

static void refresh_listener(
	void)
{
	if (game_in_progress())
	{
		struct platform_sound_listener_properties properties;
		short listener_index;

		for (listener_index = 0; listener_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; ++listener_index)
		{
			struct sound_listener *listener = listener_get(listener_index);

			if (local_player_get_player_index(listener_index) != NONE)
			{
				struct observer_result const *camera = observer_get_camera(listener_index);
				boolean underwater;

				match_assert(THIS_FILE, 1260, camera);

				listener->valid = TRUE;
				underwater = scenario_location_underwater(&camera->location, &camera->position, NULL);

				if (listener->underwater != underwater)
				{
					struct game_globals *game_globals = scenario_get_game_globals();
					struct sound_source source;

					source.spatialization_mode = _sound_spatialization_mode_none;
					source.scale = 1.0f;
					source.gain = 1.0f;

					if (underwater)
					{
						if (game_globals->sounds.count > 0)
						{
							struct tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&game_globals->sounds, 0, struct tag_reference);

							if (reference->index != NONE)
							{
								sound_new_impulse(reference->index, &source, NONE, NULL, NULL, 0);
							}
						}
					}
					else
					{
						if (game_globals->sounds.count > 1)
						{
							struct tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&game_globals->sounds, 1, struct tag_reference);

							if (reference->index != NONE)
							{
								sound_new_impulse(reference->index, &source, NONE, NULL, NULL, 0);
							}
						}
					}
				}

				listener->underwater = underwater;
				matrix4x3_from_point_and_vectors(&listener->matrix, &camera->position, &camera->forward, &camera->up);
				matrix4x3_inverse_transform_vector(&listener->matrix, &camera->velocity, &listener->translational_velocity);
			}
			else
			{
				listener->valid = FALSE;
			}
		}

		properties.forward = *global_forward3d;
		properties.up = *global_up3d;
		properties.position = *global_origin3d;
		properties.translational_velocity = *global_zero_vector3d;
		properties.environment = &sound_manager_globals.sound_environment;
		current_platform_definition()->set_listener_properties(&properties);
	}

	return;
}

static short sound_find_channel(
	long sound_index)
{
	struct sound_datum *sound = sound_get(sound_index);

	if (sound->playing_channel_index != NONE)
	{
		match_assert(THIS_FILE, 1741, channel_get(sound->playing_channel_index)->sound_index==sound_index);

		return sound->playing_channel_index;
	}

	if (sound_class_get(sound_definition_get(sound->definition_index)->class_index)->speech
		&& sound->source_identifier != NONE)
	{
		short channel_index;

		for (channel_index = 0; channel_index < sound_manager_globals.channel_count; ++channel_index)
		{
			struct sound_channel *channel = channel_get(channel_index);

			if (channel->sound_index != NONE)
			{
				struct sound_datum *other_sound = sound_get(channel->sound_index);

				if (other_sound->source_identifier == sound->source_identifier
					&& sound_class_get(sound_definition_get(other_sound->definition_index)->class_index)->speech)
				{
					sound->source.spatialization_mode = other_sound->source.spatialization_mode;

					return channel_index;
				}
			}
		}
	}
	else
	{
		struct sound_channel_summary summary;

		sound_channel_summary_build(&summary, sound_index);

		if (summary.like_source_count >= summary.maximum_source_instance_count)
		{
			return sound_find_like_channel(sound_index, summary.like_source_channel_indices, summary.like_source_count);
		}
		else if (summary.like_definition_count >= summary.maximum_instance_count)
		{
			return sound_find_like_channel(sound_index, summary.like_definition_channel_indices, summary.like_definition_count);
		}
		else
		{
			return sound_find_best_channel(sound_index);
		}
	}

	return sound_find_best_channel(sound_index);
}

static void update_channels(
	void)
{
	short channel_index;

	for (channel_index = 0; channel_index < sound_manager_globals.channel_count; ++channel_index)
	{
		struct sound_channel *channel = channel_get(channel_index);

		if (channel->sound_index != NONE)
		{
			struct sound_datum *sound = sound_get(channel->sound_index);
			struct sound_definition *definition = sound_definition_get(sound->definition_index);
			real gain = sound_calculate_fade(channel->sound_index);

			if (gain == 0.0f && sound->fade_interpolation_end == 0.0f)
			{
				sound_stop(channel->sound_index);
				channel->sound_index = NONE;
			}
			else
			{
				if (TEST_FLAG(channel->type_flags, _sound_channel_3d_bit))
				{
					switch (sound->source.spatialization_mode)
					{
					case _sound_spatialization_mode_none:
						match_halt(THIS_FILE, 2001);
						break;

					case _sound_spatialization_mode_absolute:
						{
							struct sound_listener *listener = listener_get(sound->listener_index);
							struct sound_location location;

							match_assert(THIS_FILE, 2008, listener->valid);

							matrix4x3_inverse_transform_point(&listener->matrix, &sound->source.location.position, &location.position);
							matrix4x3_inverse_transform_normal(&listener->matrix, &sound->source.location.forward, &location.forward);
							matrix4x3_inverse_transform_vector(&listener->matrix, &sound->source.location.translational_velocity, &location.translational_velocity);
							location.translational_velocity.i = location.translational_velocity.i * TICKS_PER_SECOND - listener->translational_velocity.i;
							location.translational_velocity.j = location.translational_velocity.j * TICKS_PER_SECOND - listener->translational_velocity.j;
							location.translational_velocity.k = location.translational_velocity.k * TICKS_PER_SECOND - listener->translational_velocity.k;

							current_platform_definition()->set_channel_location(channel_index, TRUE, &location, sound->source.obstruction, sound->source.occlusion, listener->underwater);
						}
						break;

					case _sound_spatialization_mode_relative:
						current_platform_definition()->set_channel_location(channel_index, TRUE, &sound->source.location, 0.0f, 0.0f, FALSE);
						break;

					default:
						match_halt(THIS_FILE, 2025);
					}
				}
				else
				{
					real_point3d position = sound->source.location.position;

					switch (sound->source.spatialization_mode)
					{
					case _sound_spatialization_mode_none:
						break;

					case _sound_spatialization_mode_absolute:
						{
							struct sound_listener *listener = listener_get(sound->listener_index);

							match_assert(THIS_FILE, 2039, listener->valid);

							matrix4x3_inverse_transform_point(&listener->matrix, &sound->source.location.position, &position);
						}

					case _sound_spatialization_mode_relative:
						{
							real minimum_distance = sound_definition_get_minimum_distance(sound->definition_index);
							real maximum_distance = sound_definition_get_maximum_distance(sound->definition_index);
							real attenuation = 1.0f - (magnitude3d((real_vector3d const *)&position) - minimum_distance) / (maximum_distance - minimum_distance);

							gain *= PIN(attenuation, 0.0f, 1.0f);
						}
						break;

					default:
						match_halt(THIS_FILE, 2055);
					}
				}

				if (sound->type == _sound_impulse)
				{
					update_channel_for_impulse_sound(channel_index, gain);
				}
				else
				{
					update_channel_for_looping_sound(channel_index, gain);
				}

				if (sound_class_get(definition->class_index)->speech && sound->track_proc == (sound_track_proc)track_object_impulse_sound)
				{
					game_sound_set_mouth_aperture(sound->source_identifier,
						sound_permutation_get_real_mouth_aperture(channel->playing_permutation, (short)(long)channel->elapsed_ticks));
				}
			}
		}
	}

	return;
}

static void process_looping_sounds(
	void)
{
	long looping_sound_index;

	for (looping_sound_index = data_next_index(looping_sound_data, NONE); looping_sound_index != NONE; looping_sound_index = data_next_index(looping_sound_data, looping_sound_index))
	{
		struct looping_sound_datum *looping_sound = looping_sound_get(looping_sound_index);
		struct looping_sound_definition *definition = looping_sound_definition_get(looping_sound->definition_index);

		if (looping_sound->flip_flop != sound_manager_globals.flip_flop)
		{
			datum_delete(looping_sound_data, looping_sound_index);
		}
		else if (looping_sound->state != _looping_sound_refresh_stop)
		{
			short detail_index;

			for (detail_index = 0; detail_index < definition->details.count; ++detail_index)
			{
				struct looping_sound_detail *detail = TAG_BLOCK_GET_ELEMENT(&definition->details, detail_index, struct looping_sound_detail);

				if (looping_sound->detail_sound_times[detail_index] < sound_manager_globals.render_time
					&& detail->sound.index != NONE)
				{
					struct sound_definition *sound = sound_definition_get(detail->sound.index);
					real scale = looping_sound->source.scale;

					if (!(TEST_FLAG(detail->flags, 0) && looping_sound->alternate)
						&& !(TEST_FLAG(detail->flags, 1) && !looping_sound->alternate))
					{
						struct sound_source source;
						real_vector3d offset;

						source.spatialization_mode = looping_sound->source.spatialization_mode == _sound_spatialization_mode_none
							? _sound_spatialization_mode_relative : _sound_spatialization_mode_absolute;
						source.gain = detail->gain;
						source.scale = scale;

						detail_sound_random_offset(detail, &offset);
						track_loop_impulse_sound(looping_sound_index, &offset, &source);
						sound_new_impulse(detail->sound.index, &source, looping_sound_index, track_loop_impulse_sound, &offset, sizeof(offset));
					}

					looping_sound->detail_sound_times[detail_index] = (long)(
						sound_scale_random_value(detail->period_lower_bound, detail->period_upper_bound,
							definition->scale_lower_bound.detail_period, definition->scale_upper_bound.detail_period, scale)
						* 1000.0f + sound->runtime_maximum_play_time + sound_manager_globals.render_time);
				}
			}
		}
	}

	return;
}

/* ---------- public code */

void sound_idle(
	void)
{
	sound_manager_globals.idling = TRUE;

	if (sound_is_active())
	{
		current_platform_definition()->begin_scene();
		if (!sound_manager_globals.paused)
		{
			sound_update_time();
			update_channels();
		}
		current_platform_definition()->end_scene();
	}

	sound_cache_idle();
	sound_manager_globals.idling = FALSE;

	return;
}

/* ---------- private code */

static void prioritize_sounds(
	void)
{
	long sound_index;

	for (sound_index = data_next_index(sound_data, NONE); sound_index != NONE; sound_index = data_next_index(sound_data, sound_index))
	{
		struct sound_datum *sound = sound_get(sound_index);

		if (sound->start_time <= sound_manager_globals.render_time)
		{
			if (sound->playing_channel_index != NONE
				|| _sound_cache_sound_request(SOUND_GET_PERMUTATION(sound), FALSE, TRUE, TRUE))
			{
				short channel_index;

				SET_FLAG(sound->flags, _sound_cached_bit, TRUE);
				channel_index = sound_find_channel(sound_index);

				if (channel_index != NONE)
				{
					struct sound_channel *channel = channel_get(channel_index);

					if (channel->sound_index != sound_index)
					{
						struct sound_definition *definition = sound_definition_get(sound->definition_index);

						match_assert(THIS_FILE, 1599, sound_valid_for_channel(definition->compression, definition->encoding, definition->sample_rate, sound->source.spatialization_mode, channel->type_flags));

						if (channel->sound_index != NONE)
						{
							sound_stop(channel->sound_index);
						}
						channel->sound_index = sound_index;
						sound->start_time = sound_manager_globals.render_time;
					}
					else
					{
						match_assert(THIS_FILE, 1617, sound->playing_channel_index==channel_index);
					}
				}
				else
				{
					sound_stop(sound_index);
				}
			}
			else if (sound->playing_channel_index == NONE && sound->track_proc != track_loop_impulse_sound)
			{
				struct sound_definition *definition = sound_definition_get(sound->definition_index);

				switch (sound_class_get(definition->class_index)->cache_miss_mode)
				{
				case _sound_cache_miss_mode_discard:
					{
						struct sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, sound->pitch_range_index, struct sound_pitch_range);

						if (pitch_range->runtime_discarded_permutation_index == NONE)
						{
							pitch_range->runtime_discarded_permutation_index = sound->permutation_index;
						}
						sound_stop(sound_index);
					}
					break;

				case _sound_cache_miss_mode_postpone:
					break;

				default:
					match_halt(THIS_FILE, 1654);
				}
			}
		}
		else
		{
			match_assert(THIS_FILE, 1664, TEST_FLAG(sound->flags, _sound_delayed_bit) || sound_class_get(sound_definition_get(sound->definition_index)->class_index)->cache_miss_mode==_sound_cache_miss_mode_postpone);
		}
	}

	return;
}

/* ---------- public code */

void sound_dispose_from_old_map(
	void)
{
	if (!sound_manager_globals.paused && sound_is_active())
	{
		long start_time = system_milliseconds();
		boolean fading = FALSE;
		long sound_index;

		for (sound_index = data_next_index(sound_data, NONE); sound_index != NONE; sound_index = data_next_index(sound_data, sound_index))
		{
			sound_start_fade(_sound_fade_mode_linear, 0.3f, NONE, sound_index);
			fading = TRUE;
		}

		while (fading && system_milliseconds() < start_time + 300.0f)
		{
			sound_idle();
		}
	}

	sound_pause(FALSE);
	sound_stop_all();

	if (looping_sound_data)
	{
		data_delete_all(looping_sound_data);
	}

	return;
}

void sound_render(
	void)
{
	profile_function_enter(sound_render);

	if (sound_is_active())
	{
		current_platform_definition()->begin_scene();
		if (!sound_manager_globals.paused)
		{
			sound_update_time();
			sound_classes_update((long)sound_manager_globals.ticks_elapsed);
			refresh_listener();
			process_looping_sounds();
			refresh_sounds();
			prioritize_sounds();
			update_channels();
			sound_manager_globals.flip_flop = !sound_manager_globals.flip_flop;
		}
		current_platform_definition()->end_scene();
	}

	if (!sound_manager_globals.paused)
	{
		sound_cache_idle();
	}

	profile_function_exit(sound_render);

	return;
}
