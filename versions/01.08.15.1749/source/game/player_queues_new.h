#ifndef __PLAYER_QUEUES_NEW_H__
#define __PLAYER_QUEUES_NEW_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/player_control.h"

/* ---------- constants */

enum
{
	MAXIMUM_NUMBER_OF_UPDATE_QUEUES = 16
};

/* ---------- types */

struct game_update
{
	unsigned short number_of_actions;
	struct player_action actions[MAXIMUM_NUMBER_OF_UPDATE_QUEUES];
};

/* ---------- prototypes */

boolean update_server_new(void);
void update_server_delete(void);
void update_server_start(void);
void update_server_add_player(long player_index);
void update_server_next_update(void);
void update_server_build_server_update(long machine_index, struct game_update *update, long *update_number);
boolean update_client_new(void);
void update_client_delete(void);
void update_client_start(void);
void update_client_add_player(long player_index);
void update_client_queue(struct player_action const *action);
void update_client_queue_push(void);
long update_client_get_maximum_actions(void);
boolean update_client_dequeue(struct player_action *actions);
long update_client_get_maximum_possible_server_time(void);
void update_client_local_ticks(short ticks_elapsed);
void update_server_handle_client_update(long machine_index, struct player_action const *actions);
void update_client_build_client_update(struct player_action *actions);
void update_client_handle_server_update(struct game_update const *new_update, long update_number);
void update_queues_reset_and_fill_with_lies(void);
long player_new_queue(long player_index);

#endif
