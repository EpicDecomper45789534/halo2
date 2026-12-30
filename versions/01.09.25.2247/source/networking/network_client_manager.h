#ifndef __NETWORK_CLIENT_MANAGER_H__
#define __NETWORK_CLIENT_MANAGER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/message_header.h"
#include "networking/network_game_manager.h"

/* ---------- types */

struct network_game_client;
struct network_game_data;
struct network_player;
struct transport_address;

struct advertised_game_data
{
	byte key_id[8];
	byte key[16];
	byte host_address[12];
	byte nonce[8];
	long time_of_last_news;
	unsigned short name[16];
	struct network_game_map map;
	short game_engine;
	unsigned short machine_count;
	unsigned short player_count;
	unsigned short maximum_player_count;
	short score_to_win;
	unsigned short platform;
	boolean open;
	boolean valid;
	boolean teams_enabled;
	boolean unknown_e3;
};

struct network_game_join_parameters
{
	unsigned short version;
	unsigned short password[8];
	byte join_token[16];
};

/* ---------- prototypes */

struct network_connection;
struct network_machine;

struct network_game_client *network_game_client_create(void);
void network_game_client_dispose(struct network_game_client *client);
void network_game_client_keep_alive(struct network_game_client *client);
boolean network_game_client_idle(struct network_game_client *client);
short network_game_client_get_state(struct network_game_client *client, unsigned short *flags);
boolean network_game_client_initiate_join_game(struct network_game_client *client, struct advertised_game_data *game, struct network_game_join_parameters *parameters, struct transport_address *address);
boolean network_game_client_set_machine(struct network_game_client *client, struct network_machine const *machine);
struct network_machine *network_game_client_get_machine(struct network_game_client *client);
short network_game_client_get_machine_index(struct network_game_client *client);
struct advertised_game_data *network_game_client_get_available_games(struct network_game_client *client);
short network_game_client_get_error(struct network_game_client *client);
short network_game_client_get_seconds_to_game_start(struct network_game_client *client);
boolean network_game_client_write(struct network_connection *connection, message_header *message, unsigned short buffer_size, struct transport_address const *address, boolean reliable);
boolean network_game_client_address_matches_server(struct network_game_client *client, struct transport_address const *address);
void network_game_client_game_out_of_sync(struct network_game_client *client);
void network_game_client_ponged(struct network_game_client *client, struct transport_address const *source_address, unsigned long time);
void network_game_client_accepted_into_game(struct network_game_client *client, struct transport_address const *source_address, void const *message_packet);
boolean network_game_client_game_settings_updated(struct network_game_client *client, struct network_game_data *message_packet);
long unstrip_player_index(long player_index);
boolean network_game_client_game_has_started(struct network_game_client *client);
boolean network_game_client_handle_game_update(struct network_game_client *client, void *message_packet);
boolean network_game_client_add_player_to_game(struct network_game_client *client, struct network_player *player);
void network_game_client_switch_to_postgame(struct network_game_client *client);
boolean network_game_client_switch_to_pregame(struct network_game_client *client);
struct network_connection *network_game_client_get_connection(struct network_game_client *client);
void network_game_client_get_remote_server_address(struct network_game_client *client, struct transport_address *address);
struct network_game_data *network_game_client_get_game(struct network_game_client *client);
boolean network_game_client_server_has_started_game(struct network_game_client *client);
long network_game_client_get_next_update_number(struct network_game_client *client);
boolean network_client_get_oos(struct network_game_client *client);
boolean network_game_client_add_player(struct network_game_client *client, short local_player_index);
boolean network_game_client_update_local_player_data(struct network_game_client *client, struct network_player *player);
boolean network_game_client_request_start_time_change(struct network_game_client *client, short request_type);
void network_game_client_countdown_timer_update(struct network_game_client *client, short seconds_to_game_start);
boolean network_game_client_advertised_game_is_valid(struct advertised_game_data const *game);
boolean network_game_client_leave_game(struct network_game_client *client);
boolean network_game_client_request_remove_player(struct network_game_client *client, struct network_player *player);
boolean network_game_client_remove_player(struct network_game_client *client, struct network_player *player, long game_time);
void network_game_client_new_advertised_game(struct network_game_client *client, void const *message_packet);
void network_game_client_game_shutdown(struct network_game_client *client);
void network_game_client_reset(struct network_game_client *client, boolean disconnect);
void network_game_client_rejected_by_game(struct network_game_client *client, struct transport_address const *source_address, unsigned short reason);
boolean network_game_client_handle_message(struct network_game_client *client, message_header *message, short message_size, struct transport_address *source_address);

#endif
