/*
PLAYER_UI.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/hud_messaging.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "interface/virtual_keyboard.h"
#include "main/main.h"
#include "memory/data.h"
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
	_saved_game_file_player_profile = 0,
	_saved_game_file_playlist_profile
};

enum
{
	_saved_game_file_default_bit = 30
};

enum
{
	k_number_of_look_sensitivities = 10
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
	boolean joined_multiplayer_game[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	short single_player_local_player_controllers[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	struct game_variant game_variant;
	boolean game_variant_specified;
	long edit_profile_index;
	union player_ui_edit_profile_data edit_profile;
	union player_ui_edit_profile_data original_profile;
	boolean unknown_22c;
};

/* ---------- prototypes */

static void hud_message_to_all(unsigned short const *message);
static void generate_default_player_profile(struct player_profile *profile);
static void set_local_player_controls_from_player_profile(short local_player_index);
static void clear_profile_edit_data(void);
static void reset_local_player_profile(short local_player_index);

/* ---------- globals */

struct player_ui_globals player_ui_globals;

static long player1_last_used_profile_index = NONE;
static char player1_last_used_profile_directory[256];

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
	player_ui_globals.unknown_22c = TRUE;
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
	match_vassert(THIS_FILE, 119, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS, "invalid local player index");
	match_vassert(THIS_FILE, 121, controller_index>=0 && controller_index<MAXIMUM_GAMEPADS, "invalid controller index");

	player_ui_globals.single_player_local_player_controllers[local_player_index] = controller_index;
}

short player_ui_get_single_player_local_player_controller(short index)
{
	match_vassert(THIS_FILE, 132, index>=0 && index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS, "invalid local player index");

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
	match_assert(THIS_FILE, 157, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	player_ui_globals.local_players[local_player_index].wants_to_play_multiplayer = TRUE;
	player_ui_globals.joined_multiplayer_game[local_player_index] = TRUE;
}

boolean player_ui_local_player_wants_to_play_multiplayer(short local_player_index)
{
	match_assert(THIS_FILE, 167, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	return player_ui_globals.local_players[local_player_index].wants_to_play_multiplayer;
}

void player_ui_clear_multiplayer_autojoin_for_local_player(short local_player_index)
{
	match_assert(THIS_FILE, 175, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	player_ui_globals.local_players[local_player_index].wants_to_play_multiplayer = FALSE;
}

void player_ui_autojoin_players_to_next_multiplayer_game(void)
{
	long local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		player_ui_globals.local_players[local_player_index].wants_to_play_multiplayer = player_ui_globals.joined_multiplayer_game[local_player_index];
	}
}

void player_ui_clear_multiplayer_joins(void)
{
	long local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		reset_local_player_profile(local_player_index);
		player_ui_globals.local_players[local_player_index].wants_to_play_multiplayer = FALSE;
		player_ui_globals.joined_multiplayer_game[local_player_index] = FALSE;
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
	match_assert(THIS_FILE, 226, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS) && (profile != NULL));

	player_ui_globals.local_players[local_player_index].profile_index = saved_game_file_index;
	csmemcpy(&player_ui_globals.local_players[local_player_index].profile, profile, sizeof(struct player_profile));
	set_local_player_controls_from_player_profile(local_player_index);
}

void player_ui_get_active_player_profile(short local_player_index, struct player_profile *profile)
{
	match_assert(THIS_FILE, 238, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS) && (profile != NULL));

	csmemcpy(profile, &player_ui_globals.local_players[local_player_index].profile, sizeof(struct player_profile));
}

long player_ui_get_active_player_profile_index(short local_player_index)
{
	if (local_player_index >= 0 && local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
	{
		return player_ui_globals.local_players[local_player_index].profile_index;
	}

	return NONE;
}

short player_ui_get_last_single_player_level_played(short local_player_index)
{
	match_assert(THIS_FILE, 265, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	return player_ui_globals.local_players[local_player_index].profile.last_single_player_map_played;
}

void player_ui_set_game_variant(struct game_variant *variant)
{
	match_assert(THIS_FILE, 273, variant);

	csmemcpy(&player_ui_globals.game_variant, variant, sizeof(struct game_variant));
	player_ui_globals.game_variant_specified = TRUE;
}

boolean player_ui_game_variant_specified(struct game_variant *variant)
{
	match_assert(THIS_FILE, 284, variant);

	if (player_ui_globals.game_variant_specified)
	{
		csmemcpy(variant, &player_ui_globals.game_variant, sizeof(struct game_variant));
	}

	return player_ui_globals.game_variant_specified;
}

boolean player_ui_rumble_disabled(short local_player_index)
{
	if (local_player_index == NONE)
	{
		return FALSE;
	}

	match_assert(THIS_FILE, 305, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	return player_ui_globals.local_players[local_player_index].profile.controller_settings.vibration_disabled;
}

boolean player_ui_autolevel_enabled(short controller_index)
{
	short local_player_index;

	match_assert(THIS_FILE, 320, (controller_index>=0) && (controller_index<MAXIMUM_GAMEPADS));

	if (!network_game_is_active())
	{
		local_player_index = player_ui_get_single_player_local_player_from_controller(controller_index);
	}
	else
	{
		local_player_index = controller_index;
	}

	if (local_player_index == NONE)
	{
		return FALSE;
	}

	match_assert(THIS_FILE, 340, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	return player_ui_globals.local_players[local_player_index].profile.controller_settings.autocenter;
}

boolean player_ui_get_path_to_local_player_profile_directory(short local_player_index, char *path)
{
	if (local_player_index >= 0 && local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS)
	{
		return player_profile_get_enclosing_directory_path(player_ui_globals.local_players[local_player_index].profile_index, path);
	}

	return FALSE;
}

void player_ui_remember_player1_profile(boolean write_to_disk)
{
	if (player_ui_globals.local_players[0].profile_index != player1_last_used_profile_index)
	{
		if (player_ui_globals.local_players[0].profile_index == NONE ||
			!player_profile_get_enclosing_directory_path(player_ui_globals.local_players[0].profile_index, player1_last_used_profile_directory))
		{
			error(_error_silent, "player 1 has no active player profile assigned");
		}

		player1_last_used_profile_index = player_ui_globals.local_players[0].profile_index;
	}

	if (write_to_disk && player1_last_used_profile_directory[0])
	{
		saved_game_file_remember_player1_last_used_profile_directory(player1_last_used_profile_directory);
	}
}

long player_ui_get_player1_last_used_profile_index(void)
{
	if (!player1_last_used_profile_directory[0] &&
		saved_game_file_retrieve_player1_last_used_profile_directory(player1_last_used_profile_directory))
	{
		player1_last_used_profile_index = saved_game_file_find_profile_index_for_directory_path(player1_last_used_profile_directory, _saved_game_file_player_profile);
	}

	return player1_last_used_profile_index;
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

boolean player_ui_edit_profile_is_default_profile(void)
{
	boolean result = FALSE;

	if (player_ui_globals.edit_profile_index != NONE)
	{
		switch (saved_game_file_get_type(player_ui_globals.edit_profile_index))
		{
		case _saved_game_file_player_profile:
		case _saved_game_file_playlist_profile:
			result = TEST_FLAG(player_ui_globals.edit_profile_index, _saved_game_file_default_bit);
			break;
		default:
			error(_error_silent, "unknown saved game file type being edited");
			break;
		}
	}

	return result;
}

boolean player_ui_edit_profile_name_is_dirty(void)
{
	boolean result = FALSE;

	if (player_ui_globals.edit_profile_index != NONE)
	{
		switch (saved_game_file_get_type(player_ui_globals.edit_profile_index))
		{
		default:
			error(_error_silent, "unknown saved game file type being edited");
			break;
		case _saved_game_file_player_profile:
			if (ustrncmp(player_ui_globals.edit_profile.player.player_name, player_ui_globals.original_profile.player.player_name, NUMBEROF(player_ui_globals.edit_profile.player.player_name)) != 0)
			{
				result = TRUE;
			}
			break;
		case _saved_game_file_playlist_profile:
			if (ustrncmp(player_ui_globals.edit_profile.playlist.human_readable_game_description, player_ui_globals.original_profile.playlist.human_readable_game_description, NUMBEROF(player_ui_globals.edit_profile.playlist.human_readable_game_description)) != 0)
			{
				result = TRUE;
			}
			break;
		}
	}
	else
	{
		error(_error_silent, "not currently editing a saved game file");
	}

	return result;
}

boolean player_ui_prompt_user_to_rename_edit_profile(void)
{
	boolean result = FALSE;

	if (player_ui_globals.edit_profile_index != NONE)
	{
		switch (saved_game_file_get_type(player_ui_globals.edit_profile_index))
		{
		default:
			error(_error_silent, "unknown saved game file type being edited");
			break;
		case _saved_game_file_player_profile:
			result = virtual_keyboard_launch(player_ui_globals.edit_profile.player.player_name, sizeof(player_ui_globals.edit_profile.player.player_name), 10);
			break;
		case _saved_game_file_playlist_profile:
			result = virtual_keyboard_launch(player_ui_globals.edit_profile.playlist.human_readable_game_description, sizeof(player_ui_globals.edit_profile.playlist.human_readable_game_description), 10);
			break;
		}
	}
	else
	{
		error(_error_silent, "not currently editing a saved game file");
	}

	return result;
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
	player_ui_globals.edit_profile_index = NONE;

	switch (saved_game_file_get_type(saved_game_file_index))
	{
	default:
		error(_error_silent, "invalid profile index (#%08lX)", saved_game_file_index);
		break;
	case _saved_game_file_playlist_profile:
		if (playlist_profile_get(saved_game_file_index, &player_ui_globals.original_profile.playlist))
		{
			csmemcpy(&player_ui_globals.edit_profile, &player_ui_globals.original_profile, sizeof(struct game_variant));
			player_ui_globals.edit_profile_index = saved_game_file_index;
		}
		else
		{
			error(_error_silent, "failed to retrieve playlist profile #%08lX for editing", saved_game_file_index);
		}
		break;
	case _saved_game_file_player_profile:
		if (player_profile_get(saved_game_file_index, &player_ui_globals.original_profile.player))
		{
			csmemcpy(&player_ui_globals.edit_profile, &player_ui_globals.original_profile, sizeof(struct player_profile));
			player_ui_globals.edit_profile_index = saved_game_file_index;
		}
		else
		{
			error(_error_silent, "failed to retrieve player profile #%08lX for editing", saved_game_file_index);
		}
		break;
	}
}

boolean player_ui_edit_profile_is_dirty(void)
{
	boolean result = FALSE;
	word edit_flags;
	word original_flags;

	if (player_ui_globals.edit_profile_index != NONE)
	{
		switch (saved_game_file_get_type(player_ui_globals.edit_profile_index))
		{
		default:
			error(_error_silent, "unknown profile type being edited");
			break;
		case _saved_game_file_playlist_profile:
		{
			original_flags = player_ui_globals.original_profile.playlist.flags;
			edit_flags = player_ui_globals.edit_profile.playlist.flags;

			player_ui_globals.original_profile.playlist.flags = 0;
			player_ui_globals.edit_profile.playlist.flags = 0;

			if (csmemcmp(&player_ui_globals.original_profile, &player_ui_globals.edit_profile, sizeof(struct game_variant)) != 0)
			{
				result = TRUE;
			}

			player_ui_globals.edit_profile.playlist.flags = edit_flags;
			player_ui_globals.original_profile.playlist.flags = original_flags;
			break;
		}
		case _saved_game_file_player_profile:
		{
			original_flags = player_ui_globals.original_profile.player.flags;
			edit_flags = player_ui_globals.edit_profile.player.flags;

			player_ui_globals.original_profile.player.flags = 0;
			player_ui_globals.edit_profile.player.flags = 0;

			if (csmemcmp(&player_ui_globals.original_profile, &player_ui_globals.edit_profile, sizeof(struct player_profile)) != 0)
			{
				result = TRUE;
			}

			player_ui_globals.edit_profile.player.flags = edit_flags;
			player_ui_globals.original_profile.player.flags = original_flags;
			break;
		}
		}
	}

	return result;
}

boolean player_ui_save_profile(void)
{
	boolean result = FALSE;
	char path[256];

	switch (saved_game_file_get_type(player_ui_globals.edit_profile_index))
	{
	default:
		error(_error_silent, "failed to save profile because we are not editing one");
		break;
	case _saved_game_file_playlist_profile:
#ifdef DEBUG
		if (!player_ui_edit_profile_is_dirty())
		{
			error(_error_silent, "### WARNING: saving player profile even though it hasn't been changed");
		}
#endif

		if (player_ui_globals.edit_profile_index & FLAG(_saved_game_file_default_bit))
		{
			if (ustrncmp(player_ui_globals.edit_profile.player.player_name, player_ui_globals.original_profile.player.player_name, NUMBEROF(player_ui_globals.edit_profile.player.player_name)) != 0)
			{
				long new_index;

				player_ui_globals.edit_profile.playlist.flags &= ~1;
				new_index = playlist_profile_new(0, player_ui_globals.edit_profile.playlist.human_readable_game_description);

				if (new_index != NONE)
				{
					playlist_profile_save(new_index, &player_ui_globals.edit_profile.playlist);
					player_ui_globals.edit_profile_index = new_index;

					if (saved_game_file_get_path_to_enclosing_directory(new_index, path))
					{
						saved_game_file_remember_last_used_multiplayer_variant_directory(path);
					}
					result = TRUE;
				}
				else
				{
					error(_error_silent, "failed to save renamed profile to disk");
				}
			}
			else
			{
				error(_error_silent, "cannot save over default profiles; must rename and save-as a new profile");
			}
		}
		else
		{
			playlist_profile_save(player_ui_globals.edit_profile_index, &player_ui_globals.edit_profile.playlist);

			if (saved_game_file_get_path_to_enclosing_directory(player_ui_globals.edit_profile_index, path))
			{
				saved_game_file_remember_last_used_multiplayer_variant_directory(path);
			}
			result = TRUE;
		}
		break;
	case _saved_game_file_player_profile:
#ifdef DEBUG
		if (player_ui_globals.edit_profile_index & FLAG(_saved_game_file_default_bit))
		{
			error(_error_silent, "### WARNING: saving over a default player profile");
		}
#endif

#ifdef DEBUG
		if (!player_ui_edit_profile_is_dirty())
		{
			error(_error_silent, "### WARNING: saving player profile even though it hasn't been changed");
		}
#endif

		player_profile_save(player_ui_globals.edit_profile_index, &player_ui_globals.edit_profile.player);
		result = TRUE;
		break;
	}

	player_ui_globals.edit_profile_index = NONE;

	return result;
}

void player_ui_end_editing_profile(void)
{
	player_ui_globals.edit_profile_index = NONE;
}

void player_ui_activate_all_solo_levels(void)
{
	long map_index;
	long difficulty;

	for (map_index = 0; map_index < 10; map_index++)
	{
		for (difficulty = 0; difficulty < NUMBER_OF_GAME_DIFFICULTY_LEVELS; difficulty++)
		{
			SET_FLAG(player_ui_globals.local_players[0].profile.single_player_map_flags[map_index], difficulty, TRUE);
		}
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
		long string_list_tag_index = tag_loaded(UNICODE_STRING_LIST_TAG, "ui\\shell\\strings\\temp_strings");

		hud_message_to_all(string_list_tag_index != NONE ? unicode_string_list_get_string(string_list_tag_index, 1) : L"");
		player_profile_save(player_ui_globals.local_players[0].profile_index, &player_ui_globals.local_players[0].profile);
	}

	set_local_player_controls_from_player_profile(0);
}

boolean player0_look_pitch_is_inverted(void)
{
	return player_ui_globals.local_players[0].profile.controller_settings.invert_look;
}

boolean player0_joystick_set_is_normal(void)
{
	byte joystick_preset = player_ui_globals.local_players[0].profile.controller_settings.joystick_preset;

	return joystick_preset == _joystick_preset_standard || joystick_preset == _joystick_preset_south_paw;
}

/* ---------- private code */

static void hud_message_to_all(unsigned short const *message)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (player->local_player_index != NONE)
		{
			hud_print_message(player->local_player_index, message);
		}
	}
}

static void generate_default_player_profile(struct player_profile *profile)
{
	match_assert(THIS_FILE, 873, profile);

	csmemset(profile, 0, sizeof(struct player_profile));
	profile->primary_color_index = NONE;
	profile->controller_settings.button_preset = 0;
	profile->controller_settings.joystick_preset = _joystick_preset_standard;
}

static void set_local_player_controls_from_player_profile(short local_player_index)
{
	struct gamepad_input_preferences preferences = { 0 };
	real pitch_rates[k_number_of_look_sensitivities] = { 40.0f, 50.0f, 60.0f, 70.0f, 80.0f, 90.0f, 100.0f, 110.0f, 120.0f, 130.0f };
	real yaw_rates[k_number_of_look_sensitivities] = { 80.0f, 100.0f, 120.0f, 140.0f, 160.0f, 180.0f, 200.0f, 220.0f, 240.0f, 260.0f };
	struct player_profile_controller_settings *settings;
	short controller_index;
	long sensitivity;
	short pitch_index;
	short yaw_index;

	match_assert(THIS_FILE, 918, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	settings = &player_ui_globals.local_players[local_player_index].profile.controller_settings;
	sensitivity = settings->look_sensitivity - 1;
	pitch_index = PIN(sensitivity, 0, k_number_of_look_sensitivities - 1);
	yaw_index = PIN(sensitivity, 0, k_number_of_look_sensitivities - 1);
	preferences.pitch_rate = pitch_rates[pitch_index];
	preferences.yaw_rate = yaw_rates[yaw_index];
	preferences.joystick_controls = MIN(settings->joystick_preset, NUMBER_OF_JOYSTICK_PRESETS - 1);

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
	case 3:
		preferences.control_to_gamepad_button_mapping[_button_jump] = 0;
		preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = 4;
		preferences.control_to_gamepad_button_mapping[_button_action_reload] = 2;
		preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = 3;
		preferences.control_to_gamepad_button_mapping[_button_melee_attack] = 6;
		preferences.control_to_gamepad_button_mapping[_button_flashlight] = 5;
		preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = 1;
		preferences.control_to_gamepad_button_mapping[_button_fire] = 7;
		preferences.control_to_gamepad_button_mapping[_button_start] = 12;
		preferences.control_to_gamepad_button_mapping[_button_back] = 13;
		preferences.control_to_gamepad_button_mapping[_button_crouch] = 14;
		preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = 15;
		break;
	case 4:
		preferences.control_to_gamepad_button_mapping[_button_jump] = 0;
		preferences.control_to_gamepad_button_mapping[_button_switch_grenade] = 4;
		preferences.control_to_gamepad_button_mapping[_button_action_reload] = 2;
		preferences.control_to_gamepad_button_mapping[_button_switch_weapon] = 3;
		preferences.control_to_gamepad_button_mapping[_button_melee_attack] = 15;
		preferences.control_to_gamepad_button_mapping[_button_flashlight] = 5;
		preferences.control_to_gamepad_button_mapping[_button_throw_grenade] = 6;
		preferences.control_to_gamepad_button_mapping[_button_fire] = 7;
		preferences.control_to_gamepad_button_mapping[_button_start] = 12;
		preferences.control_to_gamepad_button_mapping[_button_back] = 13;
		preferences.control_to_gamepad_button_mapping[_button_crouch] = 14;
		preferences.control_to_gamepad_button_mapping[_button_scope_zoom] = 1;
		break;
	}

	preferences.invert_look = settings->invert_look;
	preferences.invert_aircraft_control = settings->flight_stick_aircraft_controls;

	controller_index = player_ui_globals.single_player_local_player_controllers[local_player_index];

	if (controller_index != NONE)
	{
		input_abstraction_update_local_player_preferences(controller_index, &preferences);
	}
	else
	{
		input_abstraction_update_local_player_preferences(local_player_index, &preferences);
	}
}

static void clear_profile_edit_data(void)
{
	player_ui_globals.edit_profile_index = NONE;
}

static void reset_local_player_profile(short local_player_index)
{
	generate_default_player_profile(&player_ui_globals.local_players[local_player_index].profile);
	player_ui_globals.local_players[local_player_index].profile_index = NONE;
	player_ui_globals.single_player_local_player_controllers[local_player_index] = NONE;
}
