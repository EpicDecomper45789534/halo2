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

__declspec(noinline) s_sound_listener *listener_get_internal(long user_index)
{
	match_assert(THIS_FILE, 222, user_index>=0 && user_index<k_number_of_users);

	return &g_sound_manager_globals->listeners[user_index];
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

bool sound_make_permutation_ready(sound_datum *sound);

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

sound_channel_datum *channel_get(short index)
{
	match_assert(THIS_FILE, 215, index>=0 && index<g_sound_manager_globals->channel_count);

	return &g_sound_channels[index];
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

__declspec(noinline) real normalize_and_clamp_linear(real start, real end, real middle, bool less_than_goes_to_zero);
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

static void source_get_position(long listener_index, s_sound_source const *source, real_point3d *position)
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
