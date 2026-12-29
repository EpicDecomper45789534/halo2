#ifndef __MAIN_H__
#define __MAIN_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"

/* ---------- globals */

extern boolean debug_game_save;

/* ---------- prototypes */

real main_get_seconds_elapsed(void);
boolean gamepad_button_is_down(short button_index);
void game_connection_set(short connection);
short game_connection(void);
void main_set_map_name(char const *name);
void main_disallow_persistent_storage(void);
void main_defer_map_map_change(void);
void main_set_multiplayer_map_name(char const *name);
char const *main_get_map_name(void);
char const *main_get_multiplayer_map_name(void);
void main_set_difficulty(short difficulty);
short main_get_difficulty(void);
void main_reset_map(void);
void main_revert_map(void);
void main_skip_cinematic(void);
void main_save_map_nonsafe(void);
boolean main_saving_map(void);
void main_save_cancel(void);
void main_save_map_safe(void);
void main_won_map(void);
void main_lost_map(void);
void main_respawn(boolean immediately);
void main_save_core(void);
void main_save_core_name(char const *name);
void main_load_core(void);
void main_load_core_at_startup(void);
void main_load_core_name(char const *name);
void main_load_core_name_at_startup(char const *name);
void main_switch_structure_bsp(short structure_bsp_index);
void main_skip(short ticks);
void main_queue_map_name(char const *name);
void main_goto_main_menu(void);
void main_menu_precache_resources(void);
void main_menu_unload(void);
void main_menu_ensure_player_queues_exist(void);
long main_menu_fade_active(void);
void main_menu_switch_to_single_player(void);
void main_set_game_connection_to_film_playback(void);
long main_get_solo_level_from_name(char const *name);
short main_get_current_solo_level(void);
char const *main_get_solo_level_name(short level);
void main_run_demos(void);
void compute_window_bounds(long player_index, long player_count, rectangle2d *viewport_bounds, rectangle2d *window_bounds);
long main_get_window_count(void);
void main_rasterizer_throttle(void);
long main_taking_screenshot(void);
void main_movie_start(real frame_rate);
void main_movie_stop(void);
void main_stop_time(void);
void main_start_time(void);
void main_crash(char const *string);
void main_print_version(void);
void __cdecl main_vertical_blank_interrupt_handler(void const *data);
void main_save_current_solo_map(char const *name);
void main_load_last_solo_map(void);
void main_save_map_no_timeout(void);
void main_load_ui_scenario(boolean precache_resources);
void main_menu_load(void);
void main_roll_credits(void);
void main_pregame_render(void);
void main_present_frame(void);
void main_framerate_render(void);
void halt_and_catch_fire(void);
void main_loop_of_death(void);
void main_loop(void);

/* ---------- globals */

extern short player_spawn_count;
extern boolean global_frame_rate_throttle;
extern short global_screenshot_count;
extern short global_screenshot_size;

#endif
