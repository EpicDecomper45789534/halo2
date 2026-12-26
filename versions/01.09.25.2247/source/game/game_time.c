/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_queues_new.h"
#include "main/main.h"
#include "networking/network_server_manager.h"
#include "saved_games/game_state.h"

#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\game_time.c"

enum
{
	MAXIMUM_SERVER_UPDATE_AGE = 128,
	STATISTICS_PERIOD_IN_MILLISECONDS = 1000,
	MONITOR_PERIOD = 5
};

/* ---------- types */

struct game_time_statistics
{
	FILE *file;
	boolean active;
	boolean first_line;
	unsigned long last_milliseconds;
	short frame_count;
	short total_milliseconds_elapsed;
	short minimum_milliseconds_per_frame;
	short maximum_milliseconds_per_frame;
	short total_latency;
	short minimum_latency;
	short maximum_latency;
	short server_updates;
	short minimum_server_updates;
	short maximum_server_updates;
	short predicted_updates;
	short minimum_predicted_updates;
	short maximum_predicted_updates;
};

/* ---------- prototypes */

static void game_time_statistics_frame(short latency, short server_updates, short predicted_updates, boolean unused);

/* ---------- globals */

static struct game_time_statistics game_time_statistics;
static struct game_time_globals *game_time_globals;

/* ---------- code */

static void game_time_statistics_new(void)
{
	game_time_statistics.first_line = TRUE;
	game_time_statistics.active = FALSE;
}

boolean game_time_initialized(void)
{
	return game_time_globals && game_time_globals->initialized;
}

void game_time_initialize(void)
{
	game_time_globals = (struct game_time_globals *)game_state_malloc("game time globals", NULL, sizeof(struct game_time_globals));
	csmemset(game_time_globals, 0, sizeof(struct game_time_globals));
}

void game_time_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 131, game_time_globals && !game_time_globals->initialized);
	csmemset(game_time_globals, 0, sizeof(struct game_time_globals));
	game_time_globals->initialized = TRUE;
}

void game_time_dispose_from_old_map(void)
{
	if (game_time_globals)
	{
		game_time_globals->initialized = FALSE;
		game_time_globals->active = FALSE;
	}
}

void game_time_dispose(void)
{
}

void game_time_end(void)
{
	match_assert(THIS_FILE, 196, game_time_globals);
	game_time_globals->active = FALSE;
}

long game_time_get(void)
{
	match_assert(THIS_FILE, 463, game_time_globals && game_time_globals->initialized);
	return game_time_globals->local_time;
}

short game_time_get_elapsed(void)
{
	match_assert(THIS_FILE, 471, game_time_globals && game_time_globals->initialized);
	return game_time_globals->last_local_time_elapsed;
}

long local_time_get(void)
{
	match_assert(THIS_FILE, 479, game_time_globals && game_time_globals->initialized);
	return game_time_globals->local_time;
}

short local_time_get_elapsed(void)
{
	match_assert(THIS_FILE, 487, game_time_globals && game_time_globals->initialized);
	return game_time_globals->last_local_time_elapsed;
}

boolean game_predicting(void)
{
	match_assert(THIS_FILE, 495, game_time_globals && game_time_globals->initialized);
	return FALSE;
}

boolean game_in_progress(void)
{
	match_assert(THIS_FILE, 505, game_time_globals);
	if (game_time_globals->initialized)
	{
		if (game_time_globals->active)
		{
			return TRUE;
		}
		return game_time_globals->paused != FALSE;
	}
	return FALSE;
}

boolean game_time_get_paused(void)
{
	match_assert(THIS_FILE, 533, game_time_globals);
	return game_time_globals->paused;
}

void game_time_set_paused(boolean paused)
{
	match_assert(THIS_FILE, 541, game_time_globals);
	if (game_time_globals->initialized)
	{
		game_time_globals->active = !paused;
	}
	game_time_globals->paused = paused;
}

real game_time_get_speed(void)
{
	match_assert(THIS_FILE, 555, game_time_globals);
	return game_time_globals->speed;
}

void game_time_set_speed(real speed)
{
	match_assert(THIS_FILE, 562, game_time_globals);
	game_time_globals->speed = speed;
}

static void game_time_statistics_frame(short latency, short server_updates, short predicted_updates, boolean unused)
{
	if (!game_time_statistics.active)
	{
		game_time_statistics.frame_count = 0;
		game_time_statistics.total_milliseconds_elapsed = 0;
		game_time_statistics.minimum_milliseconds_per_frame = SHRT_MAX;
		game_time_statistics.maximum_milliseconds_per_frame = SHRT_MIN;
		game_time_statistics.total_latency = 0;
		game_time_statistics.minimum_latency = SHRT_MAX;
		game_time_statistics.maximum_latency = SHRT_MIN;
		game_time_statistics.server_updates = 0;
		game_time_statistics.minimum_server_updates = SHRT_MAX;
		game_time_statistics.maximum_server_updates = SHRT_MIN;
		game_time_statistics.predicted_updates = 0;
		game_time_statistics.minimum_predicted_updates = SHRT_MAX;
		game_time_statistics.maximum_predicted_updates = SHRT_MIN;
		game_time_statistics.last_milliseconds = system_milliseconds();
		game_time_statistics.active = TRUE;
	}
	else
	{
		unsigned long milliseconds = system_milliseconds();
		short elapsed = (short)(milliseconds - game_time_statistics.last_milliseconds);

		game_time_statistics.frame_count++;
		game_time_statistics.total_milliseconds_elapsed += elapsed;
		if (elapsed > game_time_statistics.maximum_milliseconds_per_frame)
		{
			game_time_statistics.maximum_milliseconds_per_frame = elapsed;
		}
		game_time_statistics.last_milliseconds = milliseconds;
		if (elapsed < game_time_statistics.minimum_milliseconds_per_frame)
		{
			game_time_statistics.minimum_milliseconds_per_frame = elapsed;
		}
		game_time_statistics.total_latency += latency;
		if (latency > game_time_statistics.maximum_latency)
		{
			game_time_statistics.maximum_latency = latency;
		}
		if (latency < game_time_statistics.minimum_latency)
		{
			game_time_statistics.minimum_latency = latency;
		}
		game_time_statistics.server_updates += server_updates;
		if (server_updates > game_time_statistics.maximum_server_updates)
		{
			game_time_statistics.maximum_server_updates = server_updates;
		}
		if (server_updates < game_time_statistics.minimum_server_updates)
		{
			game_time_statistics.minimum_server_updates = server_updates;
		}
		game_time_statistics.predicted_updates += predicted_updates;
		if (predicted_updates > game_time_statistics.maximum_predicted_updates)
		{
			game_time_statistics.maximum_predicted_updates = predicted_updates;
		}
		if (predicted_updates < game_time_statistics.minimum_predicted_updates)
		{
			game_time_statistics.minimum_predicted_updates = predicted_updates;
		}

		if (game_time_statistics.total_milliseconds_elapsed >= STATISTICS_PERIOD_IN_MILLISECONDS &&
			game_time_statistics.frame_count > 0)
		{
			if (game_time_statistics.minimum_latency)
			{
				short monitor_state = game_time_statistics.minimum_latency >= 0;

				if (monitor_state != game_time_globals->monitor_state)
				{
					game_time_globals->monitor_state = monitor_state;
					game_time_globals->monitor_counter = 0;
					game_time_globals->monitor_latency = monitor_state ? SHRT_MAX : SHRT_MIN;
				}

				switch (game_time_globals->monitor_state)
				{
				case 0:
					if (game_time_statistics.minimum_latency > game_time_globals->monitor_latency)
					{
						game_time_globals->monitor_latency = game_time_statistics.minimum_latency;
					}
					break;
				case 1:
					if (game_time_statistics.minimum_latency < game_time_globals->monitor_latency)
					{
						game_time_globals->monitor_latency = game_time_statistics.minimum_latency;
					}
					break;
				}

				game_time_globals->monitor_counter++;
				if (game_time_globals->monitor_counter == MONITOR_PERIOD)
				{
					game_time_globals->monitor_state = NONE;
				}
			}
			else
			{
				game_time_globals->monitor_state = NONE;
			}

			game_time_statistics.active = FALSE;
		}
	}
}

void game_time_start(void)
{
	match_assert(THIS_FILE, 162, game_time_globals && game_time_globals->initialized);
	match_assert(THIS_FILE, 163, !game_time_globals->active);

	game_time_set_speed(1.0f);
	game_time_globals->leftover_dt = 0.0f;
	game_time_globals->active = TRUE;
	game_time_statistics_new();

	switch (game_connection())
	{
	case _game_connection_local:
	case _game_connection_network_server:
		update_server_start();
		break;
	case _game_connection_network_client:
	case _game_connection_film_playback:
		update_client_start();
		break;
	}
}

void game_time_update(real dt)
{
	long ticks_elapsed;

	match_assert(THIS_FILE, 205, game_time_globals);

	if (game_time_globals->active)
	{
		real ticks_per_second = game_time_globals->speed * TICKS_PER_SECOND;

		if (ticks_per_second > 0.0f)
		{
			long maximum_ticks;
			boolean drop_time;
			real time;
			real ticks;

			switch (game_connection())
			{
			case _game_connection_film_playback:
				maximum_ticks = TICKS_PER_SECOND;
				drop_time = FALSE;
				break;
			case _game_connection_network_client:
				maximum_ticks = TICKS_PER_SECOND;
				drop_time = TRUE;
				break;
			case _game_connection_network_server:
				{
					struct network_game_server *server = global_network_game_server_get();
					unsigned long oldest_update = network_game_server_get_oldest_client_update_received(server);
					unsigned long current_time = game_time_get();

					match_vassert(THIS_FILE, 243, current_time - oldest_update <= MAXIMUM_SERVER_UPDATE_AGE,
						"update server is too far ahead of a client for the client to ever catch up!");

					if (current_time > 0)
					{
						maximum_ticks = oldest_update - current_time + MAXIMUM_SERVER_UPDATE_AGE;
						if (maximum_ticks < TICKS_PER_SECOND)
						{
							if (maximum_ticks <= 0)
							{
								network_game_server_stalled_on_client(server, TRUE);
								drop_time = TRUE;
								break;
							}
						}
						else
						{
							maximum_ticks = TICKS_PER_SECOND;
						}
						network_game_server_stalled_on_client(server, FALSE);
					}
					else
					{
						maximum_ticks = 1;
					}
					drop_time = TRUE;
				}
				break;
			case _game_connection_local:
				maximum_ticks = 7;
				drop_time = TRUE;
				break;
			}

			time = dt + game_time_globals->leftover_dt;
			ticks = (real)floor(time * ticks_per_second);
			ticks_elapsed = (long)(ticks <= 1000.0f ? ticks : 1000.0f);
			if (ticks_elapsed > maximum_ticks)
			{
				ticks_elapsed = maximum_ticks;
				if (drop_time)
				{
					time = (real)(ticks / ticks_per_second);
				}
			}
			game_time_globals->leftover_dt = (real)(time - ticks / ticks_per_second);
			if (game_time_globals->leftover_dt < 0.0f)
			{
				game_time_globals->leftover_dt = 0.0f;
			}
			match_assert(THIS_FILE, 306, game_time_globals->leftover_dt>=0.f && game_time_globals->leftover_dt<100.f);

			if (game_connection() == _game_connection_network_client)
			{
				long maximum_actions = update_client_get_maximum_actions();

				if (ticks_elapsed > maximum_actions)
				{
					ticks_elapsed = FLOOR(maximum_actions - 1, 0);
				}
				else if (ticks_elapsed + 7 < maximum_actions)
				{
					ticks_elapsed = FLOOR(maximum_actions - 1, 0);
				}
				else if (ticks_elapsed + 1 < maximum_actions)
				{
					ticks_elapsed++;
				}
				match_assert(THIS_FILE, 339, ticks_elapsed <= maximum_actions);
				ticks_elapsed = MIN(ticks_elapsed, maximum_actions);
			}

			if (ticks_elapsed > 0)
			{
				long target_time;
				long maximum_server_time;
				long server_updates;

				while (ticks_elapsed > 0 && game_time_globals->local_time < game_time_globals->server_time)
				{
					game_time_globals->local_time++;
					ticks_elapsed--;
				}
				target_time = game_time_globals->local_time + ticks_elapsed;

				switch (game_connection())
				{
				case _game_connection_local:
					update_client_local_ticks(ticks_elapsed);
					break;
				case _game_connection_network_server:
					network_game_server_update_ticks(global_network_game_server_get(), ticks_elapsed);
					break;
				}

				maximum_server_time = update_client_get_maximum_possible_server_time();
				if (maximum_server_time > game_time_globals->server_time)
				{
					server_updates = MIN(maximum_server_time, target_time) - game_time_globals->server_time;
					if (server_updates > 0)
					{
						long i;

						for (i = 0; i < server_updates; i++)
						{
							game_tick();
							game_time_globals->server_time++;
							game_time_globals->local_time++;
						}
					}
				}
				else
				{
					server_updates = 0;
				}

				game_time_statistics_frame((short)(maximum_server_time - game_time_globals->local_time), (short)server_updates, 0, FALSE);
				game_time_globals->last_local_time_elapsed = (short)ticks_elapsed;
			}
		}

		game_frame(dt * game_time_get_speed());
	}
	else
	{
		game_time_globals->last_local_time_elapsed = 0;
	}
}
