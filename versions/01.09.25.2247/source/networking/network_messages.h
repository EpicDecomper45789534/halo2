#ifndef __NETWORK_MESSAGES_H__
#define __NETWORK_MESSAGES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_game_manager.h"
#include "game/player_control.h"

/* ---------- constants */

enum
{
	_message_type_client_broadcast_game_search,
	_message_type_client_ping,
	_message_type_server_game_advertise,
	_message_type_server_pong,
	_message_type_server_machine_accepted,
	_message_type_server_machine_rejected,
	_message_type_server_game_settings_update,
	_message_type_server_pregame_countdown,
	_message_type_server_begin_game,
	_message_type_server_graceful_game_exit_pregame,
	_message_type_server_pregame_keep_alive,
	_message_type_server_postgame_keep_alive,
	_message_type_client_join_game_request,
	_message_type_client_add_player_request_pregame,
	_message_type_client_remove_player_request_pregame,
	_message_type_client_settings_request,
	_message_type_client_player_settings_request,
	_message_type_client_game_start_request,
	_message_type_client_graceful_game_exit_pregame,
	_message_type_client_map_is_precached_pregame,
	_message_type_server_game_update,
	_message_type_server_add_player_ingame,
	_message_type_server_remove_player_ingame,
	_message_type_server_game_over,
	_message_type_client_loaded,
	_message_type_client_game_update,
	_message_type_client_add_player_request_ingame,
	_message_type_client_remove_player_request_ingame,
	_message_type_client_host_crashed_cry_for_help,
	_message_type_client_join_new_host,
	_message_type_server_switch_to_pregame,
	_message_type_server_graceful_game_exit_postgame,
	_message_type_client_remove_player_request_postgame,
	_message_type_client_switch_to_pregame,
	_message_type_client_graceful_game_exit_postgame,
	NUMBER_OF_NETWORK_GAME_MESSAGE_TYPES
};

/* ---------- types */

typedef struct
{
	unsigned short port;
	unsigned short version;
	byte nonce[8];
} message_client_broadcast_game_search;

typedef struct
{
	long time;
	unsigned short port;
	byte unknown_06[2];
} message_client_ping;

typedef struct
{
	byte client_nonce[8];
	byte server_nonce[8];
	byte key_id[8];
	byte key[16];
	byte host_address[12];
	unsigned short port;
	unsigned short version;
	unsigned short platform;
	unsigned short name[16];
	byte unknown_5a[0x1a];
	struct network_game_map map;
	short game_engine;
	short machine_count;
	short player_count;
	short maximum_player_count;
	short score_to_win;
	unsigned short flags;
	byte join_token[16];
} message_server_game_advertise;

typedef struct
{
	long time;
} message_server_pong;

typedef struct
{
	long random_seed;
	short machine_index;
	byte unknown_06[2];
} message_server_machine_accepted;

typedef struct
{
	short reason;
} message_server_machine_rejected;

typedef struct
{
	byte unknown_00[0x434];
} message_server_game_settings_update;

typedef struct
{
	short seconds_to_game_start;
} message_server_pregame_countdown;

typedef struct
{
	long unknown_00;
} message_server_begin_game;

typedef struct
{
	long unknown_00;
} message_server_graceful_game_exit_pregame;

typedef struct
{
	short unknown_00;
} message_server_pregame_keep_alive;

typedef struct
{
	short unknown_00;
} message_server_postgame_keep_alive;

typedef struct
{
	unsigned short machine_name[32];
	byte join_token[16];
} message_client_join_game_request;

typedef struct
{
	byte unknown_00[0x20];
} message_client_add_player_request_pregame;

typedef struct
{
	byte unknown_00[0x20];
} message_client_remove_player_request_pregame;

typedef struct
{
	byte unknown_00[0x44];
} message_client_settings_request;

typedef struct
{
	byte unknown_00[0x20];
} message_client_player_settings_request;

typedef struct
{
	short request_type;
} message_client_game_start_request;

typedef struct
{
	byte unknown_00[0x4];
} message_client_graceful_game_exit_pregame;

typedef struct
{
	char map_name[0x100];
} message_client_map_is_precached_pregame;

typedef struct
{
	long update_number;
	unsigned long random_seed;
	long game_time;
	byte unknown_0c[2];
	short number_of_actions;
	struct player_action actions[16];
} message_server_game_update;

typedef struct
{
	byte unknown_00[0x20];
} message_server_add_player_ingame;

typedef struct
{
	struct network_player player;
	long game_time;
} message_server_remove_player_ingame;

typedef struct
{
	long unknown_00;
} message_server_game_over;

typedef struct
{
	byte unknown_00[0x4];
} message_client_loaded;

typedef struct
{
	unsigned long update_number;
	byte unknown_04[2];
	short player_count;
	struct player_action actions[4];
} message_client_game_update;

typedef struct
{
	byte unknown_00[0x20];
} message_client_add_player_request_ingame;

typedef struct
{
	byte unknown_00[0x20];
} message_client_remove_player_request_ingame;

typedef struct
{
	byte unknown_00[0x10];
} message_client_host_crashed_cry_for_help;

typedef struct
{
	byte unknown_00[0x10];
} message_client_join_new_host;

typedef struct
{
	long unknown_00;
} message_server_switch_to_pregame;

typedef struct
{
	long unknown_00;
} message_server_graceful_game_exit_postgame;

typedef struct
{
	byte unknown_00[0x20];
} message_client_remove_player_request_postgame;

typedef struct
{
	byte unknown_00[0x4];
} message_client_switch_to_pregame;

typedef struct
{
	byte unknown_00[0x4];
} message_client_graceful_game_exit_postgame;

struct network_error_message
{
	char text[128];
	byte error_code;
};

/* ---------- prototypes */

void initialize_network_game_packets(void);
#ifdef DEBUG
void network_event(char const *format, ...);
#else
#define network_event (void)
#endif
unsigned short *create_network_game_message(short message_type, void *message_struct, short message_struct_size);
boolean decode_network_game_message(void *message_struct, void *encoded_message, short *encoded_message_size, short *packet_type, short *packet_version, short expected_packet_class);

#endif
