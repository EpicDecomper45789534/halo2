#ifndef __GAME_TIME_H__
#define __GAME_TIME_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	TICKS_PER_SECOND = 30,
	SECONDS_PER_MINUTE = 60,
	TICKS_PER_MINUTE = SECONDS_PER_MINUTE * TICKS_PER_SECOND
};

enum
{
	_game_connection_local = 0,
	_game_connection_network_client,
	_game_connection_network_server,
	_game_connection_film_playback,
	NUMBER_OF_GAME_CONNECTIONS
};

/* ---------- macros */

#define SECONDS_PER_TICK (1.0f / TICKS_PER_SECOND)

/* ---------- types */

struct game_time_globals
{
	boolean initialized;
	boolean active;
	boolean paused;
	short monitor_state;
	short monitor_counter;
	short monitor_latency;
	long local_time;
	short last_local_time_elapsed;
	long server_time;
	real speed;
	real leftover_dt;
};

/* ---------- prototypes */

boolean game_time_initialized(void);
void game_time_initialize(void);
void game_time_initialize_for_new_map(void);
void game_time_dispose_from_old_map(void);
void game_time_dispose(void);
void game_time_start(void);
void game_time_end(void);
void game_time_update(real time_delta_sec);
long game_time_get(void);
short game_time_get_elapsed(void);
long local_time_get(void);
short local_time_get_elapsed(void);
boolean game_predicting(void);
boolean game_in_progress(void);
boolean game_time_get_paused(void);
void game_time_set_paused(boolean paused);
real game_time_get_speed(void);
void game_time_set_speed(real speed);

#endif
