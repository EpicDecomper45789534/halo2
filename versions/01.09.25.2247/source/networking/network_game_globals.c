/*
NETWORK_GAME_GLOBALS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "game/players.h"
#include "game/player_queues_new.h"
#include "main/main.h"
#include "math/random_math.h"
#include "memory/data_packets.h"
#include "bungie_net/network/transport_address.h"
#include "networking/network_client_manager.h"
#include "networking/network_connection.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\networking\\network_game_globals.c"

#define MAXIMUM_LOCAL_PLAYERS 4
#define GAME_UPDATE_INTERVAL_MILLISECONDS 16
#define UPDATE_NUMBER_OUT_OF_SYNC_BIT 0x80000000

/* ---------- types */

struct client_update_message
{
	long update_number;
	short unknown_04;
	short local_player_count;
	struct player_action actions[MAXIMUM_LOCAL_PLAYERS];
};

/* ---------- globals */

static struct data_packet_field player_action_packet_fields[] =
{
	{ __pack_long, 6 },
	{ __pack_short, 3 },
	{ __pack_pad, 2 },
	{ __pack_end }
};

struct data_packet_definition player_action_packet_definition =
{
	"player_action_packet_definition", 0, sizeof(struct player_action), 1, player_action_packet_fields
};

static struct data_packet_field player_action_collection_fields[] =
{
	{ __pack_long, 6 },
	{ __pack_short, 3 },
	{ __pack_pad, 2 },
	{ __pack_long, 6 },
	{ __pack_short, 3 },
	{ __pack_pad, 2 },
	{ __pack_long, 6 },
	{ __pack_short, 3 },
	{ __pack_pad, 2 },
	{ __pack_long, 6 },
	{ __pack_short, 3 },
	{ __pack_pad, 2 },
	{ __pack_end }
};

struct data_packet_definition player_action_collection_definition =
{
	"player_action_collection_definition", 0, MAXIMUM_LOCAL_PLAYERS * sizeof(struct player_action), 1, player_action_collection_fields
};

static struct network_game_server *global_network_game_server;
static struct network_game_client *global_network_game_client;
static boolean global_accept_remote_connections;
static boolean global_quickstart_local;
static boolean global_network_game_abort;
static unsigned long global_last_client_update_time;

/* ---------- public code */

boolean network_game_is_active(
	void)
{
	return global_network_game_client || global_network_game_server;
}

void network_game_set_number_of_games_played(
	long number_of_games_played)
{
	if (global_network_game_server)
	{
		network_game_server_get_game(global_network_game_server)->number_of_games_played = number_of_games_played;
	}

	if (global_network_game_client)
	{
		network_game_client_get_game(global_network_game_client)->number_of_games_played = number_of_games_played;
	}
}

void network_game_set_random_seed(
	long random_seed)
{
	if (global_network_game_server)
	{
		network_game_server_get_game(global_network_game_server)->random_seed = random_seed;
	}

	if (global_network_game_client)
	{
		network_game_client_get_game(global_network_game_client)->random_seed = random_seed;
	}
}

struct network_game_data *network_game_get_game(
	void)
{
	if (global_network_game_server)
	{
		return network_game_server_get_game(global_network_game_server);
	}

	if (global_network_game_client)
	{
		return network_game_client_get_game(global_network_game_client);
	}

	return NULL;
}

boolean network_game_player_is_local(
	struct network_player const *player)
{
	if (player && network_player_is_valid(player) && global_network_game_client)
	{
		struct network_machine *machine = network_game_client_get_machine(global_network_game_client);

		if (machine && machine->machine_index == player->machine_index)
		{
			return TRUE;
		}

		return FALSE;
	}

	if (game_connection() == 3)
	{
		match_assert(THIS_FILE, 155, player);
		return (boolean)(player->machine_index == 0);
	}

	return TRUE;
}

void network_game_accept_remote_connections(
	boolean accept)
{
	global_accept_remote_connections = accept;
}

boolean network_game_should_accept_remote_connections(
	void)
{
	return global_accept_remote_connections;
}

boolean network_game_is_splitscreen_local(
	void)
{
	return global_network_game_server && !global_accept_remote_connections;
}

void network_game_set_quickstart_local(
	void)
{
	global_quickstart_local = TRUE;
}

boolean network_game_is_quickstart_local(
	void)
{
	return global_network_game_server && !global_accept_remote_connections && global_quickstart_local == TRUE;
}

struct network_game_server *global_network_game_server_get(
	void)
{
	return global_network_game_server;
}

void dispose_global_network_game_server(
	void)
{
	if (global_network_game_server)
	{
		network_game_server_dispose(global_network_game_server);
		global_network_game_server = NULL;
		global_quickstart_local = FALSE;
	}
}

boolean network_game_server_start_frame(
	void)
{
	if (global_network_game_server)
	{
		return network_game_server_idle(global_network_game_server);
	}

	error(_error_silent, "no network game server");

	return TRUE;
}

struct network_game_client *global_network_game_client_get(
	void)
{
	return global_network_game_client;
}

boolean create_global_network_game_client(
	void)
{
	match_assert(THIS_FILE, 271, global_network_game_client==NULL);

	global_network_game_client = network_game_client_create();
	if (global_network_game_client)
	{
		global_network_game_abort = FALSE;
	}

	return global_network_game_client != NULL;
}

void dispose_global_network_game_client(
	void)
{
	if (global_network_game_client)
	{
		network_game_client_dispose(global_network_game_client);
		global_network_game_client = NULL;
	}

	global_network_game_abort = FALSE;
}

boolean network_game_client_start_frame(
	void)
{
	static unsigned short last_state = NONE;
	boolean success;

	if (global_network_game_abort == TRUE)
	{
		game_connection_set(0);
		network_game_end_and_load_ui(network_game_get_game());
		if (global_network_game_client)
		{
			network_game_client_dispose(global_network_game_client);
			global_network_game_client = NULL;
		}
		global_network_game_abort = FALSE;
		dispose_global_network_game_server();
		main_goto_main_menu();
		success = TRUE;
	}
	else
	{
		success = network_game_client_idle(global_network_game_client);
		if (success)
		{
			if (!network_game_client_get_error(global_network_game_client))
			{
				unsigned short flags;
				unsigned short state = network_game_client_get_state(global_network_game_client, &flags);

				switch (state)
				{
				case 0:
					if (last_state != state)
					{
						network_event("searching for a network game ...");
					}
					break;

				case 1:
					if (last_state != state)
					{
						network_event("joining a network game ...");
					}
					break;

				case 2:
					if (last_state != state)
					{
						network_event("waiting for game to start ...");
					}
					break;

				case 3:
					if (last_state != state)
					{
						network_event("client signalled to begin loading for network game");
					}
					break;

				case 4:
					if (last_state != state)
					{
						network_event("waiting for game to restart ...");
					}
					break;

				default:
					match_vassert(THIS_FILE, 352, FALSE, "client is in an unknown state");
					break;
				}

				last_state = state;
			}
			else
			{
				network_event("internal networking error [network_game_client_get_error()!=0]");
				success = FALSE;
			}
		}
		else
		{
			network_event("internal networking error [network_game_client_idle() failed]");
		}
	}

	return success;
}

boolean network_game_client_end_frame(
	void)
{
	boolean success = TRUE;

	if (!global_network_game_client)
	{
		game_connection_set(0);
		main_menu_ensure_player_queues_exist();
	}
	else if (network_game_client_get_state(global_network_game_client, NULL) == 3)
	{
		unsigned long time = system_milliseconds();

		if (time - global_last_client_update_time >= GAME_UPDATE_INTERVAL_MILLISECONDS
			&& network_game_client_server_has_started_game(global_network_game_client))
		{
			struct player_action actions[MAXIMUM_LOCAL_PLAYERS];
			struct client_update_message message;
			unsigned short *buffer;
			long update_number = network_game_client_get_next_update_number(global_network_game_client);
			struct network_game_data *game = network_game_client_get_game(global_network_game_client);

			update_client_build_client_update(actions);

			if (network_client_get_oos(global_network_game_client))
			{
				message.update_number = network_game_client_get_next_update_number(global_network_game_client) | UPDATE_NUMBER_OUT_OF_SYNC_BIT;
			}
			else
			{
				message.update_number = network_game_client_get_next_update_number(global_network_game_client) & ~UPDATE_NUMBER_OUT_OF_SYNC_BIT;
			}

			csmemcpy(message.actions, actions, sizeof(message.actions));
			message.local_player_count = local_player_count();

			buffer = create_network_game_message(25, &message, sizeof(message));
			if (buffer)
			{
				struct transport_address address;

				network_game_client_get_remote_server_address(global_network_game_client, &address);

				success = network_game_client_write(network_game_client_get_connection(global_network_game_client),
					buffer, (unsigned short)(*buffer >> 4), &address, 0);
				if (!success)
				{
					network_event("failed to send a game update to the server");
				}
			}
			else
			{
				network_event("failed to create a _message_type_client_game_update message");
				success = FALSE;
			}

			global_last_client_update_time = time;
		}
	}

	return success;
}

short network_game_client_get_local_machine_index(
	void)
{
	short machine_index = NONE;

	if (global_network_game_client)
	{
		struct network_machine *machine = network_game_client_get_machine(global_network_game_client);

		if (machine)
		{
			machine_index = machine->machine_index;
		}
	}

	return machine_index;
}

void network_game_client_local_player_quit(
	short controller_index)
{
	if (global_network_game_client)
	{
		struct network_machine *machine = network_game_client_get_machine(global_network_game_client);
		struct network_game_data *game = network_game_client_get_game(global_network_game_client);

		if (machine)
		{
			long i;

			for (i = 0; i < 16; i++)
			{
				if (network_player_is_valid(&game->players[i])
					&& game->players[i].machine_index == machine->machine_index
					&& game->players[i].controller_index == controller_index)
				{
					struct network_player *player = &game->players[i];

					if (player)
					{
						if (!network_game_client_request_remove_player(global_network_game_client, player))
						{
							error(_error_silent, "failed to request player removal in-game for player #%d", player->controller_index);
						}
					}
					break;
				}
			}
		}
	}
}

void network_game_abort(
	void)
{
	global_network_game_abort = TRUE;
}

void network_game_client_all_local_players_have_quit(
	void)
{
	global_network_game_abort = TRUE;
}

void network_game_client_request_immediate_start(
	void)
{
	if (global_network_game_client)
	{
		if (!network_game_client_request_start_time_change(global_network_game_client, 3))
		{
			error(_error_silent, "network_game_client_request_start() failed");
		}
	}
}

long network_game_get_number_of_games_played(
	void)
{
	struct network_game_data *game = network_game_get_game();

	match_assert(THIS_FILE, 85, game);

	return game->number_of_games_played;
}

long network_game_get_random_seed(
	void)
{
	struct network_game_data *game = network_game_get_game();

	match_assert(THIS_FILE, 115, game);

	return game->random_seed;
}

boolean create_global_network_game_server(
	void)
{
	match_assert(THIS_FILE, 214, global_network_game_server==NULL);

	global_network_game_server = network_game_server_create();
	if (global_network_game_server)
	{
		network_game_set_random_seed(seed_random(get_global_local_random_seed_address()));
	}

	return global_network_game_server != NULL;
}
