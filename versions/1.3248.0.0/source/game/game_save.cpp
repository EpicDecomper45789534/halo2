#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/items.h"
#include "items/projectiles.h"
#include "main/console.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_save.cpp"

enum
{
	_game_save_priority_none = 0,
	_game_save_priority_safe,
	_game_save_priority_no_timeout,
	_game_save_priority_immediate,
	_game_save_priority_cinematic_skip,

	k_number_of_game_save_priorities
};

enum
{
	k_game_save_safe_interval_count = 3
};

/* ---------- structures */

struct s_game_save_game_state_globals
{
	long time_of_last_game_save;
};

/* ---------- globals */

static real const k_safe_to_save_retry_time = 0.33f;
static real const k_safe_to_save_maximum_time = 8.0f;
static real const k_minimum_time_between_saves = 10.0f;

s_game_save_game_state_globals *g_game_save_game_state_globals;
bool debug_game_save;

static long game_save_priority = _game_save_priority_none;
static long game_save_ticks_until_next_check = 0;
static long game_save_start_time = 0;
static short game_save_safe_interval_count = 0;
static long game_save_unsafe_object_index = NONE;

/* ---------- public code */

void game_save_initialize_for_new_map(void)
{
	g_game_save_game_state_globals->time_of_last_game_save = NONE;
	game_save_cancel();
}

bool game_safe_to_speak(void)
{
	long dangerous_object_index = NONE;

	if (!dangerous_projectiles_near_player(&dangerous_object_index) && !players_any_are_dead())
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool game_all_quiet(void)
{
	long dangerous_object_index = NONE;

	if (!dangerous_projectiles_near_player(&dangerous_object_index) &&
		!dangerous_items_near_player(&dangerous_object_index) &&
		!dangerous_effects_near_player() &&
		!any_unit_is_dangerous(&dangerous_object_index)
#ifndef TAG_BUILD
		&& !ai_enemies_can_see_player(&dangerous_object_index)
#endif
		)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool game_saving(void)
{
	bool game_save_pending = game_save_priority != _game_save_priority_none;
	bool result = main_save_map_pending() || game_save_pending;
	return result;
}

void game_save_cancel(void)
{
	if (debug_game_save)
	{
		console_printf("game save cancelled");
	}

	game_save_priority = _game_save_priority_none;
}

void game_save_initialize_for_saved_game(long game_state_proc_flags)
{
	if (!TEST_BIT(game_state_proc_flags, _dont_cancel_pending_game_save_bit))
	{
		game_save_cancel();
	}
}
