#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cutscene/cinematics.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/real_math.h"
#include "saved_games/game_state.h"
#include "shell/shell.h"
#include "simulation/simulation.h"
#include "tag_files/tag_files.h"
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_time.cpp"

#ifdef _XBOX
#define GAME_TIME_STATISTICS_FILE_NAME "d:\\game_time_statistics.txt"
#else
#define GAME_TIME_STATISTICS_FILE_NAME "game_time_statistics.txt"
#endif

/* ---------- types */

struct game_time_globals_definition
{
	bool initialized;
	bool paused;
	short tick_rate;
	real tick_length;
	long time;
	real speed;
	real leftover_ticks;
	real rate_scale_timer;
	real rate_scale_duration;
	real rate_scale_initial;
	real rate_scale_final;
};

struct s_game_time_statistics
{
	FILE *file;
	bool active;
	bool reset;
	bool first_line;
	unsigned long last_milliseconds;
};

/* ---------- prototypes */

static void game_time_statistics_stop(void);

/* ---------- globals */

real debug_game_speed = 1.0f;
bool debug_pause_game;
bool debug_pause_game_active;
bool debug_game_time_lock;
bool debug_game_time_statistics;

static s_game_time_statistics game_time_statistics;
static game_time_globals_definition *game_time_globals;

/* ---------- code */

void game_time_dispose_from_old_map(void)
{
	if (game_time_globals && game_time_globals->initialized)
	{
		game_time_statistics_stop();
		game_time_globals->initialized = false;
	}
}

real game_time_get_safe_in_seconds(void)
{
	if (game_time_globals && game_time_globals->initialized)
	{
		return game_ticks_to_seconds((real)game_time_globals->time);
	}

	return 0.0f;
}

real game_ticks_to_seconds(real ticks);

/* the name is a guess */

static void game_time_statistics_stop(void)
{
	game_time_statistics.active = false;
}
