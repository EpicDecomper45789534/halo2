/*
NETWORK_CLIENT_MESSAGE_HANDLER.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/message_header.h"
#include "bungie_net/network/transport_address.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "networking/network_client_manager.h"
#include "networking/network_client_message_handler.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"

#define THIS_FILE "c:\\halo\\SOURCE\\networking\\network_client_message_handler.c"

/* ---------- constants */

enum
{
	_client_state_searching = 0,
	_client_state_joining,
	_client_state_pregame,
	_client_state_ingame,
	_client_state_postgame
};

enum
{
	_packet_class_advertisement = 1,
	_packet_class_pregame = 2,
	_packet_class_ingame = 4,
	_packet_class_postgame = 6
};

enum
{
	MINIMUM_ERROR_MESSAGE_SIZE = 0x83
};

/* ---------- types */

/* ---------- prototypes */

static boolean network_game_client_handle_message_server_game_advertise(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_pong(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_machine_accepted(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_machine_rejected(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_game_settings_update(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_pregame_countdown(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_pregame_keep_alive(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_postgame_keep_alive(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_begin_game(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_graceful_game_exit_pregame(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_game_update(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_add_player_ingame(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_remove_player_ingame(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_game_over(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_switch_to_pregame(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);
static boolean network_game_client_handle_message_server_graceful_game_exit_postgame(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);

/* ---------- public code */

boolean network_game_client_handle_message(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = TRUE;
	message_header header;
	unsigned short type;

	match_assert(THIS_FILE, 47, client && message && (message_size == GET_MESSAGE_SIZE(*message)) && source_address);

	header = *message;
	type = (byte)GET_MESSAGE_TYPE(header);
	if (GET_MESSAGE_FLAGS(header))
	{
		network_event("client received client message with invalid flags");
	}
	else
	{
		switch (type)
		{
		case _message_type_packet:
			switch (((byte *)message)[message_size - 1])
			{
			case _message_type_server_game_advertise:
				success = network_game_client_handle_message_server_game_advertise(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_game_advertise() failed");
				}
				break;

			case _message_type_server_pong:
				success = network_game_client_handle_message_server_pong(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_pong() failed");
				}
				break;

			case _message_type_server_machine_accepted:
				success = network_game_client_handle_message_server_machine_accepted(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_machine_accepted() failed");
				}
				break;

			case _message_type_server_machine_rejected:
				success = network_game_client_handle_message_server_machine_rejected(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_machine_rejected() failed");
				}
				break;

			case _message_type_server_game_settings_update:
				success = network_game_client_handle_message_server_game_settings_update(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_game_settings_update() failed");
				}
				break;

			case _message_type_server_pregame_countdown:
				success = network_game_client_handle_message_server_pregame_countdown(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_pregame_countdown() failed");
				}
				break;

			case _message_type_server_pregame_keep_alive:
				success = network_game_client_handle_message_server_pregame_keep_alive(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_pregame_keep_alive() failed");
				}
				break;

			case _message_type_server_postgame_keep_alive:
				success = network_game_client_handle_message_server_postgame_keep_alive(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_postgame_keep_alive() failed");
				}
				break;

			case _message_type_server_begin_game:
				success = network_game_client_handle_message_server_begin_game(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_begin_game() failed");
				}
				break;

			case _message_type_server_graceful_game_exit_pregame:
				success = network_game_client_handle_message_server_graceful_game_exit_pregame(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_graceful_game_exit_pregame() failed");
				}
				break;

			case _message_type_server_game_update:
				success = network_game_client_handle_message_server_game_update(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_game_update() failed");
				}
				break;

			case _message_type_server_add_player_ingame:
				success = network_game_client_handle_message_server_add_player_ingame(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_add_player_ingame() failed");
				}
				break;

			case _message_type_server_remove_player_ingame:
				success = network_game_client_handle_message_server_remove_player_ingame(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_remove_player_ingame() failed");
				}
				break;

			case _message_type_server_game_over:
				success = network_game_client_handle_message_server_game_over(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_game_over() failed");
				}
				break;

			case _message_type_server_switch_to_pregame:
				success = network_game_client_handle_message_server_switch_to_pregame(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_switch_to_pregame() failed");
				}
				break;

			case _message_type_server_graceful_game_exit_postgame:
				success = network_game_client_handle_message_server_graceful_game_exit_postgame(client, message, message_size, source_address);
				if (!success)
				{
					network_event("network_game_client_handle_message_server_graceful_game_exit_postgame() failed");
				}
				break;

			default:
				network_event("unknown packet type received from system @ address: %s", transport_address_to_string(source_address));
				break;
			}
			break;

		case _message_type_data:
			network_event("client received a bad message type (_message_type_data)");
			break;

		case _message_type_error:
			if (message_size >= MINIMUM_ERROR_MESSAGE_SIZE)
			{
				struct network_error_message *error_message = (struct network_error_message *)(message + 1);

				network_event("client received low-level error message: error= #%d (%s)", error_message->error_code, error_message->text);
			}
			else
			{
				network_event("client received a malformed/damaged message from a server");
			}
			break;

		default:
			network_event("client received a message with an unknown message type");
			break;
		}
	}

	return success;
}

/* ---------- private code */

static boolean network_game_client_handle_message_server_game_advertise(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	if (network_game_client_get_state(client, NULL) == _client_state_searching)
	{
		message_server_game_advertise data;
		short packet_type = _message_type_server_game_advertise;
		short packet_version = 1;

		message_size -= sizeof(message_header);
		if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_advertisement))
		{
			if (transport_is_nonce(data.client_nonce, sizeof(data.client_nonce)))
			{
				network_game_client_new_advertised_game(client, &data);
			}
		}
		else
		{
			network_event("failed to decode a message_server_game_advertise packet");
		}
	}
	else
	{
		network_event("ignoring an advertised game because we are not looking for new games");
	}

	return TRUE;
}

static boolean network_game_client_handle_message_server_pong(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	if (network_game_client_get_state(client, NULL) == _client_state_searching)
	{
		message_server_pong data;
		short packet_type = _message_type_server_pong;
		short packet_version = 1;

		message_size -= sizeof(message_header);
		if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_advertisement))
		{
			network_game_client_ponged(client, source_address, data.time);
		}
		else
		{
			network_event("failed to decode a message_server_pong packet");
		}
	}
	else
	{
		network_event("ignoring a pong message because we are not listening for them");
	}

	return TRUE;
}

static boolean network_game_client_handle_message_server_machine_accepted(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = TRUE;

	if (network_game_client_address_matches_server(client, source_address) &&
		network_game_client_get_state(client, NULL) == _client_state_joining)
	{
		message_server_machine_accepted data;
		short packet_type = _message_type_server_machine_accepted;
		short packet_version = 1;

		message_size -= sizeof(message_header);
		if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_pregame))
		{
			network_game_client_accepted_into_game(client, source_address, &data);
		}
		else
		{
			network_event("failed to decode a message_server_machine_accepted packet");
			success = FALSE;
		}
	}
	else
	{
		network_event("ignoring a message_server_machine_accepted message; either a bad machine or we aren't joining");
		success = FALSE;
	}

	return success;
}

static boolean network_game_client_handle_message_server_machine_rejected(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = TRUE;

	if (network_game_client_address_matches_server(client, source_address) &&
		network_game_client_get_state(client, NULL) == _client_state_joining)
	{
		message_server_machine_rejected data;
		short packet_type = _message_type_server_machine_rejected;
		short packet_version = 1;

		message_size -= sizeof(message_header);
		if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_pregame))
		{
			network_game_client_rejected_by_game(client, source_address, data.reason);
		}
		else
		{
			network_event("failed to decode a message_server_machine_rejected packet");
			success = FALSE;
		}
	}
	else
	{
		network_event("ignoring a message_server_machine_rejected message; either a bad machine or we aren't joining");
		success = FALSE;
	}

	return success;
}

static boolean network_game_client_handle_message_server_game_settings_update(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 361, client != NULL);
	match_assert(THIS_FILE, 362, source_address != NULL);

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_pregame)
		{
			message_server_game_settings_update data;
			short packet_type = _message_type_server_game_settings_update;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_pregame))
			{
				success = network_game_client_game_settings_updated(client, (struct network_game_data *)&data);
				if (!success)
				{
					network_event("network_game_client_game_settings_updated() failed");
				}
			}
			else
			{
				network_event("failed to decode a message_server_game_settings_update packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_game_settings_update message; not in pregame state");
			success = TRUE;
		}
	}
	else
	{
		network_event("ignoring a message_server_game_settings_update; came from a bad machine");
		success = TRUE;
	}

	return success;
}

static boolean network_game_client_handle_message_server_pregame_countdown(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	match_assert(THIS_FILE, 411, client != NULL);
	match_assert(THIS_FILE, 412, source_address != NULL);

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_pregame)
		{
			message_server_pregame_countdown data;
			short packet_type = _message_type_server_pregame_countdown;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_pregame))
			{
				network_game_client_countdown_timer_update(client, data.seconds_to_game_start);
			}
			else
			{
				network_event("failed to decode a message_server_pregame_countdown packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_pregame_countdown message; not in pregame state");
		}
	}
	else
	{
		network_event("ignoring a message_server_pregame_countdown; came from a bad machine");
	}

	return TRUE;
}

static boolean network_game_client_handle_message_server_pregame_keep_alive(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	match_assert(THIS_FILE, 452, client != NULL);
	match_assert(THIS_FILE, 453, source_address != NULL);

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_pregame)
		{
			message_server_pregame_keep_alive data;
			short packet_type = _message_type_server_pregame_keep_alive;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (!decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_pregame))
			{
				network_event("failed to decode a message_server_pregame_keep_alive packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_pregame_keep_alive message; not in pregame state");
		}
	}
	else
	{
		network_event("ignoring a message_server_pregame_keep_alive; came from a bad machine");
	}

	return TRUE;
}

static boolean network_game_client_handle_message_server_postgame_keep_alive(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	match_assert(THIS_FILE, 494, client != NULL);
	match_assert(THIS_FILE, 495, source_address != NULL);

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_postgame)
		{
			message_server_postgame_keep_alive data;
			short packet_type = _message_type_server_postgame_keep_alive;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (!decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_postgame))
			{
				network_event("failed to decode a message_server_postgame_keep_alive packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_postgame_keep_alive message; not in postgame state");
		}
	}
	else
	{
		network_event("ignoring a message_server_postgame_keep_alive; came from a bad machine");
	}

	return TRUE;
}

static boolean network_game_client_handle_message_server_begin_game(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_pregame)
		{
			message_server_begin_game data;
			short packet_type = _message_type_server_begin_game;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_pregame))
			{
				success = network_game_client_game_has_started(client);
				if (!success)
				{
					network_event("network_game_client_game_has_started() failed");
				}
			}
			else
			{
				network_event("failed to decode a message_server_begin_game packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_begin_game message; we are not in pregame");
		}
	}
	else
	{
		network_event("ignoring a message_server_begin_game message; came from a bad machine");
		success = TRUE;
	}

	return success;
}

static boolean network_game_client_handle_message_server_graceful_game_exit_pregame(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_pregame)
		{
			message_server_graceful_game_exit_pregame data;
			short packet_type = _message_type_server_graceful_game_exit_pregame;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_pregame))
			{
				network_game_client_game_shutdown(client);
			}
			else
			{
				network_event("failed to decode a message_server_graceful_game_exit_pregame packet");
			}
		}
		else
		{
			network_event("failed to handle a message_server_graceful_game_exit_pregame message; we are not in pregame");
		}
	}
	else
	{
		network_event("ignoring a message_server_graceful_game_exit_pregame message; came from a bad machine");
	}

	return TRUE;
}

static boolean network_game_client_handle_message_server_game_update(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_ingame)
		{
			message_server_game_update data;
			short packet_type = _message_type_server_game_update;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_ingame))
			{
				success = network_game_client_handle_game_update(client, &data);
				if (!success)
				{
					network_event("network_game_client_handle_game_update() failed");
					network_game_client_game_out_of_sync(client);
				}
			}
			else
			{
				network_event("failed to decode a message_server_game_update packet");
				network_game_client_game_out_of_sync(client);
			}
		}
		else
		{
			network_event("failed to handle a message_server_game_update message; we are not in game");
			network_game_client_game_out_of_sync(client);
		}
	}
	else
	{
		network_event("ignoring a message_server_game_update message; came from a bad machine");
		success = TRUE;
	}

	return success;
}

static boolean network_game_client_handle_message_server_add_player_ingame(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_ingame)
		{
			message_server_add_player_ingame data;
			short packet_type = _message_type_server_add_player_ingame;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_ingame))
			{
				success = network_game_client_add_player_to_game(client, (struct network_player *)&data);
				if (!success)
				{
					network_event("network_game_client_add_player_to_game() failed");
					network_game_client_game_out_of_sync(client);
				}
			}
			else
			{
				network_event("failed to decode a message_server_add_player_ingame packet");
				network_game_client_game_out_of_sync(client);
			}
		}
		else
		{
			network_event("failed to handle a message_server_add_player_ingame message; we are not in game");
			network_game_client_game_out_of_sync(client);
		}
	}
	else
	{
		network_event("ignoring a message_server_add_player_ingame message; came from a bad machine");
		success = TRUE;
	}

	return success;
}

static boolean network_game_client_handle_message_server_remove_player_ingame(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_ingame)
		{
			message_server_remove_player_ingame data;
			short packet_type = _message_type_server_remove_player_ingame;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_ingame))
			{
				success = network_game_client_remove_player(client, &data.player, data.game_time);
				if (!success)
				{
					network_event("network_game_client_remove_player() failed");
					network_game_client_game_out_of_sync(client);
				}
			}
			else
			{
				network_event("failed to decode a message_server_remove_player_ingame packet");
				network_game_client_game_out_of_sync(client);
			}
		}
		else
		{
			network_event("failed to handle a message_server_remove_player_ingame message; we are not in game");
			network_game_client_game_out_of_sync(client);
		}
	}
	else
	{
		network_event("ignoring a message_server_remove_player_ingame message; came from a bad machine");
		success = TRUE;
	}

	return success;
}

static boolean network_game_client_handle_message_server_game_over(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_ingame)
		{
			message_server_game_over data;
			short packet_type = _message_type_server_game_over;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (!decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_ingame))
			{
				network_event("failed to decode a message_server_game_over message (not critical)");
			}
			network_game_client_switch_to_postgame(client);
		}
		else
		{
			network_event("failed to handle a message_server_game_over message; we are not in game");
		}
	}
	else
	{
		network_event("ignoring a message_server_game_over message; came from a bad machine");
	}

	return TRUE;
}

static boolean network_game_client_handle_message_server_switch_to_pregame(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_postgame)
		{
			message_server_switch_to_pregame data;
			short packet_type = _message_type_server_switch_to_pregame;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (!decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_postgame))
			{
				network_event("failed to decode a message_server_switch_to_pregame packet");
			}
			success = network_game_client_switch_to_pregame(client);
			if (!success)
			{
				network_event("network_game_client_switch_to_pregame() failed");
			}
		}
		else
		{
			network_event("failed to handle a message_server_switch_to_pregame message; we are not in post-game");
		}
	}
	else
	{
		network_event("ignoring a message_server_switch_to_pregame message; came from a bad machine");
		success = TRUE;
	}

	return success;
}

static boolean network_game_client_handle_message_server_graceful_game_exit_postgame(
	struct network_game_client *client,
	message_header *message,
	short message_size,
	struct transport_address *source_address)
{
	boolean success = FALSE;

	if (network_game_client_address_matches_server(client, source_address))
	{
		if (network_game_client_get_state(client, NULL) == _client_state_postgame)
		{
			message_server_graceful_game_exit_postgame data;
			short packet_type = _message_type_server_graceful_game_exit_postgame;
			short packet_version = 1;

			message_size -= sizeof(message_header);
			if (!decode_network_game_message(&data, message + 1, (short *)&message_size, &packet_type, &packet_version, _packet_class_postgame))
			{
				network_event("failed to decode a message_server_graceful_game_exit_postgame packet (not critical)");
			}
			network_game_client_game_shutdown(client);
		}
		else
		{
			network_event("failed to handle a message_server_graceful_game_exit_postgame message; we are not in post-game");
		}
	}
	else
	{
		network_event("ignoring a message_server_graceful_game_exit_postgame message; came from a bad machine");
		success = TRUE;
	}

	return success;
}
