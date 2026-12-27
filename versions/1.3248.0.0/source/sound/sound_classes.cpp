#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#ifdef TAG_BUILD
#include "architect/h2alang/h2alang.h"
#endif
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "hs/hs.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "tag_files/tag_field_values.h"
#include "tag_files/tag_groups.h"
#include "toolbox/tag_helpers.h"
#endif
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_classes.cpp"

enum
{
	_sound_class_disable_ducker_bit = 0
};

enum
{
	_sound_class_update_gain_bounds = 0
};

/* ---------- types */

struct sound_class_datum
{
	real_decibel desired_gain_db;
	real_decibel gain_db;
	real seconds;
	unsigned short flags;
	unsigned short pad;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
static wchar_t *sound_class_format(long tag_index, tag_block *block, long class_index, wchar_t *string, long string_size);
#endif

#ifdef DEBUG
sound_class_datum *sound_class_datum_get(short index);
#else
#define sound_class_datum_get(index) (&sound_class_data[index])
#endif

/* ---------- globals */

char const *sound_class_names[NUMBER_OF_SOUND_CLASSES] =
{
	"projectile_impact",
	"projectile_detonation",
	"projectile_flyby",
	"",
	"weapon_fire",
	"weapon_ready",
	"weapon_reload",
	"weapon_empty",
	"weapon_charge",
	"weapon_overheat",
	"weapon_idle",
	"weapon_melee",
	"weapon_animation",
	"object_impacts",
	"particle_impacts",
	"",
	"",
	"",
	"unit_footsteps",
	"unit_dialog",
	"unit_animation",
	"",
	"vehicle_collision",
	"vehicle_engine",
	"vehicle_animation",
	"",
	"device_door",
	"",
	"device_machinery",
	"device_stationary",
	"",
	"",
	"music",
	"ambient_nature",
	"ambient_machinery",
	"",
	"huge_ass",
	"object_looping",
	"cinematic_music",
	"",
	"",
	"",
	"",
	"",
	"",
	"cortana_mission",
	"cortana_cinematic",
	"mission_dialog",
	"cinematic_dialog",
	"scripted_cinematic_foley",
	"game_event",
	"ui",
	"test",
	"multilingual_test"
};

#ifdef TAG_BUILD
/* the names of these three are guesses */
static real_decibel const k_default_gain_lower_bound_db = { -20.0f };
static real_decibel const k_dialog_reverb_gain_db = { -14.0f };
static real_decibel const k_vehicle_engine_reverb_gain_db = { -20.0f };

/* what a new tag of sound classes begins with */
static sound_class_definition const default_sound_class_definitions[NUMBER_OF_SOUND_CLASSES] =
{
	/* projectile_impact */
	{ 6, 4, 100, 0, 0, 4, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.4f, 8.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* projectile_detonation */
	{ 4, 1, 200, 0, 0, 5, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 8.0f, 120.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* projectile_flyby */
	{ 6, 4, 100, 0, 0, 4, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.4f, 8.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	/* weapon_fire */
	{ 8, 2, 0, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 4.0f, 70.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_ready */
	{ 4, 1, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_reload */
	{ 8, 2, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_empty */
	{ 4, 1, 60, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_charge */
	{ 4, 1, 500, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_overheat */
	{ 4, 1, 500, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_idle */
	{ 4, 1, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_melee */
	{ 4, 1, 500, 0, 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* weapon_animation */
	{ 4, 1, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* object_impacts */
	{ 4, 1, 100, 0, 0, 3, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* particle_impacts */
	{ 4, 1, 100, 0, 0, 3, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* unused */
	{ 4, 1, 1000, 0, 0, 3, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	/* unit_footsteps */
	{ 4, 1, 200, 0, 0, 3, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 10.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* unit_dialog */
	{ 4, 1, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_multilingual_bit), 0, 3, _sound_cache_miss_mode_postpone, k_dialog_reverb_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* unit_animation */
	{ 8, 2, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	/* vehicle_collision */
	{ 4, 2, 400, 0, 0, 3, _sound_cache_miss_mode_discard, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.4f, 8.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* vehicle_engine */
	{ 8, 3, 100, 0, 0, 3, _sound_cache_miss_mode_postpone, k_vehicle_engine_reverb_gain_db, k_minimum_sound_gain_db, 1.4f, 8.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* vehicle_animation */
	{ 10, 2, 500, FLAG(_sound_class_stops_with_object_bit), 0, 4, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 9.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	/* device_door */
	{ 4, 1, 100, 0, 0, 2, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* unused */
	{ 4, 1, 100, 0, 0, 2, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* device_machinery */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* device_stationary */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	/* music */
	{ 4, 4, 100, FLAG(_sound_class_scripted_bit), 0, 2, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* ambient_nature */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* ambient_machinery */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* unused */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* huge_ass */
	{ 4, 1, 100, 0, 0, 1, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 100.0f, 300.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* object_looping */
	{ 4, 1, 100, 0, 0, 3, _sound_cache_miss_mode_postpone, k_half_amplitude_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* cinematic_music */
	{ 4, 4, 100, FLAG(_sound_class_scripted_bit), 0, 2, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* unused */
	{ 4, 1, 100, 0, 0, 4, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.5f, 3.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	{ 0 }, /* unused */
	/* unused */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 6, _sound_cache_miss_mode_postpone, k_dialog_reverb_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* cortana_mission */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 6, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* cortana_cinematic */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 5, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* mission_dialog */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 6, _sound_cache_miss_mode_postpone, k_dialog_reverb_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* cinematic_dialog */
	{ 4, 4, 100, FLAG(_sound_class_speech_bit) | FLAG(_sound_class_scripted_bit) | FLAG(_sound_class_multilingual_bit), 0, 6, _sound_cache_miss_mode_postpone, k_dialog_reverb_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* scripted_cinematic_foley */
	{ 4, 4, 100, FLAG(_sound_class_scripted_bit), 0, 2, _sound_cache_miss_mode_postpone, k_minimum_sound_gain_db, k_minimum_sound_gain_db, 0.9f, 5.0f, k_default_gain_lower_bound_db, k_unity_sound_gain_db },
	/* game_event */
	{ 4, 1, 100, 0, 0, 5, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* ui */
	{ 4, 1, 100, 0, 0, 5, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 3.0f, 20.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* test */
	{ 16, 16, 100, 0, 0, 0, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 1000.0f, k_unity_sound_gain_db, k_unity_sound_gain_db },
	/* multilingual_test */
	{ 16, 16, 100, FLAG(_sound_class_multilingual_bit), 0, 0, _sound_cache_miss_mode_postpone, k_unity_sound_gain_db, k_minimum_sound_gain_db, 1.0f, 1000.0f, k_unity_sound_gain_db, k_unity_sound_gain_db }
};
#endif

sound_class_datum *sound_class_data;
static bool sound_class_data_valid;
s_sound_class_debug_definition g_sound_class_debug_info[NUMBER_OF_SOUND_CLASSES];

bool sound_class_is_music(short class_index)
{
	return class_index == _sound_class_music || class_index == _sound_class_cinematic_music;
}

real_decibel sound_class_get_gain_db(short class_index)
{
	return sound_class_datum_get(class_index)->gain_db;
}

bool sound_class_get_ducker_enabled(short class_index)
{
	return !TEST_BIT(sound_class_datum_get(class_index)->flags, _sound_class_disable_ducker_bit);
}

void sound_class_set_gain(char const *substring, real gain, real time)
{
	sound_class_set_gain_db(substring, real_gain_to_decibels(gain), time);
}

void sound_class_set_gain_db(char const *substring, real_decibel gain_db, real time);

void scripting_sound_class_set_gain(char const *substring, real gain, short hs_ticks)
{
	sound_class_set_gain(substring, gain, hs_ticks_to_seconds(hs_ticks));
}

void scripting_sound_class_set_gain_db(char const *substring, real gain_in_decibels, short hs_ticks)
{
	sound_class_set_gain_db(substring, convert_real_to_decibels_direct(gain_in_decibels), hs_ticks_to_seconds(hs_ticks));
}
