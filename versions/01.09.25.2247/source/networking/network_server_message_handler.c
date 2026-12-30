/* ---------- headers */

#include <stdio.h>
#include <xtl.h>

#include "cseries/cseries.h"
#include "bungie_net/common/message_header.h"
#include "bungie_net/network/transport_address.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "game/game_time.h"
#include "networking/network_connection.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"
#include "networking/network_server_message_handler.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\networking\\network_server_message_handler.c"

enum
{
	NETWORK_GAME_PROTOCOL_VERSION = 1,
	NETWORK_GAME_SERVER_PORT = 5150,
	NETWORK_GAME_CLIENT_PORT = 5151,
	CLIENT_PACKET_CLASS_SEARCH = 0,
	CLIENT_PACKET_CLASS_PREGAME = 3,
	CLIENT_PACKET_CLASS_INGAME = 5,
	CLIENT_PACKET_CLASS_POSTGAME = 7,
	QUIT_OUT_OF_GAME_DELAY_TICKS = 33,
	MAXIMUM_SERVER_MESSAGE_SIZE = 1536,
	_rejection_code_bad_join_token = 2,
	_rejection_code_not_accepting = 5,
	_rejection_code_not_in_hosts_file = 6
};

/* ---------- prototypes */

XNADDR transport_get_xnaddr(void);
XNKID transport_get_key_id(void);
XNKEY transport_get_key(void);

static boolean network_game_server_write(struct network_connection *connection, message_header *message, unsigned short buffer_size, struct transport_address const *address, boolean reliable);
static boolean network_game_server_handle_message_client_game_start_request(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_map_is_precached_pregame(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_loaded(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_add_player_request_ingame(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_remove_player_request_postgame(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_switch_to_pregame(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean handle_message_client_broadcast_game_search(struct network_game_server *server, struct transport_address const *source_address, message_client_broadcast_game_search *client_message);
static boolean handle_message_client_ping(struct network_game_server *server, struct transport_address const *source_address, message_client_ping *client_message);
static boolean network_game_server_handle_message_client_join_game_request(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_add_player_request_pregame(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_remove_player_request_pregame(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_settings_request(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_player_settings_request(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_graceful_game_exit_pregame(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);
static boolean network_game_server_handle_message_client_remove_player_request_ingame(struct network_game_server *server, struct network_client_machine *client_machine, message_header *message, short message_size);

/* ---------- public code */

static boolean network_game_server_handle_message_client_game_start_request(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_game_start_request packet;
		short packet_type = 16;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&packet, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_PREGAME))
		{
			network_game_server_update_countdown(server, packet.request_type);
		}
		else
		{
			network_event("server failed to decode a message_client_game_start_request packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_game_start_request because the server is not in pregame");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_map_is_precached_pregame(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_map_is_precached_pregame packet;
		short packet_type = 19;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&packet, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_PREGAME))
		{
			network_game_server_client_machine_is_precached(server, client_machine, packet.map_name);
		}
		else
		{
			network_event("server failed to decode a message_type_client_map_is_precached_pregame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_type_client_map_is_precached_pregame because the server is not in pregame");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_loaded(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	boolean success = TRUE;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_loaded packet;
		short packet_type = 24;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&packet, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_INGAME))
		{
			network_game_server_client_machine_game_loading_complete(server, client_machine);
		}
		else
		{
			network_event("server failed to decode a message_client_loaded packet");
			success = FALSE;
		}
	}
	else
	{
		network_event("failed to handle a message_client_loaded message because the server is not in pregame");
		success = FALSE;
	}

	return success;
}

static boolean network_game_server_handle_message_client_add_player_request_ingame(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_ingame)
	{
		struct network_player player;
		short packet_type = 26;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&player, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_INGAME))
		{
			network_game_server_queue_player_for_addition(server, &player);
		}
		else
		{
			network_event("server failed to decode a message_client_add_player_request_ingame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_add_player_request_ingame because the server is not in game");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_remove_player_request_postgame(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_postgame)
	{
		struct network_player player;
		short packet_type = 32;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&player, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_POSTGAME))
		{
			if (!network_game_server_remove_player_from_game(server, client_machine, &player))
			{
				network_event("server failed to remove a network player post-game");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_remove_player_request_postgame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_remove_player_request_postgame because the server is not in post-game");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_switch_to_pregame(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	boolean success = TRUE;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_postgame)
	{
		message_client_switch_to_pregame packet;
		short packet_type = 33;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&packet, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_POSTGAME))
		{
			success = network_game_server_switch_machine_from_postgame_to_pregame(server, client_machine);

			if (!success)
			{
				network_event("network_game_server_switch_machine_from_postgame_to_pregame() failed");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_remove_player_request_postgame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_switch_to_pregame because the server is not in post-game");
	}

	return success;
}

static boolean network_game_server_write(
	struct network_connection *connection,
	message_header *message,
	unsigned short buffer_size,
	struct transport_address const *address,
	boolean reliable)
{
	return network_connection_write(connection, message, buffer_size, address, reliable);
}

boolean network_game_server_send_message_to_machine(
	struct network_game_server *server,
	struct network_machine const *machine,
	message_header *message)
{
	boolean success = FALSE;
	struct network_connection *connection = network_game_server_get_machine_connection(server, machine);

	if (connection)
	{
		success = network_game_server_write(connection, message, (unsigned short)GET_MESSAGE_SIZE(*message), NULL, TRUE);
	}

	return success;
}

boolean network_game_server_send_message_to_all_machines(
	struct network_game_server *server,
	message_header *message)
{
	boolean success = TRUE;
	unsigned short message_length;
	long i;

	match_assert(THIS_FILE, 0x187, server && message);

	message_length = GET_MESSAGE_SIZE(*message);

	for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
	{
		struct network_client_machine *client_machine = network_game_server_get_client_machine_at_index(server, i);

		if (network_game_server_client_machine_is_joined_to_game(server, client_machine))
		{
			struct network_connection *connection = network_game_server_get_client_connection(client_machine);

			if (connection && network_connection_active(connection))
			{
				byte message_buffer[MAXIMUM_SERVER_MESSAGE_SIZE];

				match_assert(THIS_FILE, 0x19a, message_length<=sizeof(message_buffer));
				csmemcpy(message_buffer, message, message_length);

				if (!network_game_server_write(connection, (message_header *)message_buffer, message_length, NULL, TRUE))
				{
					network_event("network_game_server_write() failed in network_game_server_send_message_to_all_machines()");
					success = FALSE;
				}
			}
		}
	}

	return success;
}

boolean network_game_server_send_player_joined_info_ingame(
	struct network_game_server *server,
	struct network_player *player)
{
	boolean success = FALSE;
	struct network_player packet;
	message_header *message;

	match_assert(THIS_FILE, 0x1b0, server && player);

	packet = *player;
	message = create_network_game_message(_message_type_server_add_player_ingame, &packet, sizeof(packet));

	if (message)
	{
		success = network_game_server_send_message_to_all_machines(server, message);

		if (!success)
		{
			network_event("network_game_server_send_message_to_all_machines() failed in network_game_server_send_player_joined_info_ingame()");
		}
	}
	else
	{
		network_event("failed to create a message_server_add_player_ingame message");
	}

	return success;
}

boolean network_game_server_send_game_data_pregame(
	struct network_game_server *server)
{
	boolean success = FALSE;
	struct network_game_data *game;

	match_assert(THIS_FILE, 0x1c8, server);

	game = network_game_server_get_game(server);

	if (game)
	{
		struct network_game_data packet;
		message_header *message;

		csmemcpy(&packet, game, sizeof(packet));
		message = create_network_game_message(_message_type_server_game_settings_update, &packet, sizeof(packet));

		if (message)
		{
			success = network_game_server_send_message_to_all_machines(server, message);

			if (!success)
			{
				network_event("failed to send message_server_game_settings_update message to all machines");
			}
		}
		else
		{
			network_event("failed to create a message_server_game_settings_update message");
		}
	}
	else
	{
		network_event("failed to handle a message_server_game_settings_update because their was no server game");
	}

	return success;
}

static boolean handle_message_client_broadcast_game_search(
	struct network_game_server *server,
	struct transport_address const *source_address,
	message_client_broadcast_game_search *client_message)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 0x21f, server && source_address && client_message);

	if (client_message->version == NETWORK_GAME_PROTOCOL_VERSION)
	{
		struct network_game_data *game = network_game_server_get_game(server);

		if (game)
		{
			message_server_game_advertise packet = { 0 };
			struct transport_address address;
			message_header *message;

			address.address_length = 4;
			address.address.ipv4_address = NONE;
			address.port = NETWORK_GAME_CLIENT_PORT;

			csmemcpy(packet.client_nonce, client_message->nonce, sizeof(packet.client_nonce));
			transport_get_nonce(packet.server_nonce, sizeof(packet.server_nonce));
			*(XNKID *)packet.key_id = transport_get_key_id();
			*(XNKEY *)packet.key = transport_get_key();
			*(XNADDR *)packet.host_address = transport_get_xnaddr();
			packet.port = NETWORK_GAME_SERVER_PORT;
			packet.version = NETWORK_GAME_PROTOCOL_VERSION;
			packet.platform = 0;
			ustrncpy(packet.name, game->name, NUMBEROF(packet.name) - 1);
			packet.game_engine = (short)game->variant.game_engine_index;
			csmemcpy(&packet.map, &game->map, sizeof(packet.map));
			packet.machine_count = game->machine_count;
			packet.player_count = game->player_count;
			packet.maximum_player_count = game->maximum_player_count;
			packet.score_to_win = (short)game->variant.universal_variant.score_to_win;
			packet.flags = 0;

			if (game->variant.universal_variant.teams == TRUE)
			{
				SET_FLAG(packet.flags, 2, TRUE);
			}

			if (game->variant.game_engine_index == 3 && game->variant.game_engine_variant.oddball.oddball_ball_type == 2)
			{
				SET_FLAG(packet.flags, 3, TRUE);
			}

			if (network_game_server_game_is_open(server))
			{
				SET_FLAG(packet.flags, 1, TRUE);
			}

			network_game_generate_join_game_token(packet.join_token);
			message = create_network_game_message(_message_type_server_game_advertise, &packet, sizeof(packet));

			if (message)
			{
				success = network_game_server_write(network_game_server_get_connection(server), message, (unsigned short)GET_MESSAGE_SIZE(*message), &address, FALSE);

				if (!success)
				{
					network_event("network_game_server_write() failed in handle_message_client_broadcast_game_search()");
				}
			}
			else
			{
				network_event("failed to create a message_server_game_advertise message");
			}
		}
	}

	return success;
}

static boolean handle_message_client_ping(
	struct network_game_server *server,
	struct transport_address const *source_address,
	message_client_ping *client_message)
{
	boolean success = FALSE;
	message_server_pong pong;
	message_header *message;

	match_assert(THIS_FILE, 0x26a, server && source_address && client_message);

	pong.time = client_message->time;
	message = create_network_game_message(_message_type_server_pong, &pong, sizeof(pong));

	if (message)
	{
		struct transport_address address;

		address.address_length = 4;
		address.address.ipv4_address = source_address->address.ipv4_address;
		address.port = client_message->port;

		success = network_game_server_write(network_game_server_get_connection(server), message, (unsigned short)GET_MESSAGE_SIZE(*message), &address, FALSE);

		if (!success)
		{
			network_event("network_game_server_write() failed in handle_message_client_ping()");
		}
	}
	else
	{
		network_event("failed to create a message_server_pong message");
	}

	return success;
}

static boolean network_game_server_handle_message_client_join_game_request(
	struct network_game_server *server,
	struct network_client_machine *machine,
	message_header *message,
	short message_size)
{
	boolean success = TRUE;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_join_game_request request;
		short packet_type = _message_type_client_join_game_request;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (network_game_server_client_machine_is_joined_to_game(server, machine))
		{
			network_event("ignoring redundant join request from machine");
		}
		else if (decode_network_game_message(&request, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_PREGAME))
		{
			struct transport_address address;

			network_connection_get_address(network_game_server_get_client_connection(machine), &address, NULL);

			if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame && network_game_server_game_is_open(server))
			{
				byte join_token[16];

				network_game_generate_join_game_token(join_token);

				if (csmemcmp(request.join_token, join_token, sizeof(join_token)) == 0)
				{
					FILE *hosts_file;

					wide_to_ascii(request.machine_name, (char *)request.machine_name, sizeof(request.machine_name));
					hosts_file = fopen("d:\\hosts.txt", "r");

					if (hosts_file)
					{
						char line[32] = "";
						boolean found = FALSE;

						while (fgets(line, sizeof(line), hosts_file))
						{
							if (csstrncmp((char *)request.machine_name, line, csstrlen((char *)request.machine_name)) == 0)
							{
								found = TRUE;
								break;
							}
						}

						fclose(hosts_file);

						if (!found)
						{
							message_server_machine_rejected rejection;
							message_header *reply;

							rejection.reason = _rejection_code_not_in_hosts_file;
							network_event("server refused client '%s' because it is not in your hosts file", (char *)request.machine_name);
							reply = create_network_game_message(_message_type_server_machine_rejected, &rejection, sizeof(rejection));

							if (reply)
							{
								network_game_server_write(network_game_server_get_client_connection(machine), reply, (unsigned short)GET_MESSAGE_SIZE(*reply), NULL, TRUE);
							}

							success = FALSE;
						}
					}

					if (success == TRUE)
					{
						if (network_game_server_accept_client_machine_into_game(server, machine))
						{
							message_header *reply;
							long machine_index = NONE;
							struct network_machine *client_machine = network_game_server_get_client_machine(server, machine, &machine_index);
							message_server_machine_accepted accepted;

							network_game_server_get_game(server);
							match_assert(THIS_FILE, 0x2ce, network_machine_is_valid(client_machine));

							accepted.machine_index = (short)machine_index;
							accepted.random_seed = network_game_get_random_seed();
							reply = create_network_game_message(_message_type_server_machine_accepted, &accepted, sizeof(accepted));

							if (reply)
							{
								success = network_game_server_write(network_game_server_get_client_connection(machine), reply, (unsigned short)GET_MESSAGE_SIZE(*reply), NULL, TRUE);

								if (!success)
								{
									network_event("network_game_server_write() failed in network_game_server_handle_message_client_join_game_request()");
								}
								else
								{
									network_event("sent _message_type_server_machine_accepted message to %d", machine_index);
								}

								if (success == TRUE)
								{
									success = network_game_server_send_game_data_pregame(server);

									if (!success)
									{
										network_event("network_game_server_send_game_data_pregame() failed in network_game_server_handle_message_client_join_game_request()");
									}
								}
							}
							else
							{
								success = FALSE;
							}
						}
						else
						{
							message_server_machine_rejected rejection;
							message_header *reply;

							rejection.reason = _rejection_code_not_accepting;
							network_event("server failed to accept valid client machine '%s' @%s into the game", (char *)request.machine_name, transport_address_to_string(&address));
							reply = create_network_game_message(_message_type_server_machine_rejected, &rejection, sizeof(rejection));

							if (reply)
							{
								if (!network_game_server_write(network_game_server_get_client_connection(machine), reply, (unsigned short)GET_MESSAGE_SIZE(*reply), NULL, TRUE))
								{
									network_event("network_game_server_write() failed while sending a rejection reply");
								}
							}

							success = FALSE;
						}
					}
				}
				else
				{
					message_server_machine_rejected rejection;
					message_header *reply;

					rejection.reason = _rejection_code_bad_join_token;
					network_event("client machine '%s' @%s tried to join game with a bad join token", (char *)request.machine_name, transport_address_to_string(&address));
					reply = create_network_game_message(_message_type_server_machine_rejected, &rejection, sizeof(rejection));

					if (reply)
					{
						if (!network_game_server_write(network_game_server_get_client_connection(machine), reply, (unsigned short)GET_MESSAGE_SIZE(*reply), NULL, TRUE))
						{
							network_event("network_game_server_write() failed while sending a rejection reply");
						}
					}
					else
					{
						network_event("failed to create a message_server_machine_rejected message");
					}

					success = FALSE;
				}
			}
			else
			{
				message_server_machine_rejected rejection;
				message_header *reply;

				rejection.reason = _rejection_code_not_accepting;
				network_event("client machine '%s' @%s tried to join game when they should not be", (char *)request.machine_name, transport_address_to_string(&address));
				reply = create_network_game_message(_message_type_server_machine_rejected, &rejection, sizeof(rejection));

				if (reply)
				{
					if (!network_game_server_write(network_game_server_get_client_connection(machine), reply, (unsigned short)GET_MESSAGE_SIZE(*reply), NULL, TRUE))
					{
						network_event("network_game_server_write() failed while sending a rejection reply");
					}
				}
				else
				{
					network_event("failed to create a message_server_machine_rejected message");
				}

				success = FALSE;
			}
		}
		else
		{
			network_event("server failed to decode a message_client_join_game_request packet");
			success = FALSE;
		}
	}

	return success;
}

static boolean network_game_server_handle_message_client_add_player_request_pregame(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		struct network_player player;
		short packet_type = 13;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&player, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_PREGAME))
		{
			if (network_game_server_add_player_to_game(server, client_machine, &player))
			{
				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_add_player_request_pregame()");
				}
			}
			else
			{
				network_event("server failed to add a network player in network_game_server_handle_message_client_add_player_request_pregame()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_add_player_request_pregame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_add_player_request_pregame because the server is not in pregame");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_remove_player_request_pregame(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		struct network_player player;
		short packet_type = 14;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&player, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_PREGAME))
		{
			if (network_game_server_remove_player_from_game(server, client_machine, &player))
			{
				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_remove_player_request_pregame()");
				}
			}
			else
			{
				network_event("server failed to remove a network player in network_game_server_handle_message_client_remove_player_request_pregame()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_remove_player_request_pregame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_remove_player_request_pregame because the server is not in pregame");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_settings_request(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		struct network_machine machine;
		short packet_type = 15;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&machine, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_PREGAME))
		{
			if (network_game_server_adjust_machine_settings(server, client_machine, &machine))
			{
				network_event("server received machine settings for machine #%d/'%s'", machine.machine_index,
					wide_to_ascii(machine.name, (char *)machine.name, sizeof(machine.name)));

				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_settings_request()");
				}
			}
			else
			{
				network_event("network_game_server_adjust_machine_settings() failed in network_game_server_handle_message_client_settings_request()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_settings_request packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_settings_request because the server is not in pregame");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_player_settings_request(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		struct network_player player;
		short packet_type = 16;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&player, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_PREGAME))
		{
			if (network_game_update_player(network_game_server_get_game(server), &player))
			{
				network_event("server received updated player settings");

				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_player_settings_request()");
				}
			}
			else
			{
				network_event("network_game_update_player() failed in network_game_server_handle_message_client_player_settings_request()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_player_settings_request packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_player_settings_request because the server is not in pregame");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_graceful_game_exit_pregame(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	if (network_game_server_get_state(server, NULL) == _network_game_server_state_pregame)
	{
		message_client_graceful_game_exit_pregame packet;
		short packet_type = 18;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&packet, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_PREGAME))
		{
			if (network_game_server_remove_machine_from_game(server, network_game_server_get_client_machine(server, client_machine, NULL)))
			{
				if (!network_game_server_send_game_data_pregame(server))
				{
					network_event("server failed to send pregame game data in network_game_server_handle_message_client_graceful_game_exit_pregame()");
				}
			}
			else
			{
				network_event("network_game_server_remove_machine_from_game() failed in network_game_server_handle_message_client_graceful_game_exit_pregame()");
			}
		}
		else
		{
			network_event("server failed to decode a message_client_graceful_game_exit_pregame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_graceful_game_exit_pregame message because the server is not in pregame");
	}

	return TRUE;
}

static boolean network_game_server_handle_message_client_remove_player_request_ingame(
	struct network_game_server *server,
	struct network_client_machine *client_machine,
	message_header *message,
	short message_size)
{
	boolean success = TRUE;

	if (network_game_server_get_state(server, NULL) == _network_game_server_state_ingame)
	{
		struct network_player player;
		short packet_type = 26;
		short packet_version = NETWORK_GAME_PROTOCOL_VERSION;

		message_size -= sizeof(message_header);

		if (decode_network_game_message(&player, message + 1, &message_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_INGAME))
		{
			struct network_game_data *game = network_game_server_get_game(server);

			if (network_game_remove_player(game, &player))
			{
				message_server_remove_player_ingame removal;
				message_header *removal_message;

				removal.player = player;
				removal.game_time = game_time_get() + QUIT_OUT_OF_GAME_DELAY_TICKS;
				removal_message = create_network_game_message(_message_type_server_remove_player_ingame, &removal, sizeof(removal));

				if (removal_message)
				{
					success = network_game_server_send_message_to_all_machines(server, removal_message);

					if (!success)
					{
						network_event("network_game_server_send_message_to_all_machines() failed in network_game_server_handle_message_client_remove_player_request_ingame()");
					}
				}
			}
		}
		else
		{
			network_event("server failed to decode a message_client_remove_player_request_ingame packet");
		}
	}
	else
	{
		network_event("failed to handle a message_client_remove_player_request_ingame because the server is not in game");
	}

	return success;
}

boolean network_game_server_handle_datagram(
	struct network_game_server *server,
	message_header *message,
	short datagram_size,
	struct transport_address *source_address)
{
	boolean success = TRUE;
	unsigned short type;
	unsigned short flags;

	match_assert(THIS_FILE, 0x40, server && message && source_address && (datagram_size > sizeof(message_header)) && (datagram_size == GET_MESSAGE_SIZE(*message)));

	type = (byte)GET_MESSAGE_TYPE(*message);
	flags = GET_MESSAGE_FLAGS(*message);

	if (flags)
	{
		network_event("server received a datagram with invalid flags; sender= '%s'", transport_address_to_string(source_address));
	}
	else
	{
		switch (type)
		{
		case _message_type_error:
			if (datagram_size >= sizeof(*message) + sizeof(struct network_error_message))
			{
				struct network_error_message *error_message = (struct network_error_message *)(message + 1);

				network_event("server received low-level error message: error= #%d (%s); sender= '%s'", error_message->error_code, error_message->text, transport_address_to_string(source_address));
			}
			else
			{
				network_event("server received a malformed/damaged message; sender= '%s'", transport_address_to_string(source_address));
			}
			break;

		case _message_type_data:
			network_event("server received a bad message type (_message_type_data); sender= '%s'", transport_address_to_string(source_address));
			break;

		case _message_type_packet:
		{
			short packet_version = NETWORK_GAME_PROTOCOL_VERSION;
			short packet_type = ((byte *)message)[datagram_size - 1];

			datagram_size -= sizeof(message_header);

			switch (packet_type)
			{
			case _message_type_client_broadcast_game_search:
				if (network_game_should_accept_remote_connections())
				{
					message_client_broadcast_game_search packet;

					if (decode_network_game_message(&packet, message + 1, &datagram_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_SEARCH))
					{
						if (!handle_message_client_broadcast_game_search(server, source_address, &packet))
						{
							network_event("server failed to advertise game to prospective client at '%s'", transport_address_to_string(source_address));
						}
					}
					else
					{
						network_event("failed to decode a message_client_broadcast_game_search packet");
					}
				}
				break;

			case _message_type_client_ping:
				if (network_game_should_accept_remote_connections())
				{
					message_client_ping packet;

					if (decode_network_game_message(&packet, message + 1, &datagram_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_SEARCH))
					{
						if (!handle_message_client_ping(server, source_address, &packet))
						{
							network_event("server failed to handle a client ping");
						}
					}
					else
					{
						network_event("failed to decode a message_client_ping packet");
					}
				}
				break;

			case _message_type_client_game_update:
				if (network_game_server_get_state(server, NULL) == _network_game_server_state_ingame)
				{
					struct network_client_machine *client_machine = network_game_server_get_client_machine_at_address(server, source_address->address.ipv4_address);

					if (client_machine)
					{
						message_client_game_update packet;

						if (decode_network_game_message(&packet, message + 1, &datagram_size, &packet_type, &packet_version, CLIENT_PACKET_CLASS_INGAME))
						{
							network_game_server_handle_client_update_packet(server, client_machine, &packet);
						}
						else
						{
							network_event("failed to decode a message_client_game_update packet");
						}
					}
					else
					{
						network_event("failed to handle a message_client_game_update message; this client doesn't seem to be in the game");
					}
				}
				else
				{
					network_event("ignoring a message_client_game_update message; we are not in game");
				}
				break;

			default:
				network_event("server received datagram with an unexpected packet type; sender= '%s'", transport_address_to_string(source_address));
				break;
			}
			break;
		}

		default:
			network_event("server received a datagram with an unknown message type (#%d); sender= '%s'", type, transport_address_to_string(source_address));
			break;
		}
	}

	return success;
}

boolean network_game_server_handle_client_message(
	struct network_game_server *server,
	struct network_client_machine *machine,
	message_header *message,
	short message_buffer_size)
{
	boolean success = TRUE;
	unsigned short type;
	unsigned short flags;

	match_assert(THIS_FILE, 0xcf, server && machine && message && (message_buffer_size == GET_MESSAGE_SIZE(*message)));

	type = (byte)GET_MESSAGE_TYPE(*message);
	flags = GET_MESSAGE_FLAGS(*message);

	if (flags)
	{
		network_event("server received client message with invalid flags");
	}
	else
	{
		switch (type)
		{
		case _message_type_error:
			if (message_buffer_size >= sizeof(*message) + sizeof(struct network_error_message))
			{
				struct network_error_message *error_message = (struct network_error_message *)(message + 1);

				network_event("server received low-level error message from a client: error= #%d (%s)", error_message->error_code, error_message->text);
			}
			else
			{
				network_event("server received a malformed/damaged message from a client");
			}
			break;

		case _message_type_data:
			network_event("server received a bad message type from a client (_message_type_data)");
			break;

		case _message_type_packet:
		{
			byte packet_type = ((byte *)message)[message_buffer_size - 1];

			if (!network_game_server_client_machine_is_joined_to_game(server, machine) && packet_type != _message_type_client_join_game_request)
			{
				network_event("an un-validated client sent something other than a join request message");
				break;
			}

			switch (packet_type)
			{
			case 12:
				success = network_game_server_handle_message_client_join_game_request(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_join_game_request() failed");
				}
				break;

			case 13:
				success = network_game_server_handle_message_client_add_player_request_pregame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_add_player_request_pregame() failed");
				}
				break;

			case 14:
				success = network_game_server_handle_message_client_remove_player_request_pregame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_remove_player_request_pregame() failed");
				}
				break;

			case 15:
				success = network_game_server_handle_message_client_settings_request(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_settings_request() failed");
				}
				break;

			case 16:
				success = network_game_server_handle_message_client_player_settings_request(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_player_settings_request() failed");
				}
				break;

			case 17:
				success = network_game_server_handle_message_client_game_start_request(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_game_start_request() failed");
				}
				break;

			case 18:
				success = network_game_server_handle_message_client_graceful_game_exit_pregame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_graceful_game_exit_pregame() failed");
				}
				break;

			case 19:
				success = network_game_server_handle_message_client_map_is_precached_pregame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_graceful_game_exit_pregame() failed");
				}
				break;

			case 24:
				success = network_game_server_handle_message_client_loaded(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_loaded() failed");
				}
				break;

			case 26:
				success = network_game_server_handle_message_client_add_player_request_ingame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_add_player_request_ingame() failed");
				}
				break;

			case 27:
				success = network_game_server_handle_message_client_remove_player_request_ingame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_remove_player_request_ingame() failed");
				}
				break;

			case 32:
				success = network_game_server_handle_message_client_remove_player_request_postgame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_remove_player_request_postgame() failed");
				}
				break;

			case 33:
				success = network_game_server_handle_message_client_switch_to_pregame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_switch_to_pregame() failed");
				}
				break;

			case 34:
				success = network_game_server_handle_message_client_graceful_game_exit_pregame(server, machine, message, message_buffer_size);

				if (!success)
				{
					network_event("network_game_server_handle_message_client_graceful_game_exit_pregame() failed");
				}
				break;

			default:
				network_event("bad or inappropriate packet type received from a client (#%d)", packet_type);
				break;
			}
			break;
		}

		default:
			network_event("server received a client message with an unknown message type (#%d)", type);
			break;
		}
	}

	return success;
}
