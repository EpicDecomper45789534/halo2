/*
NETWORK_MESSAGES.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bungie_net/common/message_header.h"
#include "memory/data_packet_groups.h"
#include "memory/data_packets.h"
#include "networking/network_messages.h"

#include <stdarg.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\networking\\network_messages.c"

#define MAXIMUM_DECODED_MESSAGE_SIZE 0x600
#define MAXIMUM_ENCODED_MESSAGE_SIZE 0x800

/* ---------- prototypes */

static boolean encode_network_game_message(void *message_struct, void *encoded_message, short *encoded_message_size, short packet_type, short packet_version);

/* ---------- globals */

static struct data_packet_field message_client_broadcast_game_search_packet_fields[] =
{
	{ __pack_short, 2 },
	{ __pack_char, 8 },
	{ __pack_end }
};

static struct data_packet_definition message_client_broadcast_game_search_packet =
{
	"message_client_broadcast_game_search_packet", 0, sizeof(message_client_broadcast_game_search), 1, message_client_broadcast_game_search_packet_fields
};

static struct data_packet_field message_client_ping_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_short, 1 },
	{ __pack_pad, 2 },
	{ __pack_end }
};

static struct data_packet_definition message_client_ping_packet =
{
	"message_client_ping_packet", 0, sizeof(message_client_ping), 1, message_client_ping_packet_fields
};

static struct data_packet_field message_server_game_advertise_packet_fields[] =
{
	{ __pack_fixed_data, 276 },
	{ __pack_end }
};

static struct data_packet_definition message_server_game_advertise_packet =
{
	"message_server_game_advertise_packet", 0, sizeof(message_server_game_advertise), 1, message_server_game_advertise_packet_fields
};

static struct data_packet_field message_server_pong_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_pong_packet =
{
	"message_server_pong_packet", 0, sizeof(message_server_pong), 1, message_server_pong_packet_fields
};

static struct data_packet_field message_server_machine_accepted_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_short, 1 },
	{ __pack_pad, 2 },
	{ __pack_end }
};

static struct data_packet_definition message_server_machine_accepted_packet =
{
	"message_server_machine_accepted_packet", 0, sizeof(message_server_machine_accepted), 1, message_server_machine_accepted_packet_fields
};

static struct data_packet_field message_server_machine_rejected_packet_fields[] =
{
	{ __pack_short, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_machine_rejected_packet =
{
	"message_server_machine_rejected_packet", 0, sizeof(message_server_machine_rejected), 1, message_server_machine_rejected_packet_fields
};

static struct data_packet_field message_server_game_settings_update_packet_fields[] =
{
	{ __pack_fixed_data, 1076 },
	{ __pack_end }
};

static struct data_packet_definition message_server_game_settings_update_packet =
{
	"message_server_game_settings_update_packet", 0, sizeof(message_server_game_settings_update), 1, message_server_game_settings_update_packet_fields
};

static struct data_packet_field message_server_pregame_countdown_packet_fields[] =
{
	{ __pack_short, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_pregame_countdown_packet =
{
	"message_server_pregame_countdown_packet", 0, sizeof(message_server_pregame_countdown), 1, message_server_pregame_countdown_packet_fields
};

static struct data_packet_field message_server_pregame_keep_alive_packet_fields[] =
{
	{ __pack_short, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_pregame_keep_alive_packet =
{
	"message_server_pregame_keep_alive_packet", 0, sizeof(message_server_pregame_keep_alive), 1, message_server_pregame_keep_alive_packet_fields
};

static struct data_packet_field message_server_postgame_keep_alive_packet_fields[] =
{
	{ __pack_short, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_postgame_keep_alive_packet =
{
	"message_server_postgame_keep_alive_packet", 0, sizeof(message_server_postgame_keep_alive), 1, message_server_postgame_keep_alive_packet_fields
};

static struct data_packet_field message_server_begin_game_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_begin_game_packet =
{
	"message_server_begin_game_packet", 0, sizeof(message_server_begin_game), 1, message_server_begin_game_packet_fields
};

static struct data_packet_field message_server_graceful_game_exit_pregame_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_graceful_game_exit_pregame_packet =
{
	"message_server_graceful_game_exit_pregame_packet", 0, sizeof(message_server_graceful_game_exit_pregame), 1, message_server_graceful_game_exit_pregame_packet_fields
};

static struct data_packet_field message_client_join_game_request_packet_fields[] =
{
	{ __pack_short, 32 },
	{ __pack_char, 16 },
	{ __pack_end }
};

static struct data_packet_definition message_client_join_game_request_packet =
{
	"message_client_join_game_request_packet", 0, sizeof(message_client_join_game_request), 1, message_client_join_game_request_packet_fields
};

static struct data_packet_field message_client_add_player_request_pregame_packet_fields[] =
{
	{ __pack_short, 12 },
	{ __pack_short, 2 },
	{ __pack_char, 4 },
	{ __pack_end }
};

static struct data_packet_definition message_client_add_player_request_pregame_packet =
{
	"message_client_add_player_request_pregame_packet", 0, sizeof(message_client_add_player_request_pregame), 1, message_client_add_player_request_pregame_packet_fields
};

static struct data_packet_field message_client_remove_player_request_pregame_packet_fields[] =
{
	{ __pack_short, 12 },
	{ __pack_short, 2 },
	{ __pack_char, 4 },
	{ __pack_end }
};

static struct data_packet_definition message_client_remove_player_request_pregame_packet =
{
	"message_client_remove_player_request_pregame_packet", 0, sizeof(message_client_remove_player_request_pregame), 1, message_client_remove_player_request_pregame_packet_fields
};

static struct data_packet_field message_client_settings_request_packet_fields[] =
{
	{ __pack_short, 32 },
	{ __pack_char, 1 },
	{ __pack_pad, 3 },
	{ __pack_end }
};

static struct data_packet_definition message_client_settings_request_packet =
{
	"message_client_settings_request_packet", 0, sizeof(message_client_settings_request), 1, message_client_settings_request_packet_fields
};

static struct data_packet_field message_client_player_settings_request_packet_fields[] =
{
	{ __pack_short, 12 },
	{ __pack_short, 2 },
	{ __pack_char, 4 },
	{ __pack_end }
};

static struct data_packet_definition message_client_player_settings_request_packet =
{
	"message_client_player_settings_request_packet", 0, sizeof(message_client_player_settings_request), 1, message_client_player_settings_request_packet_fields
};

static struct data_packet_field message_client_game_start_request_packet_fields[] =
{
	{ __pack_short, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_client_game_start_request_packet =
{
	"message_client_game_start_request_packet", 0, sizeof(message_client_game_start_request), 1, message_client_game_start_request_packet_fields
};

static struct data_packet_field message_client_graceful_game_exit_pregame_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_client_graceful_game_exit_pregame_packet =
{
	"message_client_graceful_game_exit_pregame_packet", 0, sizeof(message_client_graceful_game_exit_pregame), 1, message_client_graceful_game_exit_pregame_packet_fields
};

static struct data_packet_field message_client_map_is_precached_pregame_packet_fields[] =
{
	{ __pack_char, 256 },
	{ __pack_end }
};

static struct data_packet_definition message_client_map_is_precached_pregame_packet =
{
	"message_client_map_is_precached_pregame_packet", 0, sizeof(message_client_map_is_precached_pregame), 1, message_client_map_is_precached_pregame_packet_fields
};

static struct data_packet_field message_server_game_update_packet_fields[] =
{
	{ __pack_long, 3 },
	{ __pack_pad, 2 },
	{ __pack_array, 16 },
	{ __pack_long, 6 },
	{ __pack_short, 3 },
	{ __pack_pad, 2 },
	{ __pack_end }
};

static struct data_packet_definition message_server_game_update_packet =
{
	"message_server_game_update_packet", 0, sizeof(message_server_game_update), 1, message_server_game_update_packet_fields
};

static struct data_packet_field message_server_add_player_ingame_packet_fields[] =
{
	{ __pack_short, 12 },
	{ __pack_short, 2 },
	{ __pack_char, 4 },
	{ __pack_end }
};

static struct data_packet_definition message_server_add_player_ingame_packet =
{
	"message_server_add_player_ingame_packet", 0, sizeof(message_server_add_player_ingame), 1, message_server_add_player_ingame_packet_fields
};

static struct data_packet_field message_server_remove_player_ingame_packet_fields[] =
{
	{ __pack_short, 12 },
	{ __pack_short, 2 },
	{ __pack_char, 4 },
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_remove_player_ingame_packet =
{
	"message_server_remove_player_ingame_packet", 0, sizeof(message_server_remove_player_ingame), 1, message_server_remove_player_ingame_packet_fields
};

static struct data_packet_field message_server_game_over_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_game_over_packet =
{
	"message_server_game_over_packet", 0, sizeof(message_server_game_over), 1, message_server_game_over_packet_fields
};

static struct data_packet_field message_client_loaded_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_client_loaded_packet =
{
	"message_client_loaded_packet", 0, sizeof(message_client_loaded), 1, message_client_loaded_packet_fields
};

static struct data_packet_field message_client_game_update_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_pad, 2 },
	{ __pack_array, 4 },
	{ __pack_long, 6 },
	{ __pack_short, 3 },
	{ __pack_pad, 2 },
	{ __pack_end }
};

static struct data_packet_definition message_client_game_update_packet =
{
	"message_client_game_update_packet", 0, sizeof(message_client_game_update), 1, message_client_game_update_packet_fields
};

static struct data_packet_field message_client_add_player_request_ingame_packet_fields[] =
{
	{ __pack_short, 12 },
	{ __pack_short, 2 },
	{ __pack_char, 4 },
	{ __pack_end }
};

static struct data_packet_definition message_client_add_player_request_ingame_packet =
{
	"message_client_add_player_request_ingame_packet", 0, sizeof(message_client_add_player_request_ingame), 1, message_client_add_player_request_ingame_packet_fields
};

static struct data_packet_field message_client_remove_player_request_ingame_packet_fields[] =
{
	{ __pack_short, 12 },
	{ __pack_short, 2 },
	{ __pack_char, 4 },
	{ __pack_end }
};

static struct data_packet_definition message_client_remove_player_request_ingame_packet =
{
	"message_client_remove_player_request_ingame_packet", 0, sizeof(message_client_remove_player_request_ingame), 1, message_client_remove_player_request_ingame_packet_fields
};

static struct data_packet_field message_client_host_crashed_cry_for_help_packet_fields[] =
{
	{ __pack_long, 3 },
	{ __pack_short, 1 },
	{ __pack_pad, 2 },
	{ __pack_end }
};

static struct data_packet_definition message_client_host_crashed_cry_for_help_packet =
{
	"message_client_host_crashed_cry_for_help_packet", 0, sizeof(message_client_host_crashed_cry_for_help), 1, message_client_host_crashed_cry_for_help_packet_fields
};

static struct data_packet_field message_client_join_new_host_packet_fields[] =
{
	{ __pack_long, 3 },
	{ __pack_short, 1 },
	{ __pack_pad, 2 },
	{ __pack_end }
};

static struct data_packet_definition message_client_join_new_host_packet =
{
	"message_client_join_new_host_packet", 0, sizeof(message_client_join_new_host), 1, message_client_join_new_host_packet_fields
};

static struct data_packet_field message_server_switch_to_pregame_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_switch_to_pregame_packet =
{
	"message_server_switch_to_pregame_packet", 0, sizeof(message_server_switch_to_pregame), 1, message_server_switch_to_pregame_packet_fields
};

static struct data_packet_field message_server_graceful_game_exit_postgame_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_server_graceful_game_exit_postgame_packet =
{
	"message_server_graceful_game_exit_postgame_packet", 0, sizeof(message_server_graceful_game_exit_postgame), 1, message_server_graceful_game_exit_postgame_packet_fields
};

static struct data_packet_field message_client_remove_player_request_postgame_packet_fields[] =
{
	{ __pack_short, 12 },
	{ __pack_short, 2 },
	{ __pack_char, 4 },
	{ __pack_end }
};

static struct data_packet_definition message_client_remove_player_request_postgame_packet =
{
	"message_client_remove_player_request_postgame_packet", 0, sizeof(message_client_remove_player_request_postgame), 1, message_client_remove_player_request_postgame_packet_fields
};

static struct data_packet_field message_client_switch_to_pregame_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_client_switch_to_pregame_packet =
{
	"message_client_switch_to_pregame_packet", 0, sizeof(message_client_switch_to_pregame), 1, message_client_switch_to_pregame_packet_fields
};

static struct data_packet_field message_client_graceful_game_exit_postgame_packet_fields[] =
{
	{ __pack_long, 1 },
	{ __pack_end }
};

static struct data_packet_definition message_client_graceful_game_exit_postgame_packet =
{
	"message_client_graceful_game_exit_postgame_packet", 0, sizeof(message_client_graceful_game_exit_postgame), 1, message_client_graceful_game_exit_postgame_packet_fields
};

static struct data_packet_group_packet network_game_packets[] =
{
	{ 0, &message_client_broadcast_game_search_packet },
	{ 0, &message_client_ping_packet },
	{ 1, &message_server_game_advertise_packet },
	{ 1, &message_server_pong_packet },
	{ 2, &message_server_machine_accepted_packet },
	{ 2, &message_server_machine_rejected_packet },
	{ 2, &message_server_game_settings_update_packet },
	{ 2, &message_server_pregame_countdown_packet },
	{ 2, &message_server_pregame_keep_alive_packet },
	{ 2, &message_server_begin_game_packet },
	{ 2, &message_server_graceful_game_exit_pregame_packet },
	{ 6, &message_server_postgame_keep_alive_packet },
	{ 3, &message_client_join_game_request_packet },
	{ 3, &message_client_add_player_request_pregame_packet },
	{ 3, &message_client_remove_player_request_pregame_packet },
	{ 3, &message_client_settings_request_packet },
	{ 3, &message_client_player_settings_request_packet },
	{ 3, &message_client_game_start_request_packet },
	{ 3, &message_client_graceful_game_exit_pregame_packet },
	{ 3, &message_client_map_is_precached_pregame_packet },
	{ 4, &message_server_game_update_packet },
	{ 4, &message_server_add_player_ingame_packet },
	{ 4, &message_server_remove_player_ingame_packet },
	{ 4, &message_server_game_over_packet },
	{ 5, &message_client_loaded_packet },
	{ 5, &message_client_game_update_packet },
	{ 5, &message_client_add_player_request_ingame_packet },
	{ 5, &message_client_remove_player_request_ingame_packet },
	{ 5, &message_client_host_crashed_cry_for_help_packet },
	{ 5, &message_client_join_new_host_packet },
	{ 6, &message_server_switch_to_pregame_packet },
	{ 6, &message_server_graceful_game_exit_postgame_packet },
	{ 7, &message_client_remove_player_request_postgame_packet },
	{ 7, &message_client_switch_to_pregame_packet },
	{ 7, &message_client_graceful_game_exit_postgame_packet }
};

static struct data_packet_group_definition network_game_packet_group =
{
	"network_game_messages_group", NUMBER_OF_NETWORK_GAME_MESSAGE_TYPES, 8, MAXIMUM_DECODED_MESSAGE_SIZE, MAXIMUM_ENCODED_MESSAGE_SIZE, network_game_packets
};

/* ---------- public code */

void initialize_network_game_packets(
	void)
{
	data_packet_group_initialize(&network_game_packet_group);
}

#ifdef DEBUG
void network_event(
	char const *format,
	...)
{
	va_list arglist;

	match_assert(THIS_FILE, 331, format);

	va_start(arglist, format);
	_vsnprintf(temporary, sizeof(temporary) - 1, format, arglist);
	va_end(arglist);

	error(3, temporary);
}
#endif

unsigned short *create_network_game_message(
	short message_type,
	void *message_struct,
	short message_struct_size)
{
	static byte message_buffer[0x604];
	byte encoded_message[MAXIMUM_DECODED_MESSAGE_SIZE];
	short encoded_message_size = MAXIMUM_DECODED_MESSAGE_SIZE;

#ifdef DEBUG
	switch (message_type)
	{
	case _message_type_client_broadcast_game_search:
		match_assert(THIS_FILE, 160, message_struct_size==sizeof(message_client_broadcast_game_search));
		break;
	case _message_type_client_ping:
		match_assert(THIS_FILE, 161, message_struct_size==sizeof(message_client_ping));
		break;
	case _message_type_server_game_advertise:
		match_assert(THIS_FILE, 164, message_struct_size==sizeof(message_server_game_advertise));
		break;
	case _message_type_server_pong:
		match_assert(THIS_FILE, 165, message_struct_size==sizeof(message_server_pong));
		break;
	case _message_type_server_machine_accepted:
		match_assert(THIS_FILE, 168, message_struct_size==sizeof(message_server_machine_accepted));
		break;
	case _message_type_server_machine_rejected:
		match_assert(THIS_FILE, 169, message_struct_size==sizeof(message_server_machine_rejected));
		break;
	case _message_type_server_game_settings_update:
		match_assert(THIS_FILE, 170, message_struct_size==sizeof(message_server_game_settings_update));
		break;
	case _message_type_server_pregame_countdown:
		match_assert(THIS_FILE, 171, message_struct_size==sizeof(message_server_pregame_countdown));
		break;
	case _message_type_server_pregame_keep_alive:
		match_assert(THIS_FILE, 172, message_struct_size==sizeof(message_server_pregame_keep_alive));
		break;
	case _message_type_server_begin_game:
		match_assert(THIS_FILE, 173, message_struct_size==sizeof(message_server_begin_game));
		break;
	case _message_type_server_graceful_game_exit_pregame:
		match_assert(THIS_FILE, 174, message_struct_size==sizeof(message_server_graceful_game_exit_pregame));
		break;
	case _message_type_server_postgame_keep_alive:
		match_assert(THIS_FILE, 177, message_struct_size==sizeof(message_server_postgame_keep_alive));
		break;
	case _message_type_client_join_game_request:
		match_assert(THIS_FILE, 180, message_struct_size==sizeof(message_client_join_game_request));
		break;
	case _message_type_client_add_player_request_pregame:
		match_assert(THIS_FILE, 181, message_struct_size==sizeof(message_client_add_player_request_pregame));
		break;
	case _message_type_client_remove_player_request_pregame:
		match_assert(THIS_FILE, 182, message_struct_size==sizeof(message_client_remove_player_request_pregame));
		break;
	case _message_type_client_settings_request:
		match_assert(THIS_FILE, 183, message_struct_size==sizeof(message_client_settings_request));
		break;
	case _message_type_client_player_settings_request:
		match_assert(THIS_FILE, 184, message_struct_size==sizeof(message_client_player_settings_request));
		break;
	case _message_type_client_game_start_request:
		match_assert(THIS_FILE, 185, message_struct_size==sizeof(message_client_game_start_request));
		break;
	case _message_type_client_graceful_game_exit_pregame:
		match_assert(THIS_FILE, 186, message_struct_size==sizeof(message_client_graceful_game_exit_pregame));
		break;
	case _message_type_client_map_is_precached_pregame:
		match_assert(THIS_FILE, 187, message_struct_size==sizeof(message_client_map_is_precached_pregame));
		break;
	case _message_type_server_game_update:
		match_assert(THIS_FILE, 190, message_struct_size==sizeof(message_server_game_update));
		break;
	case _message_type_server_add_player_ingame:
		match_assert(THIS_FILE, 191, message_struct_size==sizeof(message_server_add_player_ingame));
		break;
	case _message_type_server_remove_player_ingame:
		match_assert(THIS_FILE, 192, message_struct_size==sizeof(message_server_remove_player_ingame));
		break;
	case _message_type_server_game_over:
		match_assert(THIS_FILE, 193, message_struct_size==sizeof(message_server_game_over));
		break;
	case _message_type_client_loaded:
		match_assert(THIS_FILE, 196, message_struct_size==sizeof(message_client_loaded));
		break;
	case _message_type_client_game_update:
		match_assert(THIS_FILE, 197, message_struct_size==sizeof(message_client_game_update));
		break;
	case _message_type_client_add_player_request_ingame:
		match_assert(THIS_FILE, 198, message_struct_size==sizeof(message_client_add_player_request_ingame));
		break;
	case _message_type_client_remove_player_request_ingame:
		match_assert(THIS_FILE, 199, message_struct_size==sizeof(message_client_remove_player_request_ingame));
		break;
	case _message_type_client_host_crashed_cry_for_help:
		match_assert(THIS_FILE, 201, message_struct_size==sizeof(message_client_host_crashed_cry_for_help));
		break;
	case _message_type_client_join_new_host:
		match_assert(THIS_FILE, 202, message_struct_size==sizeof(message_client_join_new_host));
		break;
	case _message_type_server_switch_to_pregame:
		match_assert(THIS_FILE, 205, message_struct_size==sizeof(message_server_switch_to_pregame));
		break;
	case _message_type_server_graceful_game_exit_postgame:
		match_assert(THIS_FILE, 206, message_struct_size==sizeof(message_server_graceful_game_exit_postgame));
		break;
	case _message_type_client_remove_player_request_postgame:
		match_assert(THIS_FILE, 209, message_struct_size==sizeof(message_client_remove_player_request_postgame));
		break;
	case _message_type_client_switch_to_pregame:
		match_assert(THIS_FILE, 210, message_struct_size==sizeof(message_client_switch_to_pregame));
		break;
	case _message_type_client_graceful_game_exit_postgame:
		match_assert(THIS_FILE, 211, message_struct_size==sizeof(message_client_graceful_game_exit_postgame));
		break;
	default:
		match_vassert(THIS_FILE, 213, FALSE, "unknown network game message structure type");
		break;
	}
#endif

	if (encode_network_game_message(message_struct, encoded_message, &encoded_message_size, message_type, 1))
	{
		unsigned short *message = create_message(_message_type_packet, encoded_message, encoded_message_size, message_buffer, sizeof(message_buffer));

		if (!message)
		{
			network_event("create_message() failed");
		}

		return message;
	}

	network_event("encode_network_game_message() failed");

	return NULL;
}

boolean decode_network_game_message(
	void *message_struct,
	void *encoded_message,
	short *encoded_message_size,
	short *packet_type,
	short *packet_version,
	short expected_packet_class)
{
	boolean success;

	match_assert(THIS_FILE, 313, message_struct && encoded_message && encoded_message_size && (*encoded_message_size>0) && packet_type && (*packet_type>=0) && packet_version && (*packet_version>0));

	success = data_packet_group_decode_packet(&network_game_packet_group, message_struct, encoded_message,
		encoded_message_size, packet_type, packet_version, expected_packet_class);
	if (!success)
	{
		network_event("decode_network_game_message() failed");
	}

	return success;
}

/* ---------- private code */

static boolean encode_network_game_message(
	void *message_struct,
	void *encoded_message,
	short *encoded_message_size,
	short packet_type,
	short packet_version)
{
	match_assert(THIS_FILE, 353, message_struct && encoded_message && encoded_message_size && (*encoded_message_size>0));

	return data_packet_group_encode_packet(&network_game_packet_group, message_struct, encoded_message,
		encoded_message_size, packet_type, packet_version);
}
