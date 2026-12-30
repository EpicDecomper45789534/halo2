/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "bungie_net/common/message_header.h"
#include "bungie_net/network/transport_address.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "bungie_net/network/transport_endpoint_winsock.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/player_queues_new.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "math/random_math.h"
#include "networking/network_client_manager.h"
#include "networking/network_connection.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_game_ui.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"
#include "networking/network_server_message_handler.h"
#include "saved_games/player_profile.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\networking\\network_server_manager.c"
#define BUILD_TIME "Sep 25 200112:28:56"

enum
{
	NETWORK_GAME_SERVER_PORT = 5150,
	SERVER_SHUTDOWN_DELAY_MILLISECONDS = 1000,
	CLIENT_STALL_TIMEOUT_MILLISECONDS = 2000,
	LEVEL_LOADING_TIMEOUT_MILLISECONDS = 15000,
	KEEP_ALIVE_INTERVAL_MILLISECONDS = 5000,
	COUNTDOWN_MESSAGE_INTERVAL_MILLISECONDS = 1000,
	COUNTDOWN_ADJUSTMENT_MILLISECONDS = 5000,
	MINIMUM_GAME_START_COUNTDOWN_MILLISECONDS = 999,
	SPLITSCREEN_GAME_START_COUNTDOWN_MILLISECONDS = 10999,
	GAME_START_COUNTDOWN_MILLISECONDS = 30999,
	QUIT_OUT_OF_GAME_DELAY_TICKS = 33,
	NUMBER_OF_NETWORK_GAME_TEAMS = 2,
	MAXIMUM_CLIENT_MESSAGE_SIZE = 2048,
	MAXIMUM_SERVER_DATAGRAM_SIZE = 400
};

enum
{
	_game_start_request_delay_countdown,
	_game_start_request_speed_countdown,
	_game_start_request_defer_countdown,
	_game_start_request_start_now
};

enum
{
	_rejection_code_game_is_full = 4,
	NUMBER_OF_SERVER_REJECTION_CODES = 7
};

/* ---------- macros */

#define client_machine_is_valid(client_machine) ((client_machine)->machine_index >= 0 && (client_machine)->machine_index < MAXIMUM_NETWORK_MACHINE_COUNT)

#define network_game_server_invalidate_client_machine(client_machine) \
	((client_machine)->connection = NULL, \
	(client_machine)->last_received_update_sequence_number = 0, \
	(client_machine)->stall_start_time = 0, \
	(client_machine)->machine_index = NONE, \
	(client_machine)->flags = 0)

/* ---------- prototypes */

static void network_game_server_remove_players_from_machine_ingame(struct network_game_server *server, struct network_client_machine *client_machine);
static boolean is_name_unique(struct network_game_server *server, struct network_player *player);
static boolean network_game_server_add_new_client(struct network_game_server *server, struct network_connection *new_connection);
static boolean network_game_server_handle_public_endpoint(struct network_game_server *server);
static void network_game_server_send_rejection_message(struct transport_endpoint *endpoint, unsigned short reason);
static void network_game_server_reject_connection_game_is_full(struct transport_endpoint *endpoint);
static boolean network_game_server_idle_postgame_tasks(struct network_game_server *server);
static boolean network_game_server_have_all_machines_have_precached(struct network_game_server *server);
static boolean network_game_server_setup_game_from_playlist(struct network_game_server *server);
static short network_game_server_number_of_machines_connected(struct network_game_server *server);
static void dump_network_game_data(char const *prefix, struct network_game_data *game);
static void network_game_server_dump(struct network_game_server *server);
static boolean network_game_server_handle_client_machines(struct network_game_server *server);
static boolean network_game_server_idle_pregame_tasks(struct network_game_server *server);

/* ---------- globals */

struct network_game_server network_game_server_memory_do_not_use_directly;
boolean network_game_server_memory_do_not_use_directly_in_use = FALSE;

/* ---------- public code */

void countdown_timer_update(
	struct countdown_timer *timer)
{
	long current_time = system_milliseconds();

	if (current_time > timer->last_update_time)
	{
		long elapsed_time = current_time - timer->last_update_time;

		if (elapsed_time < timer->time_remaining)
		{
			timer->time_remaining -= elapsed_time;
		}
		else
		{
			timer->time_remaining = 0;
		}
	}

	timer->last_update_time = current_time;
}

long countdown_timer_get_time_remaining(
	struct countdown_timer *timer)
{
	long time_remaining;

	countdown_timer_update(timer);
	time_remaining = timer->time_remaining;
	match_assert(THIS_FILE, 0x5f, timer->time_remaining >= 0);

	return time_remaining;
}

void countdown_timer_increment(
	struct countdown_timer *timer,
	long adjustment,
	long maximum)
{
	countdown_timer_update(timer);
	match_assert(THIS_FILE, 0x68, adjustment >= 0);

	if (timer->time_remaining + adjustment < adjustment)
	{
		timer->time_remaining = maximum;
	}
	else
	{
		timer->time_remaining += adjustment;
		timer->time_remaining = MIN(timer->time_remaining, maximum);
	}

	match_assert(THIS_FILE, 0x75, timer->time_remaining >= 0);
}

void countdown_timer_decrement(
	struct countdown_timer *timer,
	long adjustment)
{
	countdown_timer_update(timer);
	match_assert(THIS_FILE, 0x7e, adjustment >= 0);

	if (timer->time_remaining > adjustment)
	{
		timer->time_remaining -= adjustment;
	}
	else
	{
		timer->time_remaining = 0;
	}

	match_assert(THIS_FILE, 0x89, timer->time_remaining >= 0);
}

void countdown_timer_set_time_remaining(
	struct countdown_timer *timer,
	long time_remaining)
{
	long current_time = system_milliseconds();

	timer->time_remaining = time_remaining;
	timer->last_update_time = current_time;
	match_assert(THIS_FILE, 0x95, timer->time_remaining >= 0);
}

boolean network_game_server_set_game_name(
	struct network_game_server *server,
	unsigned short const *name)
{
	match_assert(THIS_FILE, 0x1dd, server);
	match_assert(THIS_FILE, 0x1de, name);

	ustrncpy(server->game.name, name, NUMBEROF(server->game.name) - 1);
	server->game.name[NUMBEROF(server->game.name) - 1] = 0;

	return FALSE;
}

unsigned short *network_game_server_get_game_name(
	struct network_game_server *server)
{
	match_assert(THIS_FILE, 0x1e9, server);

	return server->game.name;
}

unsigned short network_game_server_get_state(
	struct network_game_server *server,
	unsigned short *progress)
{
	match_assert(THIS_FILE, 0x1f2, server);

	if (progress)
	{
		*progress = 0;
	}

	return server->state;
}

void network_game_server_open_game(
	struct network_game_server *server)
{
	match_assert(THIS_FILE, 0x1fc, server);

	SET_FLAG(server->flags, _network_game_server_game_open_bit, TRUE);
	network_server_allow_client_connections(server->connection, TRUE);
	network_event("opening game");
}

void network_game_server_close_game(
	struct network_game_server *server)
{
	match_assert(THIS_FILE, 0x208, server);

	SET_FLAG(server->flags, _network_game_server_game_open_bit, FALSE);
	network_server_allow_client_connections(server->connection, FALSE);
	network_event("closing game");
}

boolean network_game_server_game_is_open(
	struct network_game_server *server)
{
	boolean game_is_open;

	match_assert(THIS_FILE, 0x214, server);

	game_is_open = (server->flags >> _network_game_server_game_open_bit) & 1;
	match_assert(THIS_FILE, 0x217, (TRUE == game_is_open) || (FALSE == game_is_open));

	return game_is_open;
}

boolean network_game_server_game_is_valid(
	struct network_game_server *server)
{
	boolean game_is_valid;

	match_assert(THIS_FILE, 0x220, server);

	game_is_valid = (server->flags >> _network_game_server_game_valid_bit) & 1;
	match_assert(THIS_FILE, 0x223, (TRUE == game_is_valid) || (FALSE == game_is_valid));

	return game_is_valid;
}

static void network_game_server_remove_players_from_machine_ingame(
	struct network_game_server *server,
	struct network_client_machine *client_machine)
{
	long i;

	match_assert(THIS_FILE, 0x267, _network_game_server_state_ingame == server->state);

	for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
	{
		struct network_player *player = &server->game.players[i];

		if (network_player_is_valid(player) && player->machine_index == client_machine->machine_index)
		{
			message_server_remove_player_ingame message_packet;
			message_header *message;

			message_packet.player = *player;
			message_packet.game_time = game_time_get() + QUIT_OUT_OF_GAME_DELAY_TICKS;
			error(_error_silent, "sending quit out of game, time = %x", message_packet.game_time);
			message = create_network_game_message(_message_type_server_remove_player_ingame, &message_packet, sizeof(message_packet));

			if (message)
			{
				if (!network_game_server_send_message_to_all_machines(server, message))
				{
					network_event("network_game_server_send_message_to_all_machines() failed in network_game_server_handle_message_client_remove_player_request_ingame()");
				}
			}
		}
	}
}

boolean network_game_server_start_network_game(
	struct network_game_server *server)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 0x2de, server);

	if (!server->sent_start_game_message)
	{
		message_server_begin_game message_packet = { 0 };
		struct network_game_data game;
		message_header *message;

		csmemcpy(&game, &server->game, sizeof(game));

		if ((message = create_network_game_message(_message_type_server_game_settings_update, &game, sizeof(game))) != NULL &&
			network_game_server_send_message_to_all_machines(server, message) &&
			(message = create_network_game_message(_message_type_server_begin_game, &message_packet, sizeof(message_packet))) != NULL &&
			network_game_server_send_message_to_all_machines(server, message))
		{
			network_event("signalling client machines to begin loading for network game");
			server->sent_start_game_message = TRUE;
			success = TRUE;
		}
		else
		{
			network_event("failed to signal client machines to begin loading for network game");
		}
	}

	server->next_update_number = 0;

	return success;
}

void network_game_server_switch_to_postgame(
	struct network_game_server *server)
{
	match_assert(THIS_FILE, 0x2ff, server);

	if (server->state == _network_game_server_state_ingame)
	{
		message_server_game_over game_over = { 0 };
		message_header *message;

		server->state = _network_game_server_state_postgame;
		message = create_network_game_message(_message_type_server_game_over, &game_over, sizeof(game_over));

		if (message)
		{
			if (network_game_server_send_message_to_all_machines(server, message))
			{
				network_event("server sent message_game_over to all clients");
			}
			else
			{
				network_event("failed to signal all client machines to switch to postgame");
			}
		}
		else
		{
			network_event("failed to create a _message_type_server_game_over message");
		}
	}
}

boolean network_game_server_graceful_shutdown(
	struct network_game_server *server)
{
	boolean success = FALSE;
	message_header *message = NULL;

	match_assert(THIS_FILE, 0x39f, server);

	switch (network_game_server_get_state(server, NULL))
	{
	case _network_game_server_state_pregame:
	{
		message_server_graceful_game_exit_pregame graceful_game_exit = { 0 };

		message = create_network_game_message(_message_type_server_graceful_game_exit_pregame, &graceful_game_exit, sizeof(graceful_game_exit));

		if (!message)
		{
			network_event("failed to create a message_server_graceful_game_exit_pregame");
		}
		break;
	}
	case _network_game_server_state_postgame:
	{
		message_server_graceful_game_exit_postgame graceful_game_exit = { 0 };

		message = create_network_game_message(_message_type_server_graceful_game_exit_postgame, &graceful_game_exit, sizeof(graceful_game_exit));

		if (!message)
		{
			network_event("failed to create a message_server_graceful_game_exit_postgame");
		}
		break;
	}
	}

	if (message)
	{
		success = network_game_server_send_message_to_all_machines(server, message);

		if (success == TRUE)
		{
			network_event("server closing down; all client machines were properly informed");
		}
		else
		{
			network_event("server going down, but failed to properly inform all client machines");
		}
	}

	return success;
}

boolean network_game_server_client_machine_is_joined_to_game(
	struct network_game_server *server,
	struct network_client_machine *machine)
{
	match_assert(THIS_FILE, 0x3cd, server);
	match_assert(THIS_FILE, 0x3ce, machine);

	return (machine->flags >> _client_machine_joined_bit) & 1;
}

boolean network_game_server_accept_client_machine_into_game(
	struct network_game_server *server,
	struct network_client_machine *machine)
{
	long i;
	boolean success = FALSE;

	match_assert(THIS_FILE, 0x3da, server);
	match_assert(THIS_FILE, 0x3db, machine);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (!client_machine_is_valid(&server->game.machines[i]))
		{
			struct network_machine new_machine;

			csmemcpy(&new_machine, &server->game.machines[i], sizeof(new_machine));
			new_machine.machine_index = (char)i;
			success = network_game_add_machine(&server->game, &new_machine);

			if (success == TRUE)
			{
				struct transport_address address = { 0 };

				network_connection_get_address(machine->connection, &address, NULL);
				network_event("server added machine @ %s to the game at machine index #%d", transport_address_to_string(&address), i);
				SET_FLAG(machine->flags, _client_machine_joined_bit, TRUE);
				machine->machine_index = (short)i;
			}
			else
			{
				network_event("network_game_add_machine() failed in network_game_server_accept_client_machine_into_game()");
			}
			break;
		}
	}

	if (i == MAXIMUM_NETWORK_MACHINE_COUNT)
	{
		network_event("network_game_server_accept_client_machine_into_game() failed to find an available opening for the new machine");
	}

	return success;
}

static boolean is_name_unique(
	struct network_game_server *server,
	struct network_player *player)
{
	long i;

	for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
	{
		if (network_player_is_valid(&server->game.players[i]) &&
			ustrcmp(server->game.players[i].name, player->name) == 0)
		{
			return FALSE;
		}
	}

	return TRUE;
}

void get_unique_random_name(
	struct network_game_server *server,
	struct network_player *player)
{
	unsigned short *name;
	long duplicate_count;

	do
	{
		long i;

		name = network_game_get_random_player_name();

		for (i = duplicate_count = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
		{
			if (network_player_is_valid(&server->game.players[i]) &&
				ustrcmp(server->game.players[i].name, name) == 0)
			{
				duplicate_count++;
			}
		}
	}
	while (duplicate_count);

	ustrncpy(player->name, name, NUMBEROF(player->name) - 1);
	player->name[NUMBEROF(player->name) - 1] = 0;
}

void get_unique_random_color(
	struct network_game_server *server,
	struct network_player *player)
{
	boolean unique;
	long retries = 0;
	long color_index;

	do
	{
		long i;

		if (retries < 10)
		{
			color_index = player_profile_get_random_good_color();
		}
		else
		{
			color_index = player_profile_get_random_color();
		}

		unique = TRUE;

		for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
		{
			if (network_player_is_valid(&server->game.players[i]) &&
				server->game.players[i].primary_color_index == color_index)
			{
				unique = FALSE;
				break;
			}
		}

		retries++;
	}
	while (!unique);

	player->primary_color_index = (short)color_index;
}

boolean network_game_server_add_player_to_game(
	struct network_game_server *server,
	struct network_client_machine *machine,
	struct network_player *player)
{
	static long next_team_index = 0;
	boolean success = FALSE;

	match_assert(THIS_FILE, 0x46c, server);
	match_assert(THIS_FILE, 0x46d, machine);
	match_assert(THIS_FILE, 0x46e, player);

	if (machine->machine_index == player->machine_index)
	{
		player->team_index = (char)next_team_index;
		next_team_index = (next_team_index + 1) % NUMBER_OF_NETWORK_GAME_TEAMS;

		if (player->name[0] == 0)
		{
			get_unique_random_name(server, player);
		}

		if (!is_name_unique(server, player))
		{
			get_unique_random_name(server, player);
		}

		if (player->primary_color_index == NONE)
		{
			get_unique_random_color(server, player);
		}

		success = network_game_add_player(&server->game, player);

		if (success == TRUE)
		{
			network_event("server added player from machine #%d at controller index #%d to the game", player->machine_index, player->controller_index);
		}
		else
		{
			network_event("network_game_add_player() failed in network_game_server_add_player_to_game()");
		}
	}
	else
	{
		network_event("client machine tried to add a player with a non-matching machine identifier");
	}

	return success;
}

boolean network_game_server_remove_player_from_game(
	struct network_game_server *server,
	struct network_client_machine *machine,
	struct network_player *player)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 0x4a0, server);
	match_assert(THIS_FILE, 0x4a1, machine);
	match_assert(THIS_FILE, 0x4a2, player);

	if (machine->machine_index == player->machine_index)
	{
		success = network_game_remove_player(&server->game, player);

		if (success == TRUE)
		{
			network_event("server removed player from machine #%d at controller index #%d from the game", player->machine_index, player->controller_index);
		}
		else
		{
			network_event("network_game_remove_player() failed in network_game_server_remove_player_from_game()");
		}
	}
	else
	{
		network_event("client machine tried to remove a player with a non-matching machine identifier");
	}

	return success;
}

boolean network_game_server_adjust_machine_settings(
	struct network_game_server *server,
	struct network_client_machine *machine,
	struct network_machine *machine_description)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 0x4bf, server && machine && machine_description);

	if (machine->machine_index == machine_description->machine_index)
	{
		success = network_game_update_machine(&server->game, machine_description);

		if (success == TRUE)
		{
			network_event("server updated machine #%d settings", machine_description->machine_index);
		}
		else
		{
			network_event("network_game_update_machine() failed in network_game_server_adjust_machine_settings()");
		}
	}
	else
	{
		network_event("client machine tried to update itself with a non-matching machine identifier");
	}

	return success;
}

void network_game_server_all_machines_have_loaded(
	struct network_game_server *server)
{
	network_event("all machines have successfully loaded");
	server->state = _network_game_server_state_ingame;
	server->time_of_first_client_loading_completion = 0;
	server->game.game_objects_created = global_network_game_client_get() ?
		network_game_client_get_game(global_network_game_client_get())->game_objects_created : FALSE;
	match_vassert(THIS_FILE, 0x4e0, server->game.game_objects_created, "local game data not loaded");
}

void network_game_server_client_machine_game_loading_complete(
	struct network_game_server *server,
	struct network_client_machine *machine)
{
	boolean all_machines_loaded = TRUE;
	long i;

	match_assert(THIS_FILE, 0x4ed, server);
	match_assert(THIS_FILE, 0x4ee, machine);

	SET_FLAG(machine->flags, _client_machine_loaded_bit, TRUE);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (client_machine_is_valid(&server->client_machines[i]) &&
			!TEST_FLAG(server->client_machines[i].flags, _client_machine_loaded_bit))
		{
			network_event("still waiting on machine #%d to finish loading", server->client_machines[i].machine_index);
			all_machines_loaded = FALSE;
		}
	}

	if (all_machines_loaded == TRUE)
	{
		network_game_server_all_machines_have_loaded(server);
	}

	if (server->time_of_first_client_loading_completion == 0)
	{
		server->time_of_first_client_loading_completion = system_milliseconds();
	}
}

void network_game_server_client_machine_is_precached(
	struct network_game_server *server,
	struct network_client_machine *machine,
	char const *map_name)
{
	char const *current_map_name = main_get_multiplayer_map_name();

	if (csstrcmp(current_map_name, map_name) == 0)
	{
		SET_FLAG(machine->flags, _client_machine_precached_bit, TRUE);
	}
}

void network_game_server_handle_client_update_packet(
	struct network_game_server *server,
	struct network_client_machine *machine,
	void const *message_packet_data)
{
	message_client_game_update const *message_packet = message_packet_data;

	match_assert(THIS_FILE, 0x51e, server);
	match_assert(THIS_FILE, 0x51f, machine);
	match_assert(THIS_FILE, 0x520, message_packet);

	if (message_packet->update_number & 0x80000000)
	{
		network_event("client machine #%d is out of sync @ game tick #%ld; switching to post-game", machine->machine_index, game_time_get());
		game_engine_switch_to_postgame();
	}
	else if ((message_packet->update_number & 0x7fffffff) < machine->last_received_update_sequence_number)
	{
		network_event("received an outdated client update packet; ignoring (#%d / #%d)", message_packet->update_number & 0x7fffffff, machine->last_received_update_sequence_number);
	}
	else if (message_packet->player_count >= 0 && message_packet->player_count <= 4)
	{
		struct player_action actions[4] = { 0 };
		long i;

		for (i = 0; i < message_packet->player_count; i++)
		{
			actions[i] = message_packet->actions[i];
		}

		update_server_handle_client_update(machine->machine_index, actions);
		machine->last_received_update_sequence_number = message_packet->update_number & 0x7fffffff;
	}
	else
	{
		network_event("client update packet from machine #%d had a bad player count; ignoring", machine->machine_index);
	}
}

boolean network_game_server_switch_machine_from_postgame_to_pregame(
	struct network_game_server *server,
	struct network_client_machine *machine)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 0x547, server && machine);

	network_event("machine #%d has successfully switched to pregame", machine->machine_index);
	SET_FLAG(machine->flags, _client_machine_loaded_bit, FALSE);

	return success;
}

void network_game_server_update_ticks(
	struct network_game_server *server,
	short tick_count)
{
	match_assert(THIS_FILE, 0x553, server);

	switch (network_game_server_get_state(server, NULL))
	{
	case _network_game_server_state_ingame:
	{
		while (tick_count-- > 0)
		{
			long update_number = server->next_update_number++;
			struct game_update update;
			message_server_game_update game_update;
			message_header *message;

			update_server_next_update();
			update_server_build_server_update(NONE, &update, &update_number);
			game_update.update_number = update_number;
			game_update.random_seed = get_random_seed();
			game_update.game_time = game_time_get();
			game_update.number_of_actions = update.number_of_actions;
			csmemcpy(game_update.actions, update.actions, update.number_of_actions * sizeof(update.actions[0]));
			message = create_network_game_message(_message_type_server_game_update, &game_update, sizeof(game_update));

			if (message && !network_game_server_send_message_to_all_machines(server, message))
			{
				network_event("server failed to send game update message to all machines; client machine may be out of sync");
			}
		}

		if (server->queued_player_valid)
		{
			struct network_client_machine *machine = NULL;
			long i;

			for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
			{
				if (server->client_machines[i].machine_index == server->queued_player.machine_index)
				{
					machine = &server->client_machines[i];
					break;
				}
			}

			if (machine && network_game_server_add_player_to_game(server, machine, &server->queued_player))
			{
				if (!network_game_server_send_player_joined_info_ingame(server, &server->queued_player))
				{
					network_event("network_game_server_send_player_joined_info_ingame() failed in network_game_server_handle_message_client_add_player_request_ingame()");
				}
			}
			else
			{
				network_event("server failed to add a network player in-game");
			}

			server->queued_player_valid = FALSE;
		}
		break;
	}
	case _network_game_server_state_postgame:
		game_engine_update();
		break;
	}
}

void network_game_server_queue_player_for_addition(
	struct network_game_server *server,
	struct network_player *player)
{
	match_assert(THIS_FILE, 0x5de, server && player);

	if (!server->queued_player_valid && network_player_is_valid(player))
	{
		csmemcpy(&server->queued_player, player, sizeof(server->queued_player));
		server->queued_player_valid = TRUE;
	}
}

void network_game_server_begin_game_start_countdown(
	struct network_game_server *server,
	long time_remaining)
{
	match_assert(THIS_FILE, 0x5ed, server);

	if (!server->countdown.active && !server->countdown.paused)
	{
		countdown_timer_set_time_remaining(&server->countdown.timer, time_remaining);
		server->countdown.adjusted_this_tick = FALSE;
		server->countdown.active = TRUE;
		network_event("server game start countdown started");
	}
}

boolean server_needs_more_teams(
	struct network_game_server *server)
{
	boolean needs_more_teams = FALSE;

	if (server->game.variant.universal_variant.teams)
	{
		short team_player_count[NUMBER_OF_NETWORK_GAME_TEAMS] = { 0 };
		long i;

		for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
		{
			if (network_player_is_valid(&server->game.players[i]) &&
				server->game.players[i].team_index >= 0 &&
				server->game.players[i].team_index < NUMBER_OF_NETWORK_GAME_TEAMS)
			{
				team_player_count[server->game.players[i].team_index]++;
			}
		}

		for (i = 0; i < NUMBER_OF_NETWORK_GAME_TEAMS; i++)
		{
			if (team_player_count[i] == 0)
			{
				needs_more_teams = TRUE;
				break;
			}
		}
	}

	return needs_more_teams;
}

boolean server_has_a_player_on_each_machine(
	struct network_game_server *server)
{
	boolean result = TRUE;
	long machine_index;

	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		if (client_machine_is_valid(&server->client_machines[machine_index]))
		{
			boolean has_player = FALSE;
			long i;

			for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
			{
				if (network_player_is_valid(&server->game.players[i]) &&
					server->game.players[i].machine_index == server->client_machines[machine_index].machine_index)
				{
					has_player = TRUE;
				}
			}

			if (!has_player)
			{
				result = FALSE;
				break;
			}
		}
	}

	return result;
}

boolean server_has_enough_machines(
	struct network_game_server *server)
{
	long required_machines = network_game_is_splitscreen_local() ? 1 : 2;
	long machine_count = 0;
	long machine_index;

	for (machine_index = 0; machine_index < MAXIMUM_NETWORK_MACHINE_COUNT; machine_index++)
	{
		if (client_machine_is_valid(&server->client_machines[machine_index]))
		{
			machine_count++;
		}
	}

	return (boolean)(machine_count >= required_machines);
}

boolean server_ok_to_countdown(
	struct network_game_server *server)
{
	if (server_has_enough_machines(server) &&
		server_has_a_player_on_each_machine(server) &&
		!server_needs_more_teams(server) &&
		server->game.player_count >= server->game.minimum_player_count)
	{
		return TRUE;
	}

	return FALSE;
}

void network_game_server_invalidate_network_machine(
	struct network_machine *machine)
{
	match_assert(THIS_FILE, 0x6c9, machine);

	csmemset(machine, 0, sizeof(*machine));
	machine->machine_index = NONE;
}

void network_game_generate_join_game_token(
	byte *join_token)
{
	char join_token_seed[19] = { 'm', 'e', 's', 's', 'a', 'g', 'e', ' ', 'i', 'n', ' ', 'a', ' ', 'b', 'o', 't', 't', 'l', 'e' };

	match_assert(THIS_FILE, 0x6da, join_token);

	csmemset(join_token, 0, sizeof(join_token));
	csmemcpy(join_token, join_token_seed, 16);

#ifndef DEBUG
	{
		char const *build_time = BUILD_TIME;
		long build_time_length = csstrlen(build_time);
		unsigned long checksum = tag_groups_checksum();
		unsigned long i;
		long j;

		for (i = 0; i < sizeof(join_token); i++)
		{
			for (j = 0; j < build_time_length; j++)
			{
				join_token[i] ^= build_time[j];
			}
		}

		j = 0;
		i = 0;
		do
		{
			join_token[i] ^= ((byte *)&checksum)[j];
			if (++j == sizeof(checksum))
			{
				j = 0;
			}
			i++;
		}
		while (i < sizeof(join_token));
	}
#endif
}

struct network_machine *network_game_server_get_client_machine(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	long *machine_index)
{
	struct network_machine *machine;

	match_assert(THIS_FILE, 0x701, server && client_machine);
	match_assert(THIS_FILE, 0x702, client_machine->machine_index<MAXIMUM_NETWORK_MACHINE_COUNT);

	if (machine_index)
	{
		*machine_index = NONE;
	}

	machine = &server->game.machines[client_machine->machine_index];

	if (machine_index)
	{
		*machine_index = machine->machine_index;
	}

	return machine;
}

struct network_connection *network_game_server_get_connection(
	struct network_game_server *server)
{
	match_assert(THIS_FILE, 0x712, server);

	return server->connection;
}

struct network_connection *network_game_server_get_client_connection(
	struct network_client_machine *client_machine)
{
	return client_machine ? client_machine->connection : NULL;
}

struct network_connection *network_game_server_get_machine_connection(
	struct network_game_server *server,
	struct network_machine const *machine)
{
	struct network_connection *connection = NULL;
	long i;

	match_assert(THIS_FILE, 0x72f, server && network_machine_is_valid(machine));

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (server->client_machines[i].machine_index == machine->machine_index)
		{
			connection = server->client_machines[i].connection;
			break;
		}
	}

	return connection;
}

struct network_client_machine *network_game_server_get_client_machine_at_index(
	struct network_game_server *server,
	long index)
{
	match_assert(THIS_FILE, 0x741, server && (index<MAXIMUM_NETWORK_MACHINE_COUNT));

	return &server->client_machines[index];
}

struct network_client_machine *network_game_server_get_client_machine_at_address(
	struct network_game_server *server,
	unsigned long ip_address)
{
	struct network_client_machine *result = NULL;
	long i;

	match_assert(THIS_FILE, 0x74d, server && ip_address);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (client_machine_is_valid(&server->client_machines[i]))
		{
			struct transport_address address;

			match_assert(THIS_FILE, 0x755, server->client_machines[i].connection);
			network_connection_get_address(server->client_machines[i].connection, &address, NULL);

			if (address.address.ipv4_address == ip_address)
			{
				result = &server->client_machines[i];
				break;
			}
		}
	}

	if (i == MAXIMUM_NETWORK_MACHINE_COUNT)
	{
		network_event("no machine found @ ip #%lX", ip_address);
	}

	return result;
}

struct network_game_data *network_game_server_get_game(
	struct network_game_server *server)
{
	match_assert(THIS_FILE, 0x769, server);

	return &server->game;
}

long network_game_server_get_oldest_client_update_received(
	struct network_game_server *server)
{
	unsigned long oldest_update = NONE;
	long i;

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (client_machine_is_valid(&server->client_machines[i]))
		{
			oldest_update = MIN(oldest_update, server->client_machines[i].last_received_update_sequence_number);
		}
	}

	return oldest_update;
}

long network_game_server_game_can_start(
	struct network_game_server *server)
{
	match_assert(THIS_FILE, 0x782, server);

	return server->state == _network_game_server_state_pregame && server->game.player_count >= server->game.minimum_player_count;
}

void network_game_server_pause_countdown(
	struct network_game_server *server,
	boolean pause)
{
	match_assert(THIS_FILE, 0x78c, server);

	if (pause == TRUE)
	{
		csmemset(&server->countdown, 0, sizeof(server->countdown));
	}

	server->countdown.paused = pause;
}

void network_game_server_change_map_name(
	struct network_game_server *server,
	char const *map_name)
{
	long i;

	match_assert(THIS_FILE, 0x79b, server && map_name && map_name[0]);
	match_assert(THIS_FILE, 0x79c, server->state == _network_game_server_state_pregame);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (client_machine_is_valid(&server->client_machines[i]))
		{
			SET_FLAG(server->client_machines[i].flags, _client_machine_precached_bit, FALSE);
		}
	}

	csstrncpy(server->game.map.name, map_name, sizeof(server->game.map.name) - 1);
	server->game.map.name[sizeof(server->game.map.name) - 1] = 0;

	if (!network_game_server_send_game_data_pregame(server))
	{
		network_event("network_game_server_change_map_name() failed to send updated game settings to clients");
	}
}

void network_game_server_change_game_variant(
	struct network_game_server *server,
	struct game_variant *variant)
{
	match_assert(THIS_FILE, 0x7be, server && variant);
	match_assert(THIS_FILE, 0x7bf, server->state == _network_game_server_state_pregame);

	csmemcpy(&server->game.variant, variant, sizeof(server->game.variant));

	if (!network_game_server_send_game_data_pregame(server))
	{
		network_event("network_game_server_change_game_variant() failed to send updated game settings to clients");
	}
}

static boolean network_game_server_add_new_client(
	struct network_game_server *server,
	struct network_connection *new_connection)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 0x7d4, server && new_connection);

	if (network_game_server_game_is_open(server))
	{
		long i;

		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			if (server->client_machines[i].machine_index == NONE)
			{
				struct transport_address address = { 0 };

				network_connection_get_address(new_connection, &address, NULL);

				if (address.address.ipv4_address)
				{
					if (network_game_should_accept_remote_connections() || address.address.ipv4_address == 0x7f000001)
					{
						server->client_machines[i].connection = new_connection;
						network_game_invalidate_machine(&server->game, (word)i);
						server->client_machines[i].machine_index = (short)i;
						server->client_machines[i].flags = FLAG(_client_machine_connected_bit);
						success = network_connection_server_accept_client_connection(server->connection, new_connection);

						if (success == TRUE)
						{
							network_event("new remote connection accepted from %s", transport_address_to_string(&address));
						}
					}
					else
					{
						network_event("remote system tried to join our server but we are not accepting remote connections: address= '%s'", transport_address_to_string(&address));
					}
				}
				else
				{
					network_event("network_connection_get_address() failed to get a valid address in network_game_server_add_new_client()");
				}
				break;
			}
		}

		if (i == MAXIMUM_NETWORK_MACHINE_COUNT)
		{
			network_event("failed to find an available machine slot in network_game_server_add_new_client()");
		}
	}
	else
	{
		network_event("network_game_server_add_new_client() failed because the game is closed");
	}

	return success;
}

static boolean network_game_server_handle_public_endpoint(
	struct network_game_server *server)
{
	byte datagram_buffer[MAXIMUM_SERVER_DATAGRAM_SIZE];
	boolean success = TRUE;
	struct transport_address source_address;
	long datagram_size = sizeof(datagram_buffer);

	match_assert(THIS_FILE, 0x810, server);

	while (success && network_connection_read(server->connection, (message_header *)datagram_buffer, (unsigned short *)&datagram_size, &source_address))
	{
		success = network_game_server_handle_datagram(server, (message_header *)datagram_buffer, (short)datagram_size, &source_address);

		if (!success)
		{
			network_event("network_game_server_handle_datagram() failed in network_game_server_handle_public_endpoint()");
		}

		datagram_size = sizeof(datagram_buffer);
	}

	return success;
}

static void network_game_server_send_rejection_message(
	struct transport_endpoint *endpoint,
	unsigned short reason)
{
	message_server_machine_rejected rejection;
	message_header *message;

	rejection.reason = reason;
	match_assert(THIS_FILE, 0x878, endpoint && (reason < NUMBER_OF_SERVER_REJECTION_CODES));

	message = create_network_game_message(_message_type_server_machine_rejected, &rejection, sizeof(rejection));

	if (message)
	{
		long size = GET_MESSAGE_SIZE(*message);
		long bytes_written;

		byte_swap_message_header(message, _byte_order_network);
		bytes_written = write_endpoint(endpoint, message, size);

		if (bytes_written != size)
		{
			network_event("error sending rejection message to client; transport error= '%s'", transport_error_to_string((short)bytes_written));
		}
	}
	else
	{
		network_event("failed to create a message_server_machine_rejected message in network_game_server_send_rejection_message");
	}
}

static void network_game_server_reject_connection_game_is_full(
	struct transport_endpoint *endpoint)
{
	network_event("client connection refused; game is full");
	network_game_server_send_rejection_message(endpoint, _rejection_code_game_is_full);
}

static boolean network_game_server_idle_postgame_tasks(
	struct network_game_server *server)
{
	unsigned long now = system_milliseconds();
	boolean success = TRUE;

	if (now > (unsigned long)(server->time_of_last_keep_alive + KEEP_ALIVE_INTERVAL_MILLISECONDS))
	{
		message_server_postgame_keep_alive keep_alive = { 0 };

		network_game_server_send_message_to_all_machines(server,
			create_network_game_message(_message_type_server_postgame_keep_alive, &keep_alive, sizeof(keep_alive)));
		server->time_of_last_keep_alive = now;
	}

	return success;
}

static boolean network_game_server_have_all_machines_have_precached(
	struct network_game_server *server)
{
	boolean all_machines_have_precached = TRUE;
	long i;

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (client_machine_is_valid(&server->client_machines[i]))
		{
			boolean client_has_precached = (server->client_machines[i].flags >> _client_machine_precached_bit) & 1;

			if (!client_has_precached)
			{
				all_machines_have_precached = FALSE;
				break;
			}
		}
	}

	match_assert(THIS_FILE, 0x8c8, !all_machines_have_precached || cache_files_precache_map_loaded(main_get_multiplayer_map_name()));

	return all_machines_have_precached;
}

static boolean network_game_server_setup_game_from_playlist(
	struct network_game_server *server)
{
	boolean succeeded = FALSE;

	match_assert(THIS_FILE, 0x961, server);

	network_event("setting up a net game");

	if (game_engine_get_current_stage(&server->game.variant, server->game.map.name))
	{
		unsigned short local_machine_name[32] = L"<unknown>";

		network_game_generate_local_machine_name(local_machine_name);
		ustrncpy(server->game.name, local_machine_name, NUMBEROF(server->game.name) - 1);
		server->game.name[NUMBEROF(server->game.name) - 1] = 0;
		server->game.map.version = 0;
		server->game.minimum_player_count = 2;
		server->game.maximum_player_count = MAXIMUM_NETWORK_PLAYER_COUNT;
		server->game.maximum_team_count = server->game.variant.universal_variant.teams ? 2 : 1;
		network_game_server_open_game(server);
		succeeded = TRUE;
	}
	else
	{
		error(_error_silent, "network game setup failed; probably due to a missing playlist");
	}

	return succeeded;
}

static short network_game_server_number_of_machines_connected(
	struct network_game_server *server)
{
	short client_machine_count = 0;
	short i;

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (server->client_machines[i].connection && server->client_machines[i].machine_index != NONE)
		{
			client_machine_count++;
		}
	}

	return client_machine_count;
}

static void dump_network_game_data(
	char const *prefix,
	struct network_game_data *game)
{
	long i;

	network_event("%snetwork_game_data", prefix);
	network_event("%smachine_count %d", prefix, game->machine_count);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		network_event("\t%smachine %d %x", prefix, i, game->machines[i].machine_index);
	}

	network_event("%splayer_count %d", prefix, game->player_count);

	for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
	{
		network_event("%splayer %d", prefix, i);
		network_event("%s\tmachine_index %x", prefix, game->players[i].machine_index);
		network_event("%s\tcontroller_index %x", prefix, game->players[i].controller_index);
		network_event("%s\tteam_index %x", prefix, game->players[i].team_index);
		network_event("%s\tplayer_list_index %x", prefix, game->players[i].player_list_index);
	}

	network_event("%snetwork_game_random_seed %x", prefix, game->random_seed);
	network_event("%snumber_of_games_played %d", prefix, game->number_of_games_played);
}

static void network_game_server_dump(
	struct network_game_server *server)
{
#ifdef DEBUG
	long i;

	network_event("*************BEGIN*************");
	network_event("\tconnection %x", server->connection);
	network_event("\tstate %x", server->state);
	network_event("\tflags %x", server->flags);
	dump_network_game_data("\t", &server->game);
	network_event("client_machines:");

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		struct network_client_machine *client_machine = &server->client_machines[i];
		char const *connection_status = "no connection";

		if (client_machine->connection)
		{
			connection_status = network_connection_active(client_machine->connection) ? "(active)" : "(dead)";
		}

		network_event("\tclient %d", i);
		network_event("\t\tconnection %x %s", client_machine->connection, connection_status);
		network_event("\t\tlast_received_update_sequence_number %d", client_machine->last_received_update_sequence_number);
		network_event("\t\tstall_start_time %d", client_machine->stall_start_time);
		network_event("\t\tmachine_index %x", client_machine->machine_index);
		network_event("\t\tflags %x", client_machine->flags);
	}

	network_event("\tnext_update_number %d", server->next_update_number);
	network_event("\ttime_of_last_keep_alive %d", server->time_of_last_keep_alive);
	network_event("\ttime_of_first_client_loading_completion %d", server->time_of_first_client_loading_completion);
	network_event("*************END*************");
#endif
}

boolean network_game_server_remove_client_machine_from_game(
	struct network_game_server *server,
	struct network_client_machine *client)
{
	long i;
	boolean success = FALSE;

	match_assert(THIS_FILE, 0x22f, server);
	match_assert(THIS_FILE, 0x230, client);

	if (server->state == _network_game_server_state_ingame)
	{
		network_game_server_remove_players_from_machine_ingame(server, client);
	}

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (server->game.machines[i].machine_index == client->machine_index)
		{
			if (!network_game_remove_machine(&server->game, &server->game.machines[i]))
			{
				error(_error_silent, "network_game_server_remove_client_machine_from_game() failed to remove the offending machine from the server's copy of the game");
			}
			break;
		}
	}

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (&server->client_machines[i] == client)
		{
			if (server->client_machines[i].connection &&
				!network_server_close_client_connection(server->connection, server->client_machines[i].connection))
			{
				network_event("server failed to close a client's connection");
			}

			network_game_server_invalidate_client_machine(&server->client_machines[i]);
			success = TRUE;
			break;
		}
	}

	if (!success)
	{
		network_event("network_game_server_remove_client_machine_from_game() failed to find the specified machine");
	}

	return success;
}

boolean network_game_server_remove_machine_from_game(
	struct network_game_server *server,
	struct network_machine *machine)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 0x299, server);

	if (machine->machine_index == NONE)
	{
		network_event("network_game_server_remove_machine_from_game called with a machine_index of NONE");
	}

	if (network_machine_is_valid(machine))
	{
		long i;

		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			if (server->client_machines[i].machine_index == machine->machine_index)
			{
				success = network_game_server_remove_client_machine_from_game(server, &server->client_machines[i]);

				if (!success)
				{
					network_event("network_game_server_remove_client_machine_from_game() failed in network_game_server_remove_machine_from_game()");
				}
				break;
			}
		}

		if (i == MAXIMUM_NETWORK_MACHINE_COUNT)
		{
			network_event("network_game_server_remove_machine_from_game() failed to find the specified machine");
		}

		if (machine->machine_index != NONE)
		{
			success = network_game_remove_machine(&server->game, machine);

			if (!success)
			{
				network_event("network_game_remove_machine() failed in network_game_server_remove_machine_from_game()");
			}
		}

		if (server->state == _network_game_server_state_pregame)
		{
			if (!network_game_server_send_game_data_pregame(server))
			{
				network_event("network_game_server_remove_machine_from_game() failed to send updated game settings to remaining clients");
			}
		}
	}
	else
	{
		network_event("attempted to remove an invalid machine from the game in network_game_server_remove_machine_from_game()");
		network_event("machine name = <not implemented>");
		network_event("machine index = %x", machine->machine_index);
		network_game_server_dump(server);
	}

	return success;
}

void network_game_server_stalled_on_client(
	struct network_game_server *server,
	boolean stalled)
{
	long i;

	match_assert(THIS_FILE, 0x59e, server);

	if (stalled)
	{
		unsigned long oldest_update_number = NONE;
		long culprit = NONE;

		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			if (client_machine_is_valid(&server->client_machines[i]) &&
				server->client_machines[i].last_received_update_sequence_number < oldest_update_number)
			{
				oldest_update_number = server->client_machines[i].last_received_update_sequence_number;
				culprit = i;
			}
		}

		match_assert(THIS_FILE, 0x5b1, culprit != NONE);

		if (server->client_machines[culprit].stall_start_time)
		{
			if (system_milliseconds() - server->client_machines[culprit].stall_start_time >= CLIENT_STALL_TIMEOUT_MILLISECONDS)
			{
				char ascii_name[32];
				boolean removed;

				network_event("forcibly removing client system '%s' due to timeout in-game",
					wide_to_ascii(server->game.machines[server->client_machines[culprit].machine_index].name, ascii_name, sizeof(ascii_name)) ? ascii_name : "<unknown name>");
				removed = network_game_server_remove_client_machine_from_game(server, &server->client_machines[culprit]);
				match_assert(THIS_FILE, 0x5c1, removed);
			}
		}
		else
		{
			server->client_machines[culprit].stall_start_time = system_milliseconds();
		}

		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			if (i != culprit)
			{
				server->client_machines[i].stall_start_time = 0;
			}
		}
	}
	else
	{
		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			server->client_machines[i].stall_start_time = 0;
		}
	}
}

void network_game_server_update_countdown(
	struct network_game_server *server,
	short countdown_event)
{
	match_assert(THIS_FILE, 0x66e, server && server->state == _network_game_server_state_pregame);

	if (!server->countdown.paused)
	{
		if (server_ok_to_countdown(server) || countdown_event == _game_start_request_defer_countdown)
		{
			if (server->countdown.active == TRUE)
			{
				if (!server->countdown.adjusted_this_tick)
				{
					switch (countdown_event)
					{
					case _game_start_request_delay_countdown:
						server->countdown.adjusted_this_tick = TRUE;
						countdown_timer_increment(&server->countdown.timer, COUNTDOWN_ADJUSTMENT_MILLISECONDS, GAME_START_COUNTDOWN_MILLISECONDS);
						break;
					case _game_start_request_speed_countdown:
						server->countdown.adjusted_this_tick = TRUE;

						if (countdown_timer_get_time_remaining(&server->countdown.timer) > MINIMUM_GAME_START_COUNTDOWN_MILLISECONDS)
						{
							countdown_timer_decrement(&server->countdown.timer, COUNTDOWN_ADJUSTMENT_MILLISECONDS);

							if (countdown_timer_get_time_remaining(&server->countdown.timer) < MINIMUM_GAME_START_COUNTDOWN_MILLISECONDS)
							{
								countdown_timer_set_time_remaining(&server->countdown.timer, MINIMUM_GAME_START_COUNTDOWN_MILLISECONDS);
							}
						}
						break;
					case _game_start_request_defer_countdown:
						server->countdown.active = FALSE;
						server->countdown.adjusted_this_tick = TRUE;
						break;
					case _game_start_request_start_now:
						server->countdown.adjusted_this_tick = TRUE;
						countdown_timer_set_time_remaining(&server->countdown.timer, 0);
						break;
					}
				}
			}
			else
			{
				unsigned long time = system_milliseconds();

				if (countdown_event == _game_start_request_start_now)
				{
					countdown_timer_set_time_remaining(&server->countdown.timer, 0);
					server->countdown.adjusted_this_tick = FALSE;
					server->countdown.active = TRUE;
				}
				else if (!network_game_should_accept_remote_connections() ||
					network_game_server_number_of_machines_connected(server) > 1)
				{
					long countdown_time = network_game_is_splitscreen_local() ?
						SPLITSCREEN_GAME_START_COUNTDOWN_MILLISECONDS : GAME_START_COUNTDOWN_MILLISECONDS;

					server->countdown.active = TRUE;
					countdown_timer_set_time_remaining(&server->countdown.timer, countdown_time);
					server->countdown.last_message_time = 0;
					server->countdown.adjusted_this_tick = FALSE;
				}
			}
		}
	}
}

static boolean network_game_server_handle_client_machines(
	struct network_game_server *server)
{
	boolean success = TRUE;
	long i;

	match_assert(THIS_FILE, 0x827, server);

	for (i = 0; success && i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		if (server->client_machines[i].machine_index != NONE)
		{
			struct network_client_machine *client_machine = &server->client_machines[i];

			if (!network_connection_active(client_machine->connection))
			{
				if (network_game_server_remove_machine_from_game(server, &server->game.machines[client_machine->machine_index]))
				{
					network_event("client machine %x removed from game", client_machine->machine_index);
					network_game_server_dump(server);
				}
				else
				{
					network_event("failed to remove client machine %x from game", client_machine->machine_index);
					network_game_server_dump(server);
				}
				continue;
			}

			if (network_connection_idle(client_machine->connection, 0, NULL) &&
				network_connection_connected(client_machine->connection))
			{
				byte message_buffer[MAXIMUM_CLIENT_MESSAGE_SIZE];
				long message_size = sizeof(message_buffer);

				while (success && network_connection_read(client_machine->connection, (message_header *)message_buffer, (unsigned short *)&message_size, NULL))
				{
					if (!network_game_server_handle_client_message(server, client_machine, (message_header *)message_buffer, (short)message_size))
					{
						network_event("network_game_server_handle_client_message() failed in network_game_server_handle_client_machines()");

						if (network_game_server_remove_machine_from_game(server, &server->game.machines[server->client_machines[i].machine_index]))
						{
							network_event("client machine removed from game", server->client_machines[i].machine_index);
						}
						else if (!network_game_server_remove_client_machine_from_game(server, client_machine))
						{
							network_event("failed to remove client machine from game", server->client_machines[i].machine_index);
						}
						break;
					}

					message_size = sizeof(message_buffer);
				}
			}
			else if (network_game_server_remove_machine_from_game(server, &server->game.machines[client_machine->machine_index]))
			{
				network_event("client machine removed from game", client_machine->machine_index);
			}
			else
			{
				network_event("failed to remove client machine from game", client_machine->machine_index);
			}
		}
	}

	return success;
}

static boolean network_game_server_idle_pregame_tasks(
	struct network_game_server *server)
{
	long now = system_milliseconds();
	boolean success = TRUE;

	if (!server->sent_start_game_message)
	{
		long i;

		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			if (server->client_machines[i].connection && !network_connection_active(server->client_machines[i].connection))
			{
				network_event("booting dead client machine %d", i);
				network_game_server_remove_client_machine_from_game(server, &server->client_machines[i]);
			}
		}

		if (server->countdown.active == TRUE)
		{
			boolean send_countdown_update = FALSE;
			boolean ok_to_countdown = server_ok_to_countdown(server);

			if (!ok_to_countdown)
			{
				csmemset(&server->countdown, 0, sizeof(server->countdown));
				send_countdown_update = TRUE;
			}
			else if (countdown_timer_get_time_remaining(&server->countdown.timer) == 0 &&
				network_game_server_have_all_machines_have_precached(server) &&
				!server->countdown.paused)
			{
				network_game_server_close_game(server);
				success = network_game_server_start_network_game(server);

				if (success != TRUE)
				{
					network_event("network_game_server_start_network_game() failed");
				}
			}
			else if (now - server->countdown.last_message_time > COUNTDOWN_MESSAGE_INTERVAL_MILLISECONDS)
			{
				send_countdown_update = TRUE;
			}

			if (send_countdown_update == TRUE)
			{
				message_server_pregame_countdown countdown;
				message_header *message;

				server->countdown.adjusted_this_tick = FALSE;

				if (ok_to_countdown)
				{
					countdown.seconds_to_game_start = (short)(countdown_timer_get_time_remaining(&server->countdown.timer) / 1000);
				}
				else
				{
					countdown.seconds_to_game_start = NONE;
				}

				message = create_network_game_message(_message_type_server_pregame_countdown, &countdown, sizeof(countdown));

				if (message)
				{
					if (network_game_server_send_message_to_all_machines(server, message))
					{
						server->countdown.last_message_time = now;
					}
					else
					{
						network_event("failed to send a message_server_pregame_countdown to all clients");
					}
				}
			}
		}
		else if (now > server->time_of_last_keep_alive + KEEP_ALIVE_INTERVAL_MILLISECONDS)
		{
			message_server_pregame_keep_alive keep_alive = { 0 };

			network_game_server_send_message_to_all_machines(server,
				create_network_game_message(_message_type_server_pregame_keep_alive, &keep_alive, sizeof(keep_alive)));
			server->time_of_last_keep_alive = now;
		}
	}
	else if (server->time_of_first_client_loading_completion != 0 &&
		system_milliseconds() - server->time_of_first_client_loading_completion >= LEVEL_LOADING_TIMEOUT_MILLISECONDS)
	{
		long i;

		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			if (TEST_FLAG(server->client_machines[i].flags, _client_machine_connected_bit) &&
				!TEST_FLAG(server->client_machines[i].flags, _client_machine_loaded_bit))
			{
				char ascii_name[32];
				boolean removed;

				network_event("forcibly removing client system '%s' due to timeout while loading for game",
					wide_to_ascii(server->game.machines[server->client_machines[i].machine_index].name, ascii_name, sizeof(ascii_name)) ? ascii_name : "<unknown name>");
				removed = network_game_server_remove_client_machine_from_game(server, &server->client_machines[i]);
				match_assert(THIS_FILE, 0x94e, removed);
			}
		}

		network_game_server_all_machines_have_loaded(server);
	}

	return success;
}

void network_game_server_dispose(
	struct network_game_server *server)
{
	match_assert(THIS_FILE, 0x120, server);

	switch (server->state)
	{
	case _network_game_server_state_pregame:
	{
		message_server_graceful_game_exit_pregame graceful_game_exit;
		message_header *message = create_network_game_message(_message_type_server_graceful_game_exit_pregame, &graceful_game_exit, sizeof(graceful_game_exit));

		if (message)
		{
			if (network_game_server_send_message_to_all_machines(server, message))
			{
				network_event("notified all clients that we are going down");
			}
			else
			{
				network_event("failed to notify all clients that we are going down");
			}
		}
		else
		{
			network_event("failed to create a _message_type_server_graceful_game_exit_pregame message");
		}
		break;
	}
	case _network_game_server_state_postgame:
	{
		message_server_graceful_game_exit_postgame graceful_game_exit;
		message_header *message = create_network_game_message(_message_type_server_graceful_game_exit_postgame, &graceful_game_exit, sizeof(graceful_game_exit));

		if (message)
		{
			if (network_game_server_send_message_to_all_machines(server, message))
			{
				network_event("notified all clients that we are going down");
			}
			else
			{
				network_event("failed to notify all clients that we are going down");
			}
		}
		else
		{
			network_event("failed to create a _message_type_server_graceful_game_exit_postgame message");
		}
		break;
	}
	}

	if (!network_game_server_handle_client_machines(server))
	{
		error(_error_silent, "network_game_server_handle_client_machines() failed inside network_game_server_dispose()");
	}

	if (server->connection)
	{
		network_connection_delete(server->connection);
	}

	SleepEx(SERVER_SHUTDOWN_DELAY_MILLISECONDS, FALSE);
	transport_server_terminate();
	csmemset(server, 0, sizeof(*server));
	match_assert(THIS_FILE, 0x171, network_game_server_memory_do_not_use_directly_in_use);

	network_game_server_memory_do_not_use_directly_in_use = FALSE;
	network_event("network server disposed");
}

boolean network_game_server_idle(
	struct network_game_server *server)
{
	boolean success = TRUE;

	if (transport_network_available() || network_game_is_splitscreen_local())
	{
		if (network_game_server_game_is_valid(server))
		{
			struct network_connection *new_connection = NULL;

			success = network_connection_idle(server->connection, 0, &new_connection);

			if (success == TRUE)
			{
				if (new_connection)
				{
					if (network_game_server_add_new_client(server, new_connection) == TRUE)
					{
						struct transport_address address;

						network_connection_get_address(new_connection, &address, NULL);
						network_event("new client connected from ip %s (validation pending)", transport_address_to_string(&address));
					}
					else
					{
						network_event("failed to add new client connection to the game");
						network_server_close_client_connection(server->connection, new_connection);
					}
				}

				success = network_game_server_handle_public_endpoint(server);

				if (success)
				{
					success = network_game_server_handle_client_machines(server);

					if (success)
					{
						switch (server->state)
						{
						case _network_game_server_state_pregame:
							success = network_game_server_idle_pregame_tasks(server);
							break;
						case _network_game_server_state_ingame:
							break;
						case _network_game_server_state_postgame:
							success = network_game_server_idle_postgame_tasks(server);
							break;
						default:
							network_event("unknown server state");
							success = FALSE;
							break;
						}
					}
					else
					{
						network_event("network_game_server_handle_client_machines() failed");
					}
				}
				else
				{
					network_event("network_game_server_handle_public_endpoint() failed");
				}
			}
			else
			{
				network_event("network_connection_idle() failed");
			}
		}
		else
		{
			network_event("the server's game is invalid");
		}
	}
	else
	{
		display_error_when_main_menu_loaded(6);
		error(_error_silent, "network connection went down!");
		success = FALSE;
	}

	return success;
}

boolean network_game_server_reset_to_pregame(
	struct network_game_server *server)
{
	boolean success = FALSE;
	message_server_switch_to_pregame switch_to_pregame = { 0 };
	message_header *message;
	long i;

	match_assert(THIS_FILE, 0x324, server);

	csmemset(&server->countdown, 0, sizeof(server->countdown));
	server->next_update_number = 0;
	server->time_of_first_client_loading_completion = 0;
	server->sent_start_game_message = FALSE;
	server->queued_player_valid = FALSE;
	server->game.number_of_games_played++;

	if (server->state == _network_game_server_state_postgame)
	{
		message = create_network_game_message(_message_type_server_switch_to_pregame, &switch_to_pregame, sizeof(switch_to_pregame));

		if (message && network_game_server_send_message_to_all_machines(server, message))
		{
			network_event("server resetting to pregame");

			if (server->game.variant.universal_variant.teams)
			{
				for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
				{
					if (network_player_is_valid(&server->game.players[i]))
					{
						switch (server->game.players[i].team_index)
						{
						case 0:
							server->game.players[i].team_index = 1;
							break;
						case 1:
							server->game.players[i].team_index = 0;
							break;
						}
					}
				}
			}

			for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
			{
				SET_FLAG(server->client_machines[i].flags, _client_machine_loaded_bit, FALSE);
				server->client_machines[i].last_received_update_sequence_number = 0;
				server->client_machines[i].stall_start_time = 0;
			}

			network_game_reset_for_next_round(&server->game, FALSE);

			if (network_game_server_setup_game_from_playlist(server))
			{
				struct network_game_data game;

				csmemcpy(&game, &server->game, sizeof(game));
				message = create_network_game_message(_message_type_server_game_settings_update, &game, sizeof(game));

				if (message && network_game_server_send_message_to_all_machines(server, message))
				{
					server->state = _network_game_server_state_pregame;
					success = TRUE;
				}
			}
			else
			{
				message_server_graceful_game_exit_pregame graceful_game_exit = { 0 };

				message = create_network_game_message(_message_type_server_graceful_game_exit_pregame, &graceful_game_exit, sizeof(graceful_game_exit));

				if (message &&
					network_game_server_send_message_to_all_machines(server, message) &&
					network_game_server_handle_client_machines(server))
				{
					network_event("the playlist has ended - server going down");
				}
				else
				{
					network_event("the playlist has ended - server going down, but failed to alert client machines");
				}
			}
		}
		else
		{
			network_event("failed to signal all client machines to switch to pregame");
		}
	}
	else
	{
		success = network_game_server_setup_game_from_playlist(server);

		if (server->game.variant.universal_variant.teams)
		{
			for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
			{
				if (network_player_is_valid(&server->game.players[i]))
				{
					switch (server->game.players[i].team_index)
					{
					case 0:
						server->game.players[i].team_index = 1;
						break;
					case 1:
						server->game.players[i].team_index = 0;
						break;
					}
				}
			}
		}
	}

	return success;
}

struct network_game_server *network_game_server_create(
	void)
{
	struct network_game_server *server = &network_game_server_memory_do_not_use_directly;

	match_assert(THIS_FILE, 0xe0, !network_game_server_memory_do_not_use_directly_in_use);

	network_game_server_memory_do_not_use_directly_in_use = TRUE;
	csmemset(server, 0, sizeof(*server));
	server->connection = network_connection_new(FLAG(_connection_create_server_bit), NETWORK_GAME_SERVER_PORT);

	if (server->connection)
	{
		long i;

		transport_server_initialize();
		server->state = _network_game_server_state_pregame;
		server->flags = FLAG(_network_game_server_game_valid_bit);
		csmemset(&server->game, 0, sizeof(server->game));
		network_connection_set_connection_rejection_procedure(server->connection, network_game_server_reject_connection_game_is_full);
		network_game_invalidate(&server->game);
		server->game.difficulty = main_get_difficulty();
		server->game.number_of_games_played = NONE;

		for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
		{
			network_game_server_invalidate_client_machine(&server->client_machines[i]);
			network_game_invalidate_machine(&server->game, (word)i);
		}

		server->sent_start_game_message = FALSE;
		server->time_of_first_client_loading_completion = 0;

		if (!network_game_server_reset_to_pregame(server))
		{
			error(_error_silent, "failed to initialize server pregame settings");
			network_game_server_dispose(server);
			server = NULL;
		}
	}
	else
	{
		error(_error_silent, "failed to create the server connection");
		network_game_server_dispose(server);
		server = NULL;
	}

	return server;
}
