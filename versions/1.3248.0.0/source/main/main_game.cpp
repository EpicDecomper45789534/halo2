#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game_options.h"
#include "main/main_game.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "game/players.h"
#include "interface/user_interface.h"
#include "saved_games/game_variant.h"
#include "networking/network_event.h"
#include "shell/halo_guid.h"
#include <stdio.h>
#include <windows.h>
#include "math/random_math.h"
#include "scenario/scenario.h"
#include "achievements/achievement_manager.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\main_game.cpp"

enum
{
	k_maximum_cooperative_players = 2
};

void main_menu_launch_internal(e_main_menu_entry_point entry_point);

// The MCC launch settings are embedded at +0x1B28. Only fields used
// by the checked launch accessors have been identified.
struct s_main_game_launch_state
{
	byte unknown0[0x212];
	bool map_change_pending;
	byte unknown213[0x220 - 0x213];
	game_options pending_game_options;
	byte unknown1A20[0x100];
	long launch_player_count;
	byte unknown1B24[4];
	game_options launch_game_options;
};

static_assert(offsetof(s_main_game_launch_state, pending_game_options) == 0x220, "pending game options");
static_assert(offsetof(s_main_game_launch_state, launch_player_count) == 0x1b20, "launch player count");
static_assert(offsetof(s_main_game_launch_state, launch_game_options) == 0x1b28, "launch options");

inline s_main_game_launch_state &main_game_launch_state()
{
	return *reinterpret_cast<s_main_game_launch_state *>(&main_game_globals);
}

bool main_game_reset_in_progress(void)
{
	return main_game_globals.map_reset_in_progress;
}

bool main_game_change_in_progress(void)
{
	return main_game_launch_state().map_change_pending;
}

bool main_game_loaded_pregame(void)
{
	return main_game_globals.game_loaded_status == _game_loaded_status_pregame;
}

bool main_game_loaded_map(void)
{
	return main_game_globals.game_loaded_status == _game_loaded_status_map_loaded;
}

wchar_t const *main_game_loaded_map_name(void)
{
	match_assert(THIS_FILE, 1612, main_game_loaded_map());

	return main_game_globals.game_loaded_scenario_path;
}

void main_game_internal_pregame_unload(void)
{
	match_assert(THIS_FILE, 2297, main_game_globals.game_loaded_status==_game_loaded_status_pregame);

	texture_cache_close_pregame();
	main_game_globals.game_loaded_status = _game_loaded_status_none;
}

void main_game_launch_set_difficulty(long difficulty)
{
	match_assert(THIS_FILE, 2595, difficulty>=0 && difficulty<k_campaign_difficulty_levels_count);

	main_game_launch_state().launch_game_options.game_mode = _game_mode_campaign;
	main_game_launch_state().launch_game_options.campaign_difficulty = (short)difficulty;
}

void main_game_launch_set_coop_player_count(long coop_player_count)
{
	if (coop_player_count >= 1 && coop_player_count <= k_maximum_cooperative_players)
	{
		main_game_launch_state().launch_game_options.game_mode = _game_mode_campaign;
		main_game_launch_state().launch_game_options.campaign_is_cooperative = coop_player_count > 1;
		main_game_launch_state().launch_player_count = coop_player_count;
	}
	else
	{
		error(_error_silent, "main_game_launch_set_coop_player_count: invalid player count %d (must be from 1-%d)", coop_player_count, k_maximum_cooperative_players);
	}
}

void main_game_launch_set_multiplayer_splitscreen_count(long splitscreen_count)
{
	if (splitscreen_count >= 1 && splitscreen_count <= MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
	{
		main_game_launch_state().launch_game_options.game_mode = _game_mode_multiplayer;
		main_game_launch_state().launch_player_count = splitscreen_count;

		if (main_game_launch_state().launch_game_options.game_variant.game_engine_index == _game_engine_type_none)
		{
			build_default_game_variant(&main_game_launch_state().launch_game_options.game_variant, _game_variant_type_slayer);
			main_game_launch_state().launch_game_options.game_variant.round_time_limit = 0;
		}
	}
	else
	{
		error(_error_silent, "main_game_launch_set_multiplayer_splitscreen_count: invalid player count %d (must be from 1-%d)", splitscreen_count, MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);
	}
}

void main_game_launch_set_initial_structure_bsp_index(long structure_bsp_index)
{
	main_game_launch_state().launch_game_options.initial_bsp_index = (short)structure_bsp_index;
}

void main_game_launch_set_tick_rate(long tick_rate)
{
	main_game_launch_state().launch_game_options.game_tick_rate = (short)tick_rate;
}

void main_menu_launch_from_startup(void)
{
	main_menu_launch_internal(_main_menu_entry_point_startup);
}

void main_menu_launch_postgame(void)
{
	main_menu_launch_internal(_main_menu_entry_point_postgame);
}

void main_menu_launch_end_game(void)
{
	main_menu_launch_internal(_main_menu_entry_point_end_game);
}

void main_menu_launch_coop_lobby(void)
{
	main_menu_launch_internal(_main_menu_entry_point_coop_lobby);
}

void loading_screen_fade_to_white(void)
{
	main_game_globals.loading_screen_fade_to_white = true;
}

void main_game_change_abort(void)
{
	NETWORK_EVENT(_network_event_level_message, ("h2a2: main_game_change_abort"));
	main_game_launch_state().map_change_pending = false;
}

bool main_game_internal_pregame_load(void)
{
	match_assert(THIS_FILE, 2280, main_game_globals.game_loaded_status==_game_loaded_status_none);

	bool success = true;
	success = success && texture_cache_open_pregame();
	main_game_globals.game_loaded_status = _game_loaded_status_pregame;
	return success;
}

void network_memory_shared_dispose(void);
void user_interface_memory_dispose(void);
void saved_game_files_memory_dispose(void);
void network_webstats_memory_dispose(void);
void platform_sound_codec_dispose(void);
void geometry_cache_memory_dispose(void);

void main_game_dispose_map_memory(void)
{
	network_memory_shared_dispose();
	user_interface_memory_dispose();
	saved_game_files_memory_dispose();
	network_webstats_memory_dispose();
	platform_sound_codec_dispose();
	geometry_cache_memory_dispose();
}

extern "C" int fprintf_s(FILE *file, char const *format, ...);
extern "C" __declspec(dllimport) unsigned __int64 GetTickCount64(void);

extern bool g_map_profile_disabled;
extern bool g_map_profile_open_failed;
extern FILE *g_map_profile_file;
extern unsigned __int64 g_map_profile_start_time;

char const *build_report_path(c_static_string<256> &path, char const *name, bool report_directory);

void map_profile_end_map_loading(bool success)
{
	if (!g_map_profile_disabled || g_map_profile_file)
	{
		if (g_map_profile_file)
		{
			if (!success)
			{
				fprintf_s(g_map_profile_file, "MAP_LOAD_SUCCESS=FALSE\n");
			}
			fclose(g_map_profile_file);
			g_map_profile_file = NULL;
		}
		g_map_profile_open_failed = false;
	}
}

void map_profile_start_map_loading(void)
{
	if (!g_map_profile_disabled)
	{
		if (g_map_profile_file)
		{
			error(_error_silent, "map_profile: failed to call map_profile_end_map_loading before map_profile_start_map_loading");
			map_profile_end_map_loading(true);
		}
		g_map_profile_start_time = GetTickCount64();
	}
}

void map_profile_mark(char const *description)
{
	if (!g_map_profile_disabled && description && *description)
	{
		if (!g_map_profile_file && !g_map_profile_open_failed)
		{
			c_static_string<256> path;
			build_report_path(path, "map_profile.txt", true);
			int result = fopen_s(&g_map_profile_file, path.get_string(), "w");
			if (result)
			{
				g_map_profile_open_failed = true;
				error(_error_log, "map_profile: failed to open %s 0x%08X for marker %s", path.get_string(), result, description);
			}
		}
		if (g_map_profile_file)
		{
			real seconds = (GetTickCount64() - g_map_profile_start_time) / 1000.0f;
			fprintf_s(g_map_profile_file, "%8.3f: %s\n", seconds, description);
		}
	}
}


// Objects constructed when making an MCC game_options on the stack.
// The 0x220 metadata block is followed by a 0x408 block initialized separately.
#undef memset
struct s_main_game_variant_metadata
{
	byte data[0x220];
	s_main_game_variant_metadata()
	{
		memset(data, 0, sizeof(data));
	}
};

struct s_main_game_launch_data
{
	byte data[0x408];
	s_main_game_launch_data();
};

struct s_main_game_player_options
{
	byte data[0xD4];
	s_main_game_player_options();
};

s_main_game_player_options::s_main_game_player_options()
{
}

struct s_main_game_options
{
	long game_mode;
	byte unknown04[0x7C];
	s_halo_guid mcc_campaign_id;
	s_halo_guid mcc_map_id;
	byte unknownA0[8];
	wchar_t scenario_path[260];
	byte unknown2B0[0x3F8 - 0x2B0];
	s_main_game_variant_metadata metadata;
	s_main_game_launch_data launch_data;
	e_main_menu_entry_point main_menu_entry_point;
	byte unknownA24[0x98];
	s_main_game_player_options players[16];
	byte unknown17FC[4];

	s_main_game_options();
	game_options *get()
	{
		return reinterpret_cast<game_options *>(this);
	}
};

static_assert(sizeof(s_main_game_options) == sizeof(game_options), "s_main_game_options");
static_assert(offsetof(s_main_game_options, main_menu_entry_point) == 0xA20, "main_menu_entry_point");
static_assert(offsetof(s_main_game_options, players) == 0xABC, "players");

s_main_game_options::s_main_game_options()
{
}

void main_game_launch_menu(void)
{
	s_main_game_options options;
	game_options_new(options.get());
	options.game_mode = _game_mode_ui_shell;
	csstrnzcpy(options.scenario_path, L"scenarios\\ui\\mainmenu\\mainmenu", NUMBEROF(options.scenario_path));
	options.main_menu_entry_point = _main_menu_entry_point_default;
	game_options_setup_default_players(1, options.get());
	main_game_change_immediate(options.get());
}

extern bool (*g_main_menu_launch_callback)(void);

void main_menu_launch_internal(e_main_menu_entry_point entry_point)
{
	if (g_main_menu_launch_callback && g_main_menu_launch_callback())
	{
		return;
	}
	if (game_in_progress() && game_is_ui_shell())
	{
		user_interface_enter_game_shell(entry_point);
	}
	else
	{
		s_main_game_options options;
		game_options_new(options.get());
		options.game_mode = _game_mode_ui_shell;
		csstrnzcpy(options.scenario_path, L"scenarios\\ui\\mainmenu\\mainmenu", NUMBEROF(options.scenario_path));
		options.main_menu_entry_point = entry_point;
		game_options_setup_default_players(1, options.get());
		main_game_change(options.get());
	}
}

bool s_halo_guid::IsNotNull() const
{
	return data1 || data2 || data3 || tail();
}

bool main_game_map_is_builtin(s_halo_guid const &map)
{
	return map.data3 == 0x8888 && !map.tail();
}

bool main_game_start(game_options const *options)
{
	bool success = false;

	map_profile_mark("entering main_game_start()");
	game_initialize_for_new_map(options);
	game_create_objects();
	game_create_players();
	achievement_manager::get()->handle_main_game_start(options);

	if (scenario_switch_initial_structure_bsp(options->initial_bsp_index))
	{
		game_start();
		game_create_ai();
		success = true;
	}
	else
	{
		game_dispose_from_old_map();
	}

	map_profile_mark("leaving main_game_start()");
	return success;
}

game_options *shell_get_game_options(void);
long wide_to_ascii(wchar_t const *string, long length, char *out, long out_size);

void main_game_launch_generate_random_seed(void)
{
	main_game_launch_state().launch_game_options.random_seed = generate_random_seed();
}

bool main_game_pending_multiplayer(void)
{
	if (!main_game_change_in_progress())
	{
		return false;
	}
	return main_game_launch_state().pending_game_options.game_mode == _game_mode_multiplayer;
}

bool main_game_pending_ui_shell(void)
{
	if (!main_game_change_in_progress())
	{
		return false;
	}
	return main_game_launch_state().pending_game_options.game_mode == _game_mode_ui_shell;
}

bool main_game_pending_scenario_path(char *path, long size)
{
	return main_game_change_in_progress() && wide_to_ascii(main_game_launch_state().pending_game_options.scenario_path, NONE, path, size);
}

wchar_t const *main_game_get_scenario_path(void)
{
	if (main_game_change_in_progress())
	{
		return main_game_launch_state().pending_game_options.scenario_path;
	}
	if (shell_get_game_options())
	{
		return shell_get_game_options()->scenario_path;
	}
	return NULL;
}

void h2a2_debug_log(char const *category, char const *message, bool verbose)
{
	e_network_event_level level = verbose ? _network_event_level_verbose : _network_event_level_message;
	if (category && *category)
	{
		NETWORK_EVENT(level, ("h2a2:debug_log:%s: %s", category, message));
	}
	else
	{
		NETWORK_EVENT(level, ("h2a2:debug_log: %s", message));
	}
}

long game_get_return_to_menu_reason(void);
void shell_set_restart_override(long reason, void *context);
long shell_get_restart_override(void);
bool user_interface_squad_is_leader(void);
unsigned long system_milliseconds(void);
extern bool g_main_game_exit_requested;
extern bool g_main_game_delay_exit;
extern unsigned long g_main_game_exit_time;

bool h2a2_exit_requested(void)
{
	long reason = game_get_return_to_menu_reason();
	if (reason == 11)
	{
		shell_set_restart_override(game_is_server() ? 2 : 1, NULL);
	}
	else if (reason == 12)
	{
		shell_set_restart_override(7, NULL);
	}
	NETWORK_EVENT(_network_event_level_message, ("h2a2: ******************h2a2_exit_requested %d %d*************************", reason, shell_get_restart_override()));
	g_main_game_exit_requested = true;
	if (!g_main_game_delay_exit)
	{
		if (g_main_game_exit_time)
		{
			g_main_game_exit_time = 0;
		}
	}
	else if (!g_main_game_exit_time && game_is_campaign() && game_is_cooperative() && user_interface_squad_is_leader())
	{
		g_main_game_exit_time = system_milliseconds();
		g_main_game_delay_exit = false;
	}
	return true;
}
