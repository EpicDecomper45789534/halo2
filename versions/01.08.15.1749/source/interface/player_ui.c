/*
PLAYER_UI.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "networking/network_game_globals.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/playlist_profile.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\player_ui.c"

enum
{
	MAXIMUM_EDIT_PROFILE_NAME_LENGTH = 128
};

enum
{
	_saved_game_file_player_profile = 0,
	_saved_game_file_playlist_profile
};

/* ---------- types */

struct player_ui_local_player
{
	struct player_profile profile;
	long profile_index;
	boolean wants_to_play_multiplayer;
};

union player_ui_edit_profile_data
{
	struct player_profile player;
	struct game_variant playlist;
};

struct player_ui_globals
{
	struct player_ui_local_player local_players[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	short single_player_local_player_controllers[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	struct game_variant game_variant;
	boolean game_variant_specified;
	long edit_profile_index;
	union player_ui_edit_profile_data edit_profile;
	wchar_t original_edit_profile_name[MAXIMUM_EDIT_PROFILE_NAME_LENGTH];
	boolean unknown_2c0;
};

/* ---------- prototypes */

static void generate_default_player_profile(struct player_profile *profile);
static void set_local_player_controls_from_player_profile(short local_player_index);
static void clear_profile_edit_data(void);
static void reset_local_player_profile(short local_player_index);

/* ---------- globals */

struct player_ui_globals player_ui_globals;

/* ---------- public code */

void player_ui_initialize(void)
{
	long local_player_index;

	csmemset(&player_ui_globals, 0, sizeof(player_ui_globals));

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		reset_local_player_profile(local_player_index);
	}

	clear_profile_edit_data();
	player_ui_globals.unknown_2c0 = TRUE;
}

void player_ui_dispose(void)
{
	csmemset(&player_ui_globals, 0, sizeof(player_ui_globals));
}

void player_ui_reset_single_player_local_player_controllers(void)
{
	csmemset(player_ui_globals.single_player_local_player_controllers, NONE, sizeof(player_ui_globals.single_player_local_player_controllers));
}

void player_ui_set_single_player_local_player_controller(short local_player_index, short controller_index)
{
	match_vassert(THIS_FILE, 103, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS, "invalid local player index");
	match_vassert(THIS_FILE, 105, controller_index>=0 && controller_index<MAXIMUM_GAMEPADS, "invalid controller index");

	player_ui_globals.single_player_local_player_controllers[local_player_index] = controller_index;
}

short player_ui_get_single_player_local_player_controller(short index)
{
	match_vassert(THIS_FILE, 116, index>=0 && index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS, "invalid local player index");

	return player_ui_globals.single_player_local_player_controllers[index];
}

short player_ui_get_single_player_local_player_from_controller(short gamepad_index)
{
	short result = NONE;
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		if (player_ui_globals.single_player_local_player_controllers[local_player_index] == gamepad_index)
		{
			result = local_player_index;
			break;
		}
	}

	return result;
}

void player_ui_local_player_joined_multiplayer_game(short local_player_index)
{
	match_assert(THIS_FILE, 141, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	player_ui_globals.local_players[local_player_index].wants_to_play_multiplayer = TRUE;
}

boolean player_ui_local_player_wants_to_play_multiplayer(short local_player_index)
{
	match_assert(THIS_FILE, 150, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	return player_ui_globals.local_players[local_player_index].wants_to_play_multiplayer;
}

void player_ui_clear_multiplayer_joins(void)
{
	long local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		player_ui_globals.local_players[local_player_index].wants_to_play_multiplayer = FALSE;
		reset_local_player_profile((short)local_player_index);
	}
}

void player_ui_clear_multiplayer_variant(void)
{
	player_ui_globals.game_variant_specified = FALSE;
	game_connection_set(_game_connection_local);
	game_engine_dispose();
	game_set_game_variant(NULL);
}

void player_ui_set_active_player_profile(short local_player_index, long saved_game_file_index, struct player_profile *profile)
{
	match_assert(THIS_FILE, 186, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS) && (profile != NULL));

	player_ui_globals.local_players[local_player_index].profile_index = saved_game_file_index;
	csmemcpy(&player_ui_globals.local_players[local_player_index].profile, profile, sizeof(struct player_profile));
	set_local_player_controls_from_player_profile(local_player_index);
}

void player_ui_get_active_player_profile(short local_player_index, struct player_profile *profile)
{
	match_assert(THIS_FILE, 198, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS) && (profile != NULL));

	csmemcpy(profile, &player_ui_globals.local_players[local_player_index].profile, sizeof(struct player_profile));
}

long player_ui_get_active_player_profile_index(short local_player_index)
{
	match_assert(THIS_FILE, 208, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	return player_ui_globals.local_players[local_player_index].profile_index;
}

void player_ui_set_game_variant(struct game_variant *variant)
{
	match_assert(THIS_FILE, 216, variant);

	csmemcpy(&player_ui_globals.game_variant, variant, sizeof(struct game_variant));
	player_ui_globals.game_variant_specified = TRUE;
}

boolean player_ui_game_variant_specified(struct game_variant *variant)
{
	match_assert(THIS_FILE, 227, variant);

	if (player_ui_globals.game_variant_specified)
	{
		csmemcpy(variant, &player_ui_globals.game_variant, sizeof(struct game_variant));
	}

	return player_ui_globals.game_variant_specified;
}

boolean player_ui_rumble_disabled(short local_player_index)
{
	match_assert(THIS_FILE, 240, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	return player_ui_globals.local_players[local_player_index].profile.controller_settings.vibration_disabled;
}

boolean player_ui_get_path_to_local_player_profile_directory(short local_player_index, char *path)
{
	match_assert(THIS_FILE, 251, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	return player_profile_get_enclosing_directory_path(player_ui_globals.local_players[local_player_index].profile_index, path);
}

void player_ui_fast_setup_network_server(void)
{
	ui_widgets_close_all();
	dispose_global_network_game_server();
	dispose_global_network_game_client();
	game_connection_set(_game_connection_local);
	main_set_multiplayer_map_name("");
	player_ui_globals.game_variant_specified = FALSE;

	if (ui_widget_load_by_name_or_tag("ui\\shell\\main_menu\\multiplayer_type_select\\connected\\pregame\\connected_pregame_screen",
		NONE, NULL, NONE, NONE, NONE, NONE))
	{
		game_engine_playlist_initialize();
		network_game_accept_remote_connections(TRUE);

		if (create_global_network_game_server() && create_global_network_game_client())
		{
			game_engine_playlist_begin();
			game_connection_set(_game_connection_network_server);
		}
		else
		{
			dispose_global_network_game_server();
			dispose_global_network_game_client();
			network_game_accept_remote_connections(FALSE);
			error(_error_silent, "failed to initiate a multiplayer game server");
			main_goto_main_menu();
		}
	}
	else
	{
		error(_error_silent, "failed to load network pregame screen... maybe you ran this from some place other than the game shell UI?");
		main_goto_main_menu();
	}
}

struct player_profile *player_ui_get_edit_player_profile(void)
{
	return saved_game_file_get_type(player_ui_globals.edit_profile_index) == _saved_game_file_player_profile ?
		&player_ui_globals.edit_profile.player : NULL;
}

struct game_variant *player_ui_get_edit_playlist_profile(void)
{
	return saved_game_file_get_type(player_ui_globals.edit_profile_index) == _saved_game_file_playlist_profile ?
		&player_ui_globals.edit_profile.playlist : NULL;
}

void player_ui_begin_editing_profile(long saved_game_file_index)
{
	clear_profile_edit_data();

	switch (saved_game_file_get_type(saved_game_file_index))
	{
	default:
		error(_error_silent, "invalid profile index (#%08lX)", saved_game_file_index);
		break;
	case _saved_game_file_playlist_profile:
		if (playlist_profile_get(saved_game_file_index, &player_ui_globals.edit_profile.playlist))
		{
			player_ui_globals.edit_profile_index = saved_game_file_index;
			ustrncpy(player_ui_globals.original_edit_profile_name, player_ui_globals.edit_profile.playlist.human_readable_game_description, MAXIMUM_EDIT_PROFILE_NAME_LENGTH - 1);
			player_ui_globals.original_edit_profile_name[MAXIMUM_EDIT_PROFILE_NAME_LENGTH - 1] = 0;
		}
		else
		{
			error(_error_silent, "failed to retrieve playlist profile #%08lX for editing", saved_game_file_index);
		}
		break;
	case _saved_game_file_player_profile:
		if (player_profile_get(saved_game_file_index, &player_ui_globals.edit_profile.player))
		{
			player_ui_globals.edit_profile_index = saved_game_file_index;
			ustrncpy(player_ui_globals.original_edit_profile_name, player_ui_globals.edit_profile.player.player_name, MAXIMUM_EDIT_PROFILE_NAME_LENGTH - 1);
			player_ui_globals.original_edit_profile_name[MAXIMUM_EDIT_PROFILE_NAME_LENGTH - 1] = 0;
		}
		else
		{
			error(_error_silent, "failed to retrieve player profile #%08lX for editing", saved_game_file_index);
		}
		break;
	}
}

boolean player_ui_save_profile(void)
{
	boolean result = FALSE;

	switch (saved_game_file_get_type(player_ui_globals.edit_profile_index))
	{
	default:
		error(_error_silent, "failed to save profile because we are not editing one");
		break;
	case _saved_game_file_playlist_profile:
		if (ustrcmp(player_ui_globals.original_edit_profile_name, player_ui_globals.edit_profile.playlist.human_readable_game_description) != 0 &&
			playlist_profile_is_default(player_ui_globals.edit_profile_index))
		{
			long new_index = playlist_profile_new(0, player_ui_globals.edit_profile.playlist.human_readable_game_description);

			player_ui_globals.edit_profile.playlist.flags = 0;

			if (new_index != NONE)
			{
				playlist_profile_save(new_index, &player_ui_globals.edit_profile.playlist);
				result = TRUE;
			}
			else
			{
				error(_error_silent, "failed to save renamed profile to disk");
			}
		}
		else
		{
			playlist_profile_save(player_ui_globals.edit_profile_index, &player_ui_globals.edit_profile.playlist);
			result = TRUE;
		}

		player_ui_set_game_variant(&player_ui_globals.edit_profile.playlist);
		break;
	case _saved_game_file_player_profile:
		if (ustrcmp(player_ui_globals.original_edit_profile_name, player_ui_globals.edit_profile.player.player_name) != 0 &&
			player_profile_is_default(player_ui_globals.edit_profile_index))
		{
			long new_index = player_profile_new(0, player_ui_globals.edit_profile.player.player_name);

			if (new_index != NONE)
			{
				player_ui_globals.edit_profile.player.flags = 0;
				player_profile_save(new_index, &player_ui_globals.edit_profile.player);
				result = TRUE;
			}
			else
			{
				error(_error_silent, "failed to save renamed profile to disk");
			}
		}
		else
		{
			player_profile_save(player_ui_globals.edit_profile_index, &player_ui_globals.edit_profile.player);
			result = TRUE;
		}

		player_ui_set_active_player_profile(0, player_ui_globals.edit_profile_index, &player_ui_globals.edit_profile.player);
		break;
	}

	clear_profile_edit_data();

	return result;
}

void player_ui_end_editing_profile(void)
{
	clear_profile_edit_data();
}

void player_ui_activate_all_solo_levels(void)
{
	long map_index;

	for (map_index = 0; map_index < NUMBER_OF_SINGLE_PLAYER_LEVELS; map_index++)
	{
		SET_FLAG(player_ui_globals.local_players[0].profile.single_player_map_flags[map_index], _game_difficulty_level_normal, TRUE);
		SET_FLAG(player_ui_globals.local_players[0].profile.single_player_map_flags[map_index], _game_difficulty_level_hard, TRUE);
		SET_FLAG(player_ui_globals.local_players[0].profile.single_player_map_flags[map_index], _game_difficulty_level_impossible, TRUE);
	}

	if (player_ui_globals.local_players[0].profile_index != NONE)
	{
		player_profile_save(player_ui_globals.local_players[0].profile_index, &player_ui_globals.local_players[0].profile);
	}
}

void player0_look_invert_pitch(boolean invert)
{
	player_ui_globals.local_players[0].profile.controller_settings.invert_look = invert;

	if (player_ui_globals.local_players[0].profile_index != NONE)
	{
		player_profile_save(player_ui_globals.local_players[0].profile_index, &player_ui_globals.local_players[0].profile);
	}
}

/* ---------- private code */

static void generate_default_player_profile(struct player_profile *profile)
{
	match_assert(THIS_FILE, 506, profile);

	csmemset(profile, 0, sizeof(struct player_profile));
	profile->controller_settings.button_preset = 0;
	profile->controller_settings.joystick_preset = _joystick_preset_standard;
}

static void set_local_player_controls_from_player_profile(short local_player_index)
{
	struct gamepad_input_preferences preferences = { 0 };
	struct player_profile_controller_settings *settings;

	match_assert(THIS_FILE, 521, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	settings = &player_ui_globals.local_players[local_player_index].profile.controller_settings;

	switch (settings->button_preset)
	{
	case 0:
		preferences.control_to_gamepad_button_mapping[_button_jump] = 0;
		preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = 4;
		preferences.control_to_gamepad_button_mapping[_button_action_reload] = 2;
		preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = 3;
		preferences.control_to_gamepad_button_mapping[_button_melee_attack] = 1;
		preferences.control_to_gamepad_button_mapping[_button_flashlight] = 5;
		preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = 6;
		preferences.control_to_gamepad_button_mapping[_button_fire] = 7;
		preferences.control_to_gamepad_button_mapping[_button_start] = 12;
		preferences.control_to_gamepad_button_mapping[_button_back] = 13;
		preferences.control_to_gamepad_button_mapping[_button_crouch] = 14;
		preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = 15;
		break;
	case 1:
		preferences.control_to_gamepad_button_mapping[_button_jump] = 0;
		preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = 4;
		preferences.control_to_gamepad_button_mapping[_button_action_reload] = 2;
		preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = 3;
		preferences.control_to_gamepad_button_mapping[_button_melee_attack] = 1;
		preferences.control_to_gamepad_button_mapping[_button_flashlight] = 5;
		preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = 7;
		preferences.control_to_gamepad_button_mapping[_button_fire] = 6;
		preferences.control_to_gamepad_button_mapping[_button_start] = 12;
		preferences.control_to_gamepad_button_mapping[_button_back] = 13;
		preferences.control_to_gamepad_button_mapping[_button_crouch] = 14;
		preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = 15;
		break;
	case 2:
		preferences.control_to_gamepad_button_mapping[_button_jump] = 6;
		preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = 4;
		preferences.control_to_gamepad_button_mapping[_button_action_reload] = 2;
		preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = 3;
		preferences.control_to_gamepad_button_mapping[_button_melee_attack] = 1;
		preferences.control_to_gamepad_button_mapping[_button_flashlight] = 5;
		preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = 0;
		preferences.control_to_gamepad_button_mapping[_button_fire] = 7;
		preferences.control_to_gamepad_button_mapping[_button_start] = 12;
		preferences.control_to_gamepad_button_mapping[_button_back] = 13;
		preferences.control_to_gamepad_button_mapping[_button_crouch] = 14;
		preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = 15;
		break;
	}

	switch (settings->joystick_preset)
	{
	case 0:
		preferences.joystick_controls = _joystick_preset_standard;
		break;
	case 1:
		preferences.joystick_controls = _joystick_preset_south_paw;
		break;
	}

	preferences.invert_look = settings->invert_look;

	input_abstraction_update_local_player_preferences(local_player_index, &preferences);
}

static void clear_profile_edit_data(void)
{
	player_ui_globals.original_edit_profile_name[0] = 0;
	player_ui_globals.edit_profile_index = NONE;
}

static void reset_local_player_profile(short local_player_index)
{
	generate_default_player_profile(&player_ui_globals.local_players[local_player_index].profile);
	player_ui_globals.local_players[local_player_index].profile_index = NONE;
	player_ui_globals.single_player_local_player_controllers[local_player_index] = NONE;
}
