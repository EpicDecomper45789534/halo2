/*
NETWORK_CLIENT_MANAGER.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "bungie_net/common/message_header.h"
#include "bungie_net/network/transport_address.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "bungie_net/network/transport_endpoint_winsock.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "networking/network_client_manager.h"
#include "networking/network_connection.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"
#include "saved_games/player_profile.h"
#include "text/unicode.h"

#define THIS_FILE "c:\\halo\\SOURCE\\networking\\network_client_manager.c"

/* ---------- constants */

enum
{
	NUMBER_OF_ADVERTISED_GAMES = 9,
	NUMBER_OF_GAME_START_REQUESTS = 4,
	NUMBER_OF_NETWORK_GAME_CLIENT_ERRORS = 9
};

enum
{
	_network_game_client_state_searching = 0,
	_network_game_client_state_joining,
	_network_game_client_state_pregame,
	_network_game_client_state_ingame,
	_network_game_client_state_postgame
};

enum
{
	_network_game_client_reinitialize_failed_bit = 0,
	_network_game_client_join_request_sent_bit
};

enum
{
	_network_game_client_port = 5151,
	_network_game_server_port = 5150
};

enum
{
	NETWORK_GAME_PLATFORM_XBOX = 0,
	NETWORK_GAME_PLATFORM_PC
};

#ifdef DEBUG
#define NETWORK_GAME_CLIENT_CONNECT_TIMEOUT_MILLISECONDS 120000
#else
#define NETWORK_GAME_CLIENT_CONNECT_TIMEOUT_MILLISECONDS 15000
#endif
#define NETWORK_GAME_JOIN_IDLE_TIMEOUT_MILLISECONDS 5000
#define NETWORK_GAME_IDLE_TIMEOUT_MILLISECONDS 15000
#define ADVERTISED_GAME_TIMEOUT_MILLISECONDS 6000

#define network_game_get_local_platform() NETWORK_GAME_PLATFORM_XBOX

/* ---------- types */

struct advertised_game_key
{
	byte bytes[16];
};

struct advertised_game_key_id
{
	byte bytes[8];
};

struct advertised_game_address
{
	byte bytes[12];
};

struct network_ping_status
{
	struct transport_address address;
	unsigned long last_ping_time;
	unsigned short number_of_packets_sent;
	unsigned short number_of_packets_received;
	unsigned short average_round_trip_time;
	boolean active;
};

struct network_game_client
{
	unsigned short machine_index;
	struct advertised_game_data available_games[NUMBER_OF_ADVERTISED_GAMES];
	struct network_ping_status current_ping_target;
	struct network_connection *connection;
	struct transport_connect_process *connection_process;
	unsigned long connection_start_time;
	struct network_game_join_parameters current_game_join_parameters;
	struct network_game_data game;
	long next_packet_sequence_number;
	unsigned long time_of_last_game_search;
	unsigned long next_expected_update;
	unsigned long time_of_last_update;
	long time_of_last_precache_update;
	short seconds_to_game_start;
	unsigned short state;
	short error;
	unsigned short flags;
	boolean out_of_sync;
	boolean connection_going_stale;
};

/* ---------- prototypes */

static boolean add_advertised_game(struct advertised_game_data *list, message_server_game_advertise const *message);
static void network_game_client_set_error(struct network_game_client *client, short error_code);
static void network_game_client_update_precache_status(struct network_game_client *client);
static boolean network_game_client_process_incoming_messages(struct network_game_client *client);
static boolean network_game_client_idle_searching(struct network_game_client *client);
static boolean network_game_client_idle_joining(struct network_game_client *client);
static boolean network_game_client_idle_pregame(struct network_game_client *client);
static boolean network_game_client_idle_ingame(struct network_game_client *client);
static boolean network_game_client_idle_postgame(struct network_game_client *client);

/* ---------- globals */

boolean allow_out_of_sync;

static struct network_game_client network_game_client_dont_use_directly;
static boolean network_game_client_dont_use_directly_in_use;

/* ---------- code */

static boolean check_networking_and_generate_error(
	void)
{
	boolean success = TRUE;

	if (!network_game_is_splitscreen_local() && !(success = transport_network_available()))
	{
		error(_error_silent, "network connection went down!");
		display_error_when_main_menu_loaded(6);
	}

	return success;
}

struct network_game_client *network_game_client_create(
	void)
{
	struct network_game_client *client = &network_game_client_dont_use_directly;

	match_assert(THIS_FILE, 148, !network_game_client_dont_use_directly_in_use);

	network_game_client_dont_use_directly_in_use = TRUE;
	csmemset(client, 0, sizeof(*client));
	client->connection = network_connection_new(FLAG(_connection_create_clientside_client_bit), _network_game_client_port);
	if (client->connection)
	{
		network_game_client_reset(client, FALSE);
	}
	else
	{
		network_event("network_game_create_client() failed; could not create network connection");
		network_game_client_dispose(client);
		client = NULL;
	}

	return client;
}

void network_game_client_dispose(
	struct network_game_client *client)
{
	if (client)
	{
		if (client->connection)
		{
			network_connection_delete(client->connection);
		}

		match_assert(THIS_FILE, 178, network_game_client_dont_use_directly_in_use);
		network_game_client_dont_use_directly_in_use = FALSE;
	}

	network_event("network client disposed");
}

void network_game_client_keep_alive(
	struct network_game_client *client)
{
	network_connection_keep_alive(client->connection);
}

boolean network_game_client_idle(
	struct network_game_client *client)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 198, client);

	switch (client->state)
	{
	case _network_game_client_state_searching:
		success = network_game_client_idle_searching(client);
		if (!success)
		{
			network_event("network_game_client_idle_searching() failed");
		}
		break;

	case _network_game_client_state_joining:
		success = network_game_client_idle_joining(client);
		if (!success)
		{
			network_event("network_game_client_idle_joining() failed");
		}
		break;

	case _network_game_client_state_pregame:
		success = network_game_client_idle_pregame(client);
		if (!success)
		{
			network_event("network_game_client_idle_pregame() failed");
		}
		break;

	case _network_game_client_state_ingame:
		success = network_game_client_idle_ingame(client);
		if (!success)
		{
			network_event("network_game_client_idle_ingame() failed");
		}
		break;

	case _network_game_client_state_postgame:
		success = network_game_client_idle_postgame(client);
		if (!success)
		{
			network_event("network_game_client_idle_postgame() failed");
		}
		break;

	default:
		match_assert(THIS_FILE, 238, !"unknown client state");
		break;
	}

	return success;
}

short network_game_client_get_state(
	struct network_game_client *client,
	unsigned short *flags)
{
	match_assert(THIS_FILE, 249, client);

	if (flags)
	{
		*flags = 0;
		if (client->state == _network_game_client_state_joining)
		{
			*flags = (unsigned short)((system_milliseconds() * 100 - client->connection_start_time * 100) / NETWORK_GAME_CLIENT_CONNECT_TIMEOUT_MILLISECONDS);
		}
	}

	return client->state;
}

boolean network_game_client_initiate_join_game(
	struct network_game_client *client,
	struct advertised_game_data *game,
	struct network_game_join_parameters *join_parameters,
	struct transport_address *address)
{
	boolean success;

	match_assert(THIS_FILE, 343, client && (client->state == _network_game_client_state_searching) && game && join_parameters && client->connection && !network_connection_connected(client->connection) && (game->platform == network_game_get_local_platform()));

	client->next_packet_sequence_number = 1;
	client->connection_process = NULL;
	client->connection_start_time = system_milliseconds();
	csmemcpy(&client->current_game_join_parameters, join_parameters, sizeof(client->current_game_join_parameters));

	success = network_connection_connect(client->connection, address, NULL);
	if (success == TRUE)
	{
		client->state = _network_game_client_state_joining;
		network_event("attempting to connect to game @ %s", transport_address_to_string(address));
	}
	else
	{
		display_error_when_main_menu_loaded(7);
		network_event("failed attempt to initiate a connection to game @ %s", transport_address_to_string(address));
	}

	return success;
}

boolean network_game_client_leave_game(
	struct network_game_client *client)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 377, client && client->connection);

	network_event("leaving network game");

	switch (client->state)
	{
	case _network_game_client_state_searching:
		match_assert(THIS_FILE, 384, !network_connection_connected(client->connection));
		break;

	case _network_game_client_state_joining:
		if (client->connection_process)
		{
			cancel_connect_process(client->connection_process);
			client->connection_process = NULL;
		}
		if (network_connection_connected(client->connection))
		{
			success = network_connection_disconnect(client->connection);
			if (!success)
			{
				network_event("network_connection_disconnect() failed _network_game_client_state_joining");
			}
		}
		break;

	case _network_game_client_state_pregame:
	{
		long request = 0;

		if (network_connection_connected(client->connection))
		{
			message_header *message = (message_header *)create_network_game_message(_message_type_client_graceful_game_exit_pregame, &request, sizeof(request));

			if (message)
			{
				if (!network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE))
				{
					network_event("network_game_client_write() failed while sending a message_client_graceful_game_exit_pregame message");
				}
			}
			else
			{
				network_event("failed to create a message_client_graceful_game_exit_pregame message");
			}

			success = network_connection_disconnect(client->connection);
			if (!success)
			{
				network_event("network_connection_disconnect() failed _network_game_client_state_pregame");
			}
		}
		break;
	}

	case _network_game_client_state_ingame:
		if (network_connection_connected(client->connection))
		{
			success = network_connection_disconnect(client->connection);
			if (!success)
			{
				network_event("network_connection_disconnect() failed _network_game_client_state_ingame");
			}
		}
		break;

	case _network_game_client_state_postgame:
	{
		long request = 0;

		if (network_connection_connected(client->connection))
		{
			message_header *message = (message_header *)create_network_game_message(_message_type_client_graceful_game_exit_postgame, &request, sizeof(request));

			if (message && !network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE))
			{
				network_event("network_game_client_write() failed while sending a message_client_graceful_game_exit_postgame message");
			}

			success = network_connection_disconnect(client->connection);
			if (!success)
			{
				network_event("network_connection_disconnect() failed _network_game_client_state_postgame");
			}
		}
		break;
	}

	default:
		network_event("client is in an unknown state");
		break;
	}

	network_game_invalidate(&client->game);
	client->state = _network_game_client_state_searching;

	return success;
}

boolean network_game_client_set_machine(
	struct network_game_client *client,
	struct network_machine const *machine)
{
	match_assert(THIS_FILE, 481, client && (client->machine_index<MAXIMUM_NETWORK_MACHINE_COUNT) && network_machine_is_valid(machine));

	csmemcpy(&client->game.machines[client->machine_index], machine, sizeof(client->game.machines[0]));

	return TRUE;
}

struct network_machine *network_game_client_get_machine(
	struct network_game_client *client)
{
	return client && client->machine_index < MAXIMUM_NETWORK_MACHINE_COUNT ? &client->game.machines[client->machine_index] : NULL;
}

short network_game_client_get_machine_index(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 509, client);

	return client->machine_index;
}

boolean network_game_client_request_remove_player(
	struct network_game_client *client,
	struct network_player *player)
{
	boolean success = TRUE;
	struct network_player request;
	message_header *message;

	match_assert(THIS_FILE, 520, client && network_player_is_valid(player));
	match_vassert(THIS_FILE, 521, client->game.machines[client->machine_index].machine_index == player->machine_index, "client's can only remove players from their own machines");

	network_event("requesting a player removal (controller index #%d)", player->controller_index);

	switch (client->state)
	{
	case _network_game_client_state_searching:
	case _network_game_client_state_joining:
		network_event("can't remove players from a game until after a game is joined");
		success = FALSE;
		break;

	case _network_game_client_state_pregame:
		csmemcpy(&request, player, sizeof(request));
		message = (message_header *)create_network_game_message(_message_type_client_remove_player_request_pregame, &request, sizeof(request));
		if (message)
		{
			success = network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE);
		}
		else
		{
			network_event("failed to create a message_client_remove_player_request_pregame mesage");
			success = FALSE;
		}
		break;

	case _network_game_client_state_ingame:
		csmemcpy(&request, player, sizeof(request));
		message = (message_header *)create_network_game_message(_message_type_client_remove_player_request_ingame, &request, sizeof(request));
		if (message)
		{
			success = network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE);
		}
		else
		{
			network_event("failed to create a message_client_remove_player_request_ingame message");
			success = FALSE;
		}
		break;

	case _network_game_client_state_postgame:
		csmemcpy(&request, player, sizeof(request));
		message = (message_header *)create_network_game_message(_message_type_client_remove_player_request_postgame, &request, sizeof(request));
		if (message)
		{
			success = network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE);
			if (!success)
			{
				network_event("network_game_client_write() failed while sending a message_client_remove_player_request_postgame message");
			}
		}
		else
		{
			network_event("failed to create a message_client_remove_player_request_postgame message");
			success = FALSE;
		}
		break;

	default:
		network_event("client is in an unknown state");
		break;
	}

	return success;
}

boolean network_game_client_remove_player(
	struct network_game_client *client,
	struct network_player *player,
	long game_time)
{
	long i;

	match_assert(THIS_FILE, 627, client && player);

	for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
	{
		if (network_player_is_valid(&client->game.players[i]) &&
			client->game.players[i].machine_index == player->machine_index &&
			client->game.players[i].controller_index == player->controller_index)
		{
			long player_index = unstrip_player_index(client->game.players[i].player_list_index);
			boolean success = network_game_remove_player(&client->game, player);

			if (success && client->game.game_objects_created)
			{
				if (player_index && player_index != NONE)
				{
					struct player_datum *datum = player_get(player_index);
					long j;

					if (game_time != NONE)
					{
						error(_error_silent, "%x quit of of game at tick %d (now %d)", player_index, game_time, game_time_get());
						datum->quit_out_of_game_time = game_time;
					}

					for (j = 0; j < MAXIMUM_NETWORK_PLAYER_COUNT; j++)
					{
						if (network_player_is_valid(&client->game.players[j]) && client->game.players[j].machine_index == client->machine_index)
						{
							break;
						}
					}

					if (j == MAXIMUM_NETWORK_PLAYER_COUNT)
					{
						network_game_client_all_local_players_have_quit();
						network_event("no local players remain in the game, exiting the game now");
					}
				}
				else
				{
					error(_error_silent, "network game tried to delete a player with a phony player index (#0x%08lX)", player_index);
					return FALSE;
				}
			}

			return success;
		}
	}

	return FALSE;
}

struct advertised_game_data *network_game_client_get_available_games(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 684, client);

	return client->available_games;
}

short network_game_client_get_error(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 692, client);

	return client->error;
}

short network_game_client_get_seconds_to_game_start(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 700, client);

	return client->seconds_to_game_start;
}

boolean network_game_client_write(
	struct network_connection *connection,
	message_header *message,
	unsigned short buffer_size,
	struct transport_address const *address,
	boolean reliable)
{
	return network_connection_write(connection, message, buffer_size, address, reliable);
}

boolean network_game_client_address_matches_server(
	struct network_game_client *client,
	struct transport_address const *address)
{
	struct transport_address server_address;
	boolean matches;

	match_assert(THIS_FILE, 722, client != NULL);
	match_assert(THIS_FILE, 723, client->connection);
	match_assert(THIS_FILE, 724, address != NULL);
	match_assert(THIS_FILE, 725, address->address.ipv4_address);

	network_connection_get_address(client->connection, &server_address, NULL);

	matches = server_address.address.ipv4_address == address->address.ipv4_address;

	return matches;
}

void network_game_client_game_out_of_sync(
	struct network_game_client *client)
{
	if (!allow_out_of_sync)
	{
		network_event("local machine is out of sync with the server");
		if (!client->out_of_sync)
		{
			short local_player_index;

			for (local_player_index = local_player_get_next(NONE); local_player_index != NONE; local_player_index = local_player_get_next(local_player_index))
			{
				display_error(8, local_player_index, TRUE, FALSE);
			}
		}
		client->out_of_sync = TRUE;
	}
}

void network_game_client_new_advertised_game(
	struct network_game_client *client,
	void const *message_packet)
{
	match_assert(THIS_FILE, 764, client && message_packet);

	add_advertised_game(client->available_games, (message_server_game_advertise const *)message_packet);
}

void network_game_client_ponged(
	struct network_game_client *client,
	struct transport_address const *source_address,
	unsigned long time)
{
	match_assert(THIS_FILE, 775, client && source_address);

	if (client->current_ping_target.active &&
		client->current_ping_target.address.address.ipv4_address == source_address->address.ipv4_address)
	{
		unsigned long now = system_milliseconds();

		if (time <= now)
		{
			client->current_ping_target.average_round_trip_time = (unsigned short)((client->current_ping_target.average_round_trip_time * client->current_ping_target.number_of_packets_received + now - time) / (client->current_ping_target.number_of_packets_received + 1));
			client->current_ping_target.number_of_packets_received++;
		}
		else
		{
			network_event("received a pong from the future");
		}
	}
	else
	{
		network_event("received a pong from a system we aren't interested in");
	}
}

void network_game_client_accepted_into_game(
	struct network_game_client *client,
	struct transport_address const *source_address,
	void const *message_packet)
{
	message_server_machine_accepted const *message = (message_server_machine_accepted const *)message_packet;

	match_assert(THIS_FILE, 807, client && source_address && message_packet && (client->state == _network_game_client_state_joining));

	if (message->machine_index >= 0 && message->machine_index < MAXIMUM_NETWORK_MACHINE_COUNT)
	{
		struct network_machine machine;
		message_header *request;

		client->machine_index = message->machine_index;
		client->game.machines[message->machine_index].machine_index = (char)message->machine_index;
		client->state = _network_game_client_state_pregame;
		network_game_set_random_seed(message->random_seed);
		network_event("successfully joined a net game; our machine is #%d", message->machine_index);

		network_game_generate_local_machine_name(machine.name);
		machine.machine_index = (char)message->machine_index;

		request = (message_header *)create_network_game_message(_message_type_client_settings_request, &machine, sizeof(machine));
		if (request)
		{
			if (!network_game_client_write(client->connection, request, GET_MESSAGE_SIZE(*request), NULL, TRUE))
			{
				network_event("network_game_client_write() failed while sending a message_client_settings_request message");
			}
		}
		else
		{
			network_event("failed to create a message_client_settings_request message");
		}
	}
	else
	{
		network_event("received a message_server_machine_accepted message with a bad machine_index");
	}
}

void network_game_client_rejected_by_game(
	struct network_game_client *client,
	struct transport_address const *source_address,
	unsigned short reason)
{
	char const *reason_string = "<unknown>";

	match_assert(THIS_FILE, 858, client && source_address);

	client->state = _network_game_client_state_searching;

	switch (reason)
	{
	case 0:
		reason_string = "_rejection_code_version_too_old";
		break;
	case 1:
		reason_string = "_rejection_code_version_too_new";
		break;
	case 2:
		reason_string = "_rejection_code_bad_join_token";
		break;
	case 3:
		reason_string = "_rejection_code_bad_password";
		break;
	case 4:
		reason_string = "_rejection_code_game_is_full";
		break;
	case 5:
		reason_string = "_rejection_code_game_is_closed";
		break;
	case 6:
		reason_string = "_rejection_code_blacklisted_machine";
		break;
	}

	network_event("unable to join game: reason= #%d/%s", reason, reason_string);
	network_game_client_reset(client, TRUE);
}

boolean network_game_client_game_settings_updated(
	struct network_game_client *client,
	struct network_game_data *message_packet)
{
	boolean success;

	match_assert(THIS_FILE, 885, client && message_packet);

	if (message_packet->machine_count >= 0 && message_packet->machine_count <= MAXIMUM_NETWORK_MACHINE_COUNT &&
		message_packet->player_count >= 0 && message_packet->player_count <= MAXIMUM_NETWORK_PLAYER_COUNT)
	{
		struct network_game_data old_game;

		if (csstrcmp(message_packet->map.name, client->game.map.name))
		{
			network_event("precaching map '%s'...", message_packet->map.name);
			main_set_multiplayer_map_name(message_packet->map.name);
		}

		csmemcpy(&old_game, &client->game, sizeof(old_game));
		csmemcpy(&client->game, message_packet, sizeof(client->game));
		csmemcpy(&client->game.game_objects_created, &old_game.game_objects_created, 4);

		network_event("received updated game settings from the server; there are %d players on %d machines in the game", message_packet->player_count, message_packet->machine_count);
		network_event("player count %d machine count %d", message_packet->player_count, message_packet->machine_count);
		success = TRUE;
	}
	else
	{
		network_event("invalid message_server_game_settings_update message received player count %d machine count %d", message_packet->player_count, message_packet->machine_count);
		success = FALSE;
	}

	return success;
}

long unstrip_player_index(
	long player_index)
{
	struct data_iterator iterator;
	long result = NONE;

	data_iterator_new(&iterator, player_data);
	while (data_iterator_next(&iterator))
	{
		if ((iterator.index & 0xffff) == (player_index & 0xffff))
		{
			result = iterator.index;
			break;
		}
	}

	return result;
}

boolean network_game_client_game_has_started(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 944, client && (client->state == _network_game_client_state_pregame));

	client->seconds_to_game_start = NONE;
	network_connection_keep_alive(client->connection);
	if (network_game_create_game_objects(&client->game))
	{
		long i;
		long loaded;
		message_header *message;

		for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
		{
			if (client->game.players[i].machine_index == client->machine_index)
			{
				for (; client->game.players[i].machine_index == client->machine_index && network_player_is_valid(&client->game.players[i]); i++)
				{
					local_player_set_player_index(client->game.players[i].controller_index, unstrip_player_index(client->game.players[i].player_list_index));
				}
				break;
			}
		}

		network_connection_keep_alive(client->connection);
		loaded = 0;
		message = (message_header *)create_network_game_message(_message_type_client_loaded, &loaded, sizeof(loaded));
		if (message)
		{
			if (network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE))
			{
				network_event("local machine is loaded & ready to play");
				client->state = _network_game_client_state_ingame;
				client->next_expected_update = 0;
				client->time_of_last_update = 0;
				client->connection_going_stale = FALSE;
				ui_widgets_close_all();
				game_time_start();
				game_initial_pulse();
			}
			else
			{
				network_event("network_game_client_write() failed while sending a message_client_loaded message");
			}
		}
		else
		{
			network_event("failed to create a message_client_loaded message");
		}
	}
	else
	{
		network_event("failed to load the necessary game data");
	}

	return client->state == _network_game_client_state_ingame;
}

void network_game_client_game_shutdown(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 1020, client);

	network_game_client_set_error(client, 8);
	network_event("the game host is shutting down");
	network_game_client_all_local_players_have_quit();
}

boolean network_game_client_handle_game_update(
	struct network_game_client *client,
	void *message_packet)
{
	message_server_game_update *message = (message_server_game_update *)message_packet;
	struct game_update update;

	match_assert(THIS_FILE, 1037, client && message_packet);

	if (message->number_of_actions < client->game.player_count)
	{
		csmemset(&message->actions[message->number_of_actions], 0, (client->game.player_count - message->number_of_actions) * sizeof(message->actions[0]));
		message->number_of_actions = client->game.player_count;
	}

	if (message->update_number != client->next_expected_update)
	{
		network_event("out of sync: missed a server update (expected #%ld, got #%ld)", client->next_expected_update, message->update_number);
		network_game_client_game_out_of_sync(client);
	}
	else if (!global_network_game_server_get())
	{
#ifdef DEBUG
		if (game_time_get() == message->update_number && message->game_time != game_time_get())
		{
			network_event("not a bug, but update %d time %d our time %d", message->update_number, message->game_time, game_time_get());
		}
#endif

		if (game_time_get() == message->game_time)
		{
			if (message->random_seed != get_random_seed())
			{
				network_event("out of sync: client/server random seed mismatch, update= #%ld, game time= #%ld (%ld) (#%lx/#%lx)", message->update_number, game_time_get(), message->game_time, get_random_seed(), message->random_seed);
				network_game_client_game_out_of_sync(client);
			}
		}

#ifdef DEBUG
		if (!((unsigned long)message->update_number % 30))
		{
			network_event("client is lagging behind the server by #%d game ticks", message->update_number - game_time_get());
		}
#endif
	}

	update.number_of_actions = message->number_of_actions;
	csmemcpy(update.actions, message->actions, update.number_of_actions * sizeof(update.actions[0]));
	update_client_handle_server_update(&update, message->update_number);
	client->next_expected_update++;
	client->time_of_last_update = system_milliseconds();

	return TRUE;
}

boolean network_game_client_add_player_to_game(
	struct network_game_client *client,
	struct network_player *player)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 1122, client && player);

	if (network_player_is_valid(player))
	{
		success = network_game_add_player(&client->game, player);
		if (success)
		{
			if (client->state == _network_game_client_state_ingame)
			{
				player = &client->game.players[client->game.player_count - 1];
				success = network_game_spawn_player(player);
				if (success)
				{
					long player_index = unstrip_player_index(player->player_list_index);

					if (player->machine_index == client->machine_index)
					{
						local_player_set_player_index(player->controller_index, player_index);
					}
					update_client_add_player(player_index);
					if (global_network_game_server_get())
					{
						update_server_add_player(player_index);
					}
				}
			}

			if (success)
			{
				network_event("added new player to the game (machine #%d / controller #%d)", player->machine_index, player->controller_index);
			}
		}
	}

	return success;
}

void network_game_client_switch_to_postgame(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 1164, client);

	game_engine_switch_to_postgame();
	client->state = _network_game_client_state_postgame;
	network_event("switching to postgame");
}

boolean network_game_client_switch_to_pregame(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 1177, client);

	if (client->state != _network_game_client_state_pregame)
	{
		network_game_reset_for_next_round(&client->game, TRUE);
		network_connection_keep_alive(client->connection);
		client->next_expected_update = 0;
		client->next_packet_sequence_number = 1;
		client->time_of_last_update = 0;
		client->connection_going_stale = FALSE;
		client->state = _network_game_client_state_pregame;
		client->out_of_sync = FALSE;
		network_event("switching to pregame");
		network_game_reset_to_pregame_ui();
		network_connection_keep_alive(client->connection);
	}

	return TRUE;
}

struct network_connection *network_game_client_get_connection(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 1203, client);

	return client->connection;
}

void network_game_client_get_remote_server_address(
	struct network_game_client *client,
	struct transport_address *address)
{
	match_assert(THIS_FILE, 1212, client);

	network_connection_get_address(client->connection, address, NULL);
}

struct network_game_data *network_game_client_get_game(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 1229, client);

	return &client->game;
}

boolean network_game_client_server_has_started_game(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 1237, client);

	return client->next_expected_update > 0;
}

long network_game_client_get_next_update_number(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 1245, client);

	return client->next_expected_update;
}

boolean network_client_get_oos(
	struct network_game_client *client)
{
	match_assert(THIS_FILE, 1253, client);

	return client->out_of_sync;
}

void network_game_client_reset(
	struct network_game_client *client,
	boolean disconnect)
{
	match_assert(THIS_FILE, 1262, client);

	network_game_invalidate(&client->game);
	client->machine_index = (unsigned short)NONE;
	client->state = _network_game_client_state_searching;

	if (disconnect && client->connection && network_connection_connected(client->connection))
	{
		client->next_packet_sequence_number = 1;
		if (network_connection_disconnect(client->connection))
		{
			SET_FLAG(client->flags, _network_game_client_reinitialize_failed_bit, FALSE);
		}
		else
		{
			network_game_client_set_error(client, 1);
			network_event("failed to reinitialize network game client");
		}
	}

	SET_FLAG(client->flags, _network_game_client_join_request_sent_bit, FALSE);
	client->error = 0;
	client->time_of_last_game_search = 0;
	client->next_expected_update = 0;
	client->time_of_last_update = 0;
	client->connection_going_stale = FALSE;
	client->seconds_to_game_start = NONE;
	client->out_of_sync = FALSE;
}

boolean network_game_client_add_player(
	struct network_game_client *client,
	short local_player_index)
{
	boolean success = TRUE;
	struct player_profile profile;
	struct network_player player;

	match_assert(THIS_FILE, 1328, client && (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	player_ui_get_active_player_profile(local_player_index, &profile);
	player.controller_index = (char)local_player_index;
	player.machine_index = (char)client->machine_index;
	ustrncpy(player.name, profile.player_name, 11);
	player.name[11] = 0;
	player.primary_color_index = profile.primary_color_index;
	player.icon_index = NONE;
	player.team_index = NONE;
	player.player_list_index = NONE;

	network_event("requesting a player addition (controller index #%d)", player.controller_index);

	switch (client->state)
	{
	case _network_game_client_state_searching:
	case _network_game_client_state_joining:
		network_event("can't add players to a game until after a game is joined");
		success = FALSE;
		break;

	case _network_game_client_state_pregame:
	{
		struct network_player request;
		message_header *message;

		csmemcpy(&request, &player, sizeof(request));
		message = (message_header *)create_network_game_message(_message_type_client_add_player_request_pregame, &request, sizeof(request));
		if (message)
		{
			success = network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE);
			if (!success)
			{
				network_event("network_game_client_write() failed while sending a message_client_add_player_request_pregame message");
			}
		}
		else
		{
			network_event("failed to create a message_client_add_player_request_pregame message");
		}
		break;
	}

	case _network_game_client_state_ingame:
	{
		struct network_player request;
		message_header *message;

		csmemcpy(&request, &player, sizeof(request));
		message = (message_header *)create_network_game_message(_message_type_client_add_player_request_ingame, &request, sizeof(request));
		if (message)
		{
			success = network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE);
			if (!success)
			{
				network_event("network_game_client_write() failed while sending a message_client_add_player_request_ingame message");
			}
		}
		else
		{
			network_event("failed to create a message_client_add_player_request_ingame message");
		}
		break;
	}

	case _network_game_client_state_postgame:
		network_event("client tried to add a new player in post-game");
		success = FALSE;
		break;

	default:
		network_event("client is in an unknown state");
		break;
	}

	return success;
}

boolean network_game_client_update_local_player_data(
	struct network_game_client *client,
	struct network_player *player)
{
	boolean success = FALSE;
	struct network_player request;
	message_header *message;

	match_assert(THIS_FILE, 1415, client && player);
	match_assert(THIS_FILE, 1416, player->machine_index==client->machine_index);
	match_assert(THIS_FILE, 1417, network_player_is_valid(player));

	csmemcpy(&request, player, sizeof(request));
	if (request.team_index == NONE)
	{
		request.team_index = 0;
	}

	message = (message_header *)create_network_game_message(_message_type_client_player_settings_request, &request, sizeof(request));
	if (message)
	{
		if (network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE))
		{
			success = TRUE;
		}
		else
		{
			network_event("network_game_client_update_local_player_data() failed while sending a message_client_player_settings_request message");
		}
	}

	return success;
}

boolean network_game_client_request_start_time_change(
	struct network_game_client *client,
	short request_type)
{
	match_assert(THIS_FILE, 1445, client);
	match_assert(THIS_FILE, 1446, (request_type>=0) && (request_type<NUMBER_OF_GAME_START_REQUESTS));

	if (client->state == _network_game_client_state_pregame)
	{
		message_header *message;
		message_client_game_start_request packet;

		packet.request_type = request_type;
		message = (message_header *)create_network_game_message(_message_type_client_game_start_request, &packet, sizeof(packet));

		if (message && !network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE))
		{
			network_event("network_game_client_request_start_time_change() failed to send a message_client_game_start_request message");
		}
	}
	else
	{
		network_event("failed to send a message_client_game_start_request because we are not in the pregame state");
	}

	return TRUE;
}

void network_game_client_countdown_timer_update(
	struct network_game_client *client,
	short seconds_to_game_start)
{
	match_assert(THIS_FILE, 1475, client);

	client->seconds_to_game_start = seconds_to_game_start;
}

boolean network_game_client_advertised_game_is_valid(
	struct advertised_game_data const *game)
{
	boolean success = TRUE;

	if (!game->valid || (long)(system_milliseconds() - game->time_of_last_news) > ADVERTISED_GAME_TIMEOUT_MILLISECONDS)
	{
		success = FALSE;
	}

	return success;
}

static boolean network_game_client_idle_searching(
	struct network_game_client *client)
{
	unsigned long time = system_milliseconds();
	boolean success;

	network_game_client_keep_alive(client);

	success = check_networking_and_generate_error();
	if (success == TRUE)
	{
		if (global_network_game_server_get())
		{
			struct advertised_game_data game = { 0 };
			struct transport_address address;
			struct network_game_join_parameters parameters;

			address.address.ipv4_address = 0x7f000001;
			address.port = _network_game_server_port;
			address.address_length = IPV4_ADDRESS_LENGTH;
			game.platform = NETWORK_GAME_PLATFORM_XBOX;
			transport_get_nonce(game.nonce, sizeof(game.nonce));
			parameters.password[0] = 0;
			network_game_generate_join_game_token(parameters.join_token);

			if (!network_game_client_initiate_join_game(client, &game, &parameters, &address))
			{
				success = FALSE;
				display_error_when_main_menu_loaded(7);
				network_event("network_game_client_initiate_join_game() failed");
			}
		}
		else
		{
			success = network_connection_idle(client->connection, NETWORK_GAME_JOIN_IDLE_TIMEOUT_MILLISECONDS, NULL);
			if (!success)
			{
				display_error_when_main_menu_loaded(7);
				network_event("network_connection_idle() failed in network_game_client_idle_searching()");
			}
			else
			{
				success = network_game_client_process_incoming_messages(client);
				if (!success)
				{
					network_event("network_game_client_process_incoming_messages() failed in network_game_client_idle_searching()");
				}
				else if (time - client->time_of_last_game_search > 2000)
				{
					if (!global_network_game_server_get())
					{
						message_client_broadcast_game_search search;
						struct transport_address address;
						message_header *message;

						search.port = _network_game_client_port;
						search.version = 1;
						transport_get_nonce(search.nonce, sizeof(search.nonce));
						address.address_length = IPV4_ADDRESS_LENGTH;
						address.address.ipv4_address = NONE;
						address.port = _network_game_server_port;

						message = (message_header *)create_network_game_message(_message_type_client_broadcast_game_search, &search, sizeof(search));
						if (message)
						{
							success = network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), &address, FALSE);
							if (success == TRUE)
							{
								network_event("sent out a broadcast game search packet");
								client->time_of_last_game_search = time;
							}
							else
							{
								network_event("network_game_client_write() failed while sending a message_client_broadcast_game_search message");
							}
						}
						else
						{
							network_event("failed to create a message_client_broadcast_game_search message");
						}
					}
				}
				else if (client->current_ping_target.active == TRUE &&
					time - client->current_ping_target.last_ping_time > 1000)
				{
					message_client_ping ping;
					message_header *message;

					ping.time = time;
					ping.port = _network_game_client_port;

					message = (message_header *)create_network_game_message(_message_type_client_ping, &ping, sizeof(ping));
					if (message)
					{
						if (network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), &client->current_ping_target.address, FALSE))
						{
							client->current_ping_target.last_ping_time = time;
						}
						else
						{
							network_event("network_game_client_write() failed while sending a message_client_ping message");
						}
					}
					else
					{
						network_event("failed to create a message_client_ping message");
					}
				}
			}
		}
	}

	return success;
}

static boolean network_game_client_idle_joining(
	struct network_game_client *client)
{
	boolean success = check_networking_and_generate_error();

	if (success == TRUE)
	{
		if (network_connection_connected(client->connection))
		{
			if (!(client->flags & FLAG(_network_game_client_join_request_sent_bit)))
			{
				message_client_join_game_request request;
				message_header *message;

				csmemset(&request, 0, sizeof(request));
				network_game_generate_local_machine_name(request.machine_name);
				csmemcpy(request.join_token, client->current_game_join_parameters.join_token, sizeof(request.join_token));

				message = (message_header *)create_network_game_message(_message_type_client_join_game_request, &request, sizeof(request));
				if (message)
				{
					if (network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE))
					{
						SET_FLAG(client->flags, _network_game_client_join_request_sent_bit, TRUE);
					}
					else
					{
						network_event("network_game_client_write() failed to send a message_client_join_game_request message");
					}
				}
				else
				{
					network_event("failed to create a message_client_join_game_request message");
				}
			}

			client->connection_process = NULL;
		}
		else if (client->connection_process &&
			system_milliseconds() - client->connection_start_time > NETWORK_GAME_CLIENT_CONNECT_TIMEOUT_MILLISECONDS)
		{
			network_event("client connection process has timed out; aborting connection attempt");
			cancel_connect_process(client->connection_process);
			client->connection_process = NULL;
			success = FALSE;
		}

		if (success)
		{
			success = network_connection_idle(client->connection, NETWORK_GAME_JOIN_IDLE_TIMEOUT_MILLISECONDS, NULL);
			if (success)
			{
				success = network_game_client_process_incoming_messages(client);
				if (!success)
				{
					network_event("network_game_client_process_incoming_messages() failed in network_game_client_idle_joining()");
				}
			}
			else
			{
				network_event("network_connection_idle() failed in network_game_client_idle_joining()");
			}
		}
	}

	return success;
}

static boolean network_game_client_idle_pregame(
	struct network_game_client *client)
{
	boolean success = check_networking_and_generate_error();

	if (success)
	{
		if (network_connection_active(client->connection) && network_connection_connected(client->connection))
		{
			network_game_client_update_precache_status(client);
			success = network_connection_idle(client->connection, NETWORK_GAME_IDLE_TIMEOUT_MILLISECONDS, NULL);
			if (!success)
			{
				network_event("network_connection_idle() failed in network_game_client_idle_pregame()");
			}
			else
			{
				success = network_game_client_process_incoming_messages(client);
				if (!success)
				{
					network_event("network_game_client_process_incoming_messages() failed in network_game_client_idle_pregame()");
				}
			}
		}
		else
		{
			success = FALSE;
		}
	}

	if (!success && !network_connection_active(client->connection))
	{
		display_error_when_main_menu_loaded(4);
		success = FALSE;
	}

	return success;
}

static boolean network_game_client_idle_ingame(
	struct network_game_client *client)
{
	boolean success = TRUE;

	if (network_connection_active(client->connection) && network_connection_connected(client->connection))
	{
		if (!network_game_is_splitscreen_local())
		{
			boolean going_stale = network_connection_going_stale(client->connection);

			if (!transport_network_available())
			{
				display_error_when_main_menu_loaded(6);
				network_event("network connection went down (idle in game)!");
				success = FALSE;
			}
			else if (going_stale && !client->connection_going_stale)
			{
				short local_player_index;

				for (local_player_index = local_player_get_next(NONE); local_player_index != NONE; local_player_index = local_player_get_next(local_player_index))
				{
					display_error(9, local_player_index, FALSE, FALSE);
				}
				network_event("network client connection has been silent for a dangerously long amount of time");
			}
			client->connection_going_stale = going_stale;
		}
	}
	else
	{
		error(_error_silent, "new idle in game abort hit");
		display_error_when_main_menu_loaded(4);
		success = FALSE;
	}

	if (success == TRUE)
	{
		success = network_connection_idle(client->connection, NETWORK_GAME_IDLE_TIMEOUT_MILLISECONDS, NULL);
		if (success)
		{
			success = network_game_client_process_incoming_messages(client);
			if (!success)
			{
				network_event("network_game_client_process_incoming_messages() failed in network_game_client_idle_ingame()");
			}
		}
		else
		{
			if (!network_connection_active(client->connection) || !network_connection_connected(client->connection))
			{
				error(_error_silent, "new2 idle in game abort hit");
				display_error_when_main_menu_loaded(4);
				success = FALSE;
			}
			network_event("network_connection_idle() failed in network_game_client_idle_ingame()");
		}
	}

	return success;
}

static boolean network_game_client_idle_postgame(
	struct network_game_client *client)
{
	boolean success = check_networking_and_generate_error();

	if (success)
	{
		success = network_connection_idle(client->connection, NETWORK_GAME_IDLE_TIMEOUT_MILLISECONDS, NULL);
		if (!success)
		{
			network_event("network_connection_idle() failed in network_game_client_idle_postgame()");
		}
		else
		{
			success = network_game_client_process_incoming_messages(client);
			if (!success)
			{
				network_event("network_game_client_process_incoming_messages() failed in network_game_client_idle_postgame()");
			}
		}
	}

	if (!success && !network_connection_active(client->connection))
	{
		display_error_when_main_menu_loaded(4);
		success = FALSE;
	}

	return success;
}

static boolean add_advertised_game(
	struct advertised_game_data *list,
	message_server_game_advertise const *message)
{
	boolean game_to_add_is_open = (message->flags & FLAG(1)) && message->machine_count < MAXIMUM_NETWORK_MACHINE_COUNT;
	boolean success = FALSE;
	struct advertised_game_data *game = NULL;
	long i;

	for (i = 0; i < NUMBER_OF_ADVERTISED_GAMES; i++)
	{
		struct advertised_game_data *current = &list[i];

		if (!network_game_client_advertised_game_is_valid(current))
		{
			csmemset(current, 0, sizeof(*current));
		}
	}

	for (i = 0; i < NUMBER_OF_ADVERTISED_GAMES; i++)
	{
		struct advertised_game_data *current = &list[i];

		if (transport_nonce_is_equal(current->nonce, message->server_nonce))
		{
			game = current;
			break;
		}
	}

	if (!game)
	{
		for (i = 0; i < NUMBER_OF_ADVERTISED_GAMES; i++)
		{
			struct advertised_game_data *current = &list[i];

			if (!current->valid)
			{
				game = current;
				break;
			}
		}
	}

	if (!game && game_to_add_is_open)
	{
		for (i = 0; i < NUMBER_OF_ADVERTISED_GAMES; i++)
		{
			struct advertised_game_data *current = &list[i];

			match_assert(THIS_FILE, 1567, current->valid);
			if (!current->open)
			{
				game = current;
				csmemset(game, 0, sizeof(*game));
				break;
			}
		}
	}

	if (game)
	{
		game->valid = TRUE;
		*(struct advertised_game_key *)game->key = *(struct advertised_game_key const *)message->key;
		*(struct advertised_game_key_id *)game->key_id = *(struct advertised_game_key_id const *)message->key_id;
		*(struct advertised_game_address *)game->host_address = *(struct advertised_game_address const *)message->host_address;
		csmemcpy(game->nonce, message->server_nonce, sizeof(game->nonce));
		game->time_of_last_news = system_milliseconds();
		game->platform = message->platform;
		if (message->name[0])
		{
			ustrncpy(game->name, message->name, 15);
		}
		else
		{
			ustrncpy(game->name, L"???", 15);
		}
		game->name[15] = 0;
		game->game_engine = message->game_engine;
		csmemcpy(&game->map, &message->map, sizeof(game->map));
		game->machine_count = message->machine_count;
		game->player_count = message->player_count;
		game->maximum_player_count = message->maximum_player_count;
		game->score_to_win = message->score_to_win;
		game->open = game_to_add_is_open;
		game->teams_enabled = (message->flags >> 2) & 1;
		game->unknown_e3 = game->game_engine == 3 && (message->flags & FLAG(3));
		success = TRUE;

		network_event("there is %s %s net game with %d players and %d machines",
			game_to_add_is_open ? "an open" : "a closed",
			game->platform == NETWORK_GAME_PLATFORM_XBOX ? "XBox" : game->platform == NETWORK_GAME_PLATFORM_PC ? "PC" : "<unknown platform>",
			game->player_count,
			game->machine_count);
	}
	else
	{
		error(_error_silent, "not fatal, but we have to many active network games cannot add more to the list");
	}

	return success;
}

static void network_game_client_set_error(
	struct network_game_client *client,
	short error_code)
{
	match_assert(THIS_FILE, 1634, client);

	if ((unsigned short)error_code >= NUMBER_OF_NETWORK_GAME_CLIENT_ERRORS)
	{
		error_code = 1;
	}

	if (!client->error)
	{
		client->error = error_code;
	}
}

static void network_game_client_update_precache_status(
	struct network_game_client *client)
{
	long time = system_milliseconds();

	if (time > client->time_of_last_precache_update + 1000)
	{
		char const *map_name = main_get_multiplayer_map_name();

		client->time_of_last_precache_update = time;
		if (cache_files_give_time_to_precache(map_name))
		{
			char name[256] = "";
			message_header *message;

			csstrncpy(name, map_name, sizeof(name));
			message = (message_header *)create_network_game_message(_message_type_client_map_is_precached_pregame, name, sizeof(name));
			if (message && !network_game_client_write(client->connection, message, GET_MESSAGE_SIZE(*message), NULL, TRUE))
			{
				network_event("network_game_client_write() failed while sending a message_client_graceful_game_exit_pregame message");
			}
		}
	}
}

static boolean network_game_client_process_incoming_messages(
	struct network_game_client *client)
{
	boolean success = TRUE;
	byte buffer[RELIABLE_MESSAGE_MAXIMUM_SIZE];
	unsigned short buffer_size = sizeof(buffer);
	struct transport_address source_address;

	while (success && network_connection_read(client->connection, (message_header *)buffer, &buffer_size, &source_address))
	{
		success = network_game_client_handle_message(client, (message_header *)buffer, buffer_size, &source_address);
		if (!success)
		{
			network_event("network_game_client_handle_message() failed in network_game_client_process_incoming_messages()");
		}
		buffer_size = sizeof(buffer);
	}

	return success;
}
