#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "hs/hs.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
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

sound_class_datum *sound_class_data;
static bool sound_class_data_valid;
s_sound_class_debug_definition g_sound_class_debug_info[NUMBER_OF_SOUND_CLASSES];

/* ---------- public code */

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

s_sound_class_debug_definition *sound_class_debug_get(short class_index)
{
	match_assert(THIS_FILE, 1214, IN_RANGE(class_index, 0, NUMBER_OF_SOUND_CLASSES-1));

	return &g_sound_class_debug_info[class_index];
}

void sound_classes_show_in_channel_debug(char const *substring, bool show)
{
	for (short class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_debug_get(class_index)->suppress_channel_debug = !show;
		}
	}
}

void sound_classes_debug_sound_start(char const *substring, bool debug)
{
	for (short class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_debug_get(class_index)->dump_to_console = debug;
		}
	}
}

void debug_sound_classes_enable(char const *substring, unsigned char enabled)
{
	for (short class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
	{
		if (sound_class_names[class_index][0] && strstr(sound_class_names[class_index], substring))
		{
			sound_class_debug_get(class_index)->disabled = !enabled;
		}
	}
}
