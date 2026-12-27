#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "devices/device_controls.h"
#include "devices/device_machines.h"
#include "effects/effects.h"
#include "effects/player_effects.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input.h"
#include "interface/hud_messaging.h"
#include "interface/terminal.h"
#include "items/equipment.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/crate_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "sound/sound_scenery.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\cheats.cpp"

#ifdef _XBOX
#define CHEATS_FILE_PATH "d:\\cheats.txt"
#else
#define CHEATS_FILE_PATH "cheats.txt"
#endif

enum
{
	MAXIMUM_CHEAT_STRING_LENGTH = 200,
	MAXIMUM_CHEAT_REFERENCES = 16
};

/* ---------- types */

struct s_game_globals_tag_reference
{
	tag_reference reference;
};

/* ---------- prototypes */

static void cheat_objects(s_game_globals_tag_reference const *references, short name_count);
static long cheat_player_index(void);
static long cheat_get_tag_definition(unsigned long group_tag, char const *tag_path, bool local);
static bool cheat_drop_object(unsigned long drop_group_tag, char const *drop_tag_path, unsigned long base_group_tag, long object_definition_index, long shader_definition_index, real_point3d const *position, real_vector3d const *forward);
static bool cheat_drop_effect(unsigned long drop_group_tag, char const *drop_tag_path, long effect_definition_index, real_point3d const *position, real_vector3d const *forward);

/* ---------- globals */

char const *k_cheat_shader_scenery_path = "test\\shader_drop_object\\shader_drop_object";

static bool ice_cream_flavor_stocked[k_ice_cream_flavor_count];
#ifndef TAG_BUILD

static string_id const ice_cream_flavor_messages[k_ice_cream_flavor_count] =
{
	_string_id_unlocked_extra_1,
	_string_id_unlocked_extra_2,
	_string_id_unlocked_extra_3,
	_string_id_unlocked_extra_4,
	_string_id_unlocked_extra_5,
	_string_id_unlocked_extra_6,
	_string_id_unlocked_extra_7,
	_string_id_unlocked_extra_8,
	_string_id_unlocked_extra_9,
	_string_id_unlocked_extra_10,
	_string_id_unlocked_extra_11,
	_string_id_unlocked_extra_12,
	_string_id_unlocked_extra_13,
	_string_id_unlocked_extra_14
};
#endif
cheat_globals cheat;
static char cheat_strings[NUMBER_OF_GAMEPAD_BUTTONS][MAXIMUM_CHEAT_STRING_LENGTH];

/* ---------- code */

bool cheats_process_gamepad(long user_index, gamepad_state const *gamepad)
{
	bool inhibit_input = false;

	if (cheat.controller_enabled && gamepad && user_index != NONE && !game_is_networked() && gamepad->button_frames[_gamepad_binary_button_back] > 0)
	{
		inhibit_input = true;

		for (long button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
		{
			if (cheat_strings[button_index][0] && gamepad->button_frames[button_index] == 1)
			{
				console_printf(cheat_strings[button_index]);

				if (!hs_compile_and_evaluate(cheat_strings[button_index], true))
				{
					cheat_strings[button_index][0] = '\0';
				}
			}
		}
	}

	return inhibit_input;
}
