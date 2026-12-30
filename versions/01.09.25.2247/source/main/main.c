/*
MAIN.C
*/

/* ---------- headers */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "bitmaps/bitmaps.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/predicted_resources.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "editor/editor_stubs.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/attract_mode.h"
#include "interface/event_manager.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/interface.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/player_ui.h"
#include "interface/terminal.h"
#include "interface/ui_widget.h"
#include "main/console.h"
#include "main/d3d_intimacy.h"
#include "main/debug_keys.h"
#include "main/main.h"
#include "networking/network_game_globals.h"
#include "physics/collision_usage.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/sound_manager.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\main\\main.c"

#define MAIN_MENU_MAP_NAME "levels\\ui\\ui"
#define LAST_SOLO_MAP_FILE_NAME "z:\\last_solo.txt"
#ifdef DEBUG
#define BUILD_DESCRIPTION "halobeta xbox 01.09.25.2247"
#define BUILD_TIME "Sep 25 2001 12:27:39"
#else
#define BUILD_DESCRIPTION "halo xbox 01.09.25.2247"
#define BUILD_TIME "Sep 25 2001 12:28:48"
#endif

enum
{
	MAXIMUM_LOCAL_PLAYERS = 4,
	NUMBER_OF_SOLO_LEVELS = 10,
	MAXIMUM_MAP_NAME_LENGTH = 255,
	MAXIMUM_CORE_NAME_LENGTH = 63,
	MAXIMUM_SKIP_TICKS = 15,
	NUMBER_OF_THROTTLE_HISTORY_ENTRIES = 6,
	NUMBER_OF_VBLANK_DELTAS = 15,
	NUMBER_OF_FRAME_TIMES = 8,
	TIMING_STRING_LENGTH = 0x200,
	DEFAULT_REFRESH_RATE = 30
};

/* ---------- macros */

#ifndef DEBUG

#define collision_log_continue_period(period)
#define collision_log_end_period()
#define debug_keys_initialize()
#define debug_keys_update()
#define debug_keys_dispose()
#define profile_frame_start()
#define profile_frame_end()
#define profile_render_start()
#define profile_render_end()
#define profile_idle_start()
#define profile_idle_end()
#define profile_seconds_elapsed(seconds_elapsed)
#define profile_lapsed_frames(lapsed_frames, synchronized, message)
#define profile_lapsed_msec(lapsed_msec)
#define telnet_console_process()

#endif

/* ---------- types */

struct _main_globals
{
	unsigned long last_time_msec;
	__int64 last_time_clocks;
	__int64 initial_render_clocks;
	__int64 achieved_render_clocks;
	__int64 presented_render_clocks;
	real seconds_elapsed;
	short connection;
	word screenshot_identifier;
	struct bitmap_data *movie;
	long recording_start_tick;
	long recording_stop_tick;
	long recording_frame_index;
	real recording_dt;
	boolean reset_map;
	boolean change_map;
	boolean revert_map;
	boolean skip_cinematic;
	boolean save_map;
	boolean save_map_safely;
	boolean save_map_timeout;
	boolean saving_map;
	long ticks_until_next_save_check;
	long ticks_unable_to_save;
	unsigned long map_change_load_timer;
	short safe_intervals;
	boolean won_map;
	boolean lost_map;
	boolean respawn;
	boolean save_core;
	boolean load_core;
	boolean load_core_at_startup;
	short switch_to_structure_bsp_index;
	boolean main_menu_scenario_loaded;
	boolean want_to_be_at_main_menu;
	boolean run_xdemos;
	boolean film_playback;
	boolean time_running;
	boolean restart_time;
	boolean load_last_solo_level;
	boolean cutscene_skip;
	short skip_ticks;
	short loss_timer;
	short respawn_timer;
	boolean queue_map;
	byte unused[3];
	char map_name[MAXIMUM_MAP_NAME_LENGTH + 1];
	char multiplayer_map_name[MAXIMUM_MAP_NAME_LENGTH + 1];
	char queued_map_name[MAXIMUM_MAP_NAME_LENGTH + 1];
	char core_name[MAXIMUM_CORE_NAME_LENGTH + 1];
	short current_frame_rate;
	short target_frame_rate;
	boolean frame_rate_lapsed;
	short throttle_failures[NUMBER_OF_THROTTLE_HISTORY_ENTRIES];
	__int64 throttle_failure_clocks[NUMBER_OF_THROTTLE_HISTORY_ENTRIES];
	unsigned long *flip_count;
	short vblank_delta_index;
	short vblank_deltas[NUMBER_OF_VBLANK_DELTAS];
#ifdef DEBUG
	char timing_string[TIMING_STRING_LENGTH];
#endif
};

/* ---------- prototypes */

extern boolean debug_render_freeze;

void bink_playback_update(void);
void display_error_when_main_menu_loaded(short error_code);
boolean editor_should_exit(void);
void game_engine_update_non_deterministic(real seconds_elapsed);
boolean network_game_client_start_frame(void);
boolean network_game_client_end_frame(void);
boolean network_game_server_start_frame(void);
void player_effect_get_camera_effect_matrix(short local_player_index, real_matrix4x3 *matrix);
void player_profile_save_last_level_played(short local_player_index);
void player_profile_save_level_completed(short local_player_index);
boolean players_respawn_coop(void);
real render_camera_get_adjusted_field_of_view_tangent(real field_of_view);
void scripted_camera_set(short, short, long);
#ifdef DEBUG
void telnet_console_process(void);
#endif
char const *tiff_export(struct file_reference *file, struct bitmap_data *bitmap);
void ui_set_next_level(short level);
void ui_widgets_disable_pause_game(long ticks);
void ui_widgets_inhibit_processing(boolean inhibit);
void main_screen_shell_begin_fade(unsigned long duration);
void main_screen_shell_load(void);
void main_menu_active(boolean active);

static int __cdecl sort_desired_local_player_controllers(void const *a, void const *b);
static void create_local_players(void);
static void main_queue_map_private(void);
static void compute_subframe_counts(long player_count, long *horizontal_count, long *vertical_count);
static void main_new_map(struct game_options *options);
static void main_change_map_name(void);
static void main_revert_map_private(void);
static void main_skip_cinematic_private(void);
static void main_skip_private(void);
static void main_saving_map_private(void);
static void main_save_map_private(void);
static void main_switch_to_structure_bsp_private(void);
static void main_lost_map_private(void);
static void main_respawn_private(void);
static void main_won_map_private(void);
static void main_load_core_private(void);
static void main_save_core_private(void);
static void main_reset_map_private(void);
static void main_run_demos_private(void);
static void main_frame_rate_debug(void);
static void main_exit(void);
static void main_reset_time(void);
static void main_update_time(void);
static void screenshot_record(struct file_reference *file, struct bitmap_data *bitmap);
static void main_setup_connection(void);
static void main_initialize_time(void);
static void screenshot_render(struct render_window *window);
static void main_game_render(double time_delta_since_tick);

/* ---------- globals */

short global_difficulty_level = _game_difficulty_level_normal;
short player_spawn_count = 1;
boolean global_frame_rate_throttle = TRUE;
short global_screenshot_size = 1;

static char const *solo_level_names[NUMBER_OF_SOLO_LEVELS] =
{
	"levels\\a10\\a10",
	"levels\\a30\\a30",
	"levels\\a50\\a50",
	"levels\\b30\\b30",
	"levels\\b40\\b40",
	"levels\\c10\\c10",
	"levels\\c20\\c20",
	"levels\\c40\\c40",
	"levels\\d20\\d20",
	"levels\\d40\\d40"
};

boolean debug_force_frame_rate_update = FALSE;
boolean debug_no_drawing = FALSE;
boolean debug_game_save = FALSE;
boolean debug_frame_rate = FALSE;
boolean display_framerate = FALSE;
boolean display_vblank_deltas = FALSE;
boolean display_precache_progress = FALSE;
short global_screenshot_count = 0;

static struct _main_globals main_globals;

/* ---------- code */

real main_get_seconds_elapsed(
	void)
{
	return main_globals.seconds_elapsed;
}

boolean gamepad_button_is_down(
	short button_index)
{
	boolean result = FALSE;
	short gamepad_index;

	match_assert(THIS_FILE, 244, button_index>=0 && button_index<NUMBER_OF_GAMEPAD_BUTTONS);

	for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
	{
		if (input_has_gamepad(gamepad_index))
		{
			break;
		}
	}

	if (gamepad_index < MAXIMUM_GAMEPADS)
	{
		struct gamepad_state const *state = input_get_gamepad_state(gamepad_index);

		result = state->button_frames[button_index] > 0;
	}

	return result;
}

void game_connection_set(
	short connection)
{
	main_globals.connection = connection;

	return;
}

short game_connection(
	void)
{
	return main_globals.connection;
}

void main_set_map_name(
	char const *name)
{
	main_globals.want_to_be_at_main_menu = FALSE;
	csstrncpy(main_globals.map_name, name, MAXIMUM_MAP_NAME_LENGTH);
	main_globals.map_name[MAXIMUM_MAP_NAME_LENGTH] = 0;

	if ((game_in_editor() || game_in_progress()) && game_connection() == _game_connection_local)
	{
		main_globals.change_map = TRUE;
	}

	game_precache_new_map(main_globals.map_name, FALSE);

	return;
}

void main_defer_map_map_change(
	void)
{
	main_globals.change_map = FALSE;

	return;
}

void main_set_multiplayer_map_name(
	char const *name)
{
	csstrncpy(main_globals.multiplayer_map_name, name, MAXIMUM_MAP_NAME_LENGTH);
	main_globals.multiplayer_map_name[MAXIMUM_MAP_NAME_LENGTH] = 0;
	cache_files_give_time_to_precache(main_globals.multiplayer_map_name);

	return;
}

char const *main_get_map_name(
	void)
{
	return main_globals.map_name;
}

char const *main_get_multiplayer_map_name(
	void)
{
	return main_globals.multiplayer_map_name;
}

void main_set_difficulty(
	short difficulty)
{
	if (difficulty >= 0 && difficulty < NUMBER_OF_GAME_DIFFICULTY_LEVELS)
	{
		global_difficulty_level = difficulty;
	}

	return;
}

short main_get_difficulty(
	void)
{
	return global_difficulty_level;
}

static int __cdecl sort_desired_local_player_controllers(
	void const *a,
	void const *b)
{
	short controller_a = *(short const *)a;
	short controller_b = *(short const *)b;

	if (controller_a == NONE && controller_b != NONE)
	{
		return 1;
	}

	if (controller_a != NONE && controller_b == NONE)
	{
		return -1;
	}

	return controller_a > controller_b ? 1 : (controller_a < controller_b ? -1 : 0);
}

static void create_local_players(
	void)
{
	if (main_globals.main_menu_scenario_loaded)
	{
		local_player_set_player_index(0, player_new(0, NONE, 0, NULL));
	}
	else
	{
		short controller_players[MAXIMUM_GAMEPADS];
		short default_controllers[MAXIMUM_GAMEPADS];
		short desired_controllers[MAXIMUM_GAMEPADS];
		long i;

		csmemset(controller_players, NONE, sizeof(controller_players));
		csmemset(desired_controllers, NONE, sizeof(desired_controllers));

		default_controllers[0] = 0;
		default_controllers[1] = 1;
		default_controllers[2] = 2;
		default_controllers[3] = 3;

		match_assert(THIS_FILE, 731, game_connection() == _game_connection_local);

		for (i = 0; i < player_spawn_count; i++)
		{
			desired_controllers[i] = player_ui_get_single_player_local_player_controller(i);

			if (desired_controllers[i] == NONE)
			{
				desired_controllers[i] = default_controllers[i];
			}

			match_assert(THIS_FILE, 745, (desired_controllers[i]>=0) && (desired_controllers[i]<MAXIMUM_GAMEPADS));

			if (controller_players[desired_controllers[i]] != NONE)
			{
				long j;

				for (j = 0; j < MAXIMUM_GAMEPADS; j++)
				{
					if (controller_players[j] == NONE)
					{
						desired_controllers[i] = (short)j;
						controller_players[desired_controllers[i]] = desired_controllers[i];
						break;
					}
				}

				match_assert(THIS_FILE, 758, j<MAXIMUM_GAMEPADS);
			}
			else
			{
				controller_players[desired_controllers[i]] = desired_controllers[i];
			}
		}

		qsort(desired_controllers, MAXIMUM_GAMEPADS, sizeof(desired_controllers[0]), sort_desired_local_player_controllers);

		for (i = 0; i < player_spawn_count; i++)
		{
			short gamepad_index = desired_controllers[i];

			match_assert(THIS_FILE, 774, (gamepad_index>=0) && (gamepad_index<MAXIMUM_GAMEPADS));

			local_player_set_player_index(gamepad_index, player_new(0, NONE, gamepad_index, NULL));
		}
	}

	return;
}

void main_reset_map(
	void)
{
	main_globals.switch_to_structure_bsp_index = NONE;
	main_globals.save_map = FALSE;
	main_globals.reset_map = TRUE;
	main_globals.lost_map = FALSE;

	return;
}

void main_revert_map(
	void)
{
	main_globals.switch_to_structure_bsp_index = NONE;
	main_globals.save_map = FALSE;
	main_globals.revert_map = TRUE;
	main_globals.lost_map = FALSE;

	return;
}

void main_skip_cinematic(
	void)
{
	main_globals.switch_to_structure_bsp_index = NONE;
	main_globals.save_map = FALSE;
	main_globals.skip_cinematic = TRUE;

	return;
}

void main_save_map_nonsafe(
	void)
{
	main_globals.save_map = TRUE;
	main_globals.save_map_safely = FALSE;

	return;
}

boolean main_saving_map(
	void)
{
	return main_globals.save_map;
}

void main_save_cancel(
	void)
{
	main_globals.save_map = FALSE;

	return;
}

void main_save_map_safe(
	void)
{
	if (!main_globals.save_map || main_globals.save_map_timeout)
	{
		main_globals.save_map = TRUE;
		main_globals.save_map_safely = TRUE;
		main_globals.save_map_timeout = TRUE;
		main_globals.ticks_until_next_save_check = 0;
		main_globals.ticks_unable_to_save = 0;
		main_globals.safe_intervals = 0;
	}

	return;
}

void main_won_map(
	void)
{
	main_globals.save_map = FALSE;
	main_globals.won_map = TRUE;

	return;
}

void main_lost_map(
	void)
{
	main_globals.save_map = FALSE;
	main_globals.lost_map = TRUE;

	return;
}

void main_respawn(
	boolean immediately)
{
	main_globals.respawn = TRUE;

	if (immediately)
	{
		main_globals.respawn_timer = 91;
	}

	return;
}

void main_save_core(
	void)
{
	main_globals.save_core = TRUE;
	csstrcpy(main_globals.core_name, "core.bin");

	return;
}

void main_save_core_name(
	char const *name)
{
	match_vwarn(THIS_FILE, 923, csstrlen(name)<sizeof(main_globals.core_name), "warning, core file name will be truncated to 63 characters");

	csstrncpy(main_globals.core_name, name, MAXIMUM_CORE_NAME_LENGTH);
	main_globals.save_core = TRUE;

	return;
}

void main_load_core(
	void)
{
	main_globals.load_core = TRUE;
	csstrcpy(main_globals.core_name, "core.bin");

	return;
}

void main_load_core_at_startup(
	void)
{
	main_globals.load_core_at_startup = TRUE;
	csstrcpy(main_globals.core_name, "core.bin");

	return;
}

void main_load_core_name(
	char const *name)
{
	match_vwarn(THIS_FILE, 959, csstrlen(name)<sizeof(main_globals.core_name), "warning, core file name will be truncated to 63 characters");

	csstrncpy(main_globals.core_name, name, MAXIMUM_CORE_NAME_LENGTH);
	main_globals.load_core = TRUE;

	return;
}

void main_load_core_name_at_startup(
	char const *name)
{
	match_vwarn(THIS_FILE, 973, csstrlen(name)<sizeof(main_globals.core_name), "warning, core file name will be truncated to 63 characters");

	csstrncpy(main_globals.core_name, name, MAXIMUM_CORE_NAME_LENGTH);
	main_globals.load_core_at_startup = TRUE;

	return;
}

void main_switch_structure_bsp(
	short structure_bsp_index)
{
	struct scenario *scenario = global_scenario_get();

	if (structure_bsp_index >= 0 && structure_bsp_index < scenario->structure_bsp_references.count)
	{
		if (structure_bsp_index == global_structure_bsp_index)
		{
			console_warning("tried to switch to current structure-bsp %d", structure_bsp_index);
		}
		else
		{
			main_globals.switch_to_structure_bsp_index = structure_bsp_index;
			hud_load(TRUE);
		}
	}
	else
	{
		console_warning("tried to switch to invalid structure-bsp %d", structure_bsp_index);
	}

	return;
}

void main_skip(
	short ticks)
{
	if (ticks <= MAXIMUM_SKIP_TICKS)
	{
		main_globals.skip_ticks = ticks;
		main_globals.cutscene_skip = TRUE;
	}
	else
	{
		error(2, "cannot skip more than 15 frames (half a second)");
	}

	return;
}

void main_queue_map_name(
	char const *name)
{
	if (name)
	{
		csstrncpy(main_globals.queued_map_name, name, MAXIMUM_MAP_NAME_LENGTH);
		main_globals.queue_map = TRUE;
	}
	else
	{
		main_globals.queued_map_name[0] = 0;
		main_globals.queue_map = FALSE;
	}

	return;
}

static void main_queue_map_private(
	void)
{
	if (cache_files_precache_in_progress())
	{
		real progress;

		if (cache_files_precache_map_status(&progress) == 1)
		{
			cache_files_precache_map_end();
		}
	}

	if (!cache_files_precache_in_progress())
	{
		cache_files_precache_map_begin(main_globals.queued_map_name, FALSE);
		main_globals.queue_map = FALSE;
	}

	return;
}

void main_goto_main_menu(
	void)
{
	main_globals.switch_to_structure_bsp_index = NONE;
	main_globals.save_map = FALSE;
	main_globals.want_to_be_at_main_menu = TRUE;

	return;
}

void main_menu_precache_resources(
	void)
{
	struct scenario *scenario = global_scenario_get();

	if (scenario)
	{
		match_assert(THIS_FILE, 1123, scenario->type==_scenario_type_main_menu);

		predicted_resources_precache(&scenario->predicted_ui_resources);
	}

	return;
}

void main_menu_unload(
	void)
{
	ui_stop_main_menu_music();
	main_menu_active(FALSE);
	main_globals.main_menu_scenario_loaded = FALSE;

	return;
}

void main_menu_ensure_player_queues_exist(
	void)
{
	update_server_delete();
	update_server_new();
	update_server_start();

	return;
}

long main_menu_fade_active(
	void)
{
	return main_globals.map_change_load_timer != 0;
}

void main_menu_switch_to_single_player(
	void)
{
	main_globals.change_map = TRUE;

	return;
}

void main_set_game_connection_to_film_playback(
	void)
{
	main_globals.film_playback = TRUE;

	return;
}

short main_get_solo_level_from_name(
	char const *name)
{
	char current_map[128] = "";
	short level;

	csstrncpy(current_map, name, sizeof(current_map) - 1);
	current_map[sizeof(current_map) - 1] = 0;
	strlwr(current_map);

	if (strstr(current_map, "a10"))
	{
		level = 0;
	}
	else if (strstr(current_map, "a30"))
	{
		level = 1;
	}
	else if (strstr(current_map, "a50"))
	{
		level = 2;
	}
	else if (strstr(current_map, "b30"))
	{
		level = 3;
	}
	else if (strstr(current_map, "b40"))
	{
		level = 4;
	}
	else if (strstr(current_map, "c10"))
	{
		level = 5;
	}
	else if (strstr(current_map, "c20"))
	{
		level = 6;
	}
	else if (strstr(current_map, "c40"))
	{
		level = 7;
	}
	else if (strstr(current_map, "d20"))
	{
		level = 8;
	}
	else if (strstr(current_map, "d40"))
	{
		level = 9;
	}
	else
	{
		level = NONE;
	}

	return level;
}

short main_get_current_solo_level(
	void)
{
	return main_get_solo_level_from_name(main_globals.map_name);
}

char const *main_get_solo_level_name(
	short level)
{
	char const *result = NULL;

	if (level >= 0 && level < NUMBEROF(solo_level_names))
	{
		result = solo_level_names[level];
	}

	return result;
}

void main_run_demos(
	void)
{
	main_globals.run_xdemos = TRUE;

	return;
}

static void compute_subframe_counts(
	long num_players,
	long *horizontal_count,
	long *vertical_count)
{
	long horizontal = 1;
	long vertical = 1;
	boolean prefer_wide = TRUE;

	match_assert(THIS_FILE, 1291, num_players>0);

	while (horizontal * vertical < num_players)
	{
		boolean widen = prefer_wide ? horizontal < vertical : horizontal <= vertical;

		if (widen)
		{
			horizontal++;
		}
		else
		{
			horizontal = 1;
			vertical++;
		}
	}

	*horizontal_count = horizontal;
	*vertical_count = vertical;

	return;
}

void compute_window_bounds(
	long player_index,
	long num_players,
	rectangle2d *viewport_bounds,
	rectangle2d *window_bounds)
{
	boolean double_wide;
	short horizontal_separation;
	short vertical_separation;
	long horizontal_count;
	long vertical_count;
	long horizontal_index;
	long vertical_index;
	long sub_width;
	long sub_height;

	match_assert(THIS_FILE, 1342, player_index<num_players);

	double_wide = FALSE;
	horizontal_separation = num_players > 1 ? 4 : 0;
	vertical_separation = num_players > 1 ? 4 : 0;
	compute_subframe_counts(num_players, &horizontal_count, &vertical_count);

	if (horizontal_count * vertical_count > num_players)
	{
		if (player_index == 0)
		{
			double_wide = TRUE;
		}
		else
		{
			player_index++;
		}
	}

	vertical_index = player_index / horizontal_count;
	horizontal_index = player_index - vertical_index * horizontal_count;

	match_assert(THIS_FILE, 1373, vertical_index>=0 && vertical_index<vertical_count);
	match_assert(THIS_FILE, 1374, horizontal_index>=0 && horizontal_index<horizontal_count);

	sub_height = (rasterizer_globals.frame_bounds.y1 - rasterizer_globals.frame_bounds.y0) / vertical_count;
	sub_width = (rasterizer_globals.frame_bounds.x1 - rasterizer_globals.frame_bounds.x0) / horizontal_count;

	sub_width *= double_wide ? 2 : 1;

	window_bounds->x0 = rasterizer_globals.frame_bounds.x0 + sub_width * horizontal_index;
	window_bounds->x1 = rasterizer_globals.frame_bounds.x0 + (horizontal_index + 1) * sub_width;
	window_bounds->y0 = rasterizer_globals.frame_bounds.y0 + sub_height * vertical_index;
	window_bounds->y1 = rasterizer_globals.frame_bounds.y0 + (vertical_index + 1) * sub_height;

	*viewport_bounds = *window_bounds;

	window_bounds->x0 += horizontal_separation * horizontal_index;
	window_bounds->x1 -= horizontal_separation * (horizontal_index == 0);
	window_bounds->y0 += vertical_separation * vertical_index;
	window_bounds->y1 -= vertical_separation * (vertical_index == 0);

	if (horizontal_index == 0)
	{
		viewport_bounds->x0 = rasterizer_globals.screen_bounds.x0;
	}
	if (horizontal_index + (double_wide ? 1 : 0) + 1 == horizontal_count)
	{
		viewport_bounds->x1 = rasterizer_globals.screen_bounds.x1;
	}
	if (vertical_index == 0)
	{
		viewport_bounds->y0 = rasterizer_globals.screen_bounds.y0;
	}
	if (vertical_index + 1 == vertical_count)
	{
		viewport_bounds->y1 = rasterizer_globals.screen_bounds.y1;
	}

	return;
}

short main_get_window_count(
	void)
{
	long window_count;

	if (game_engine_force_single_screen())
	{
		window_count = 1;
	}
	else if (cinematic_in_progress())
	{
		window_count = 1;
	}
	else
	{
		window_count = PIN(local_player_count(), 1, MAXIMUM_LOCAL_PLAYERS);
	}

	return (short)window_count;
}

static void main_new_map(
	struct game_options *options)
{
	input_flush();

	if (game_load(options))
	{
		game_initialize_for_new_map();
	}
	else
	{
		error(0, "game_load() failed.");
	}

	if (!errors_handle())
	{
		create_local_players();
		game_time_start();
	}
	else
	{
		error(0, "main_new_map() failed.");
	}

	game_initial_pulse();

	main_globals.switch_to_structure_bsp_index = NONE;
	main_globals.reset_map = FALSE;
	main_globals.change_map = FALSE;
	main_globals.revert_map = FALSE;
	main_globals.skip_cinematic = FALSE;
	main_globals.save_map = FALSE;
	main_globals.won_map = FALSE;
	main_globals.lost_map = FALSE;
	main_globals.respawn = FALSE;
	main_globals.save_core = FALSE;
	main_globals.load_core = main_globals.load_core_at_startup;
	main_globals.load_core_at_startup = FALSE;

	game_state_try_and_load_from_persistent_storage();
	ui_widgets_disable_pause_game(30);

	return;
}

static void main_change_map_name(
	void)
{
	if (main_globals.main_menu_scenario_loaded == TRUE)
	{
		if (!main_globals.map_change_load_timer)
		{
			if (ui_main_menu_music_active() == TRUE)
			{
				main_globals.map_change_load_timer = main_globals.last_time_msec + 1000;
				main_screen_shell_begin_fade(1000);
				ui_widgets_inhibit_processing(TRUE);
				ui_widgets_set_fade_value(0.0f);
			}
		}
		else
		{
			ui_widgets_set_fade_value(1.0f - (main_globals.map_change_load_timer - main_globals.last_time_msec) * 0.001f);
		}
	}
	else
	{
		main_globals.map_change_load_timer = 0;
	}

	if (main_globals.last_time_msec >= main_globals.map_change_load_timer)
	{
		ui_widgets_set_fade_value(-1.0f);
		main_menu_unload();
		ui_widgets_inhibit_processing(FALSE);

		if (game_in_progress() && game_connection() == _game_connection_local)
		{
			struct game_options options;
			short i;

			game_options_new(&options);
			csstrncpy(options.map_name, main_globals.map_name, MAXIMUM_MAP_NAME_LENGTH);
			options.map_name[MAXIMUM_MAP_NAME_LENGTH] = 0;
			options.difficulty = global_difficulty_level;

			game_dispose_from_old_map();
			game_precache_new_map(options.map_name, TRUE);
			game_unload();
			main_new_map(&options);

			for (i = 0; i < player_spawn_count; i++)
			{
				player_profile_save_last_level_played(i);
			}
		}

		main_globals.map_change_load_timer = 0;
	}

	return;
}

static void main_revert_map_private(
	void)
{
	game_state_revert();
	ui_widgets_disable_pause_game(30);
	main_globals.revert_map = FALSE;

	return;
}

static void main_skip_cinematic_private(
	void)
{
	if (cinematic_can_be_skipped())
	{
		main_revert_map_private();
	}

	main_globals.skip_cinematic = FALSE;

	return;
}

static void main_skip_private(
	void)
{
	if (main_globals.skip_ticks && cinematic_in_progress())
	{
		real speed = game_time_get_speed();

		game_time_set_speed(1.0f);

		while (main_globals.skip_ticks-- > 0)
		{
			game_time_update(SECONDS_PER_TICK);
		}

		game_time_set_speed(speed);
	}
	else
	{
		error(2, "manual skipping doesn't work outside of cinemtatic start/stop...");
	}

	main_globals.skip_ticks = 0;
	main_globals.cutscene_skip = FALSE;

	return;
}

static void main_saving_map_private(
	void)
{
	game_state_save();
	hud_autosave(FALSE);
	main_globals.saving_map = FALSE;

	return;
}

static void main_save_map_private(
	void)
{
	if (!game_time_get_paused())
	{
		boolean save = FALSE;

		if (main_globals.save_map_safely)
		{
			if (main_globals.ticks_unable_to_save++ >= 240 && main_globals.save_map_timeout)
			{
				if (debug_game_save)
				{
					console_printf(FALSE, "gave up trying to save");
				}

				main_globals.save_map = FALSE;
			}
			else if (main_globals.ticks_until_next_save_check-- <= 0)
			{
				if (game_safe_to_save())
				{
					if (main_globals.safe_intervals++ >= 3)
					{
						save = TRUE;
					}
				}
				else
				{
					main_globals.safe_intervals = 0;
				}

				main_globals.ticks_until_next_save_check = 10;
			}
		}
		else
		{
			if (debug_game_save)
			{
				console_printf(FALSE, "unsafe save");
			}

			save = TRUE;
		}

		if (save)
		{
			hud_autosave(TRUE);
			main_globals.saving_map = TRUE;
			main_globals.save_map = FALSE;
		}
	}

	return;
}

static void main_switch_to_structure_bsp_private(
	void)
{
	scenario_switch_structure_bsp(main_globals.switch_to_structure_bsp_index);
	main_globals.switch_to_structure_bsp_index = NONE;
	hud_load(FALSE);

	return;
}

static void main_lost_map_private(
	void)
{
	if (!game_time_get_paused() && main_globals.loss_timer++ > 90)
	{
		main_globals.lost_map = FALSE;
		main_globals.loss_timer = 0;
		game_state_revert();
	}

	return;
}

static void main_respawn_private(
	void)
{
	if (!game_time_get_paused() && !cinematic_in_progress() && main_globals.respawn_timer++ > 90 && players_respawn_coop())
	{
		main_globals.respawn = FALSE;
		main_globals.respawn_timer = 0;
	}

	return;
}

static void main_won_map_private(
	void)
{
	short level;
	short i;

	main_globals.want_to_be_at_main_menu = TRUE;
	main_globals.won_map = FALSE;

	level = main_get_solo_level_from_name(main_globals.map_name) + 1;

	if (level >= NUMBER_OF_SOLO_LEVELS)
	{
		level = NONE;
	}

	for (i = 0; i < player_spawn_count; i++)
	{
		player_profile_save_level_completed(i);
	}

	ui_set_next_level(level);

	return;
}

static void main_load_core_private(
	void)
{
	game_state_load_core(main_globals.core_name);
	main_globals.load_core = FALSE;

	return;
}

static void main_save_core_private(
	void)
{
	game_state_save_core(main_globals.core_name);
	main_globals.save_core = FALSE;

	return;
}

static void main_reset_map_private(
	void)
{
	if (!game_time_get_paused())
	{
		scenario_switch_structure_bsp(0);
		game_dispose_from_old_map();
		input_flush();
		game_initialize_for_new_map();
		create_local_players();
		game_time_start();
		game_initial_pulse();
		ui_widgets_disable_pause_game(30);
		main_globals.reset_map = FALSE;
	}

	return;
}

static void main_run_demos_private(
	void)
{
	main_globals.run_xdemos = FALSE;
	xbox_demos_launch();

	return;
}

static void main_frame_rate_debug(
	void)
{
	static real frame_times[NUMBER_OF_FRAME_TIMES];
	static word slow_frame_flags;
	static char frame_time_index;
	static boolean dumped;
	static char fast_frame_count;
	static boolean initialized;

	if (initialized && !debug_frame_rate)
	{
		initialized = FALSE;
		csmemset(frame_times, 0, sizeof(frame_times));
		slow_frame_flags = 0;
		frame_time_index = 0;
		dumped = FALSE;
		fast_frame_count = 0;
		initialized = FALSE;
	}

	if (debug_frame_rate)
	{
		frame_times[frame_time_index] = main_globals.seconds_elapsed;
		SET_FLAG(slow_frame_flags, frame_time_index, main_globals.seconds_elapsed > 36 * 0.001);
		frame_time_index = (char)(frame_time_index + 1) % NUMBER_OF_FRAME_TIMES;
		initialized = TRUE;

		if (dumped)
		{
			if (frame_time_index == 0)
			{
				if (!slow_frame_flags)
				{
					if (++fast_frame_count >= 60)
					{
						fast_frame_count = 0;
						dumped = FALSE;
					}
				}
				else
				{
					fast_frame_count = 0;
				}
			}
		}
		else if (slow_frame_flags == MASK(NUMBER_OF_FRAME_TIMES))
		{
			char const *map_name = tag_name_strip_path(tag_get_name(global_scenario_index));
			char core_name[256];
			char file_name[MAX_PATH];
			SYSTEMTIME time;
			FILE *file;

			GetSystemTime(&time);
			sprintf(core_name, "%s_slow_%d_%d_%d_%d_%d_%d.bin", map_name, time.wMonth, time.wDay, time.wYear, time.wHour, time.wMinute, time.wSecond);
			game_state_save_core(core_name);

			sprintf(file_name, "d:\\%s_init.txt", map_name);
			file = fopen(file_name, "r");

			if (!file)
			{
				file = fopen(file_name, "wt");
				fprintf(file, "map_name %s\n", map_name);
			}
			else
			{
				fclose(file);
				file = fopen(file_name, "a+t");
			}

			fprintf(file, ";core_load_name_at_startup %s\n", core_name);
			fflush(file);
			fclose(file);

			dumped = TRUE;
		}
	}

	return;
}

static void main_exit(
	void)
{
	switch (game_connection())
	{
	case _game_connection_network_client:
		dispose_global_network_game_client();
		break;

	case _game_connection_network_server:
		dispose_global_network_game_client();
		dispose_global_network_game_server();
		break;
	}

	game_dispose_from_old_map();
	game_dispose();
	debug_keys_dispose();
	console_dispose();

	return;
}

static void main_reset_time(
	void)
{
	main_globals.last_time_msec = system_milliseconds();
	main_globals.last_time_clocks = rasterizer_globals.frame_index;

	return;
}

static void main_update_time(
	void)
{
	unsigned long msec = system_milliseconds();
	__int64 last_clocks = MAX(main_globals.last_time_clocks, main_globals.presented_render_clocks);
	__int64 clocks = last_clocks;
	real seconds_elapsed;

	if (rasterizer_globals.use_rasterizer_frame_rate_throttle)
	{
#ifdef DEBUG
		csstrcpy(main_globals.timing_string, "");
#endif

		if (global_frame_rate_throttle && rasterizer_globals.refresh_rate >= 0)
		{
			short best;

			main_globals.target_frame_rate = 60 / (rasterizer_globals.refresh_rate ? rasterizer_globals.refresh_rate : DEFAULT_REFRESH_RATE);

			if (rasterizer_globals.use_rasterizer_frame_rate_stabilization)
			{
				short elapsed = game_time_get_elapsed();
				__int64 now;
				short i;

#ifdef DEBUG
				_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string),
					"last%6I64d init%6I64d achv%6I64d pres%6I64d g%d cur%d... ",
					main_globals.last_time_clocks, main_globals.initial_render_clocks, main_globals.achieved_render_clocks, main_globals.presented_render_clocks,
					elapsed, main_globals.current_frame_rate);
#endif

				best = NUMBER_OF_THROTTLE_HISTORY_ENTRIES - 1;
				now = (short)last_clocks;

				for (i = NUMBER_OF_THROTTLE_HISTORY_ENTRIES - 1; i > 0; i--)
				{
					boolean ignore = FALSE;
					short shown = MIN(99, main_globals.throttle_failures[i]);
					long age = MIN(99, now - main_globals.throttle_failure_clocks[i]);
					short half = (i + 1) / 2;

					if ((short)((main_globals.current_frame_rate + 1) / 2) > half
						&& (short)(main_globals.current_frame_rate / 2) <= half
						&& elapsed > half)
					{
						ignore = TRUE;
					}

					if (main_globals.achieved_render_clocks > main_globals.initial_render_clocks + i)
					{
						if (!ignore)
						{
							main_globals.throttle_failures[i]++;
							main_globals.throttle_failure_clocks[i] = last_clocks;
						}

#ifdef DEBUG
						_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string),
							"(%s%2d) ", ignore ? "ignor" : "fail ", (short)shown);
#endif
					}
					else if (last_clocks >= main_globals.throttle_failure_clocks[i] + 15)
					{
						main_globals.throttle_failures[i] = 0;
#ifdef DEBUG
						_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string),
							"(ok   %2d) ", (short)age);
#endif
					}
					else
					{
#ifdef DEBUG
						_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string),
							"(%s%2d/%2d) ", main_globals.throttle_failures[i] >= 4 ? "dn" : "wt", (short)shown, (short)age);
#endif
					}

					if (i >= main_globals.target_frame_rate && main_globals.throttle_failures[i] < 4)
					{
						best = i;
					}
				}

#ifdef DEBUG
				{
					short rate = !best ? 999 : 60 / best;

					if (best > main_globals.current_frame_rate)
					{
						_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string), " FAILDOWN %d", rate);
					}
					else if (best < main_globals.current_frame_rate)
					{
						_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string), " RESTORE  %d", rate);
					}
					else
					{
						_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string), " MAINTAIN %d", rate);
					}
				}
#endif

#ifdef DEBUG
				_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string),
					" des %d targ%6I64d", best, last_clocks + best);
#endif

			}
			else
			{
				best = main_globals.target_frame_rate;
			}

			main_globals.current_frame_rate = best;
			clocks = last_clocks + best;
		}
	}
	else
	{
		long milliseconds = msec - main_globals.last_time_msec;

		main_globals.frame_rate_lapsed = FALSE;

		if (milliseconds < 33)
		{
			profile_idle_start();

			if (global_frame_rate_throttle)
			{
				Sleep(33 - milliseconds);
			}

			profile_idle_end();
		}
		else
		{
			profile_lapsed_msec(milliseconds - 33);
		}
	}

	msec = system_milliseconds();
	clocks = MAX(rasterizer_globals.frame_index, clocks);

	if (rasterizer_globals.use_rasterizer_frame_rate_throttle)
	{
		seconds_elapsed = (real)(clocks - main_globals.last_time_clocks) * (1.0f / 60);
	}
	else
	{
		seconds_elapsed = (msec - main_globals.last_time_msec) * 0.001f;
	}

	if (main_globals.movie)
	{
		seconds_elapsed = main_globals.recording_dt;
	}
	else
	{
		seconds_elapsed = PIN(seconds_elapsed, 0.0f, 1.0f);

		if (game_connection() == _game_connection_local)
		{
			if (debug_force_frame_rate_update)
			{
				seconds_elapsed = CEILING(seconds_elapsed, 1.0f / 30);
			}
			else
			{
				seconds_elapsed = CEILING(seconds_elapsed, 1.0f / 15);
			}
		}
	}

	main_globals.last_time_msec = msec;
	main_globals.last_time_clocks = clocks;
	main_globals.seconds_elapsed = seconds_elapsed;
	profile_seconds_elapsed(seconds_elapsed);
	main_globals.initial_render_clocks = rasterizer_globals.frame_index;

	return;
}

void main_rasterizer_throttle(
	void)
{
#ifdef DEBUG
	__int64 start = rasterizer_globals.frame_index;
	boolean waited = FALSE;
	boolean synchronized;
	char const *message;
	__int64 value;
#endif
	short lapsed;

	main_globals.achieved_render_clocks = rasterizer_globals.frame_index + 1;

	if (global_frame_rate_throttle && rasterizer_globals.use_rasterizer_frame_rate_throttle)
	{
		__int64 limit = main_globals.last_time_clocks - 1;

		if (rasterizer_globals.frame_index < limit)
		{
#ifdef DEBUG
			unsigned long timeout = system_milliseconds();
#endif
			boolean precaching = cache_files_precache_in_progress();

#ifdef DEBUG
			waited = TRUE;
			profile_idle_start();

#endif
			while (rasterizer_globals.frame_index < limit)
			{
				if (precaching)
				{
					Sleep(1);
				}

#ifdef DEBUG

				if (system_milliseconds() > timeout + 1000)
				{
					console_warning("stuck waiting for VBLANK callback! disabling rasterizer framerate control");
					rasterizer_globals.use_rasterizer_frame_rate_throttle = FALSE;
					break;
				}
#endif
			}

			profile_idle_end();
		}
	}

	main_globals.presented_render_clocks = rasterizer_globals.frame_index + 1;
#ifdef DEBUG
	synchronized = main_globals.current_frame_rate == main_globals.target_frame_rate;
#endif
	lapsed = (short)PIN(main_globals.presented_render_clocks - main_globals.last_time_clocks, 0, SHORT_MAX);

#ifdef DEBUG
	if (waited)
	{
		value = rasterizer_globals.frame_index - start;
		message = "THROTTLE";
	}
	else
	{
		value = lapsed;
		message = !lapsed ? "SYNCED  " : "LAPSED  ";
	}

#ifdef DEBUG
	_snprintf(main_globals.timing_string + csstrlen(main_globals.timing_string), TIMING_STRING_LENGTH - csstrlen(main_globals.timing_string),
		"%6I64d(targ%6I64d %s%2d)", start, main_globals.last_time_clocks, message, value);
#endif
#endif

	if (main_globals.current_frame_rate > 0 && !lapsed)
	{
		main_globals.frame_rate_lapsed = TRUE;
	}
	else
	{
		main_globals.frame_rate_lapsed = FALSE;
	}

	profile_lapsed_frames(lapsed, synchronized, main_globals.timing_string);

	return;
}

static void screenshot_record(
	struct file_reference *file,
	struct bitmap_data *bitmap)
{
	char const *message = tiff_export(file, bitmap);

	if (message)
	{
		error(2, message);
	}

	return;
}

long main_taking_screenshot(
	void)
{
	return global_screenshot_count > 0 || main_globals.movie;
}

void main_movie_start(
	real frame_rate)
{
	match_assert(THIS_FILE, 2647, main_globals.movie==NULL);

	main_globals.movie = bitmap_2d_new(640, 480, 0, 10);

	if (main_globals.movie)
	{
		directory_create_or_delete_contents("movie");
		main_globals.recording_frame_index = 0;

		if (frame_rate > 0.0001f)
		{
			main_globals.recording_dt = 1.0f / frame_rate;
		}
		else
		{
			main_globals.recording_dt = SECONDS_PER_TICK;
		}

		game_time_set_speed(1.0f);
	}

	return;
}

void main_movie_stop(
	void)
{
	if (main_globals.movie)
	{
		bitmap_delete(main_globals.movie);
		main_globals.movie = NULL;
	}

	return;
}

void main_stop_time(
	void)
{
	main_globals.time_running = FALSE;
	main_globals.restart_time = FALSE;

	return;
}

void main_start_time(
	void)
{
	main_globals.restart_time = TRUE;

	return;
}

void main_crash(
	char const *string)
{
	*(char const **)NULL = "chucky was here!  NULL belongs to me!!!!!";

	return;
}

void main_print_version(
	void)
{
	console_printf(FALSE, BUILD_DESCRIPTION " " BUILD_TIME);

	return;
}

void __cdecl main_vertical_blank_interrupt_handler(
	void const *data)
{
	rasterizer_globals.frame_index++;

	if (!main_globals.flip_count)
	{
		rasterizer_globals.flip_index = rasterizer_globals.frame_index;
	}
	else if (*main_globals.flip_count != rasterizer_globals.last_flip_count)
	{
		main_globals.vblank_deltas[main_globals.vblank_delta_index] = (word)rasterizer_globals.frame_index - (word)rasterizer_globals.flip_index;
		main_globals.vblank_delta_index = (main_globals.vblank_delta_index + 1) % NUMBER_OF_VBLANK_DELTAS;
		rasterizer_globals.flip_index = rasterizer_globals.frame_index;
		rasterizer_globals.last_flip_count = *main_globals.flip_count;
	}

	input_vertical_blank_interrupt();

	return;
}

void main_save_current_solo_map(
	char const *name)
{
	if ((short)main_get_solo_level_from_name(name) != NONE)
	{
		FILE *file = fopen(LAST_SOLO_MAP_FILE_NAME, "w");

		if (file)
		{
			fwrite(name, 1, csstrlen(name) + 1, file);
			fclose(file);
		}
		else
		{
			error(2, "Couldn't create a file to write the current solo map to");
		}
	}

	return;
}

void main_load_last_solo_map(
	void)
{
	if (main_globals.load_last_solo_level && !bink_playback_active())
	{
		char name[256];
		boolean valid = FALSE;
		FILE *file = fopen(LAST_SOLO_MAP_FILE_NAME, "r");

		if (file)
		{
			long count = fread(name, 1, sizeof(name) - 1, file);

			fclose(file);
			name[CEILING(count, (long)sizeof(name) - 1)] = 0;
			valid = (short)main_get_solo_level_from_name(name) != NONE;
		}

		if (file && valid)
		{
			main_set_map_name(name);
		}
		else
		{
			main_set_map_name(solo_level_names[0]);
		}
		main_globals.change_map = FALSE;
		main_globals.load_last_solo_level = FALSE;
	}

	return;
}

void main_save_map_no_timeout(
	void)
{
	if (!main_globals.save_map || main_globals.save_map_timeout)
	{
		main_globals.save_map = TRUE;
		main_globals.save_map_safely = TRUE;
		main_globals.ticks_until_next_save_check = 0;
		main_globals.ticks_unable_to_save = 0;
		main_globals.safe_intervals = 0;
	}

	main_globals.save_map_timeout = FALSE;

	return;
}

void main_load_ui_scenario(
	boolean precache_resources)
{
	struct game_options options;

	game_precache_new_map(MAIN_MENU_MAP_NAME, TRUE);

	match_assert(THIS_FILE, 1082, !main_globals.main_menu_scenario_loaded);

	game_options_new(&options);
	csstrncpy(options.map_name, MAIN_MENU_MAP_NAME, MAXIMUM_MAP_NAME_LENGTH);
	options.map_name[MAXIMUM_MAP_NAME_LENGTH] = 0;

	game_precache_new_map(options.map_name, TRUE);
	game_dispose_from_old_map();
	game_unload();
	game_engine_dispose();
	game_set_game_variant(NULL);

	main_globals.main_menu_scenario_loaded = TRUE;
	main_new_map(&options);

	director_script_camera(TRUE);
	scripted_camera_set(0, 0, NONE);
	main_menu_active(TRUE);
	main_globals.load_last_solo_level = TRUE;

	if (precache_resources)
	{
		main_menu_precache_resources();
	}

	return;
}

void main_menu_load(
	void)
{
	if (!main_globals.main_menu_scenario_loaded)
	{
		main_load_ui_scenario(FALSE);
	}

	main_screen_shell_load();
	main_menu_precache_resources();
	main_menu_ensure_player_queues_exist();
	game_time_dispose_from_old_map();
	game_time_initialize_for_new_map();
	game_time_start();
	main_globals.want_to_be_at_main_menu = FALSE;

	return;
}

void main_roll_credits(
	void)
{
	error(2, "congratulations, you won the game!");
	main_menu_load();
	game_end_credits_start();

	return;
}

void main_pregame_render(
	void)
{
	static struct render_window window;
	real_point3d camera_position;
	real_vector3d forward;
	real_vector3d up;

	collision_log_continue_period(1);
	sound_render();

	window.local_player_index = NONE;
	window.console_window = TRUE;
	camera_position.x = 0.0f;
	camera_position.y = 0.0f;
	camera_position.z = 0.0f;
	forward.i = 0.0f;
	forward.j = 0.0f;
	forward.k = 1.0f;
	up.i = 0.0f;
	up.j = 1.0f;
	up.k = 0.0f;
	window.rasterizer_camera.position = camera_position;
	window.rasterizer_camera.forward = forward;
	window.rasterizer_camera.up = up;

	window.rasterizer_camera.mirrored = FALSE;
	window.rasterizer_camera.vertical_field_of_view = (real)atan2(render_camera_get_adjusted_field_of_view_tangent(1.3962634f) * 0.75f, 1.0) * 2.0f;
	compute_window_bounds(0, 1, &window.rasterizer_camera.viewport_bounds, &window.rasterizer_camera.window_bounds);
	window.rasterizer_camera.z_near = 0.01f;
	window.rasterizer_camera.z_far = 1.0f;
	window.render_camera = window.rasterizer_camera;

	render_frame_pregame(&window, main_globals.movie);
	collision_log_end_period();

	return;
}

void set_window_camera_values(
	struct render_window *window,
	struct observer_result const *observer)
{
	if (observer)
	{
		window->rasterizer_camera.position = observer->position;
		window->rasterizer_camera.forward = observer->forward;
		window->rasterizer_camera.up = observer->up;
		window->rasterizer_camera.vertical_field_of_view = (real)atan2(render_camera_get_adjusted_field_of_view_tangent(observer->field_of_view) * 0.75f, 1.0) * 2.0f;

		if (window->local_player_index != NONE
			&& !console_is_active()
			&& !game_time_get_paused()
			&& director_get_perspective(window->local_player_index) != 3)
		{
			real_matrix4x3 effect_matrix;
			real_matrix4x3 matrix;

			player_effect_get_camera_effect_matrix(window->local_player_index, &effect_matrix);
			matrix4x3_from_point_and_vectors(&matrix, &observer->position, &observer->forward, &observer->up);
			matrix4x3_multiply(&matrix, &effect_matrix, &matrix);
			matrix4x3_to_point_and_vectors(&matrix, &window->rasterizer_camera.position, &window->rasterizer_camera.forward, &window->rasterizer_camera.up);
		}
	}
	else
	{
		window->rasterizer_camera.position = *global_origin3d;
		window->rasterizer_camera.forward = *global_forward3d;
		window->rasterizer_camera.up = *global_up3d;
		window->rasterizer_camera.vertical_field_of_view = (real)atan2(render_camera_get_adjusted_field_of_view_tangent(1.3962634f) * 0.75f, 1.0) * 2.0f;
	}

	window->rasterizer_camera.mirrored = FALSE;
	window->rasterizer_camera.z_near = rasterizer_globals.z_near;
	window->rasterizer_camera.z_far = rasterizer_globals.z_far;

	if (!debug_render_freeze)
	{
		window->render_camera = window->rasterizer_camera;
	}

	return;
}

void main_present_frame(
	void)
{
	render_frame_present(0, main_globals.movie);

	if (global_screenshot_count <= 0 && main_globals.movie)
	{
		char file_name[512];
		struct file_reference file;

		_snprintf(file_name, sizeof(file_name), "movie\\frame%06d.tga", main_globals.recording_frame_index++);
		file_reference_create_from_path(&file, file_name, FALSE);
		screenshot_record(&file, main_globals.movie);
	}

	return;
}

static void main_setup_connection(
	void)
{
	if (main_globals.film_playback)
	{
		main_globals.want_to_be_at_main_menu = FALSE;
		game_connection_set(_game_connection_film_playback);
		error(2, "error opening saved film");
		main_globals.want_to_be_at_main_menu = TRUE;
	}

	if (main_globals.want_to_be_at_main_menu)
	{
		main_menu_load();
	}
	else
	{
		struct game_options options;

		game_connection_set(_game_connection_local);
		game_options_new(&options);
		csstrncpy(options.map_name, main_globals.map_name, MAXIMUM_MAP_NAME_LENGTH);
		options.map_name[MAXIMUM_MAP_NAME_LENGTH] = 0;
		options.difficulty = global_difficulty_level;

		game_precache_new_map(options.map_name, TRUE);
		game_dispose_from_old_map();
		main_new_map(&options);
	}

	return;
}

static void main_initialize_time(
	void)
{
	main_globals.last_time_msec = system_milliseconds();
	main_globals.last_time_clocks = 0;
	rasterizer_set_vblank_callback(main_vertical_blank_interrupt_handler);
	main_globals.vblank_delta_index = 0;
	csmemset(main_globals.vblank_deltas, 0, sizeof(main_globals.vblank_deltas));
	main_globals.flip_count = d3d_find_flipcount();

	return;
}

static void screenshot_render(
	struct render_window *window)
{
	long width;
	long height;
	struct bitmap_data *bitmap;

	global_screenshot_size = PIN(global_screenshot_size, 1, 3);

	width = rasterizer_globals.screen_bounds.x1 - rasterizer_globals.screen_bounds.x0;
	height = rasterizer_globals.screen_bounds.y1 - rasterizer_globals.screen_bounds.y0;

	bitmap = bitmap_2d_new(global_screenshot_size * width, global_screenshot_size * height, 0, 10);

	if (bitmap && bitmap->base_address)
	{
		point2d screenshot_index;
		point2d screenshot_page_index;

		console_printf(TRUE, "");
		console_close();

		for (screenshot_page_index.y = 0; screenshot_page_index.y < global_screenshot_count; screenshot_page_index.y++)
		{
			for (screenshot_page_index.x = 0; screenshot_page_index.x < global_screenshot_count; screenshot_page_index.x++)
			{
				char file_name[512];
				struct file_reference file;

				for (screenshot_index.y = 0; screenshot_index.y < global_screenshot_size; screenshot_index.y++)
				{
					for (screenshot_index.x = 0; screenshot_index.x < global_screenshot_size; screenshot_index.x++)
					{
						if (global_screenshot_count <= 1 && global_screenshot_size <= 1)
						{
							render_frame(window, 1, NULL, NULL, bitmap, 0.0f);
							render_frame_present(0, bitmap);
						}
						else
						{
							render_frame(window, 1, &screenshot_page_index, &screenshot_index, bitmap, 0.0f);
							render_frame_present((long)&screenshot_index, bitmap);
						}
					}
				}

				sprintf(file_name, "%dscreenshot%d%d.tif", main_globals.screenshot_identifier, screenshot_page_index.y, screenshot_page_index.x);
				file_reference_create_from_path(&file, file_name, FALSE);
				screenshot_record(&file, bitmap);
			}
		}

		main_globals.screenshot_identifier++;
		bitmap_delete(bitmap);
	}

	global_screenshot_count = 0;

	return;
}

void main_framerate_render(
	void)
{
	if (display_framerate)
	{
		long font_index = hud_globals->messaging.single_player_font.index;

		if (font_index != NONE)
		{
			rectangle2d bounds = render.camera.window_bounds;
			short frame_rate = fast_ftol(1.0f / MAX(main_globals.seconds_elapsed, 0.01f));
			char string[4];

			if (main_globals.frame_rate_lapsed)
			{
				frame_rate = 60 / main_globals.current_frame_rate;
			}

			_snprintf(string, 3, "%d", frame_rate);
			string[3] = 0;

			bounds.x0 = bounds.x1 - 50;
			bounds.y0 = bounds.y1 - 50;

			draw_string_set_format(NONE, 0, 0);
			draw_string_set_color(frame_rate >= 30 ? global_real_argb_green : global_real_argb_red);
			draw_string_set_font(font_index);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, string);
		}
	}

	if (display_vblank_deltas)
	{
		long font_index = hud_globals->messaging.single_player_font.index;

		if (font_index != NONE)
		{
			rectangle2d bounds = render.camera.window_bounds;
			short i;

			bounds.x0 = bounds.x1 - 50;
			bounds.y0 = bounds.y1 - 50;

			for (i = (main_globals.vblank_delta_index + NUMBER_OF_VBLANK_DELTAS - 1) % NUMBER_OF_VBLANK_DELTAS;
				i != main_globals.vblank_delta_index;
				i = (i + NUMBER_OF_VBLANK_DELTAS - 1) % NUMBER_OF_VBLANK_DELTAS)
			{
				char string[4];

				bounds.y0 -= 20;
				bounds.y1 -= 20;

				_snprintf(string, 3, "%d", main_globals.vblank_deltas[i]);
				string[3] = 0;

				draw_string_set_format(NONE, 1, 0);
				draw_string_set_font(font_index);
				draw_string_set_color(main_globals.vblank_deltas[i] == 2 ? global_real_argb_white : global_real_argb_red);
				rasterizer_draw_string(&bounds, NULL, NULL, 0, string);
			}
		}
	}

	if (display_precache_progress && cache_files_precache_in_progress())
	{
		long font_index = hud_globals->messaging.single_player_font.index;

		if (font_index != NONE)
		{
			real progress;

			if (cache_files_precache_map_status(&progress) == 0)
			{
				rectangle2d bounds = render.camera.window_bounds;
				char string[4];

				_snprintf(string, 3, "%d", (short)fast_ftol(progress * 100.0f));
				string[3] = 0;

				bounds.x0 = bounds.x1 - 50;
				bounds.y0 = bounds.y1 - 100;

				draw_string_set_format(NONE, 0, 0);
				draw_string_set_color(global_real_argb_purple);
				draw_string_set_font(font_index);
				rasterizer_draw_string(&bounds, NULL, NULL, 0, string);
			}
		}
	}

	return;
}

void halt_and_catch_fire(
	void)
{
	static boolean halted;

	if (!halted)
	{
		struct scenario *scenario = global_scenario_try_and_get();
		long font_index;
		short i;

		halted = TRUE;

		for (i = 0; i < MAXIMUM_GAMEPADS; i++)
		{
			if (input_has_gamepad(i))
			{
				input_set_gamepad_rumbler_state(i, 0, 0);
			}
		}

		font_index = scenario ? interface_get_tag_index(1) : NONE;

		if (font_index == NONE)
		{
			font_index = tag_loaded('font', "old tags\\internal system plain");
		}

		for (;;)
		{
			struct rasterizer_frame_begin_parameters frame_parameters;
			struct rasterizer_window_begin_parameters parameters;

			rasterizer_reset_state();
			csmemset(&frame_parameters, 0, sizeof(frame_parameters));
			rasterizer_frame_begin(&frame_parameters);
			rasterizer_windows_begin();

			csmemset(&parameters, 0, sizeof(parameters));
			parameters.camera.position = *global_origin3d;
			parameters.camera.forward = *global_forward3d;
			parameters.camera.up = *global_up3d;
			parameters.camera.mirrored = FALSE;
			parameters.camera.vertical_field_of_view = (real)atan2(render_camera_get_adjusted_field_of_view_tangent(1.3962634f) * 0.75f, 1.0) * 2.0f;
			parameters.camera.viewport_bounds.x0 = 0;
			parameters.camera.viewport_bounds.x1 = 640;
			parameters.camera.viewport_bounds.y0 = 0;
			parameters.camera.viewport_bounds.y1 = 480;
			parameters.camera.z_near = rasterizer_globals.z_near;
			parameters.camera.z_far = rasterizer_globals.z_far;
			render_camera_build_frustum(&parameters.camera, NULL, &parameters.frustum, TRUE);

			parameters.rasterizer_target = _rasterizer_target_render_primary;
			parameters.fog.atmospheric_color = *global_real_rgb_blue;
			parameters.fog.atmospheric_maximum_distance = 0.0f;
			parameters.fog.atmospheric_minimum_distance = 0.0f;
			parameters.fog.planar_mode = 0;

			render.camera = parameters.camera;
			rasterizer_window_begin(&parameters);

			if (font_index != NONE)
			{
				point2d cursor = {0, 0};
				rectangle2d bounds = rasterizer_globals.frame_bounds;

				draw_string_set_draw_mode(font_index, NONE, 0, 0, global_real_argb_white);
				draw_string_set_tab_stops(NULL, 0);
				draw_string_set_color(global_real_argb_white);
				rasterizer_draw_string(&bounds, NULL, &cursor, -4, BUILD_DESCRIPTION " built at: " BUILD_TIME);
				bounds.y0 = cursor.y - 1;
				rasterizer_draw_string(&bounds, NULL, &cursor, -4, error_get());
			}

			rasterizer_transparent_geometry_draw(TRUE);
			rasterizer_transparent_geometry_draw(FALSE);
			rasterizer_debug_draw();
			rasterizer_window_end();
			rasterizer_windows_end();
			rasterizer_frame_end();
			rasterizer_present(NULL, 0);
			input_update();
		}
	}

	exit(0);
}

void main_loop_of_death(
	void)
{
	for (;;)
	{
		input_frame_begin();
		input_update();
		shell_idle();
		event_manager_update();
		telnet_console_process();
		process_ui_widgets();
		main_pregame_render();
		main_rasterizer_throttle();
		main_present_frame();
		input_frame_end();
	}
}

static void main_game_render(
	double time_delta_since_tick)
{
	static struct render_window windows[MAXIMUM_LOCAL_PLAYERS + 1];
	boolean force_single_screen;
	short local_player_index;
	long player_window_count;
	long window_count;
	long i;

	lock_global_random_seed();
	collision_log_continue_period(1);
	sound_render();

	force_single_screen = game_engine_force_single_screen();
	local_player_index = NONE;
	player_window_count = PIN(local_player_count(), 1, MAXIMUM_LOCAL_PLAYERS);
	window_count = player_window_count;

	if (force_single_screen || cinematic_in_progress())
	{
		player_window_count = 1;
		window_count = 1;
	}

	for (i = 0; i < window_count; i++)
	{
		struct render_window *window = &windows[i];
		struct observer_result const *observer = NULL;

		compute_window_bounds(i, window_count, &window->rasterizer_camera.viewport_bounds, &window->rasterizer_camera.window_bounds);

		if (!force_single_screen && i < player_window_count)
		{
			if (!rasterizer_debug_options.force_all_player_views_to_default_player || local_player_index == NONE)
			{
				if (game_connection() == _game_connection_film_playback)
				{
					local_player_index = 0;
				}
				else
				{
					local_player_index = local_player_get_next(local_player_index);
				}
			}

			window->local_player_index = local_player_index;
			observer = observer_get_camera(local_player_index);
		}
		else
		{
			window->local_player_index = NONE;
		}

		set_window_camera_values(window, observer);
		window->console_window = FALSE;
	}

	{
		struct render_window *window = &windows[window_count];

		compute_window_bounds(0, 1, &window->rasterizer_camera.viewport_bounds, &window->rasterizer_camera.window_bounds);
		window->local_player_index = NONE;
		window->console_window = TRUE;
		set_window_camera_values(window, NULL);
	}

	if (global_screenshot_count <= 0)
	{
		render_frame(windows, window_count + 1, NULL, NULL, main_globals.movie, (real)time_delta_since_tick);
	}
	else
	{
		screenshot_render(windows);
	}

	collision_log_end_period();
	unlock_global_random_seed();

	return;
}

void main_loop(
	void)
{
	if (!game_in_editor())
	{
		csstrncpy(main_globals.map_name, "levels\\b30\\b30", MAXIMUM_MAP_NAME_LENGTH);
		main_globals.map_name[MAXIMUM_MAP_NAME_LENGTH] = 0;
	}

	main_globals.want_to_be_at_main_menu = !game_in_editor();
	main_globals.switch_to_structure_bsp_index = NONE;
	main_globals.time_running = TRUE;

	console_initialize();
	debug_keys_initialize();
	game_initialize();
	console_startup();
	main_setup_connection();
	main_initialize_time();

	for (;;)
	{
		if (!game_in_editor())
		{
			if (main_globals.switch_to_structure_bsp_index != NONE)
			{
				main_switch_to_structure_bsp_private();
			}
			if (main_globals.lost_map)
			{
				main_lost_map_private();
			}
			if (main_globals.won_map)
			{
				main_won_map_private();
			}
			if (main_globals.respawn)
			{
				main_respawn_private();
			}
			if (main_globals.saving_map)
			{
				main_saving_map_private();
			}
			if (main_globals.change_map)
			{
				main_change_map_name();
			}
			if (main_globals.revert_map)
			{
				main_revert_map_private();
			}
			if (main_globals.skip_cinematic)
			{
				main_skip_cinematic_private();
			}
			if (main_globals.reset_map)
			{
				main_reset_map_private();
			}
			if (main_globals.save_core)
			{
				main_save_core_private();
			}
			if (main_globals.load_core)
			{
				main_load_core_private();
			}
			if (main_globals.want_to_be_at_main_menu)
			{
				main_menu_load();
			}
			if (main_globals.load_last_solo_level)
			{
				main_load_last_solo_map();
			}
			if (main_globals.run_xdemos)
			{
				main_run_demos_private();
			}
			if (main_globals.cutscene_skip)
			{
				main_skip_private();
			}
			if (main_globals.queue_map)
			{
				main_queue_map_private();
			}
		}
		else if (main_globals.reset_map)
		{
			main_reset_map_private();
		}

		profile_frame_start();
		input_frame_begin();
		input_update();
		input_abstraction_update();
		shell_idle();
		event_manager_update();
		telnet_console_process();

		if (!shell_application_is_paused())
		{
			boolean render = TRUE;

			{
				long connection = game_connection();

				if (connection == _game_connection_network_client)
				{
					if (!network_game_client_start_frame())
					{
						display_error_when_main_menu_loaded(6);
						error(2, "the game host went down");
						network_game_abort();
					}
				}
				else if (connection == _game_connection_network_server)
				{
					if (!network_game_client_start_frame())
					{
						display_error_when_main_menu_loaded(1);
						error(2, "the game host went down");
						network_game_abort();
					}
					else if (!network_game_server_start_frame())
					{
						display_error_when_main_menu_loaded(1);
						error(2, "the game host went down");
						network_game_abort();
					}
				}
				else if (connection == _game_connection_film_playback)
				{
					error(2, "end of saved film");
					main_exit();
					return;
				}
			}

			main_update_time();
			process_ui_widgets();
			bink_playback_update();

			if ((!game_in_editor() && (input_key_is_down(_key_end) || input_key_is_down(_key_escape)))
				|| editor_should_exit())
			{
#ifdef DEBUG
				main_movie_stop();
#endif

				if (!game_engine_running())
				{
					main_reset_map();
				}
			}

			if (game_in_progress())
			{
				terminal_update();

				if (!console_update() || (long)main_globals.connection != _game_connection_local)
				{
					debug_keys_update();
					cheats_update();
					player_control_update(main_globals.time_running * main_globals.seconds_elapsed);

					switch (main_globals.connection)
					{
					case _game_connection_network_client:
					case _game_connection_network_server:
						if (!network_game_client_end_frame())
						{
							display_error_when_main_menu_loaded(1);
							network_game_abort();
						}
						break;
					}

					game_time_update(main_globals.time_running * main_globals.seconds_elapsed);

					render = main_globals.main_menu_scenario_loaded
						|| (main_globals.time_running && (game_time_get_paused() || game_time_get_elapsed() > 0 || game_time_get_speed() < 1.0f));
					render &= !(game_engine_running() && game_time_get() < 3);

					collision_log_continue_period(1);
					director_update(main_globals.time_running * main_globals.seconds_elapsed);
					observer_update(main_globals.time_running * main_globals.seconds_elapsed);
					collision_log_end_period();
					game_engine_update_non_deterministic(main_globals.time_running * main_globals.seconds_elapsed);
				}

				if (main_globals.save_map)
				{
					main_save_map_private();
				}

				if (render && !debug_no_drawing)
				{
					profile_render_start();
					main_game_render(main_globals.seconds_elapsed);
					profile_render_end();
				}
			}
			else
			{
				profile_render_start();
				main_pregame_render();
				profile_render_end();
			}

			main_rasterizer_throttle();

			if (render && !debug_no_drawing)
			{
				main_present_frame();
			}
		}

		input_frame_end();
		profile_frame_end();
		main_frame_rate_debug();

		if (main_globals.restart_time)
		{
			main_globals.restart_time = FALSE;
			main_reset_time();
			main_globals.time_running = TRUE;
		}
	}
}
