#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "main/levels_constants.h"
#include "networking/network_event.h"
#include "saved_games/game_state.h"
#include "game/game_time.h"
#include "cutscene/cinematics.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_incidents.cpp"

long game_incidents_get_map_id(wchar_t const *scenario_path)
{
	match_assert(THIS_FILE, 116, scenario_path);
	return levels_constants_get_mcc_map_id_from_path(scenario_path);
}

bool game_is_mcc_map_48(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == 48;
}

bool game_is_mcc_map_52(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == 52;
}

bool game_is_mcc_map_53(void)
{
	return game_incidents_get_map_id(game_options_get()->scenario_path) == 53;
}

game_options *shell_get_game_options(void);
bool shell_has_external_host(void);
bool shell_flag_4(void);

bool game_is_mcc_map_42(void)
{
	game_options const *options = shell_get_game_options();
	if (!options)
	{
		return false;
	}
	return game_incidents_get_map_id(options->scenario_path) == 42;
}

bool game_has_external_host_flag_4(void)
{
	if (!shell_has_external_host())
	{
		return false;
	}
	return shell_flag_4();
}

long game_incidents_get_game_type(void)
{
	game_options const *current_game_options = game_options_get();
	match_assert(THIS_FILE, 350, current_game_options);
	s_game_variant const *game_variant = &current_game_options->game_variant;
	match_assert(THIS_FILE, 352, game_variant);

	bool const special_mode = (game_variant->game_engine_flags.get_unsafe() >> 19) & 1;
	if (special_mode)
	{
		return 26;
	}

	switch (game_variant->game_engine_index)
	{
	case _game_engine_type_slayer: return 1;
	case _game_engine_type_oddball: return 2;
	case _game_engine_type_juggernaut: return 4;
	case _game_engine_type_king: return 3;
	case _game_engine_type_ctf: return 0;
	case _game_engine_type_assault: return 16;
	case _game_engine_type_territories: return 15;
	default: return NONE;
	}
}

long game_incidents_get_team_index(short team_index)
{
	if (game_engine_has_teams())
	{
		switch (team_index)
		{
		case 0: return 0;
		case 1: return 1;
		case 2: return 2;
		case 3: return 3;
		case 4: return 4;
		case 5: return 5;
		case 6: return 6;
		case 7: return 7;
		}
	}
	return team_index;
}

long game_incidents_translate_index(byte index)
{
	switch (index)
	{
	case 0: return 1;
	case 1: return 73;
	case 2: return 74;
	case 3: return 75;
	case 4: return 76;
	case 5: return 12;
	case 6: return 24;
	case 7: return 25;
	case 10: return 16;
	case 11: return 29;
	case 12: return 15;
	case 13: return 17;
	case 14: return 30;
	case 15: return 18;
	case 20: return 27;
	case 21: return 20;
	case 22: return 28;
	case 23: return 79;
	case 24: return 80;
	case 25: return 81;
	case 26: return 82;
	case 27: return 86;
	case 28: return 89;
	case 29: return 39;
	case 30: return 34;
	case 31: return 46;
	case 32: return 51;
	case 35: return 47;
	case 36: return 48;
	case 37: return 37;
	case 38: return 92;
	case 41: return 83;
	case 8: return 106;
	case 9: return 98;
	case 16: return 33;
	case 17: return 101;
	case 18: return 102;
	case 19: return 99;
	case 39: return 103;
	case 33: return 104;
	case 34: return 105;
	case 42: return 49;
	case 43: return 50;
	default: return 0;
	}
}

// Only the launch map id is accessed here.
struct s_shell_launch_parameters
{
	byte unknown00[0x10];
	long mcc_map_id;
};

s_shell_launch_parameters const *shell_get_launch_parameters(void);
wchar_t const *main_game_change_get_pending_or_current_map_name(void);

real game_incidents_get_progress_bar_time(void)
{
	long map_id = NONE;
	s_shell_launch_parameters const *parameters = shell_get_launch_parameters();
	wchar_t const *scenario_path = main_game_change_get_pending_or_current_map_name();
	if (scenario_path)
	{
		map_id = game_incidents_get_map_id(scenario_path);
	}
	if (map_id == NONE && parameters)
	{
		map_id = parameters->mcc_map_id;
	}

	real seconds;
	switch (map_id)
	{
	case 29: seconds = 10.0f; break;
	case 30: seconds = 12.0f; break;
	case 31: seconds = 34.0f; break;
	case 32: seconds = 41.0f; break;
	case 33:
	case 35: seconds = 30.0f; break;
	case 34: seconds = 25.0f; break;
	case 36: seconds = 43.0f; break;
	case 37: seconds = 38.0f; break;
	case 38: seconds = 31.0f; break;
	case 39: seconds = 29.0f; break;
	case 40: seconds = 27.0f; break;
	case 41: seconds = 36.0f; break;
	case 42: seconds = 17.0f; break;
	case 43: seconds = 37.0f; break;
	case 44: seconds = 15.0f; break;
	case 45: seconds = 15.0f; break;
	case 46: seconds = 15.0f; break;
	case 47: seconds = 16.0f; break;
	case 48: seconds = 15.0f; break;
	case 49: seconds = 15.0f; break;
	case 50: seconds = 15.0f; break;
	case 51: seconds = 15.0f; break;
	case 52: seconds = 15.0f; break;
	case 53: seconds = 15.0f; break;
	case 54: seconds = 15.0f; break;
	case 55: seconds = 16.0f; break;
	case 56: seconds = 15.0f; break;
	case 57: seconds = 15.0f; break;
	case 58: seconds = 15.0f; break;
	case 59: seconds = 15.0f; break;
	case 60: seconds = 15.0f; break;
	case 61: seconds = 15.0f; break;
	case 62: seconds = 15.0f; break;
	case 63: seconds = 15.0f; break;
	case 64: seconds = 16.0f; break;
	case 65: seconds = 15.0f; break;
	case 66: seconds = 15.0f; break;
	case 67: seconds = 15.0f; break;
	case 68: seconds = 15.0f; break;
	default:
		seconds = 13.0f;
		break;
	}

	NETWORK_EVENT(_network_event_level_message, ("h2a2: progress bar %f %d %S", seconds, map_id, scenario_path));
	return seconds * 1000.0f;
}

#undef memset

struct s_game_incidents_globals
{
	byte unknown00;
};

extern s_game_incidents_globals *game_incidents_globals;
static long g_game_incidents_counter;
extern long g_game_incidents_map_index;

void game_incidents_initialize(void)
{
	game_incidents_globals = (s_game_incidents_globals *)game_state_malloc("game incidents globals", NULL, sizeof(s_game_incidents_globals));
	memset(game_incidents_globals, 0, sizeof(s_game_incidents_globals));
}

void game_incidents_dispose(void)
{
}

void game_incidents_initialize_for_new_map(void)
{
	memset(game_incidents_globals, 0, sizeof(*game_incidents_globals));
	g_game_incidents_counter = 0;
}

void game_incidents_dispose_from_old_map(void)
{
	g_game_incidents_map_index = NONE;
}

struct s_incident_listener;
struct s_incident_listener_vtable
{
	void *unknown000[143];
	void (*set_elapsed_seconds)(s_incident_listener *, real);
};

struct s_incident_listener
{
	s_incident_listener_vtable *vtable;
};

struct s_incident_host
{
	virtual void unknown00() = 0;
	virtual void unknown08() = 0;
	virtual void unknown10() = 0;
	virtual void unknown18() = 0;
	virtual void unknown20() = 0;
	virtual void unknown28() = 0;
	virtual void unknown30() = 0;
	virtual void unknown38() = 0;
	virtual void unknown40() = 0;
	virtual void unknown48() = 0;
	virtual s_incident_listener *get_listener() = 0;
};

void *shell_get_game_engine(void);
long game_time_get_unknown24(void);

void game_incidents_update(void)
{
	if (game_is_campaign() && !cinematic_in_progress())
	{
		g_game_incidents_counter++;
		long elapsed_ticks = g_game_incidents_counter - game_time_get_unknown24();
		s_incident_host *host = (s_incident_host *)shell_get_game_engine();
		if (host && host->get_listener())
		{
			s_incident_listener *listener = host->get_listener();
			listener->vtable->set_elapsed_seconds(listener, game_ticks_to_seconds((real)elapsed_ticks));
		}
	}
}
