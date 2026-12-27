#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#endif
#include "architect/architect_directories.h"
#include "cache/geometry_cache.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "camera/director.h"
#include "cseries/async.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "editor/editor_flags.h"
#include "editor/editor_stubs.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/debug_keys.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_screenshot.h"
#include "main/main_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "render/render.h"
#include "render/render_debug_commands.h"
#include "tag_files/files.h"
#include "units/units.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\debug_keys.cpp"

#define DEBUG_GAME_SPEED_MINOR_STEP 0.1f
#define DEBUG_GAME_SPEED_MAJOR_STEP 1.0f
#define MAXIMUM_DEBUG_GAME_SPEED 5.0f

enum
{
	_debug_key_no_modifier = 0,
	_debug_key_shift,
	_debug_key_ctrl,
	_debug_key_shift_ctrl,
	k_debug_key_modifier_count
};

enum
{
	k_maximum_screenshots = 100
};

#ifndef TAG_BUILD
/* from VSPerf.h of Visual Studio 2005's profiler */
enum
{
	PROFILE_PROCESSLEVEL = 1,
	PROFILE_CURRENTID = -1
};

extern "C" __declspec(dllimport) int __stdcall StartProfile(int level, unsigned int id);
extern "C" __declspec(dllimport) int __stdcall StopProfile(int level, unsigned int id);
#endif

/* ---------- types */

typedef void (*debug_keypress_function)(byte key_is_down);

struct debug_key
{
	char const *name;
	short key_code;
	short modifier;
	debug_keypress_function function;
	bool allow_out_of_game;
	bool allow_in_editor;
	bool toggle_variable;
	bool *variable;
};

struct s_debug_button
{
	char const *name;
	short gamepad_button;
	debug_keypress_function function;
	bool allow_out_of_game;
	bool allow_in_editor;
	bool toggle_variable;
	bool *variable;
};

/* ---------- prototypes */

void debug_key_select_this_actor(byte key_is_down);
void debug_key_select_next_encounter(byte key_is_down);
void debug_key_select_prev_encounter(byte key_is_down);
void debug_key_select_next_actor(byte key_is_down);
void debug_key_select_prev_actor(byte key_is_down);
void debug_key_render_spray(byte key_is_down);
void debug_key_profile_prev_mode(byte key_is_down);
void debug_key_profile_next_mode(byte key_is_down);
void debug_key_profile_off(byte key_is_down);
void debug_key_profile_summary(byte key_is_down);
void debug_key_profile_summary_off(byte key_is_down);
void debug_key_profile_freeze(byte key_is_down);
void debug_key_profile_reset(byte key_is_down);
void debug_key_profile_dump_frame(byte key_is_down);
void debug_key_profile_external(byte key_is_down);
void debug_key_profile_frame_external(byte key_is_down);
void debug_key_erase_all_actors(byte key_is_down);
void debug_key_rotate_units(byte key_is_down);
void debug_key_rotate_all_units(byte key_is_down);
void debug_key_ninja_rope(byte key_is_down);
void debug_key_exit_game_tutorial(byte key_is_down);
void debug_key_exit_game(byte key_is_down);
#ifdef TAG_BUILD
void debug_key_toggle_mouse_focus(byte key_is_down);
#endif
void debug_key_play_animation(byte key_is_down);
void debug_key_teleport_to_camera(byte key_is_down);
void debug_key_load_xsync_camera(byte key_is_down);
void debug_key_save_camera(byte key_is_down);
void debug_key_load_camera(byte key_is_down);
void debug_key_clear_screen(byte key_is_down);
void debug_key_toggle_pause(byte key_is_down);
void debug_key_print_screen(byte key_is_down);
void debug_button_drop_flag_at_camera(byte button_is_down);
void debug_button_drop_flag_as_projectile(byte button_is_down);
void debug_key_increment_minor(byte key_is_down);
void debug_key_decrement_minor(byte key_is_down);
void debug_key_increment_major(byte key_is_down);
void debug_key_decrement_major(byte key_is_down);

/* ---------- globals */

/* in another file; the names are guesses after the texts in the list below */
extern bool debug_memory_summary;
extern bool debug_animation_size;

debug_key global_debug_key_list[] =
{
#ifdef DEBUG
	{ "Select This Actor", _key_f1, _debug_key_no_modifier, debug_key_select_this_actor, false, true, false, NULL },
	{ "Select Prev Encounter", _key_f2, _debug_key_no_modifier, debug_key_select_prev_encounter, false, true, false, NULL },
	{ "Select Next Encounter", _key_f3, _debug_key_no_modifier, debug_key_select_next_encounter, false, true, false, NULL },
	{ "Select Next Actor", _key_f4, _debug_key_no_modifier, debug_key_select_next_actor, false, true, false, NULL },
	{ "Select Prev Actor", _key_f4, _debug_key_shift, debug_key_select_prev_actor, false, true, false, NULL },
#endif
	{ "Show Actor Spray", _key_f5, _debug_key_no_modifier, debug_key_render_spray, false, true, false, NULL },
	{ "Erase All Actors", _key_f6, _debug_key_no_modifier, debug_key_erase_all_actors, false, true, false, NULL },
	{ "Rotate Units", _key_backslash, _debug_key_no_modifier, debug_key_rotate_units, false, true, false, NULL },
	{ "Rotate All Units", _key_right_bracket, _debug_key_no_modifier, debug_key_rotate_all_units, false, true, false, NULL },
	{ "Ninja Rope", _key_left_bracket, _debug_key_no_modifier, debug_key_ninja_rope, false, true, false, NULL },
	{ "Play Animation", _key_k, _debug_key_no_modifier, debug_key_play_animation, false, true, false, NULL },
	{ "Profile Next Mode", _key_f7, _debug_key_no_modifier, debug_key_profile_next_mode, false, true, false, NULL },
	{ "Profile Prev Mode", _key_f7, _debug_key_shift, debug_key_profile_prev_mode, false, true, false, NULL },
	{ "Profile Off", _key_f7, _debug_key_ctrl, debug_key_profile_off, false, true, false, NULL },
	{ "Profile Freeze", _key_f8, _debug_key_no_modifier, debug_key_profile_freeze, false, true, false, NULL },
	{ "Profile Reset", _key_f9, _debug_key_no_modifier, debug_key_profile_reset, false, true, false, NULL },
	{ "Profile Summary", _key_f10, _debug_key_no_modifier, debug_key_profile_summary, false, true, false, NULL },
	{ "Profile Summary Off", _key_f10, _debug_key_ctrl, debug_key_profile_summary_off, false, true, false, NULL },
	{ "Profile Dump Frame", _key_f11, _debug_key_no_modifier, debug_key_profile_dump_frame, false, true, false, NULL },
	{ "Profile External", _key_p, _debug_key_shift, debug_key_profile_external, true, true, false, NULL },
	{ "Profile Frame External", _key_p, _debug_key_ctrl, debug_key_profile_frame_external, true, true, false, NULL },
	{ "Exit Game (tutorial)", _key_escape, _debug_key_no_modifier, debug_key_exit_game_tutorial, true, true, false, NULL },
	{ "Exit Game", _key_escape, _debug_key_shift, debug_key_exit_game, true, false, false, NULL },
#ifdef TAG_BUILD
	{ "Toggle mouse focus", _key_m, _debug_key_ctrl, debug_key_toggle_mouse_focus, false, false, false, NULL },
#endif
	{ "clear screen", _key_return, _debug_key_shift, debug_key_clear_screen, false, false, false, NULL },
	{ "deathless player", _key_c, _debug_key_ctrl, NULL, false, false, true, &cheat.deathless_player },
	{ "infinite ammo", _key_c, _debug_key_shift_ctrl, NULL, false, false, true, &cheat.infinite_ammo },
	{ "display framerate", _key_f, _debug_key_ctrl, NULL, false, false, true, &display_framerate },
	{ "infinite framerate", _key_f, _debug_key_shift_ctrl, NULL, false, false, true, &render_debug_infinite_framerate },
	{ "render model vertex", _key_r, _debug_key_ctrl, NULL, false, false, true, &debug_render_model_vertex_counts },
	{ "render model names", _key_r, _debug_key_shift_ctrl, NULL, false, false, true, &debug_render_model_names },
	{ "save camera", _key_j, _debug_key_ctrl, debug_key_save_camera, false, false, false, NULL },
	{ "load camera", _key_k, _debug_key_ctrl, debug_key_load_camera, false, false, false, NULL },
	{ "teleport to Camera", _key_l, _debug_key_ctrl, debug_key_teleport_to_camera, false, false, false, NULL },
	{ "load xsync camera", _key_o, _debug_key_ctrl, debug_key_load_xsync_camera, false, false, false, NULL },
	{ "sound cache status", _key_4, _debug_key_ctrl, NULL, false, false, true, &debug_sound_cache },
	{ "sound cache graph", _key_4, _debug_key_shift, NULL, false, false, true, &sound_cache_graph },
	{ "animation size", _key_5, _debug_key_ctrl, NULL, false, false, true, &debug_animation_size },
	{ "texture cache usage", _key_6, _debug_key_ctrl, NULL, false, false, true, &texture_cache_debug_options.usage },
	{ "texture cache debug mip", _key_6, _debug_key_shift, NULL, false, false, true, &texture_cache_debug_options.display_mipmap_bias },
	{ "texture cache status", _key_7, _debug_key_ctrl, NULL, false, false, true, &texture_cache_debug_options.status },
	{ "texture cache graph", _key_7, _debug_key_shift, NULL, false, false, true, &texture_cache_debug_options.display_cache_graph },
	{ "texture cache list", _key_7, _debug_key_shift_ctrl, NULL, false, false, true, &texture_cache_debug_options.display_cache_list },
	{ "geometry cache status", _key_8, _debug_key_ctrl, NULL, false, false, true, &geometry_cache_debug_options.status },
	{ "geometry cache graph", _key_8, _debug_key_shift, NULL, false, false, true, &geometry_cache_debug_options.display_cache_graph },
	{ "geometry cache list", _key_8, _debug_key_shift_ctrl, NULL, false, false, true, &geometry_cache_debug_options.display_cache_list },
	{ "toggle pause", _key_pause, _debug_key_shift_ctrl, debug_key_toggle_pause, false, false, false, NULL },
	{ "print screen", _key_print_screen, _debug_key_no_modifier, debug_key_print_screen, false, false, false, NULL },
	{ "game speed minor +", _key_right_arrow, _debug_key_ctrl, debug_key_increment_minor, false, false, false, NULL },
	{ "game speed minor -", _key_left_arrow, _debug_key_ctrl, debug_key_decrement_minor, false, false, false, NULL },
	{ "game speed major +", _key_right_arrow, _debug_key_shift_ctrl, debug_key_increment_major, false, false, false, NULL },
	{ "game speed major -", _key_left_arrow, _debug_key_shift_ctrl, debug_key_decrement_major, false, false, false, NULL },
	{ "async status", _key_9, _debug_key_ctrl, NULL, false, false, true, &g_async_display_statistics },
	{ "memory summery", _key_0, _debug_key_ctrl, NULL, false, false, true, &debug_memory_summary },
	{ NULL, NONE, _debug_key_no_modifier, NULL, false, false, false, NULL }
};

s_debug_button g_debug_button_list[] =
{
	{ "drop flag at camera", _gamepad_analog_button_y, debug_button_drop_flag_at_camera, false, false, false, NULL },
	{ "drop flag as bullet", _gamepad_analog_button_x, debug_button_drop_flag_as_projectile, false, false, false, NULL }
};

static bool debug_keys_enabled = true;
long *global_debug_key_down;
unsigned long g_debug_button_down_flags;
#ifdef TAG_BUILD
static byte profile_frame_external; /* nothing reads it */
#endif
#ifndef TAG_BUILD
static bool profiling_external; /* the name is ours */
#endif

/* ---------- public code */

/* input_abstraction.cpp calls it while it reads its preferences; the name is a guess */

/* ---------- private code */

void debug_key_select_this_actor(byte key_is_down)
{
#ifndef TAG_BUILD
	if (key_is_down && game_in_progress())
	{
		ai_debug.select_this_actor = true;
	}
#endif
}

void debug_key_erase_all_actors(byte key_is_down)
{
#ifndef TAG_BUILD
	if (key_is_down && game_in_progress())
	{
		ai_scripting_erase_all();
	}
#endif
}

void debug_key_rotate_units(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			long unit_index = USER_GET_UNIT_INDEX(user_index);
			long new_unit_index = units_debug_get_closest_unit(unit_index);

			if (new_unit_index != NONE)
			{
				player_set_unit_index(player_index_from_user_index(user_index), new_unit_index);
			}
		}
	}
}

void debug_key_rotate_all_units(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			long unit_index = USER_GET_UNIT_INDEX(user_index);
			long new_unit_index = NONE;

			if (unit_index != NONE)
			{
				new_unit_index = units_debug_get_next_unit(unit_index);
			}

			if (new_unit_index != NONE)
			{
				player_set_unit_index(player_index_from_user_index(user_index), new_unit_index);
			}
		}
	}
}

void debug_key_ninja_rope(byte key_is_down)
{
	if (key_is_down && game_in_progress())
	{
		long user_index = players_first_active_user();

		if (user_index != NONE)
		{
			long unit_index = USER_GET_UNIT_INDEX(user_index);

			if (unit_index != NONE)
			{
				unit_debug_ninja_rope(unit_index);
			}
		}
	}
}

void debug_key_exit_game_tutorial(byte key_is_down)
{
	if (key_is_down)
	{
		console_printf("press shift and escape to exit the game");
	}
}

void debug_key_load_xsync_camera(byte key_is_down)
{
	if (key_is_down)
	{
		director_load_camera_named(k_xsync_camera_save_filename);
	}
}

void debug_key_toggle_pause(byte key_is_down)
{
	if (key_is_down)
	{
		if (debug_game_speed == 0.0f)
		{
			debug_game_speed = 1.0f;
		}
		else
		{
			debug_game_speed = 0.0f;
		}
	}
}

void debug_key_increment_minor(byte key_is_down)
{
	if (key_is_down)
	{
		debug_game_speed += DEBUG_GAME_SPEED_MINOR_STEP;
	}

	debug_game_speed = PIN(debug_game_speed, 0.0f, MAXIMUM_DEBUG_GAME_SPEED);
	console_printf("game speed = %.2f", debug_game_speed);
}
