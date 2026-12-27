#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "cseries/system_headers.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/terminal.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "render/render_debug.h"
#include "saved_games/game_state_procs.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/game_sound.h"
#include "sound/game_sound_definitions.h"
#include "sound/game_sound_transmission.h"
#include "sound/looping_sound_manager.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_events.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_math.h"
#include "sound/sound_playback_controller.h"
#include "sound/sound_preferences.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/text_group.h"
#include "toolbox/misc_helpers.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include <dsound.h>
#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_manager.cpp"

enum
{
	k_valid_impulse_definition_flags = FLAG(_sound_impulse_playback_flags_valid_bit) | FLAG(_sound_impulse_source_valid_bit)
};

enum e_sound_promotion_result
{
	_sound_promotion_do = 0,
	_sound_promotion_dont_play,
	NUMBER_OF_SOUND_PROMOTION_RESULTS
};

static real const k_sound_inaudible_fade_out_time = 2.0f;
static real const k_sound_inaudible_fade_back_in_time = 0.5f;

enum
{
	k_render_sound_class_instance_counts = false
};

#define unit_definition_get_seat(definition, index) TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 1996, definition)->unit.seats, index, unit_seat)
#define sound_mix_configuration_get(index) ((s_sound_mix_configuration_definition const *)tag_get(SOUND_MIX_DEFINITION_TAG, index))

/* ---------- types */

typedef c_static_array<s_sound_environment_parameters const *, MAXIMUM_SOUND_SOURCES> c_sound_environment_source_map;

/* ---------- prototypes */

#ifdef DEBUG
void sound_debug_state(void);
#else
#define sound_debug_state() ((void)0)
#endif

/* ---------- globals */

real sound_global_room_gain = 1.0f;

bool debug_sound_manager_channels = false;
bool debug_speaker_output_rms = false;
bool debug_speaker_output_peak = false;
bool debug_sound_reverb = false;
bool debug_sound_channels = false;
bool debug_looping_sound = false;
bool debug_sound = false;
bool debug_sound_sources = false;
bool loud_dialog_hack = false;

static long g_sound_class_instance_counts[NUMBER_OF_SOUND_CLASSES] = { 0 };
static long g_sound_manager_reference_count = 0;
static bool g_sound_disabled = false;
static long g_sound_device_count = 0;
sound_channel_datum *g_sound_channels = NULL;
s_data_array *g_sound_data = NULL;
s_sound_manager_globals *g_sound_manager_globals = NULL;

bool debug_sound_channel_overflow = false;
bool debug_sound_listeners = false;
bool debug_sound_impulse_spam = false;

/* ---------- code */

static __forceinline s_sound_listener *sound_listener_get(long user_index)
{
	match_assert(THIS_FILE, 222, user_index>=0 && user_index<k_number_of_users);

	return &g_sound_manager_globals->listeners[user_index];
}

__declspec(noinline) s_sound_listener *listener_get_internal(long user_index)
{
	return sound_listener_get(user_index);
}

s_sound_listener const *sound_manager_try_and_get_default_listener(void)
{
	s_sound_listener const *listener = NULL;

	if (players_first_active_user() != NONE)
	{
		listener = sound_manager_get_listener(players_first_active_user());
	}

	if (listener && !listener->valid)
	{
		listener = NULL;
	}

	return listener;
}

s_sound_listener const *sound_manager_get_listener(long user_index)
{
	return listener_get_internal(user_index);
}

/* the names of these two and of the callback are guesses */

__declspec(noinline) bool sound_make_permutation_ready(sound_datum *sound);

void scripted_sound_predict(long definition_index)
{
	if (definition_index != NONE)
	{
		sound_definition *sound = sound_definition_get(definition_index);

		if (sound_definition_get_pitch_range_count(sound))
		{
			s_sound_pitch_range *pitch_range = sound_definition_get_pitch_range(sound, 0);

			if (sound_pitch_range_get_permutation_count(pitch_range))
			{
				s_sound_permutation *first_permutation = sound_pitch_range_get_permutation(pitch_range, 0);
				s_sound_permutation_chunk *first_chunk = sound_permutation_get_chunk(first_permutation, 0);

				sound_cache_sound_request(definition_index, first_chunk);
			}
		}
	}
}

void sound_stop_impulse(long sound_index)
{
	if (datum_try_and_get(g_sound_data, sound_index))
	{
		sound_datum *sound = sound_get(sound_index);

		if (sound->type == _sound_impulse)
		{
			if (sound->tracker && sound->tracker->on_scripted_stop_proc)
			{
				sound->tracker->on_scripted_stop_proc(sound->source_identifier, sound_index);
			}

			sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_stopped, 0.3f, NONE, sound_index);
		}
	}
}

void sound_stop_impulse_by_source_and_definition(long source_identifier, long definition_index)
{
	for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
	{
		sound_datum *sound = sound_get(sound_index);

		if (sound->type == _sound_impulse && sound->source_identifier == source_identifier && sound->definition_index == definition_index)
		{
			sound_stop_impulse(sound_index);
			break;
		}
	}
}

void sound_manager_set_global_environment(s_sound_global_environment_parameters const *global_environment)
{
	match_assert(THIS_FILE, 1507, global_environment);

	platform_sound_set_global_environment_parameters(global_environment);
}

void sound_start_fade(short mode, sound_event_fade_reason reason, real seconds, long fade_in_sound_index, long fade_out_sound_index);

bool sound_update_readiness(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);
	bool ready = false;

	if (sound_make_permutation_ready(sound))
	{
		ready = true;
	}

	return ready;
}

char const *sound_definition_get_debug_name(long sound_definition_index)
{
	char const *sound_tag_path = tag_get_name(sound_definition_index);
	char const *sound_tag_name = tag_name_strip_path(sound_tag_path);
	char const *sound_output_name = path_add_parent_directory(sound_tag_path, sound_tag_name);

	return sound_output_name;
}

void render_debug_sound_at_point(e_sound_volume_type volume_type, real_point3d const *position, real_vector3d const *forward, real cylinder_height, real minimum_distance, real maximum_distance, real inner_cone_angle, real outer_cone_angle, real_argb_color const *override_min_color, real_argb_color const *override_max_color)
{
	match_assert(THIS_FILE, 4484, position);
	match_assert(THIS_FILE, 4485, forward);

	real_argb_color const *min_color = override_min_color ? override_min_color : global_real_argb_green;
	real_argb_color const *max_color = override_max_color ? override_max_color : global_real_argb_darkgreen;

	switch (volume_type)
	{
	case _sound_volume_sphere:
		render_debug_sphere(false, position, minimum_distance, min_color);
		render_debug_sphere(false, position, maximum_distance, max_color);
		break;

	case _sound_volume_cylinder:
		{
			real_vector3d height;

			scale_vector3d(global_up3d, cylinder_height, &height);
			render_debug_cylinder(false, position, &height, minimum_distance, min_color);
			render_debug_cylinder(false, position, &height, maximum_distance, max_color);
		}
		break;
	}

	if ((inner_cone_angle > 0.0f && inner_cone_angle < _pi) || (outer_cone_angle > 0.0f && outer_cone_angle < _pi))
	{
		render_debug_cone_outline(false, position, forward, maximum_distance, inner_cone_angle, global_real_argb_orange);
		render_debug_cone_outline(false, position, forward, maximum_distance, outer_cone_angle, global_real_argb_red);
	}
}

bool first_person_spatialization(long user_index)
{
	long const k_first_person_spatialization_modes = FLAG(_director_perspective_first_person) | FLAG(_director_perspective_third_person);
	bool result = TEST_MASK(FLAG(director_get_perspective(user_index)), k_first_person_spatialization_modes);

	return result;
}

void sound_source_get_world_position(s_sound_source const *source, long listener_index, real_point3d *out_source_position)
{
	switch (source->volume_type)
	{
	case _sound_volume_sphere:
		*out_source_position = source->location.position;
		break;

	case _sound_volume_cylinder:
		{
			s_sound_listener const *listener = sound_manager_get_listener(listener_index);
			match_assert(THIS_FILE, 4609, listener->valid);

			out_source_position->x = source->location.position.x;
			out_source_position->y = source->location.position.y;
			out_source_position->z = listener->matrix.origin.z;
		}
		break;

	default:
		match_vwarn(THIS_FILE, 4619, false, "invalid sound\tsource volume type");
		break;
	}
}

void platform_sound_source_initialize_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, long sound_index);
void platform_sound_source_update_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, long sound_index, bool gain_only);
void refresh_listener(bool update_global_listener);
void reset_platform_sound_mix(void);
void sound_datum_unlock(sound_datum *sound);
real source_distance_squared(long listener_index, s_sound_source const *source);

void sound_enable(void)
{
	g_sound_disabled = false;
}

void sound_set_active(bool active)
{
	g_sound_manager_globals->active = active;
}

unsigned long sound_render_time(void)
{
	return g_sound_manager_globals->system_render_time;
}

void sound_disable(void)
{
	g_sound_disabled = true;
}

bool sound_is_disabled(void)
{
	return g_sound_disabled;
}

bool sound_is_active(void)
{
	return !g_sound_disabled && g_sound_manager_globals->fully_initialized && g_sound_manager_globals->active && g_sound_manager_globals->game_active;
}

unsigned char sound_manager_get_flip_flop(void)
{
	return g_sound_manager_globals->flip_flop;
}

void sound_manager_prepare_for_tag_reload(void)
{
	sound_stop_all(0);
}

void sound_manager_handle_tag_reload(void)
{
	reset_platform_sound_mix();
}

void sound_update(void)
{
	if (sound_is_active())
	{
		refresh_listener(false);
	}
}

void sound_update_frame(void)
{
	g_sound_manager_globals->sound_completed_frame = true;
}

void sound_set_playing_permutation(long sound_index, long new_definition_index, short new_range_index, short new_permutation_index, short new_chunk_index)
{
	sound_datum *sound = sound_get(sound_index);

	sound_datum_unlock(sound);

	sound->definition_index = new_definition_index;
	sound->pitch_range_index = (char)new_range_index;
	sound->permutation_index = (char)new_permutation_index;
	sound->chunk_index = new_chunk_index;
}

static __forceinline sound_channel_datum *sound_channel_get(short index)
{
	match_assert(THIS_FILE, 215, index>=0 && index<g_sound_manager_globals->channel_count);
	return &g_sound_channels[index];
}

sound_channel_datum *channel_get(short index)
{
	return sound_channel_get(index);
}

short channel_get_state(short channel_index)
{
	sound_channel_datum const *channel = channel_get(channel_index);

	return platform_sound_source_get_state(channel->hardware_source_index);
}

void channel_initialize(short channel_index, s_sound_channel_properties const *channel_properties)
{
	sound_channel_datum const *channel = channel_get(channel_index);

	platform_sound_source_initialize_properties(channel->hardware_source_index, &channel_properties->source, &channel_properties->playback, channel->sound_index);
}

void channel_update_properties(short channel_index, s_sound_channel_properties const *channel_properties, bool gain_only)
{
	sound_channel_datum const *channel = channel_get(channel_index);

	platform_sound_source_update_properties(channel->hardware_source_index, &channel_properties->source, &channel_properties->playback, channel->sound_index, gain_only);
}

void channel_signal_complete(short channel_index)
{
	sound_channel_datum const *channel = channel_get(channel_index);

	platform_sound_source_signal_complete(channel->hardware_source_index);
}

static void sound_permutation_release(s_sound_permutation_chunk *chunk)
{
	sound_cache_sound_finished(chunk);
}

/* The 256-source bitset uses the out-of-line set implementation. */
template<> void c_static_flags<256>::set(long index, bool value);

void channel_stop(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);

	channel->sound_index = NONE;

	if (channel->queued_permutation)
	{
		sound_permutation_release(sound_permutation_get_chunk(channel->queued_permutation, channel->queued_chunk_index));
		channel->queued_permutation = NULL;
	}

	if (channel->playing_permutation)
	{
		sound_permutation_release(sound_permutation_get_chunk(channel->playing_permutation, channel->playing_chunk_index));
		channel->playing_permutation = NULL;
	}

	if (channel->hardware_source_index != NONE)
	{
		platform_sound_source_stop(channel->hardware_source_index);
		g_sound_manager_globals->used_sources.set(channel->hardware_source_index, false);
	}

	channel->output_flags.clear();
	channel->last_update_output_flags.clear();
	channel->hardware_source_index = NONE;
	channel->paused = false;
}

real source_distance(long listener_index, s_sound_source const *source)
{
	return square_root(source_distance_squared(listener_index, source));
}

long sound_definition_get_encoding(sound_definition const *sound);
real sound_definition_get_minimum_audible_distance(long sound_definition_index);
bool sound_valid_for_channel(sound_definition const *definition, short channel_type)
{
	long encoding = sound_definition_get_encoding(definition);
	if (encoding == 0)
	{
		if (channel_type == 0)
		{
			return true;
		}
	}
	else if (encoding == 1)
	{
		if (channel_type == 1)
		{
			return true;
		}
	}
	else if (encoding == 3 && channel_type == 2)
	{
		return true;
	}

	return false;
}

real sound_source_get_minimum_audible_distance(s_sound_source const *source, long sound_definition_index)
{
	match_assert(SOUND_MANAGER_INTERNALS_H, 328, source);
	return sound_definition_get_minimum_audible_distance(sound_definition_index);
}

static bool g_sound_cache_disabled;

void sound_dispose(void)
{
	if (--g_sound_manager_reference_count == 0)
	{
		if (!g_sound_cache_disabled)
		{
			sound_cache_delete();
		}
		platform_sound_dispose();
		sound_effect_manager_dispose();
		looping_sound_dispose();
		sound_playback_controllers_dispose();

		if (g_sound_manager_globals)
		{
			g_sound_manager_globals = NULL;
		}

		if (g_sound_data)
		{
			data_make_invalid(g_sound_data);
			g_sound_data = NULL;
		}

		if (g_sound_channels)
		{
			g_sound_channels = NULL;
		}
	}
}

static void sound_permutation_add_reference(s_sound_permutation_chunk *chunk)
{
	bool added_reference = sound_cache_sound_add_reference(chunk);

	match_assert(THIS_FILE, 978, added_reference);
}

void sound_datum_lock(sound_datum *sound)
{
	if (!sound->flags.test(_sound_cached_bit))
	{
		sound->flags.set(_sound_cached_bit, true);
		sound_permutation_add_reference(sound_permutation_get_chunk(sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get(sound->definition_index), sound->pitch_range_index), sound->permutation_index), sound->chunk_index));
	}
}

__declspec(noinline) void sound_datum_unlock(sound_datum *sound)
{
	if (sound->flags.test(_sound_cached_bit))
	{
		sound_permutation_release(sound_permutation_get_chunk(sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get(sound->definition_index), sound->pitch_range_index), sound->permutation_index), sound->chunk_index));
		sound->flags.set(_sound_cached_bit, false);
	}
}

real sound_source_get_maximum_distance(s_sound_source const *source, long sound_definition_index);
real sound_source_get_minimum_distance(s_sound_source const *source, long sound_definition_index);
real sound_source_get_inner_cone_angle(s_sound_source const *source, long sound_definition_index);
real sound_source_get_outer_cone_angle(s_sound_source const *source, long sound_definition_index);
real sound_source_calculate_distance_rolloff_factor_direct(s_sound_source const *source, long definition_index, real distance)
{
	real minimum_distance = MAX(sound_source_get_minimum_distance(source, definition_index), 0.001f);
	real maximum_distance = sound_source_get_maximum_distance(source, definition_index);

	return calculate_distance_attenuation(minimum_distance, maximum_distance, distance);
}

static real sound_source_calculate_distance_rolloff_factor(s_sound_source const *source, long definition_index, real_point3d const *local_position)
{
	return sound_source_calculate_distance_rolloff_factor_direct(source, definition_index, magnitude3d((real_vector3d const *)local_position));
}

real normalize_and_clamp_linear(real start, real end, real middle, bool less_than_goes_to_zero);
__declspec(noinline) real normalize3d(real_vector3d *v);
real angle_between_normals3d(real_vector3d const *a, real_vector3d const *b);
bool valid_real_normal3d(real_vector3d const *normal);
real sound_source_calculate_location_rolloff_factor(s_sound_source const *source, long definition_index, real_point3d const *local_position, real_vector3d const *local_forward)
{
	real distance_factor = sound_source_calculate_distance_rolloff_factor(source, definition_index, local_position);
	real orientation_factor = 1.0f;

	if (sound_source_has_directional_attenuation(source, definition_index)
		&& !((real)fabs(distance_factor - 0.0f) < k_real_epsilon)
		&& magnitude_squared3d((real_vector3d const *)local_position) >= 0.001f * 0.001f)
	{
		match_assert(THIS_FILE, 4656, valid_real_normal3d(local_forward));

		real_vector3d origin_direction = *(real_vector3d const *)local_position;
		negate_vector3d(&origin_direction, &origin_direction);

		if (normalize3d(&origin_direction) > 0.0f)
		{
			real cone_angle = angle_between_normals3d(local_forward, &origin_direction);
			real inner_cone_angle = sound_source_get_inner_cone_angle(source, definition_index);
			real outer_cone_angle = sound_source_get_outer_cone_angle(source, definition_index);
			real cone_t = normalize_and_clamp_linear(inner_cone_angle, outer_cone_angle, cone_angle, true);

			orientation_factor = interpolate_linear(1.0f, real_decibels_to_gain(sound_source_get_outer_cone_gain_db(source, definition_index)), cone_t);
		}
	}

	real rolloff_factor = distance_factor * orientation_factor;

	if (source->flags.test(_sound_source_invert_rolloff_bit))
	{
		rolloff_factor = 1.0f - rolloff_factor;
	}

	return rolloff_factor;
}

long sound_definition_get_compression(sound_definition const *sound);

__declspec(noinline) bool sound_definition_is_valid(long definition_index)
{
	sound_definition const *definition = sound_definition_get(definition_index);
	return ((sound_definition_get_compression(definition) == 1
		|| sound_definition_get_compression(definition) == 3
		|| sound_definition_get_compression(definition) == 5) && sound_definition_get_encoding(definition) != _sound_encoding_codec)
		|| (sound_definition_get_encoding(definition) == _sound_encoding_codec && platform_sound_codec_available());
}

bool sound_definition_is_playable(long definition_index, s_sound_source const *source)
{
	sound_definition *definition = sound_definition_get(definition_index);

	return sound_definition_is_valid(definition_index)
		&& sound_definition_get_pitch_range_count(definition) != 0
		&& sound_pitch_range_get_permutation_count(sound_definition_get_pitch_range(definition, 0)) != 0
		&& (!sound_class_debug_get(definition->class_index)->disabled
			|| source->flags.test(_sound_source_override_sound_class_disabled_bit));
}

real source_distance_squared(long listener_index, s_sound_source const *source)
{
	real distance_squared = 0.0f;

	switch (source->spatialization_mode)
	{
	case _sound_spatialization_mode_none:
		distance_squared = 0.0f;
		break;
	case _sound_spatialization_mode_relative:
		distance_squared = magnitude3d((real_vector3d const *)&source->location.position);
		break;
	case _sound_spatialization_mode_absolute:
	{
		s_sound_listener const *listener = sound_manager_get_listener(listener_index);

		match_assert(THIS_FILE, 2410, listener->valid);

		switch (source->volume_type)
		{
		case _sound_volume_sphere:
			distance_squared = distance_squared3d(&source->location.position, &listener->matrix.position);
			break;
		case _sound_volume_cylinder:
			if (IN_RANGE(listener->matrix.position.z - source->location.position.z, 0.0f, source->cylinder_height))
			{
				distance_squared = distance_squared2d((real_point2d const *)&listener->matrix.position, (real_point2d const *)&source->location.position);
			}
			else
			{
				distance_squared = k_real_max;
			}
			break;
		default:
			match_unreachable(THIS_FILE, 2430);
		}
		break;
	}
	default:
		match_unreachable(THIS_FILE, 2435);
	}

	return distance_squared;
}

void source_get_position(long listener_index, s_sound_source const *source, real_point3d *position)
{
	match_assert(THIS_FILE, 2351, source);
	match_assert(THIS_FILE, 2352, position);

	s_sound_listener const *listener = sound_manager_get_listener(listener_index);
	match_assert(THIS_FILE, 2355, listener->valid);

	switch (source->spatialization_mode)
	{
	case _sound_spatialization_mode_none:
		*position = listener->matrix.origin;
		break;

	case _sound_spatialization_mode_relative:
		matrix4x3_transform_point(&listener->matrix, &source->location.position, position);
		break;

	case _sound_spatialization_mode_absolute:
		switch (source->volume_type)
		{
		case _sound_volume_sphere:
			*position = source->location.position;
			break;

		case _sound_volume_cylinder:
			*position = source->location.position;
			position->z = listener->matrix.origin.z;
			break;

		default:
			match_unreachable(THIS_FILE, 2380);
			break;
		}
		break;

	default:
		match_unreachable(THIS_FILE, 2385);
		break;
	}
}

__declspec(noinline) long player_get_unit_index_from_user_index(long user_index);

void render_debug_sound(long sound_index)
{
	if (debug_sound)
	{
		sound_datum const *sound = sound_get(sound_index);

		if (TEST_BIT(sound->playback_flags, _sound_playback_3d_bit))
		{
			char printbuffer[512];
			real_vector3d forward;

			render_debug_string_at_point(
				&sound->source.location.position,
				csnzprintf(printbuffer, sizeof(printbuffer), "%s|n%.2f|n%.2f",
					sound_definition_get_debug_name(sound->definition_index),
					sound_definition_map_pitch(sound_definition_get(sound->definition_index), sound->pitch, sound->source.scale),
					sound->source.scale),
				global_real_argb_white);

			render_debug_sound_at_point(
				sound->source.volume_type,
				&sound->source.location.position,
				game_sound_dequantize_normal3d(sound->source.location.quantized_forward, &forward),
				sound->source.cylinder_height,
				sound_source_get_minimum_distance(&sound->source, sound->definition_index),
				sound_source_get_maximum_distance(&sound->source, sound->definition_index),
				sound_source_get_inner_cone_angle(&sound->source, sound->definition_index),
				sound_source_get_outer_cone_angle(&sound->source, sound->definition_index),
				NULL,
				NULL);

			if (sound->listener_index != NONE
				&& !sound->source.flags.test(_sound_source_dont_obstruct_with_objects_bit)
				&& !sound->source.flags.test(_sound_source_dont_obstruct_bit))
			{
				long unit_index = player_get_unit_index_from_user_index(sound->listener_index);

				if (unit_index != NONE)
				{
					real_point3d position;
					real_point3d head_position;

					source_get_position(sound->listener_index, &sound->source, &position);
					unit_get_head_position(unit_index, &head_position);
					render_debug_line(true, &position, &head_position, global_real_argb_red);
				}
			}
		}
	}
}

void update_channels(void);
void refresh_channels(void);
void channel_restore_from_pause(short channel_index);
sound_class_definition const *sound_class_get(sound_definition const *sound);

__declspec(noinline) void sound_update_time(void)
{
	unsigned long time = system_milliseconds();
	long time_delta = time - g_sound_manager_globals->system_render_time;

	g_sound_manager_globals->seconds_elapsed = time_delta / 1000.0f;
	g_sound_manager_globals->system_render_time = time;
	g_sound_manager_globals->render_time += time_delta;
	g_sound_manager_globals->active_ducker_time += ((real)time_delta) / 1000.0f;
	g_sound_manager_globals->last_ducker_inactive_time += ((real)time_delta) / 1000.0f;

	if (game_in_progress() && game_is_campaign())
	{
		if (game_is_lost())
		{
			if (g_sound_manager_globals->game_fade_timer == NONE)
			{
				g_sound_manager_globals->game_fade_timer = (long)(1000.0f * g_sound_manager_globals->game_fade_delay);
			}

			if (g_sound_manager_globals->game_fade_timer > 0)
			{
				g_sound_manager_globals->game_fade_timer = MAX(g_sound_manager_globals->game_fade_timer - time_delta, 0);
			}

			if (g_sound_manager_globals->game_fade_timer == 0)
			{
				real fade_out_speed = g_sound_manager_globals->seconds_elapsed / MAX(k_valid_real_epsilon, g_sound_manager_globals->game_fade_out_time);

				interpolate_scalar(&g_sound_manager_globals->game_fade_scale, 0.0f, fade_out_speed);
			}
		}
		else if (!main_events_pending())
		{
			real fade_in_speed = g_sound_manager_globals->seconds_elapsed / MAX(k_valid_real_epsilon, g_sound_manager_globals->game_fade_in_time);

			interpolate_scalar(&g_sound_manager_globals->game_fade_scale, 1.0f, fade_in_speed);
			g_sound_manager_globals->game_fade_timer = NONE;
		}
	}
	else
	{
		g_sound_manager_globals->game_fade_scale = 1.0f;
	}
}

__declspec(noinline) void sound_idle(void)
{
	if (game_in_progress() && (long)(system_milliseconds() - sound_render_time()) > game_tick_length() * 1000.0f)
	{
		g_sound_manager_globals->idling = true;

		if (!g_sound_manager_globals->recursion_lock)
		{
			g_sound_manager_globals->recursion_lock = true;

			if (sound_is_active())
			{
				platform_sound_begin_scene();
				sound_update_time();
				refresh_channels();
				update_channels();
				platform_sound_end_scene();
			}

			if (!g_sound_cache_disabled)
			{
				sound_cache_idle();
			}
			g_sound_manager_globals->recursion_lock = false;
		}

		g_sound_manager_globals->idling = false;
	}
}

bool sound_permutation_available_to_start(s_sound_permutation_chunk *chunk)
{
	return sound_cache_sound_loaded(chunk);
}

bool sound_make_permutation_ready(sound_datum *sound)
{
	s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(sound_pitch_range_get_permutation(sound_definition_get_pitch_range(sound_definition_get(sound->definition_index), sound->pitch_range_index), sound->permutation_index), sound->chunk_index);
	unsigned long cache_entry_flags = sound_cache_sound_request(sound->definition_index, chunk);

	if (TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit) || TEST_BIT(cache_entry_flags, _sound_cache_entry_loading_bit))
	{
		sound_datum_lock(sound);
	}

	return TEST_BIT(cache_entry_flags, _sound_cache_entry_available_bit);
}

void sound_manager_set_ducker(e_sound_class_ducker new_ducker_type)
{
	if (new_ducker_type != g_sound_manager_globals->active_ducker_type)
	{
		if (new_ducker_type != _sound_class_ducker_none && new_ducker_type == g_sound_manager_globals->last_ducker_type)
		{
			g_sound_manager_globals->active_ducker_type = g_sound_manager_globals->last_ducker_type;
			g_sound_manager_globals->active_ducker_time = g_sound_manager_globals->last_ducker_inactive_time;
			g_sound_manager_globals->last_ducker_inactive_time = 0.0f;
		}
		else
		{
			g_sound_manager_globals->last_ducker_type = g_sound_manager_globals->active_ducker_type;
			g_sound_manager_globals->active_ducker_type = new_ducker_type;
			g_sound_manager_globals->last_ducker_inactive_time = 0.0f;
			g_sound_manager_globals->active_ducker_time = 0.0f;
		}
	}
}

bool sound_is_fading_out(long sound_index)
{
	sound_datum const *sound = sound_get(sound_index);

	return sound->flags.test(_sound_fading_bit) && sound->fade_lower_time > sound->fade_upper_time;
}

void sound_start_fade(short mode, sound_event_fade_reason reason, real seconds, long fade_in_sound_index, long fade_out_sound_index)
{
	match_assert(THIS_FILE, 1715, mode==_sound_fade_mode_linear || mode==_sound_fade_mode_crossfade);
	match_assert(THIS_FILE, 1716, seconds>=0.f);
	match_assert(THIS_FILE, 1717, fade_in_sound_index!=NONE || fade_out_sound_index!=NONE);

	if (fade_in_sound_index != NONE)
	{
		sound_datum *sound = sound_get(fade_in_sound_index);

		if (sound->flags.test(_sound_fading_bit))
		{
			sound->fade_db_reference = sound_calculate_fade_db(fade_in_sound_index);
		}
		else
		{
			sound->fade_db_reference = k_minimum_sound_gain_db;
		}
		sound->fade_mode = mode;
		sound->fade_lower_time = NONE;
		sound->fade_upper_time = (long)(1000.0f * seconds);
		sound->flags.set(_sound_fading_bit, true);
	}

	if (fade_out_sound_index != NONE)
	{
		sound_datum *sound = sound_get(fade_out_sound_index);

		sound->fade_db_reference = sound_calculate_fade_db(fade_out_sound_index);
		sound->fade_mode = mode;
		sound->fade_lower_time = (long)(1000.0f * seconds);
		sound->fade_upper_time = NONE;
		sound->flags.set(_sound_fading_bit, true);
	}
}

real_decibel sound_calculate_fade_db(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);
	real_decibel fade_db = k_maximum_sound_gain_db;

	if (sound->flags.test(_sound_fading_bit))
	{
		if (sound->fade_lower_time == NONE || sound->fade_upper_time == NONE)
		{
			sound->fade_lower_time += g_sound_manager_globals->render_time + 1;
			sound->fade_upper_time += g_sound_manager_globals->render_time + 1;
		}

		long time_offset = MAX(sound->fade_lower_time, sound->fade_upper_time);
		real scale = normalize_and_clamp_linear(
			(real)(sound->fade_lower_time - time_offset),
			(real)(sound->fade_upper_time - time_offset),
			(real)(g_sound_manager_globals->render_time - time_offset),
			sound->fade_lower_time < sound->fade_upper_time);
		real_decibel fade_db_min = sound->fade_lower_time < sound->fade_upper_time ? sound->fade_db_reference : k_minimum_sound_gain_db;
		real_decibel fade_db_max = sound->fade_lower_time >= sound->fade_upper_time ? sound->fade_db_reference : k_maximum_sound_gain_db;

		switch (sound->fade_mode)
		{
		case _sound_fade_mode_linear:
			fade_db = real_decibel_interpolate(_sound_gain_scale_intensity, fade_db_min, fade_db_max, scale);
			break;

		case _sound_fade_mode_crossfade:
			fade_db = real_decibel_interpolate(_sound_gain_scale_power, fade_db_min, fade_db_max, scale);
			break;

		default:
			match_halt(THIS_FILE, 4308);
			break;
		}

		fade_db = pin_gain_db(fade_db);
	}

	return fade_db;
}

real_decibel sound_calculate_fade_db_value(short fade_mode, real time, real time_till_end)
{
	real scale = fabs(time / time_till_end);
	real_decibel fade_db;

	scale = PIN(scale, 0.0f, 1.0f);

	if (time_till_end < 0.0f)
	{
		scale = 1.0f - scale;
	}

	switch (fade_mode)
	{
	case _sound_fade_mode_linear:
		fade_db = scale_real_decibel(_sound_gain_scale_intensity, k_maximum_sound_gain_db, scale);
		break;

	case _sound_fade_mode_crossfade:
		fade_db = scale_real_decibel(_sound_gain_scale_power, k_maximum_sound_gain_db, scale);
		break;

	default:
		match_vassert(THIS_FILE, 4251, false, "unreachable");
		break;
	}

	return fade_db;
}

static bool sound_is_looping(long sound_index)
{
	sound_datum *sound = sound_get(sound_index);

	return TEST_BIT(k_sound_type_loop_flags, sound->type);
}

bool sound_track_and_update(long sound_index, s_sound_tracker const *tracker, c_sound_datum_flags *out_sound_flags)
{
	match_assert(THIS_FILE, 2463, tracker);

	sound_datum *sound = sound_get(sound_index);
	bool continue_playing = true;
	sound_definition const *definition = sound_definition_get(sound->definition_index);

	if (tracker)
	{
		if (tracker->track_proc(sound->source_identifier, sound->definition_index, sound->track_data, &sound->source))
		{
			continue_playing = true;
		}
		else
		{
			continue_playing = !sound_is_looping(sound_index) && !match_assert_return(THIS_FILE, 2481, sound_class_get(definition))->stops_when_attached_to_object();
			out_sound_flags->set(_sound_stop_tracking_bit, true);
		}
	}

	return continue_playing;
}

static bool channel_can_pause(short channel_index)
{
	bool can_pause = true;
	sound_channel_datum const *channel = channel_get(channel_index);

	if (channel->sound_index != NONE)
	{
		sound_datum const *sound = sound_get(channel->sound_index);

		match_assert(THIS_FILE, 3946, sound);

		sound_definition const *definition = sound_definition_get(sound->definition_index);

		match_assert(THIS_FILE, 3948, definition);

		if (IN_RANGE(definition->class_index, 0, NUMBER_OF_SOUND_CLASSES - 1))
		{
			can_pause = !sound_class_get(definition)->plays_during_pause();
		}
	}

	return can_pause;
}

static void channel_pause(short channel_index)
{
	sound_channel_datum *channel = channel_get(channel_index);

	if (channel->hardware_source_index != NONE && !channel->paused && channel_can_pause(channel_index))
	{
		platform_sound_source_pause(channel->hardware_source_index);
		channel->paused = true;
	}
}

void sound_pause(e_sound_pause_state new_state)
{
	if (sound_is_active())
	{
		bool paused = new_state == _sound_pause_state_pausing;

		if (paused != g_sound_manager_globals->paused)
		{
			g_sound_manager_globals->recursion_lock = true;
			g_sound_manager_globals->paused = paused;

			switch (new_state)
			{
				case _sound_pause_state_pausing:
				{
					for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
					{
						channel_pause((short)channel_index);
					}

					platform_sound_pause();
					break;
				}
				case _sound_pause_state_resuming:
				{
					for (long channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
					{
						channel_restore_from_pause((short)channel_index);
					}

					sound_playback_controllers_synch_playback(true);
					platform_sound_unpause();
					g_sound_manager_globals->system_render_time = system_milliseconds();
					break;
				}
			}

			g_sound_manager_globals->recursion_lock = false;
		}
	}
}

void reset_platform_sound_mix(void)
{
	s_sound_globals_definition const *sound_globals = GAME_GLOBALS_GET_BLOCK_ELEMENT(scenario_get_game_globals(), sound_globals, 0, s_sound_globals_definition);

	match_assert(THIS_FILE, 937, sound_globals);

	if (sound_globals->sound_mix_reference.index != NONE)
	{
		s_sound_mix_configuration_definition const *sound_mix = match_assert_return(THIS_FILE, 941, sound_mix_configuration_get(sound_globals->sound_mix_reference.index));

		g_sound_manager_globals->game_fade_delay = sound_mix->global_mix.game_fade_delay;
		g_sound_manager_globals->game_fade_out_time = sound_mix->global_mix.game_fade_out_time;
		g_sound_manager_globals->game_fade_in_time = sound_mix->global_mix.game_fade_in_time;
	}
}

long source_audible(s_sound_source const *source, real minimum_audible_distance, real maximum_distance, real *out_closest_distance)
{
	long best_listener_index = NONE;
	real minimum_distance = k_real_max;

	if (source->spatialization_mode != _sound_spatialization_mode_absolute)
	{
		if (minimum_audible_distance <= 0.001f)
		{
			best_listener_index = players_first_active_user();
			minimum_distance = 0.0f;
		}
	}
	else
	{
		real minimum_distance_squared = k_real_max;
		real minimum_audible_distance_squared = minimum_audible_distance * minimum_audible_distance;

		for (long listener_index = 0; listener_index < k_number_of_users; listener_index++)
		{
			s_sound_listener const *listener = sound_listener_get(listener_index);

			if (listener->valid)
			{
				real distance_squared = source_distance_squared(listener_index, source);

				if (distance_squared >= minimum_audible_distance_squared && distance_squared < minimum_distance_squared)
				{
					best_listener_index = listener_index;
					minimum_distance_squared = distance_squared;
				}
			}
		}

		minimum_distance = square_root(minimum_distance_squared);

		{
			real occlusion_multiplier = minimum_distance / maximum_distance;

			if (sound_occluded_simply(best_listener_index, source, occlusion_multiplier))
			{
				best_listener_index = NONE;
			}
		}

		if (!source->flags.test(_sound_source_radioize_hack_bit) && !source->flags.test(_sound_source_always_use_speakers_bit))
		{
			if (minimum_distance_squared > maximum_distance * maximum_distance)
			{
				best_listener_index = NONE;
				minimum_distance = k_real_max;
			}
		}
		else if (best_listener_index == NONE)
		{
			best_listener_index = players_first_active_user();
		}
	}

	match_assert(THIS_FILE, 2337, best_listener_index==NONE || (best_listener_index>=0 && best_listener_index<k_number_of_users));

	if (out_closest_distance)
	{
		*out_closest_distance = minimum_distance;
	}

	return best_listener_index;
}

void sound_initialize_for_new_map(void)
{
	g_sound_manager_globals->game_fade_scale = 1.0f;
	g_sound_manager_globals->game_active = true;
	g_sound_manager_globals->system_render_time = system_milliseconds();
	g_sound_manager_globals->render_time = 0;
	g_sound_manager_globals->active_ducker_type = _sound_class_ducker_none;
	g_sound_manager_globals->last_ducker_type = _sound_class_ducker_none;
	g_sound_manager_globals->active_reverbs[0].reverb_gain = 0.0f;
	g_sound_manager_globals->active_reverbs[0].sound_environment_index = NONE;
	g_sound_manager_globals->active_reverbs[0].azimuth_image.start_angle = 0.0f;
	g_sound_manager_globals->active_reverbs[0].azimuth_image.end_angle = 2.0f * _pi;
	g_sound_manager_globals->active_reverbs[1].reverb_gain = 0.0f;
	g_sound_manager_globals->active_reverbs[1].sound_environment_index = NONE;
	g_sound_manager_globals->active_reverbs[1].azimuth_image.start_angle = 0.0f;
	g_sound_manager_globals->active_reverbs[1].azimuth_image.end_angle = 0.0f;

	for (long user_index = 0; user_index < k_number_of_users; user_index++)
	{
		s_sound_listener *listener = sound_listener_get(user_index);

		listener->valid = false;
	}

	reset_platform_sound_mix();
	platform_sound_reset();
	platform_sound_codec_set_memory_size(game_is_ui_shell());
}

void sound_initialize_for_new_structure_bsp(void)
{
	if (sound_is_active())
	{
		for (long sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
		{
			sound_datum *sound = sound_get(sound_index);

			if (sound->source.spatialization_mode == _sound_spatialization_mode_absolute)
			{
				location location;

				scenario_location_from_point(&location, &sound->source.location.position);
				sound->source.location.game_location = location;
			}
		}

		for (long user_index = 0; user_index < k_number_of_users; user_index++)
		{
			s_sound_listener *listener = sound_listener_get(user_index);

			if (listener->valid)
			{
				listener->leaf_index = scenario_leaf_index_from_point(&listener->matrix.position);
				listener->cluster_index = scenario_cluster_index_from_leaf_index(listener->leaf_index);
			}
		}

		looping_sound_initialize_for_new_structure_bsp();
	}
}

e_sound_promotion_result sound_definition_promote(long definition_index, long *out_promotion_rule_index)
{
	e_sound_promotion_result result = _sound_promotion_do;
	sound_definition *definition = sound_definition_get(definition_index);

	match_assert(THIS_FILE, 1832, out_promotion_rule_index);

	s_sound_promotion_parameters *promotion = sound_definition_try_and_get_promotion_parameters(definition);

	if (promotion)
	{
		match_assert(THIS_FILE, 1840, promotion->runtime_active_promotion_index==NONE || IN_RANGE(promotion->runtime_active_promotion_index, 0, promotion->rules.count-1));

		if (promotion->runtime_suppression_timeout <= g_sound_manager_globals->render_time)
		{
			promotion->runtime_active_promotion_index = NONE;
			promotion->runtime_suppression_timeout = 0;
		}

		long time_since_last_promotion_check = g_sound_manager_globals->render_time - promotion->runtime_last_promotion_time;

		for (long promotion_timer_index = 0; promotion_timer_index < promotion->runtime_timers.count; promotion_timer_index++)
		{
			long *promotion_timer = TAG_BLOCK_GET_ELEMENT(&promotion->runtime_timers, promotion_timer_index, long);

			*promotion_timer -= time_since_last_promotion_check;
			*promotion_timer = FLOOR(*promotion_timer, 0);
		}

		long current_promotion_rule_index = 0;

		while (current_promotion_rule_index < promotion->rules.count)
		{
			long *promotion_timer = TAG_BLOCK_GET_ELEMENT(&promotion->runtime_timers, current_promotion_rule_index, long);
			s_sound_promotion_rule const *promotion_rule = TAG_BLOCK_GET_ELEMENT(&promotion->rules, current_promotion_rule_index, s_sound_promotion_rule);

			*promotion_timer += promotion_rule->impulse_promotion_time;
			if (promotion_rule->maximum_playing_count > 0
				&& *promotion_timer >= promotion_rule->promotion_rollover_time
				&& current_promotion_rule_index < promotion->rules.count - 1)
			{
				*promotion_timer = 0;
				current_promotion_rule_index++;
			}
			else
			{
				break;
			}
		}

		*out_promotion_rule_index = current_promotion_rule_index;

		result = current_promotion_rule_index <= promotion->runtime_active_promotion_index
			&& g_sound_manager_globals->render_time < promotion->runtime_suppression_timeout
			? _sound_promotion_dont_play
			: _sound_promotion_do;

		{
			s_sound_promotion_rule const *promotion_rule = TAG_BLOCK_GET_ELEMENT(&promotion->rules, current_promotion_rule_index, s_sound_promotion_rule);

			if (current_promotion_rule_index >= promotion->runtime_active_promotion_index && result == _sound_promotion_do)
			{
				promotion->runtime_active_promotion_index = current_promotion_rule_index;
				promotion->runtime_suppression_timeout = (long)(g_sound_manager_globals->render_time + promotion_rule->playback_suppression_time * 1000.0f);
			}
		}

		promotion->runtime_last_promotion_time = g_sound_manager_globals->render_time;
	}
	else
	{
		*out_promotion_rule_index = NONE;
	}

	return result;
}

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

void channel_queue_sound(short channel_index, s_sound_permutation *permutation, short chunk_index)
{
	sound_channel_datum *channel = channel_get(channel_index);
	match_assert(THIS_FILE, 3902, channel->hardware_source_index!=NONE);

	short state = platform_sound_source_get_state(channel->hardware_source_index);
	match_assert(THIS_FILE, 3907, state!=_sound_source_full);

	s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(permutation, chunk_index);

	if (channel->queued_permutation)
	{
		profile_enter(L"sound_cqs_release");
		sound_permutation_release(sound_permutation_get_chunk(channel->queued_permutation, channel->queued_chunk_index));
		profile_exit();

		channel->queued_chunk_index = NONE;
	}

	{
		profile_enter(L"sound_cqs_queue_sound");
		platform_sound_source_queue_sound(channel->hardware_source_index, chunk);
		profile_exit();
	}

	{
		profile_enter(L"sound_cqs_add_ref");
		sound_permutation_add_reference(chunk);
		profile_exit();
	}

	if (channel->playing_permutation)
	{
		channel->queued_permutation = permutation;
		channel->queued_chunk_index = chunk_index;
	}
	else
	{
		channel->playing_permutation = permutation;
		channel->playing_chunk_index = chunk_index;
		channel->estimated_elapsed_seconds = 0.0f;
	}
}

bool sound_preempts_sound(long challenger_sound_index, long champion_sound_index, real challenger_distance_squared)
{
	sound_datum *challenger = match_assert_return(THIS_FILE, 3069, sound_get(challenger_sound_index));
	sound_definition *challenger_definition = match_assert_return(THIS_FILE, 3070, sound_definition_get(challenger->definition_index));
	sound_datum *champion = match_assert_return(THIS_FILE, 3071, sound_get(champion_sound_index));
	sound_definition *champion_definition = match_assert_return(THIS_FILE, 3072, sound_definition_get(champion->definition_index));

	match_assert(THIS_FILE, 3074, challenger_sound_index!=champion_sound_index);

	long challenge_priority = sound_class_get(challenger_definition)->priority;
	long champion_priority = sound_class_get(champion_definition)->priority;

	return challenge_priority > champion_priority
		|| (challenge_priority == champion_priority
			&& (challenger->definition_index != champion->definition_index
				? challenger_distance_squared < source_distance_squared(champion->listener_index, &champion->source)
				: challenger->promotion_rule_index > champion->promotion_rule_index
					|| (challenger->promotion_rule_index == champion->promotion_rule_index
						&& challenger_distance_squared < source_distance_squared(champion->listener_index, &champion->source))));
}

short sound_find_like_channel(long sound_index, short *channel_indices, short channel_count)
{
	sound_datum *sound = sound_get(sound_index);
	sound_definition *definition = sound_definition_get(sound->definition_index);
	long longest_sound_time = 0;
	short best_channel_index = NONE;

	for (short channel_index_index = 0; channel_index_index < channel_count; channel_index_index++)
	{
		short channel_index = channel_indices[channel_index_index];
		sound_datum *sound_in_channel = sound_get(sound_channel_get(channel_index)->sound_index);
		long play_time = g_sound_manager_globals->render_time - sound_in_channel->start_time;

		if ((play_time >= sound_class_get(definition)->preemption_time && play_time > longest_sound_time)
			|| sound->promotion_rule_index > sound_in_channel->promotion_rule_index)
		{
			best_channel_index = channel_index;
			longest_sound_time = play_time;
		}
	}

	return best_channel_index;
}

short sound_find_best_channel(long sound_index, e_sound_event_stop_reason *out_stop_reason)
{
	short best_channel_index = NONE;
	sound_datum *sound = sound_get(sound_index);
	short channel_index;
	long best_sound_index = NONE;
	real sound_distance_squared = source_distance_squared(sound->listener_index, &sound->source);
	real best_distance_squared;

	match_assert(THIS_FILE, 2993, out_stop_reason);

	*out_stop_reason = _sound_stopped_unknown;

	for (channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum *channel = sound_channel_get(channel_index);

		if (sound_valid_for_channel(sound_definition_get(sound->definition_index), channel->type_index))
		{
			if (channel->sound_index == NONE)
			{
				best_channel_index = channel_index;
				break;
			}
			else if (sound_preempts_sound(sound_index, channel->sound_index, sound_distance_squared)
				&& (best_channel_index == NONE || sound_preempts_sound(best_sound_index, channel->sound_index, best_distance_squared)))
			{
				sound_datum *best_sound = sound_get(channel->sound_index);

				*out_stop_reason = _sound_stopped_preempted_less_important;
				best_channel_index = channel_index;
				best_sound_index = channel->sound_index;
				best_distance_squared = source_distance_squared(best_sound->listener_index, &best_sound->source);
			}
		}
	}

	return best_channel_index;
}

void sound_channel_summary_build(sound_channel_summary *summary, long sound_index)
{
	sound_datum const *sound = match_assert_return(THIS_FILE, 2742, sound_get(sound_index));
	sound_definition const *definition = match_assert_return(THIS_FILE, 2743, sound_definition_get(sound->definition_index));
	short channel_index;

	summary->like_source_any_other_sound_started_playing_this_tick = false;
	summary->like_definition_count = 0;
	summary->like_source_count = 0;
	summary->maximum_instance_count = sound_class_get(definition)->maximum_number_per_definition;
	summary->maximum_source_instance_count = sound_class_get(definition)->maximum_number_per_object;

	match_assert(THIS_FILE, 2752, summary->maximum_source_instance_count<=MAXIMUM_SOUND_INSTANCES_PER_DEFINITION);
	match_assert(THIS_FILE, 2753, summary->maximum_instance_count<=MAXIMUM_SOUND_INSTANCES_PER_OBJECT_PER_DEFINITION);

	for (channel_index = 0; channel_index < g_sound_manager_globals->channel_count; channel_index++)
	{
		sound_channel_datum const *channel = sound_channel_get(channel_index);

		if (channel->sound_index != NONE && channel->sound_index != sound_index)
		{
			sound_datum const *other_sound = sound_get(channel->sound_index);

			if (sound_valid_for_channel(sound_definition_get(sound->definition_index), channel->type_index) && sound->definition_index == other_sound->definition_index)
			{
				if (summary->like_definition_count < MAXIMUM_SOUND_INSTANCES_PER_DEFINITION)
				{
					summary->like_definition_channels[summary->like_definition_count++] = channel_index;
				}

				if (sound->source_identifier != NONE
					&& other_sound->source_identifier != NONE
					&& sound->tracker == other_sound->tracker
					&& (sound->source_identifier == other_sound->source_identifier
						|| (sound->tracker->identifiers_are_equivalent
							&& sound->tracker->identifiers_are_equivalent(sound->source_identifier, sound->track_data, other_sound->source_identifier, other_sound->track_data))))
				{
					if (summary->like_source_count < MAXIMUM_SOUND_INSTANCES_PER_DEFINITION)
					{
						summary->like_source_channels[summary->like_source_count++] = channel_index;
					}

					if (g_sound_manager_globals->render_time == other_sound->start_time)
					{
						summary->like_source_any_other_sound_started_playing_this_tick = true;
					}
				}
			}
		}
	}
}

void sound_opus_dispose_from_old_map(void);

void sound_dispose_from_old_map(void)
{
	if (!g_sound_manager_globals->paused && sound_is_active())
	{
		long time = system_milliseconds();
		long sound_index;
		real const fadeout_time = 0.3f;
		bool faded_sounds = false;

		for (sound_index = data_next_index(g_sound_data, NONE); sound_index != NONE; sound_index = data_next_index(g_sound_data, sound_index))
		{
			sound_start_fade(_sound_fade_mode_linear, _sound_fade_out_cleanup_all, fadeout_time, NONE, sound_index);
			faded_sounds = true;
		}

		while (faded_sounds && system_milliseconds() < time + fadeout_time * 1000.0f)
		{
			sound_idle();
		}
	}

	sound_stop_all(0);
	g_sound_manager_globals->game_active = false;
	sound_effect_manager_dispose_from_old_map();
	looping_sound_dispose_from_old_map();
	sound_playback_controllers_dispose_from_old_map();

	platform_sound_reset();
	sound_opus_dispose_from_old_map();
}
