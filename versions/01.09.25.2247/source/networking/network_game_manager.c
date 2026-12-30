/*
NETWORK_GAME_MANAGER.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "main/main.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_game_ui.h"
#include "text/unicode.h"

#include <stdlib.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\networking\\network_game_manager.c"

#define MAXIMUM_MACHINE_NAME_LENGTH 32
#define MAXIMUM_LOCAL_PLAYERS 4

/* ---------- prototypes */

static int __cdecl sort_network_players(void const *a, void const *b);
static void network_game_assign_players_to_team(struct network_game_data *game);

/* ---------- code */

void network_game_invalidate(
	struct network_game_data *game)
{
	long i;

	match_assert(THIS_FILE, 35, game);

	csmemset(game, 0, sizeof(*game));
	csmemset(&game->map, 0, sizeof(game->map));
	game->machine_count = 0;
	game->player_count = 0;

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		network_game_invalidate_machine(game, (word)i);
	}

	csmemset(game->players, NONE, sizeof(game->players));
	game->minimum_player_count = 2;
	game->maximum_player_count = MAXIMUM_NETWORK_PLAYER_COUNT;
	game->game_objects_created = FALSE;
}

void network_game_invalidate_machine(
	struct network_game_data *game,
	word machine_index)
{
	long i;

	match_assert(THIS_FILE, 64, game && (machine_index<MAXIMUM_NETWORK_MACHINE_COUNT));

	game->machines[machine_index].machine_index = NONE;
	game->machines[machine_index].name[0] = 0;

	for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
	{
		if (game->players[i].machine_index == machine_index)
		{
			network_game_invalidate_player(&game->players[i]);
		}
	}
}

void network_game_invalidate_player(
	struct network_player *player)
{
	match_assert(THIS_FILE, 88, player);

	player->machine_index = NONE;
	player->controller_index = NONE;
	player->team_index = NONE;
	player->player_list_index = NONE;
	player->name[0] = 0;
}

boolean network_game_add_machine(
	struct network_game_data *game,
	struct network_machine const *machine)
{
	boolean success = FALSE;
	long i;

	match_assert(THIS_FILE, 106, game && machine && network_machine_is_valid(machine));

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (!network_machine_is_valid(&game->machines[i]))
		{
			csmemcpy(&game->machines[i], machine, sizeof(game->machines[i]));
			game->machine_count++;
			success = TRUE;
			break;
		}
	}

	return success;
}

boolean network_game_update_machine(
	struct network_game_data *game,
	struct network_machine const *machine)
{
	boolean success = FALSE;
	long i;

	match_assert(THIS_FILE, 129, game && machine && network_machine_is_valid(machine));

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (game->machines[i].machine_index == machine->machine_index)
		{
			csmemcpy(&game->machines[i], machine, sizeof(game->machines[i]));
			success = TRUE;
			break;
		}
	}

	return success;
}

boolean network_game_remove_machine(
	struct network_game_data *game,
	struct network_machine const *machine)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 151, game && machine);

	if (network_machine_is_valid(machine))
	{
		long i;

		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			if (game->machines[i].machine_index == machine->machine_index)
			{
				long j;

				for (j = 0; j < MAXIMUM_NETWORK_PLAYER_COUNT; j++)
				{
					if (network_player_is_valid(&game->players[j])
						&& game->players[j].machine_index == machine->machine_index)
					{
						if (!network_game_remove_player(game, &game->players[j]))
						{
							error(_error_silent, "failed to remove a machine's player");
						}
					}
				}

				network_game_invalidate_machine(game, machine->machine_index);
				game->machine_count--;
				success = TRUE;
				break;
			}
		}
	}

	return success;
}

boolean network_game_add_player(
	struct network_game_data *game,
	struct network_player *player)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 187, game && player);

	if (game->player_count < game->maximum_player_count)
	{
		if (player->machine_index >= 0 && player->machine_index < MAXIMUM_NETWORK_MACHINE_COUNT
			&& player->controller_index >= 0 && player->controller_index < MAXIMUM_LOCAL_PLAYERS)
		{
			long i;

			for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
			{
				if (game->players[i].machine_index == player->machine_index
					&& game->players[i].controller_index == player->controller_index)
				{
					break;
				}
			}

			if (i == MAXIMUM_NETWORK_PLAYER_COUNT && network_player_is_valid(player))
			{
				long player_list_index = NONE;

				for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
				{
					if (game->players[i].player_list_index == NONE)
					{
						player_list_index = i;
						break;
					}
				}

				if ((player->player_list_index == NONE || player_list_index == player->player_list_index)
					&& player_list_index != NONE)
				{
					player->player_list_index = (char)player_list_index;
					csmemcpy(&game->players[player_list_index], player, sizeof(game->players[player_list_index]));
					game->player_count++;
					success = TRUE;
				}
			}
		}
	}
	else
	{
		error(_error_silent, "game is already at maximum players; can't add new player");
	}

	return success;
}

boolean network_game_update_player(
	struct network_game_data *game,
	struct network_player const *player)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 257, game && player);

	if (network_game_player_is_valid(player, game))
	{
		struct network_player *existing_player = &game->players[player->player_list_index];

		if (existing_player->controller_index == player->controller_index
			&& existing_player->machine_index == player->machine_index)
		{
			csmemcpy(existing_player, player, sizeof(*existing_player));
			success = TRUE;
		}
		else
		{
			error(_error_silent, "tried to update a player with indvalid data");
		}
	}
	else
	{
		error(_error_silent, "tried to update a player with indvalid data");
	}

	return success;
}

boolean network_game_remove_player(
	struct network_game_data *game,
	struct network_player const *player)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 288, game && player);

	if (network_game_player_is_valid(player, game))
	{
		long i;

		for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
		{
			if (network_player_is_valid(&game->players[i])
				&& game->players[i].machine_index == player->machine_index
				&& game->players[i].controller_index == player->controller_index)
			{
				network_game_invalidate_player(&game->players[i]);
				game->player_count--;
				success = TRUE;
				break;
			}
		}
	}
	else
	{
		error(_error_silent, "tried to remove a player with indvalid data");
	}

	return success;
}

static int __cdecl sort_network_players(
	void const *a,
	void const *b)
{
	struct network_player const *p1 = a;
	struct network_player const *p2 = b;
	int result = 0;

	match_assert(THIS_FILE, 322, p1 && p2);

	if (!network_player_is_valid(p1) && !network_player_is_valid(p2))
	{
		result = 0;
	}
	else if (!network_player_is_valid(p1) && network_player_is_valid(p2))
	{
		result = 1;
	}
	else if (network_player_is_valid(p1) && !network_player_is_valid(p2))
	{
		result = NONE;
	}
	else if (p1->machine_index > p2->machine_index)
	{
		result = 1;
	}
	else if (p1->machine_index < p2->machine_index)
	{
		result = NONE;
	}
	else if (p1->controller_index > p2->controller_index)
	{
		result = 1;
	}
	else if (p1->controller_index < p2->controller_index)
	{
		result = NONE;
	}
	else
	{
		match_vassert(THIS_FILE, 357, FALSE, "multiple players on the same machine cannot have the same controller index");
	}

	return result;
}

boolean network_game_create_game_objects(
	struct network_game_data *game)
{
	struct game_options options;

	match_assert(THIS_FILE, 368, game);

	game_options_new(&options);
	csstrncpy(options.map_name, game->map.name, sizeof(game->map.name) - 1);
	options.difficulty = game->difficulty;

	switch (game_connection())
	{
	case 1:
	case 2:
		options.random_seed = network_game_get_random_seed();
		break;

	case 3:
		options.random_seed = game->random_seed;
		break;

	default:
		match_assert(THIS_FILE, 383, !"bad game connection");
		break;
	}

	game_precache_new_map(options.map_name, TRUE);
	main_menu_unload();

	if (game_in_progress())
	{
		game_dispose_from_old_map();
		game_unload();
	}

	if (game->variant.game_engine_index)
	{
		game_set_game_variant(&game->variant);
	}

	if (game_load(&options))
	{
		long i;

		game->game_objects_created = TRUE;
		game_initialize_for_new_map();
		network_game_assign_players_to_team(game);
		qsort(game->players, MAXIMUM_NETWORK_PLAYER_COUNT, sizeof(game->players[0]), sort_network_players);

		for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
		{
			if (network_player_is_valid(&game->players[i]))
			{
				if (!network_game_spawn_player(&game->players[i]))
				{
					game->game_objects_created = FALSE;
					break;
				}
			}
			else
			{
				break;
			}
		}
	}
	else
	{
		error(_error_immediate, "game_load() failed.");
	}

	return game->game_objects_created;
}

boolean network_game_spawn_player(
	struct network_player *player)
{
	short controller_index;
	long player_index;

	match_assert(THIS_FILE, 444, network_player_is_valid(player));

	controller_index = network_game_player_is_local(player) ? player->controller_index : NONE;
	player_index = player_new(player->machine_index, NONE, controller_index, player);
	if (player_index != NONE)
	{
		player->player_list_index = (char)player_index;

		return TRUE;
	}

	return FALSE;
}

void xbox_set_machine_name(
	char const *name)
{
	if (name && *name)
	{
		wchar_t wide_name[MAXIMUM_MACHINE_NAME_LENGTH];

		if (ascii_to_wide(name, wide_name, sizeof(wide_name)))
		{
			wide_name[MAXIMUM_MACHINE_NAME_LENGTH - 1] = 0;
			if (!XSetNicknameW(wide_name, TRUE))
			{
				error(_error_silent, "XSetNickname() failed");
			}
		}
		else
		{
			error(_error_silent, "'%s' is not a valid machine name (max. name length= %d characters)",
				wide_name, MAXIMUM_MACHINE_NAME_LENGTH - 1);
		}
	}
}

void network_game_generate_local_machine_name(
	unsigned short *name)
{
	HANDLE handle = XFindFirstNicknameW(FALSE, name, MAXIMUM_MACHINE_NAME_LENGTH);

	if (handle == INVALID_HANDLE_VALUE)
	{
		ustrncpy(name, network_game_get_random_player_name(), MAXIMUM_MACHINE_NAME_LENGTH);
		name[MAXIMUM_MACHINE_NAME_LENGTH - 1] = 0;

		if (XSetNicknameW(name, TRUE))
		{
			char ascii_name[MAXIMUM_MACHINE_NAME_LENGTH];

			error(_error_silent, "system nickname set to '%s'", wide_to_ascii(name, ascii_name, sizeof(ascii_name)));
		}
		else
		{
			error(_error_silent, "XSetNickname() failed to set system nickname");
		}
	}
	else
	{
		XFindClose(handle);
	}

	name[MAXIMUM_MACHINE_NAME_LENGTH - 1] = 0;
}

void network_game_end_and_load_ui(
	struct network_game_data *game)
{
	if (game->game_objects_created)
	{
		main_load_ui_scenario(TRUE);
	}

	csmemset(&game->game_objects_created, 0, 4);
}

void network_game_reset_for_next_round(
	struct network_game_data *game,
	boolean load_ui)
{
	match_assert(THIS_FILE, 557, game);

	if (load_ui && game->game_objects_created)
	{
		main_load_ui_scenario(TRUE);
		csmemset(&game->game_objects_created, 0, 4);

		if (global_network_game_server_get())
		{
			game_connection_set(2);
		}
		else if (global_network_game_client_get())
		{
			game_connection_set(1);
		}
	}
	else
	{
		csmemset(&game->game_objects_created, 0, 4);
	}

	game_time_end();
}

boolean network_game_player_is_valid(
	struct network_player const *player,
	struct network_game_data const *game)
{
	boolean result = FALSE;

	match_assert(THIS_FILE, 583, player && game);

	if (network_player_is_valid(player))
	{
		long i;

		for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
		{
			if (game->players[i].machine_index == player->machine_index
				&& game->players[i].controller_index == player->controller_index)
			{
				result = TRUE;
				break;
			}
		}
	}

	return result;
}

static void network_game_assign_players_to_team(
	struct network_game_data *game)
{
}

boolean network_player_is_valid(
	struct network_player const *player)
{
	if (player
		&& player->controller_index >= 0 && player->controller_index < MAXIMUM_LOCAL_PLAYERS
		&& player->machine_index >= 0 && player->machine_index < MAXIMUM_NETWORK_MACHINE_COUNT)
	{
		return TRUE;
	}

	return FALSE;
}
