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
	byte unknown213[0x1b20 - 0x213];
	long launch_player_count;
	byte unknown1B24[4];

	struct
	{
		long game_mode;
		byte unknown4[4];
		short game_tick_rate;
		byte unknownA[0x2b0 - 0xa];
		short initial_bsp_index;
		byte unknown2B2[0xc];
		short campaign_difficulty;
		bool campaign_is_cooperative;
		byte unknown2C1[3];
		s_game_variant game_variant;
	} launch_game_options;
};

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
