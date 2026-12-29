/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/errors.h"
#include "game/cheats.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "hs/hs.h"
#include "input/input.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\cheats.c"

#define CHEATS_FILE_PATH "d:\\cheats.txt"

enum
{
	MAXIMUM_CHEAT_STRING_LENGTH = 200,
	MAXIMUM_CHEAT_REFERENCES = 16
};

/* ---------- prototypes */

static void cheat_objects(struct game_globals_tag_reference const *references, short name_count);
static long cheat_player_index(void);

/* ---------- globals */

struct cheat_globals cheat;

static char cheat_strings[NUMBER_OF_GAMEPAD_BUTTONS][MAXIMUM_CHEAT_STRING_LENGTH];

/* ---------- code */

void cheats_initialize(void)
{
	csmemset(cheat_strings, 0, sizeof(cheat_strings));
}

void cheats_dispose(void)
{
}

void cheats_dispose_from_old_map(void)
{
}

void cheats_update(void)
{
	if (cheat.controller_enabled)
	{
		short local_player_index;

		for (local_player_index = local_player_get_next(NONE); local_player_index != NONE; local_player_index = local_player_get_next(local_player_index))
		{
			struct gamepad_state const *gamepad = input_get_gamepad_state(local_player_index);

			if (gamepad && gamepad->button_frames[_gamepad_binary_button_back] > 0)
			{
				short button_index;

				for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
				{
					if (cheat_strings[button_index][0] && gamepad->button_frames[button_index] > 0)
					{
						director_inhibit_input(local_player_index);

						if (gamepad->button_frames[button_index] == 1)
						{
							console_printf(FALSE, cheat_strings[button_index]);
							if (!hs_compile_and_evaluate(cheat_strings[button_index]))
							{
								cheat_strings[button_index][0] = '\0';
							}
						}
					}
				}
			}
		}
	}
}

void cheats_load(void)
{
	FILE *cheat_file = fopen(CHEATS_FILE_PATH, "r");

	if (cheat_file)
	{
		short button_index;

		for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
		{
			char *cheat_string = cheat_strings[button_index];

			if (fgets(cheat_string, sizeof(cheat_strings[button_index]) - 1, cheat_file))
			{
				csstrtok(cheat_string, "\r\n\t;");
				if ((button_index == _gamepad_binary_button_back || button_index == _gamepad_binary_button_start) &&
					cheat_string[0])
				{
					cheat_string[0] = '\0';
					error(_error_silent, "Cannot execute cheats attached to the back or start button");
				}
			}
		}

		fclose(cheat_file);
	}
}

void cheat_active_camouflage_local_player(short local_player_index)
{
	if (local_player_index >= 0 && local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
	{
		long player_index = local_player_get_player_index(local_player_index);

		if (player_index != NONE)
		{
			struct player_datum *player = player_get(player_index);
			struct unit_datum *unit = unit_get(player->unit_index);

			unit->unit.active_camouflage = 1.0f;
			if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
			{
				SET_FLAG(unit->unit.flags, _unit_super_camouflaged_bit, TRUE);
			}
			SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, TRUE);
		}
	}
}

static long cheat_player_index(void)
{
	long result_index = NONE;
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while (player = (struct player_datum *)data_iterator_next(&iterator))
	{
		if (player->unit_index != NONE)
		{
			result_index = iterator.index;
			break;
		}
	}

	return result_index;
}

void cheats_initialize_for_new_map(void)
{
	cheats_load();
}

void cheat_teleport_to_camera(void)
{
	long player_index = cheat_player_index();

	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (player->local_player_index != NONE)
		{
			struct observer_result const *result = observer_get_camera(player->local_player_index);

			match_assert(THIS_FILE, 256, result);

			if (result->location.cluster_index != NONE)
			{
				long object_index = unit_get(player->unit_index)->object.parent_object_index;

				if (object_index == NONE)
				{
					object_index = player->unit_index;
				}

				object_set_position(object_index, &result->position, NULL, NULL);
			}
			else
			{
				terminal_printf(global_real_argb_orange, "Camera is outside BSP... cannot initiate teleportation...");
			}
		}
	}
}

void cheat_active_camouflage(void)
{
	long player_index = cheat_player_index();

	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);
		struct unit_datum *unit = unit_get(player->unit_index);

		unit->unit.active_camouflage = 1.0f;
		if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
		{
			SET_FLAG(unit->unit.flags, _unit_super_camouflaged_bit, TRUE);
		}
		SET_FLAG(unit->unit.flags, _unit_active_camouflaged_bit, TRUE);
	}
}

static void cheat_objects(struct game_globals_tag_reference const *references, short name_count)
{
	long player_index = cheat_player_index();

	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);
		struct unit_datum *unit = unit_get(player->unit_index);
		real_point3d origin;
		real_vector3d forward;
		real_vector3d up;
		short name_index;

		object_get_origin(player->unit_index, &origin);
		object_get_orientation(player->unit_index, &forward, &up);

		for (name_index = 0; name_index < name_count; name_index++)
		{
			long definition_index = references[name_index].reference.index;

			if (definition_index != NONE)
			{
				struct object_placement_data data;
				real angle_step = MIN(_full_circle / name_count, _pi / 8.0f);
				real angle = arctangent(forward.i, forward.j) + (name_index - name_count / 2) * angle_step;

				object_placement_data_new(&data, definition_index, NONE);
				data.position.x = (real)cos(angle) * 1.5f + origin.x;
				data.position.y = (real)sin(angle) * 1.5f + origin.y;
				data.position.z = origin.z + 0.8f;
				data.forward = forward;
				data.up = up;
				object_new(&data);
			}
		}
	}
}

void cheat_all_weapons(void)
{
	struct game_globals *game_globals = scenario_get_game_globals();
	struct game_globals_tag_reference *references = game_globals->weapon_list.count ?
		TAG_BLOCK_GET_ELEMENT(&game_globals->weapon_list, 0, struct game_globals_tag_reference) : NULL;

	if (references)
	{
		cheat_objects(game_globals->weapon_list.count ?
			TAG_BLOCK_GET_ELEMENT(&game_globals->weapon_list, 0, struct game_globals_tag_reference) : NULL,
			(short)game_globals->weapon_list.count);
	}
	else
	{
		long weapon_definition_index;
		short weapon_count = 0;
		struct game_globals_tag_reference weapon_references[MAXIMUM_CHEAT_REFERENCES];
		struct tag_iterator iterator;

		tag_iterator_new(&iterator, 'weap');

		while ((weapon_definition_index = tag_iterator_next(&iterator)) != NONE && weapon_count < NUMBEROF(weapon_references))
		{
			weapon_references[weapon_count++].reference.index = weapon_definition_index;
		}

		cheat_objects(weapon_references, weapon_count);
	}
}

void cheat_all_powerups(void)
{
	struct game_globals *game_globals = scenario_get_game_globals();

	cheat_objects(game_globals->cheat_powerups.count ?
		TAG_BLOCK_GET_ELEMENT(&game_globals->cheat_powerups, 0, struct game_globals_tag_reference) : NULL,
		(short)game_globals->cheat_powerups.count);
}

void cheat_all_vehicles(void)
{
	struct game_globals *game_globals = scenario_get_game_globals();

	if (game_globals->multiplayer_information.count)
	{
		cheat_objects((struct game_globals_tag_reference *)TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information)->vehicles.address,
			(short)TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information)->vehicles.count);
	}
}
