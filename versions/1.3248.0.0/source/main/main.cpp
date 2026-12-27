#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"

#include "cseries/debug_memory.h"
#include "cseries/profile.h"

#include "cutscene/cinematics.h"
#include "data_mining/data_mining.h"
#include "debug/menu/debug_menu_main.h"
#include "editor/editor_stubs.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/loading.h"
#include "main/main.h"
#include "main/main_game.h"
#include "main/main_render.h"
#include "main/main_time.h"
#include "main/map_manager.h"
#include "memory/static_arrays.h"
#include "physics/collision_usage.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "sound/sound_manager.h"
#include "text/font_group.h"

#include <windows.h>

#include "architect/h2alang/h2alang.h"

#ifndef TAG_BUILD
#include "achievements/achievement_manager.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cseries/progress.h"
#include "cseries/upload_debug.h"
#include "interface/attract_mode.h"
#include "interface/hud.h"
#include "interface/user_interface.h"
#include "interface/user_interface_networking.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_loading.h"
#include "networking/tools/remote_command.h"
#include "networking/tools/telnet_console.h"
#include "networking/tools/xbox_connection_manager.h"
#include "networking/transport/transport.h"
#include "simulation/simulation.h"
#include "text/draw_string.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main.cpp"

#ifndef TAG_BUILD
enum
{
	k_main_status_type_length = 256,
	k_main_status_data_length = 512,
	k_maximum_main_status_values = 32
};
#endif

/* ---------- types */

struct s_main_globals
{
	bool startup_sequence;
	bool halted_with_errors;
	bool run_xdemos;
	bool save_core;
	byte unknown4;
	bool load_core;
	c_static_string<64> core_file_name;
	bool reset_map;
	bool revert_map;
	bool save_map;
	bool save_map_and_exit;
	bool skip_cinematic;
	bool switch_structure_bsp;
	bool reverted_by_scripting;
	bool keep_playing_cinematic_outros_on_revert;
	bool ui_saving_files;
	bool unknown4F; /* it has a function to set and one to get it, which nothing calls */
	short switch_to_structure_bsp_index;
	bool cinematic_sound_sync_in_progress;
	bool cinematic_sound_sync_completed;
};

#ifndef TAG_BUILD
struct s_main_status_value
{
	char status_type[k_main_status_type_length];
	char status_data[k_main_status_data_length];
};

#endif

static s_main_globals main_globals = { false };

void main_cinematic_sound_sync_begin(void)
{
	match_vassert(THIS_FILE, 304, campaign_cinematic_in_progress(), "cinematic_in_progress_not_main_menu()");

	main_globals.cinematic_sound_sync_in_progress = true;
	main_globals.cinematic_sound_sync_completed = false;
}

bool main_cinematic_sound_sync_completed(void)
{
	if (main_globals.cinematic_sound_sync_completed)
	{
		match_assert(THIS_FILE, 324, !main_globals.cinematic_sound_sync_in_progress);
	}

	return main_globals.cinematic_sound_sync_completed;
}

void main_loop_pregame(e_main_pregame_frame pregame_frame, char const *text)
{
#ifndef TAG_BUILD
	if (!network_loading_initialized())
	{
		network_receive();
		network_update();
		network_send();
	}

#endif
	if (pregame_frame != _main_pregame_frame_none && pregame_frame != _main_pregame_frame_loading_debug)
	{
		main_render_pregame(pregame_frame, text);
		main_time_throttle();
		render_frame_present(NULL);
	}
}

void main_loop_blocking_load(real progress)
{
#ifndef TAG_BUILD
	if (!network_loading_initialized())
	{
		network_receive();
		network_update();
		network_send();
	}

#endif
	main_render_blocking_load(progress);
	main_time_throttle();
	render_frame_present(NULL);
}

void main_reset_map(void)
{
	main_globals.reset_map = true;
}

void main_revert_map(void)
{
	main_globals.revert_map = true;
}

void main_revert_map_scripting(void)
{
	main_revert_map();
	main_globals.keep_playing_cinematic_outros_on_revert = true;
	main_globals.reverted_by_scripting = true;
}

void main_save_and_exit_campaign(void)
{
	main_globals.save_map_and_exit = true;
}

bool main_save_map_pending(void)
{
	return main_globals.save_map;
}

void main_save_map(void)
{
#ifndef TAG_BUILD
	main_globals.save_map = true;
	hud_autosave(true);
#endif
}

void main_save_core(void)
{
	main_save_core_name("core");
}

void main_save_core_name(char const *core_name)
{
	main_globals.save_core = true;
	main_globals.core_file_name.set(core_name);
}

void main_load_core(void)
{
	main_load_core_name("core");
}

void main_load_core_name(char const *core_name)
{
	main_globals.load_core = true;
	main_globals.core_file_name.set(core_name);
}

void main_switch_structure_bsp(short new_structure_bsp_index)
{
	struct scenario *scenario = global_scenario_get();

	if (new_structure_bsp_index < 0 || new_structure_bsp_index >= scenario->structure_bsp_references.count)
	{
		console_warning("tried to switch to invalid structure-bsp %d", new_structure_bsp_index);
	}
	else if (new_structure_bsp_index == global_structure_bsp_index)
	{
		if (main_globals.switch_structure_bsp)
		{
			main_globals.switch_structure_bsp = false;
			main_globals.switch_to_structure_bsp_index = new_structure_bsp_index;
#ifndef TAG_BUILD
			hud_load(false);
#endif
		}
		else
		{
			console_warning("tried to switch to current structure-bsp %d", new_structure_bsp_index);
		}
	}
	else
	{
		main_globals.switch_structure_bsp = true;
		main_globals.switch_to_structure_bsp_index = new_structure_bsp_index;
#ifndef TAG_BUILD
		hud_load(true);
#endif
	}
}

bool main_time_halted(void)
{
	bool halted = shell_application_is_paused();

	if (debug_console_pauses_game &&
		console_is_active() &&
		(!game_in_progress() || !game_is_networked() || game_is_playback()))
	{
		halted = true;
	}

	return halted;
}

bool main_events_pending(void)
{
	bool events_pending = false;

	if (main_game_change_in_progress())
	{
		events_pending = true;
	}

	if (game_in_editor())
	{
		if (main_globals.switch_structure_bsp || main_globals.reset_map)
		{
			events_pending = true;
		}
	}
	else if (main_globals.switch_structure_bsp ||
		main_globals.reset_map ||
		main_globals.revert_map ||
		main_globals.skip_cinematic ||
		main_globals.save_map ||
		main_globals.save_map_and_exit ||
		main_globals.ui_saving_files)
	{
		events_pending = true;
	}

	return events_pending;
}

void main_halt_and_display_errors(void)
{
	main_globals.halted_with_errors = true;
	main_game_change(NULL);
}

void main_prepare_for_xlaunch_new_image(void)
{
#ifdef TAG_BUILD
	error(_error_silent, c_string_resource(2280).c_str());
#else
	error(_error_silent, "preparing for XLaunchNewImage()...");
	cache_files_copy_halt();
#endif
	saved_game_files_finish_pending_io();
}
