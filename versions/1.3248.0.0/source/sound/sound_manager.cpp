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
real sound_source_calculate_distance_rolloff_factor_direct(s_sound_source const *source, long definition_index, real distance);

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

s_sound_listener *listener_get_internal(long user_index);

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

bool first_person_spatialization(long user_index)
{
	long const k_first_person_spatialization_modes = FLAG(_director_perspective_first_person) | FLAG(_director_perspective_third_person);
	bool result = TEST_MASK(FLAG(director_get_perspective(user_index)), k_first_person_spatialization_modes);

	return result;
}

real sound_source_calculate_distance_rolloff_factor_direct(s_sound_source const *source, long definition_index, real distance)
{
	real minimum_distance = MAX(sound_source_get_minimum_distance(source, definition_index), 0.001f);
	real maximum_distance = sound_source_get_maximum_distance(source, definition_index);

	return calculate_distance_attenuation(minimum_distance, maximum_distance, distance);
}
