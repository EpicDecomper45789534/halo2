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

static long cheat_get_tag_definition(unsigned long group_tag, char const *tag_path, bool local);
bool cheat_drop_object(unsigned long drop_group_tag, char const *drop_tag_path, unsigned long base_group_tag, long object_definition_index, long shader_definition_index, real_point3d const *position, real_vector3d const *forward);
static bool cheat_drop_effect(unsigned long drop_group_tag, char const *drop_tag_path, long effect_definition_index, real_point3d const *position, real_vector3d const *forward);

/* ---------- globals */

char const *k_cheat_shader_scenery_path = "test\\shader_drop_object\\shader_drop_object";

static bool ice_cream_flavor_stocked[k_ice_cream_flavor_count];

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

void cheat_drop_tag_name(char const *tag_name)
{
	char tagnamebuf[256];
	char *separator;
	unsigned long group_tag = NONE;
	bool success = false;

	csstrnzcpy(tagnamebuf, tag_name, sizeof(tagnamebuf));
	separator = strrchr(tagnamebuf, '.');

	if (separator)
	{
		*separator = '\0';

	}

	if (group_tag == NONE)
	{
		unsigned long const tag_group_list[] =
		{
			VEHICLE_DEFINITION_TAG,
			BIPED_DEFINITION_TAG,
			CREATURE_DEFINITION_TAG,
			WEAPON_DEFINITION_TAG,
			CRATE_DEFINITION_TAG,
			EQUIPMENT_DEFINITION_TAG,
			MACHINE_DEFINITION_TAG,
			CONTROL_DEFINITION_TAG,
			LIGHT_FIXTURE_DEFINITION_TAG,
			PROJECTILE_DEFINITION_TAG,
			GARBAGE_DEFINITION_TAG,
			SOUND_SCENERY_DEFINITION_TAG,
			SCENERY_DEFINITION_TAG,
			SHADER_DEFINITION_TAG,
			EFFECT_DEFINITION_TAG
		};

		for (unsigned long tag_group_index = 0; tag_group_index < NUMBEROF(tag_group_list); tag_group_index++)
		{
			if (cheat_drop_tag(tag_group_list[tag_group_index], tagnamebuf, true))
			{
				success = true;
				break;
			}
		}

		if (!success)
		{
			error(_error_silent, "could not find any tags named '%s' to drop", tagnamebuf);
		}
	}
}

bool cheat_drop_tag(unsigned long group_tag, char const *tag_path, bool local)
{
	bool success = false;
	long tag_index = NONE;
	char const *group_name = "unknown";

	tag_index = cheat_get_tag_definition(group_tag, tag_path, local);

	if (tag_index != NONE)
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			s_observer_result const *camera = observer_try_and_get_camera(user_index);
			unsigned long base_group_tag;

			switch (group_tag)
			{
			case BIPED_DEFINITION_TAG:
			case CRATE_DEFINITION_TAG:
			case CREATURE_DEFINITION_TAG:
			case CONTROL_DEFINITION_TAG:
			case EQUIPMENT_DEFINITION_TAG:
			case GARBAGE_DEFINITION_TAG:
			case LIGHT_FIXTURE_DEFINITION_TAG:
			case MACHINE_DEFINITION_TAG:
			case PROJECTILE_DEFINITION_TAG:
			case SCENERY_DEFINITION_TAG:
			case SOUND_SCENERY_DEFINITION_TAG:
			case VEHICLE_DEFINITION_TAG:
			case WEAPON_DEFINITION_TAG:
				base_group_tag = OBJECT_DEFINITION_TAG;
				break;
			default:
				base_group_tag = group_tag;
				break;
			}

			random_seed_allow_use();

			if (camera)
			{
				switch (base_group_tag)
				{
				case OBJECT_DEFINITION_TAG:
					success = cheat_drop_object(group_tag, tag_path, base_group_tag, tag_index, NONE, &camera->position, &camera->forward);
					break;
				case SHADER_DEFINITION_TAG:
					success = cheat_drop_object(group_tag, tag_path, base_group_tag, cheat_get_tag_definition(SCENERY_DEFINITION_TAG, k_cheat_shader_scenery_path, local), tag_index, &camera->position, &camera->forward);
					break;
				case EFFECT_DEFINITION_TAG:
					success = cheat_drop_effect(group_tag, tag_path, tag_index, &camera->position, &camera->forward);
					break;
				default:
					error(_error_silent, "### ERROR don't know how to place tags of type '%s'", group_name);
					break;
				}
			}

			random_seed_disallow_use();
		}
	}
	else if (!local)
	{
		error(_error_silent, "### ERROR couldn't load tag '%s.%s' to place", tag_path, group_name);
	}

	return success;
}

static long cheat_get_tag_definition(unsigned long group_tag, char const *tag_path, bool local)
{
	long tag_index = tag_loaded(group_tag, tag_path);

	return tag_index;
}

static bool cheat_drop_effect(unsigned long drop_group_tag, char const *drop_tag_path, long effect_definition_index, real_point3d const *position, real_vector3d const *forward)
{
	match_assert_valid_real_normal3d(THIS_FILE, 870, forward);

	bool success = false;

	if (effect_definition_index != NONE)
	{
		unsigned long collision_flags = _collision_test_structure_geometry_flags;
		collision_result collision;
		real_vector3d displacement;

		scale_vector3d(forward, 1000.0f, &displacement);

		if (collision_test_vector(collision_flags, position, &displacement, NONE, NONE, &collision))
		{
			real_point3d point = collision.point;

			point.x -= (forward->i * 0.25f);
			point.y -= (forward->j * 0.25f);
			point.z -= (forward->k * 0.25f);
			effect_new_from_point_vector(effect_definition_index, &point, forward, &collision.plane.n, _match_all_markers, _effect_deterministic);
			success = true;
		}
		else
		{
			error(_error_silent, "### WARNING couldn't find location to drop effect '%s.effect'", drop_tag_path);
		}
	}
	else
	{
		error(_error_silent, "### ERROR couldn't load effect '%s.effect' to drop it", drop_tag_path);
	}

	return success;
}
