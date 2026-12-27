#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "game/game.h"
#include "game/players.h"
#include "objects/objects.h"
#include "tag_files/tag_files.h"
#include "units/units.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_options.h"
#include "main/levels_constants.h"
#include "networking/network_event.h"
#include "saved_games/game_state.h"
#include "game/game_time.h"
#include "interface/user_interface_controller.h"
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

// The game engine exposes the incident service through slot 10.
#define INCIDENT_SLOT(n) virtual void unknown_##n() = 0
#define INCIDENT_SLOTS(n) \
	INCIDENT_SLOT(n##0); INCIDENT_SLOT(n##1); INCIDENT_SLOT(n##2); INCIDENT_SLOT(n##3); INCIDENT_SLOT(n##4); \
	INCIDENT_SLOT(n##5); INCIDENT_SLOT(n##6); INCIDENT_SLOT(n##7); INCIDENT_SLOT(n##8); INCIDENT_SLOT(n##9)

struct s_incident_listener
{
	virtual void award(wchar_t const *user, void *session, wchar_t const *game, long achievement) = 0;
	INCIDENT_SLOT(01); INCIDENT_SLOT(02); INCIDENT_SLOT(03); INCIDENT_SLOT(04); INCIDENT_SLOT(05);
	INCIDENT_SLOT(06); INCIDENT_SLOT(07); INCIDENT_SLOT(08); INCIDENT_SLOT(09);
	INCIDENT_SLOTS(1); INCIDENT_SLOT(20);
	INCIDENT_SLOT(21);
	virtual void game_exit(wchar_t const *user, void *session, unsigned __int64 timestamp) = 0;
	virtual void notify_23(wchar_t const *user, void *session, unsigned __int64 timestamp) = 0;
	virtual void round_start(wchar_t const *user, void *session, unsigned __int64 timestamp, long round_index) = 0;
	virtual void match_start(wchar_t const *user, void *session, unsigned __int64 timestamp, long map_id, long game_type, void *context) = 0;
	virtual void medal(wchar_t const *user, void *session, unsigned __int64 timestamp, long medal) = 0;
	INCIDENT_SLOT(27);
	INCIDENT_SLOT(28);
	virtual void player_spawned(wchar_t const *user, void *session, unsigned __int64 timestamp) = 0;
	INCIDENT_SLOT(30);
	INCIDENT_SLOT(31);
	INCIDENT_SLOT(32);
	INCIDENT_SLOT(33);
	INCIDENT_SLOT(34);
	virtual void notify_35(wchar_t const *user, void *session, long map_id) = 0;
	INCIDENT_SLOT(36);
	INCIDENT_SLOT(37);
	INCIDENT_SLOT(38);
	INCIDENT_SLOT(39); INCIDENT_SLOT(40);
	INCIDENT_SLOT(41);
	INCIDENT_SLOT(42);
	INCIDENT_SLOT(43);
	virtual void notify_44(wchar_t const *user, void *session, long map_id) = 0;
	INCIDENT_SLOT(45);
	INCIDENT_SLOT(46);
	INCIDENT_SLOT(47);
	INCIDENT_SLOT(48);
	INCIDENT_SLOT(49);
	INCIDENT_SLOTS(5); INCIDENT_SLOTS(6); INCIDENT_SLOTS(7); INCIDENT_SLOTS(8);
	INCIDENT_SLOT(90);
	INCIDENT_SLOT(91);
	INCIDENT_SLOT(92);
	INCIDENT_SLOT(93);
	INCIDENT_SLOT(94);
	INCIDENT_SLOT(95);
	INCIDENT_SLOT(96);
	INCIDENT_SLOT(97);
	INCIDENT_SLOT(98);
	virtual void notify_99(wchar_t const *user, void *session, wchar_t const *game, long map_id, long value) = 0;
	virtual void medal_detail(wchar_t const *user, void *session, wchar_t const *game, long map_id, long game_type, long mode, long value, long medal, long count) = 0;
	INCIDENT_SLOT(101); INCIDENT_SLOT(102); INCIDENT_SLOT(103); INCIDENT_SLOT(104); INCIDENT_SLOT(105); INCIDENT_SLOT(106); INCIDENT_SLOT(107); INCIDENT_SLOT(108); INCIDENT_SLOT(109); INCIDENT_SLOT(110);
	INCIDENT_SLOT(111);
	INCIDENT_SLOT(112);
	INCIDENT_SLOT(113);
	INCIDENT_SLOT(114);
	virtual void notify_115(wchar_t const *user, void *session, long map_id) = 0;
	INCIDENT_SLOT(116);
	INCIDENT_SLOT(117);
	INCIDENT_SLOT(118);
	INCIDENT_SLOT(119); INCIDENT_SLOTS(12);
	INCIDENT_SLOT(130); INCIDENT_SLOT(131); INCIDENT_SLOT(132); INCIDENT_SLOT(133); INCIDENT_SLOT(134);
	INCIDENT_SLOT(135); INCIDENT_SLOT(136); INCIDENT_SLOT(137); INCIDENT_SLOT(138);
	virtual void cinematic_begin(void) = 0;
	virtual void cinematic_end(void) = 0;
	INCIDENT_SLOT(141);
	virtual void set_display_option(long index, bool enabled) = 0;
	virtual void set_elapsed_seconds(real seconds) = 0;
	INCIDENT_SLOT(144);
	virtual void set_postgame_in_progress(bool active) = 0;
	INCIDENT_SLOT(146);
	virtual void *get_session(void) = 0;
	INCIDENT_SLOT(148); INCIDENT_SLOT(149);
	virtual void notify_checkpoint_revert(void) = 0;
};

struct s_incident_host
{
	INCIDENT_SLOT(0); INCIDENT_SLOT(1); INCIDENT_SLOT(2);
	virtual void set_game_state(long state) = 0;
	INCIDENT_SLOT(4); INCIDENT_SLOT(5); INCIDENT_SLOT(6); INCIDENT_SLOT(7); INCIDENT_SLOT(8); INCIDENT_SLOT(9);
	virtual s_incident_listener *get_listener(void) = 0;
};

#undef INCIDENT_SLOT
#undef INCIDENT_SLOTS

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
			listener->set_elapsed_seconds(game_ticks_to_seconds((real)elapsed_ticks));
		}
	}
}

bool online_get_controller_xuid(e_controller_index controller, unsigned __int64 *xuid);
extern "C" __declspec(dllimport) int _ui64tow_s(unsigned __int64 value, wchar_t *buffer, size_t size, int radix);
static __declspec(thread) wchar_t incident_user_id[21];

static inline long game_incidents_translate_achievement_index(long achievement_index)
{
	switch (achievement_index)
	{
	case 0: return 82;
	case 1: return 84;
	case 2: return 53;
	case 3: return 83;
	case 4: return 85;
	case 5: return 80;
	case 6: return 81;
	case 7: return 59;
	case 8: return 60;
	case 9: return 66;
	case 10: return 51;
	case 11: return 50;
	case 12: return 52;
	case 13: return 86;
	case 14: return 88;
	case 15: return 70;
	case 17: return 67;
	case 18: return 76;
	case 16: return 63;
	case 19: return 64;
	case 20: return 65;
	case 22: return 69;
	case 23: return 75;
	case 24: return 61;
	case 25: return 204;
	case 26: return 73;
	case 27: return 72;
	case 28: return 74;
	case 29: return 71;
	case 30: return 89;
	case 31: return 90;
	case 32: return 91;
	case 33: return 92;
	case 34: return 78;
	}
	return achievement_index;
}

bool player_award_achievement(long player_index, long achievement_index)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			long const host_index = game_incidents_translate_achievement_index(achievement_index);
			void *session = engine->get_listener()->get_session();
			engine->get_listener()->award(incident_user_id, session, L"Halo2", host_index);
			return true;
		}
	}
	return false;
}

void cinematic_set_unknown_display_option(bool enabled)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		if (!enabled || game_incidents_get_map_id(game_options_get()->scenario_path) != 30)
		{
			engine->get_listener()->set_display_option(0, enabled);
		}
	}
}

void game_state_notify_checkpoint_revert(void)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		engine->get_listener()->notify_checkpoint_revert();
	}
}

void game_incidents_cinematic_end(void)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		engine->get_listener()->cinematic_end();
	}
}

void h2a2_sub_180cf8190(void)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		engine->get_listener()->cinematic_begin();
		cinematic_set_unknown_display_option(false);
	}
}

void h2a2_sub_180cf8210(bool enabled)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		engine->get_listener()->cinematic_end();
		if (enabled)
		{
			cinematic_set_unknown_display_option(true);
		}
	}
}

void game_campaign_postgame_update(void);
bool game_incidents_set_mission_segment(char const *segment);

void main_game_unknown_180cf7fc0(void)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		game_campaign_postgame_update();
		game_incidents_set_mission_segment(NULL);
		engine->get_listener()->set_postgame_in_progress(true);
		NETWORK_EVENT(_network_event_level_message, ("h2a2: SetPostgameInProgress"));
		engine->set_game_state(2);
		cinematic_set_unknown_display_option(false);
	}
}

char const *tag_get_name(long tag_index);
extern char const *game_incidents_phantom_turret_tag;

bool game_incidents_is_phantom_turret(long object_index)
{
	if (object_get_type(object_index) == _object_type_weapon)
	{
		object_datum *object = (object_datum *)object_try_and_get_and_verify_type(object_index, _object_mask_weapon);
		if (object)
		{
			char const *name = tag_get_name(object->definition_index);
			return strcmp_debug(name, game_incidents_phantom_turret_tag) == 0;
		}
	}
	return false;
}

bool game_incidents_is_tartarus(long object_index)
{
	if (game_options_get()->map_id == 805)
	{
		unit_datum *unit = unit_try_and_get(object_index);
		if (unit)
		{
			char const *name = tag_name_strip_path(tag_get_name(unit->definition_index));
			return strcmp_debug(name, "brute_tartarus") == 0;
		}
	}
	return false;
}

bool game_incidents_is_regret(long object_index)
{
	if (game_options_get()->map_id == 505)
	{
		unit_datum *unit = unit_try_and_get(object_index);
		if (unit)
		{
			char const *name = tag_name_strip_path(tag_get_name(unit->definition_index));
			return strcmp_debug(name, "prophet_regret") == 0;
		}
	}
	return false;
}

bool game_incidents_player_is_elite(long player_index)
{
	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	if (!player)
	{
		return false;
	}
	e_player_character_type type = player->configuration.appearance.player_character_type;
	return type == _player_character_type_dervish || type == _player_character_type_elite;
}

bool game_incidents_player_is_masterchief(long player_index)
{
	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	if (!player)
	{
		return false;
	}
	e_player_character_type type = player->configuration.appearance.player_character_type;
	return type == _player_character_type_masterchief;
}

struct s_incident_system_time
{
	word year, month, day_of_week, day, hour, minute, second, milliseconds;
};

struct s_incident_file_time
{
	dword low, high;
};

extern "C" __declspec(dllimport) void __stdcall GetSystemTime(s_incident_system_time *time);
extern "C" __declspec(dllimport) int __stdcall SystemTimeToFileTime(s_incident_system_time const *time, s_incident_file_time *file_time);

unsigned __int64 game_incidents_get_timestamp(void)
{
	s_incident_system_time time;
	s_incident_file_time file_time;
	GetSystemTime(&time);
	SystemTimeToFileTime(&time, &file_time);
	return ((unsigned __int64)file_time.high << 32) | file_time.low;
}

bool game_incidents_player_profile_enabled(long player_index)
{
	if (!shell_get_game_engine())
	{
		return true;
	}

	player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
	if (player)
	{
		s_player_profile profile;
		long profile_index;
		user_interface_controller_get_player_profile(player->controller_index, &profile, &profile_index);
		return profile.unknown2D8 == NONE || profile.unknown2D8 == 1;
	}
	return false;
}

void game_incidents_cinematic_begin(void)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		engine->get_listener()->cinematic_begin();
	}
}

bool h2a2_notify_game_exit(void)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		void *session = engine->get_listener()->get_session();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				engine->get_listener()->game_exit(incident_user_id, session, timestamp);
			}
		}
		return true;
	}
	return false;
}

bool game_incidents_notify_23(void)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		void *session = engine->get_listener()->get_session();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				engine->get_listener()->notify_23(incident_user_id, session, timestamp);
			}
		}
		return true;
	}
	return false;
}

bool game_incidents_notify_44(long event_index)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		void *session = engine->get_listener()->get_session();
		long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				engine->get_listener()->notify_44(incident_user_id, session, map_id);
			}
		}
		return true;
	}
	return false;
}

bool mcc_notify_player_spawned(long player_index)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		void *session = engine->get_listener()->get_session();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			engine->get_listener()->player_spawned(incident_user_id, session, timestamp);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_35(long player_index)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			void *session = engine->get_listener()->get_session();
			engine->get_listener()->notify_35(incident_user_id, session, map_id);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_99(long player_index)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		void *session = engine->get_listener()->get_session();
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			engine->get_listener()->notify_99(incident_user_id, session, L"Halo2", map_id, 0);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_115(long player_index, long event_index)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			void *session = engine->get_listener()->get_session();
			engine->get_listener()->notify_115(incident_user_id, session, map_id);
			return true;
		}
	}
	return false;
}

bool game_incidents_notify_round_start(void)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		void *session = engine->get_listener()->get_session();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		long round_index = current_game_engine() ? game_engine_globals->round_index : 0;
		long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
		long game_type = game_incidents_get_game_type();

		c_data_iterator<player_datum> players;
		players.begin(player_data);
		while (players.next())
		{
			unsigned __int64 xuid;
			if (online_get_controller_xuid(players.get_datum()->controller_index, &xuid))
			{
				_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
				if (round_index == 0)
				{
					engine->get_listener()->match_start(incident_user_id, session, timestamp, map_id, game_type, NULL);
				}
				engine->get_listener()->round_start(incident_user_id, session, timestamp, round_index);
			}
		}
		return true;
	}
	return false;
}

// Convert the original game's medal index to the id expected by the host.
long game_incidents_translate_medal(e_game_results_medal medal)
{
	switch ((long)medal)
	{
	case 0: return 62;
	case 1: return 224;
	case 2: return 162;
	case 3: return 140;
	case 4: return 142;
	case 5: return 134;
	case 6: return 136;
	case 7: return 135;
	case 8: return 189;
	case 9: return 173;
	case 10: return 231;
	case 11: return 266;
	case 12: return 212;
	case 13: return 156;
	case 14: return 29;
	case 15: return 105;
	case 16: return 114;
	case 17: return 233;
	case 18: return 78;
	case 19: return 86;
	case 20: return 84;
	case 21: return 33;
	case 22: return 38;
	case 23: return 141;
	case 24: return 139;
	case 25: return 137;
	case 26: return 127;
	case 27: return 210;
	case 28: return 197;
	case 29: return 199;
	case 30: return 159;
	case 31: return 220;
	case 32: return 206;
	case 33: return 213;
	case 34: return 236;
	case 35: return 205;
	case 36: return 69;
	case 37: return 44;
	case 38: return 216;
	case 39: return 130;
	case 40: return 138;
	case 41: return 239;
	case 42: return 77;
	case 43: return 108;
	case 44: return 16;
	case 45: return 132;
	case 46: return 128;
	case 47: return 120;
	case 48: return 150;
	case 49: return 124;
	case 50: return 157;
	case 51: return 241;
	case 52: return 112;
	case 53: return 167;
	case 54: return 55;
	case 55: return 129;
	case 56: return 111;
	case 57: return 123;
	case 58: return 229;
	case 59: return 187;
	case 60: return 98;
	case 61: return 219;
	case 63: return 43;
	case 64: return 228;
	case 65: return 217;
	case 66: return 235;
	case 67: return 119;
	case 68: return 104;
	case 69: return 169;
	case 70: return 180;
	case 71: return 184;
	case 72: return 9;
	case 73: return 171;
	case 74: return 54;
	case 75: return 208;
	case 76: return 8;
	case 77: return 232;
	case 78: return 85;
	case 79: return 79;
	case 80: return 117;
	case 81: return 234;
	case 82: return 73;
	case 83: return 116;
	case 84: return 118;
	case 85: return 14;
	case 86: return 15;
	case 87: return 17;
	case 88: return 13;
	case 89: return 155;
	case 90: return 10;
	case 91: return 75;
	case 92: return 35;
	case 93: return 60;
	case 94: return 48;
	case 95: return 221;
	case 96: return 225;
	case 97: return 151;
	case 98: return 74;
	case 99: return 223;
	case 100: return 83;
	case 101: return 207;
	case 102: return 238;
	default: return NONE;
	}
}

static long game_incidents_get_game_mode(void)
{
	switch (game_options_get()->game_mode)
	{
	case _game_mode_campaign: return 1;
	case _game_mode_multiplayer: return 3;
	case _game_mode_ui_shell: return 4;
	default: return 0;
	}
}

bool game_incidents_notify_medal(long player_index, e_game_results_medal medal)
{
	s_incident_host *engine = static_cast<s_incident_host *>(shell_get_game_engine());
	if (engine && engine->get_listener())
	{
		void *session = engine->get_listener()->get_session();
		unsigned __int64 timestamp = game_incidents_get_timestamp();
		player_datum *player = (player_datum *)datum_try_and_get(player_data, player_index);
		unsigned __int64 xuid;
		if (player && online_get_controller_xuid(player->controller_index, &xuid))
		{
			_ui64tow_s(xuid, incident_user_id, NUMBEROF(incident_user_id), 10);
			long map_id = game_incidents_get_map_id(game_options_get()->scenario_path);
			long game_type = game_incidents_get_game_type();
			long game_mode = game_incidents_get_game_mode();
			long host_medal = game_incidents_translate_medal(medal);
			engine->get_listener()->medal(incident_user_id, session, timestamp, host_medal);
			engine->get_listener()->medal_detail(incident_user_id, session, L"Halo2", map_id, game_type, game_mode, 0, host_medal, 1);
			return true;
		}
	}
	return false;
}
