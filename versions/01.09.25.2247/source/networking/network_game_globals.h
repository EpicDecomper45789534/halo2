#ifndef __NETWORK_GAME_GLOBALS_H__
#define __NETWORK_GAME_GLOBALS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct network_game_client *global_network_game_client_get(void);
boolean network_game_is_active(void);
boolean create_global_network_game_client(void);
boolean create_global_network_game_server(void);
void dispose_global_network_game_client(void);
void dispose_global_network_game_server(void);
struct network_game_data *network_game_get_game(void);
void network_game_abort(void);
void network_game_accept_remote_connections(boolean accept);
boolean network_game_should_accept_remote_connections(void);
short network_game_client_get_local_machine_index(void);
void network_game_client_local_player_quit(short controller_index);
void network_game_set_quickstart_local(void);
boolean network_game_player_is_local(struct network_player const *player);
boolean network_game_is_splitscreen_local(void);
boolean network_game_is_quickstart_local(void);
boolean network_game_server_start_frame(void);
boolean network_game_client_start_frame(void);
boolean network_game_client_end_frame(void);
void network_game_client_all_local_players_have_quit(void);
void network_game_client_request_immediate_start(void);
void network_game_set_number_of_games_played(long number_of_games_played);
long network_game_get_number_of_games_played(void);
void network_game_set_random_seed(long random_seed);
long network_game_get_random_seed(void);

#endif
