#include "mcc/vista.h"
#define MCC_CACHE_WINDOWS
#include <stddef.h>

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
	unsigned long load_complete_start_time;
	bool load_complete_pending;
	bool startup_sequence;
	bool startup_sequence_started;
	bool halted_with_errors;
	bool exit_game;
	bool save_core;
	bool save_rally_point;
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
	bool unknown55; // Accessed through main_unknown4F_get and main_unknown4F_set.
	short switch_to_structure_bsp_index;
	bool cinematic_sound_sync_in_progress;
	bool cinematic_sound_sync_completed;
	bool save_map_silently;
	bool suspended;
	bool suspending;
};

#ifndef TAG_BUILD
struct s_main_status_value
{
	char status_type[k_main_status_type_length];
	char status_data[k_main_status_data_length];
};

#endif

static_assert(offsetof(s_main_globals, core_file_name) == 0x0C);
static_assert(offsetof(s_main_globals, switch_to_structure_bsp_index) == 0x56);
static_assert(offsetof(s_main_globals, suspending) == 0x5C);
static_assert(sizeof(s_main_globals) == 0x60);

static s_main_globals main_globals = {};
static bool main_debug_flags[1];
bool check_system_heap = false;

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

bool main_cinematic_sound_sync_in_progress(void)
{
	if (main_globals.cinematic_sound_sync_in_progress)
	{
		match_assert(THIS_FILE, 314, !main_globals.cinematic_sound_sync_completed);
	}

	return main_globals.cinematic_sound_sync_in_progress;
}

void main_debug_flag_set(long index, bool value)
{
	main_debug_flags[index] = value;
}

void main_user_interface_save_files(void)
{
#ifndef TAG_BUILD
	if (!main_globals.ui_saving_files)
	{
		main_globals.ui_saving_files = true;
		if (game_in_progress())
		{
			hud_saving(true);
		}
	}
#endif
}

bool main_unknown4F_get(void)
{
	return main_globals.unknown55;
}

void main_unknown4F_set(bool value)
{
	main_globals.unknown55 = value;
}

bool main_exit_game_requested(void)
{
	return main_globals.exit_game;
}

bool main_halted_with_errors(void)
{
	return main_globals.halted_with_errors;
}

bool main_startup_sequence_pending(void)
{
	return main_globals.startup_sequence;
}

void main_verify_memory(void)
{
	if (check_system_heap)
	{
		system_heap_validate();
	}
}

// The external host handles suspend and exit events through the same callback.
struct s_main_external_host
{
	virtual void begin_frame();
	virtual void end_frame(void *, void *);
	virtual void unknown02();
	virtual void notify(long event);
};

void *shell_get_game_engine(void);

static inline s_main_external_host *main_external_host(void)
{
	return static_cast<s_main_external_host *>(shell_get_game_engine());
}

void main_exit_game(void)
{
	main_globals.exit_game = true;
	s_main_external_host *host = main_external_host();
	if (host)
	{
		host->notify(10);
	}
}

bool main_is_suspending(void)
{
	return main_globals.suspending;
}

void main_set_suspending(bool suspending)
{
	main_globals.suspending = suspending;
}

bool main_is_suspended(void)
{
	return main_globals.suspended;
}

void main_set_suspended(bool suspended)
{
	main_globals.suspended = suspended;
}

void main_suspend(void)
{
	main_set_suspended(true);
	main_external_host()->notify(3);
}

bool main_kick_startup_masking_sequence(bool starting_for_blocking_map_load)
{
	if (main_globals.startup_sequence)
	{
		if (starting_for_blocking_map_load)
		{
			input_update_devices();
		}
		main_globals.startup_sequence = false;
		main_globals.startup_sequence_started = true;
		return true;
	}

	main_globals.startup_sequence_started = true;
	return false;
}

bool main_startup_sequence(void)
{
	bool suppress_main_menu_ui = false;
	if (main_globals.startup_sequence)
	{
		if (!bink_playback_active())
		{
			main_globals.startup_sequence = false;
			main_globals.startup_sequence_started = true;
		}
		suppress_main_menu_ui = bink_playback_active();
		input_abstraction_reset_controller_detection_timer();
		main_globals.startup_sequence = false;
	}
	return suppress_main_menu_ui;
}

void main_print_version(void)
{
	console_printf(shell_get_version());
	long minor_version_number = cache_files_get_header()->minor_version_number;
	e_language language = get_map_language();
	wchar_t const *language_name = get_language_display_name(language);
	console_printf("minor version %d cache file language %S", minor_version_number, language_name);
}

void main_loop_exit(void)
{
	main_globals.suspending = false;
	main_game_unload(NULL);
	game_dispose();
	console_dispose();
	main_loading_dispose();
}

void main_switch_structure_bsp_private(void)
{
	bool success;

	if (game_in_editor())
	{
		success = editor_switch_structure_bsp(main_globals.switch_to_structure_bsp_index);
	}
	else
	{
		success = scenario_switch_structure_bsp(main_globals.switch_to_structure_bsp_index);
#ifndef TAG_BUILD
		hud_load(false);
#endif
	}

	if (!success)
	{
#ifdef TAG_BUILD
		error(_error_log, c_string_resource(2274).c_str(), c_string_converter(game_options_get()->scenario_path).get_wide(), main_globals.switch_to_structure_bsp_index);
#else
		error(_error_log, "### ERROR main_switch_structure_bsp() failed for '%S' bsp %d, must abort game", game_options_get()->scenario_path, main_globals.switch_to_structure_bsp_index);
#endif
		main_game_load_panic();
	}

	main_globals.switch_structure_bsp = false;
	main_globals.switch_to_structure_bsp_index = NONE;
}

struct ID3D11Device;
ID3D11Device **rasterizer_get_d3d_device(void);

void main_update_pending_structure_bsp_switch(void)
{
	rasterizer_get_d3d_device();
	if (main_globals.switch_structure_bsp)
	{
		main_switch_structure_bsp_private();
	}
}

void stack_walk(short levels_to_ignore);

void main_crash(char const *str)
{
	stack_walk(0);

	if (csstricmp(str, "test_fatal_error") == 0)
	{
#ifdef TAG_BUILD
		handle_fatal_error(NONE, c_string_converter(c_string_resource(2275).c_str()).get_utf8());
#else
		handle_fatal_error(NONE, "testing fatal error yay!");
#endif
	}
	else if (csstricmp(str, "assert") == 0)
	{
		match_vassert(THIS_FILE, 1604, false, "asserting on command");
	}
	else if (csstricmp(str, "now") == 0)
	{
		*(char const **)NULL = "chucky was here!  NULL belongs to me!!!!!";
	}
	else if (csstricmp(str, "gpu") == 0)
	{
		rasterizer_crash_gpu();
	}
	else if (csstricmp(str, "halt") == 0)
	{
		// The comparison remains in the release build.
	}
}

#undef profile_enter
#undef profile_exit

extern bool (*g_shell_sign_in_profiles)(void);
void profile_enter(wchar_t const *name);
void profile_exit(void);
void main_loop_body(void);

void main_loop_enter(void)
{
	main_globals.startup_sequence = true;
	main_globals.startup_sequence_started = false;

	main_loading_initialize();
	system_debug_memory_internal("after main_loading_initialize()", THIS_FILE, 223);
	main_game_initialize();
	system_debug_memory_internal("after main_game_initialize()", THIS_FILE, 225);
	main_time_initialize();
	system_debug_memory_internal("after main_time_initialize()", THIS_FILE, 227);
	console_initialize();
	system_debug_memory_internal("after console_initialize()", THIS_FILE, 229);
	game_initialize();
	system_debug_memory_internal("after game_initialize()", THIS_FILE, 231);
	console_execute_initial_commands();
	system_debug_memory_internal("after console_execute_initial_commands()", THIS_FILE, 233);

	if (!shell_get_game_engine())
	{
		g_map_manager.initialize();
		g_map_manager.start_map_synchronize();
		system_debug_memory_internal("after starting map manager synchronize()", THIS_FILE, 239);
	}
	if (g_shell_sign_in_profiles)
	{
		g_shell_sign_in_profiles();
	}
	system_debug_memory_internal("finished initialization, ready to launch main loop", THIS_FILE, 243);
}

void main_loop(void)
{
	main_loop_enter();
	while (!main_globals.exit_game)
	{
		profile_enter(L"main_loop_body");
		main_loop_body();
		profile_exit();
	}
	main_loop_exit();
}

void main_save_rally_point(char const *core_name)
{
	main_globals.save_rally_point = true;
	main_globals.core_file_name.set(core_name);
}

extern void (*g_async_profile_begin)(char const *);
extern void (*g_async_profile_end)();

class c_async_profile_scope
{
public:
	c_async_profile_scope(char const *name)
	{
		if (g_async_profile_begin)
		{
			g_async_profile_begin(name);
		}
	}

	~c_async_profile_scope()
	{
		if (g_async_profile_end)
		{
			g_async_profile_end();
		}
	}
};


// The method names reflect the observed call sites in save and revert.
struct s_main_checkpoint_host
{
	virtual void unknown00(), unknown01(), unknown02(), unknown03(), unknown04(), unknown05();
	virtual void unknown06(), unknown07(), unknown08(), unknown09(), unknown10(), unknown11();
	virtual void unknown12(), unknown13(), unknown14(), unknown15(), unknown16(), unknown17();
	virtual void unknown18(), unknown19(), unknown20(), unknown21(), unknown22(), unknown23();
	virtual void unknown24(), unknown25(), unknown26(), unknown27(), unknown28(), unknown29();
	virtual void unknown30(), unknown31(), unknown32(), unknown33(), unknown34(), unknown35();
	virtual void unknown36(), unknown37(), unknown38(), unknown39(), unknown40(), unknown41();
	virtual void unknown42(), unknown43(), unknown44(), unknown45(), unknown46(), unknown47();
	virtual void unknown48(), unknown49(), unknown50(), unknown51(), unknown52(), unknown53();
	virtual void unknown54(), unknown55(), unknown56(), unknown57(), unknown58(), unknown59();
	virtual void unknown60(), unknown61(), unknown62(), unknown63(), unknown64(), unknown65();
	virtual void unknown66(), unknown67(), unknown68(), unknown69(), unknown70(), unknown71();
	virtual void unknown72(), unknown73(), unknown74(), unknown75(), unknown76(), unknown77();
	virtual void unknown78(), unknown79(), unknown80(), unknown81(), unknown82(), unknown83();
	virtual void unknown84(), unknown85(), unknown86(), unknown87(), unknown88(), unknown89();
	virtual void unknown90(), unknown91(), unknown92(), unknown93(), unknown94(), unknown95();
	virtual void unknown96(), unknown97(), unknown98(), unknown99(), unknown100(), unknown101();
	virtual void unknown102(), unknown103(), unknown104(), unknown105(), unknown106(), unknown107();
	virtual void unknown108(), unknown109(), unknown110(), unknown111(), unknown112(), unknown113();
	virtual void unknown114(), unknown115(), unknown116(), unknown117(), unknown118(), unknown119();
	virtual void unknown120(), unknown121(), unknown122(), unknown123(), unknown124(), unknown125();
	virtual void unknown126(), unknown127(), unknown128(), unknown129(), unknown130(), unknown131();
	virtual void unknown132(), unknown133(), unknown134(), unknown135(), unknown136(), unknown137();
	virtual void unknown138(), unknown139(), unknown140(), unknown141(), unknown142(), unknown143();
	virtual void unknown144(), unknown145(), unknown146(), unknown147(), unknown148();
	virtual void on_save();
};

struct s_main_game_host : s_main_external_host
{
	virtual void unknown04(), unknown05(), unknown06(), unknown07(), unknown08(), unknown09();
	virtual s_main_checkpoint_host *get_checkpoint_host();
	virtual void unknown11(), unknown12(), unknown13(), unknown14(), unknown15(), unknown16();
	virtual void unknown17(), unknown18(), unknown19(), unknown20(), unknown21(), unknown22();
	virtual void unknown23(), unknown24(), unknown25(), unknown26(), unknown27(), unknown28();
	virtual void unknown29(), unknown30(), unknown31(), unknown32(), unknown33(), unknown34();
	virtual void unknown35(), unknown36(), unknown37(), unknown38(), unknown39(), unknown40();
	virtual void unknown41(), unknown42(), unknown43(), unknown44(), unknown45(), unknown46();
	virtual void unknown47(), unknown48(), unknown49(), unknown50(), unknown51(), unknown52();
	virtual void unknown53(), unknown54(), unknown55(), unknown56(), unknown57(), unknown58();
	virtual void unknown59(), unknown60(), unknown61(), unknown62(), unknown63(), unknown64();
	virtual void unknown65(), unknown66(), unknown67(), unknown68(), unknown69(), unknown70();
	virtual void unknown71(), unknown72(), unknown73(), unknown74(), unknown75(), unknown76();
	virtual void unknown77(), unknown78(), unknown79(), unknown80(), unknown81(), unknown82();
	virtual void unknown83(), unknown84(), unknown85(), unknown86(), unknown87(), unknown88();
	virtual void unknown89(), unknown90();
	virtual void reset_state(long, long);
	virtual void unknown92(), unknown93();
	virtual void on_reset();
};

void player_control_update_host_weapon_state(void);
void game_state_notify_checkpoint_revert(void);
void game_time_set_rally_point(void);
// The flag names are inferred from the checkpoint and rally point callers.
void game_state_save(bool silent, bool checkpoint);

static inline void main_reset_host_state(void)
{
	player_control_update_host_weapon_state();
	s_main_game_host *host = static_cast<s_main_game_host *>(shell_get_game_engine());
	if (host)
	{
		host->on_reset();
		host->reset_state(0, 0);
	}
}

__declspec(noinline) void main_reset_map_private(void)
{
	if (game_in_progress() && !game_time_get_paused())
	{
		main_reset_host_state();
		main_game_reset_map();
		main_globals.reset_map = false;
	}
}

void main_events_process(void)
{
	c_async_profile_scope profile("main_events_process");
	if (main_globals.skip_cinematic)
	{
		c_async_profile_scope scope("main_skip_cinematic_private");
		if (cinematic_can_be_skipped())
		{
			main_globals.revert_map = true;
			main_globals.reverted_by_scripting = true;
			main_globals.keep_playing_cinematic_outros_on_revert = false;
		}
		main_globals.skip_cinematic = false;
	}
	if (main_globals.revert_map)
	{
		c_async_profile_scope scope("main_revert_map_private");
		unsigned long revert_flags = 0;
		SET_FLAG(revert_flags, _game_state_revert_by_scripting_bit, main_globals.reverted_by_scripting);
		SET_FLAG(revert_flags, _game_state_revert_keep_playing_cinematic_outros_bit, main_globals.keep_playing_cinematic_outros_on_revert);

		if (main_globals.switch_structure_bsp)
		{
			main_globals.switch_structure_bsp = false;
			main_globals.switch_to_structure_bsp_index = NONE;
		}

		game_state_revert(revert_flags);
		game_state_notify_checkpoint_revert();
		main_reset_host_state();
		main_globals.reverted_by_scripting = false;
		main_globals.keep_playing_cinematic_outros_on_revert = false;
		main_globals.revert_map = false;
	}
	if (main_globals.reset_map)
	{
		c_async_profile_scope scope("main_reset_map_private");
		main_reset_map_private();
	}
	if (main_globals.switch_structure_bsp)
	{
		c_async_profile_scope scope("main_switch_structure_bsp_private");
		main_switch_structure_bsp_private();
	}
	if (main_globals.save_map)
	{
		c_async_profile_scope scope("main_save_map_private");
		if (game_in_progress())
		{
			if (shell_get_game_engine())
			{
				s_main_game_host *host = static_cast<s_main_game_host *>(shell_get_game_engine());
				s_main_checkpoint_host *checkpoints = host->get_checkpoint_host();
				checkpoints->on_save();
			}
			game_state_save(main_globals.save_map_silently, true);
			main_globals.save_map_silently = false;
		}
		hud_autosave(false);
		main_globals.save_map = false;
	}
	if (main_globals.save_map_and_exit)
	{
		c_async_profile_scope scope("main_save_map_and_exit_private");
		if (!main_globals.unknown55)
		{
			user_interface_networking_set_xbox_voluntarily_left_session(true);
		}
		if (game_is_cooperative())
		{
			main_menu_launch_coop_lobby();
		}
		else
		{
			main_menu_launch();
		}
		main_globals.save_map_and_exit = false;
	}
	if (main_globals.save_core)
	{
		c_async_profile_scope scope("main_save_core_private");
		if (game_in_progress())
		{
			game_state_save_core(main_globals.core_file_name.get_string());
			main_globals.save_core = false;
		}
	}
	if (main_globals.save_rally_point)
	{
		c_async_profile_scope scope("main_save_rally_point_private");
		if (game_in_progress())
		{
			game_time_set_rally_point();
			game_state_save_core(main_globals.core_file_name.get_string());
			main_globals.save_rally_point = false;
		}
	}
	if (main_globals.load_core)
	{
		c_async_profile_scope scope("main_load_core_private");
		if (game_in_progress())
		{
			game_state_load_core(main_globals.core_file_name.get_string());
			main_globals.load_core = false;
		}
	}
	if (main_globals.ui_saving_files)
	{
		c_async_profile_scope scope("main_user_interface_save_files_private");
		user_interface_save_pending_changes_blocking();
		main_globals.ui_saving_files = false;
		if (game_in_progress())
		{
			hud_saving(false);
		}
		input_flush();
		main_time_reset();
	}
}

void main_set_save_map_silent(bool silent)
{
	main_globals.save_map_silently = silent;
}

// The load-complete callback arms this timer for the next main-loop update.
void main_set_load_complete_pending(bool pending)
{
	main_globals.load_complete_pending = pending;
	main_globals.load_complete_start_time = system_milliseconds();
}

// The simulation queue dispatches this request through its own entry point.
void main_save_and_exit_from_simulation(void)
{
	main_globals.save_map_and_exit = true;
}

void sound_cache_idle(void);

void main_sound_render(void)
{
	sound_render();
	sound_cache_idle();
}
