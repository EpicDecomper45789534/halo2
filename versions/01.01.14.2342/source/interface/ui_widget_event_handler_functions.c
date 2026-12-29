/*
UI_WIDGET_EVENT_HANDLER_FUNCTIONS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>

#include "cseries/errors.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "game/game_engine.h"
#include "interface/event_manager.h"
#include "interface/marketing_and_strategic_business_development.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "interface/ui_widget_event_handler_functions.h"
#include "interface/virtual_keyboard.h"
#include "main/console.h"
#include "main/main.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/playlist_profile.h"
#include "saved_games/saved_game_files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\ui_widget_event_handler_functions.c"

enum
{
	NUMBER_OF_SOLO_LEVELS = 10,
	NUMBER_OF_MULTIPLAYER_LEVELS = 13,
	MAXIMUM_PROFILE_LIST_ITEMS = 100,
	SPINNER_LIST_VISIBLE_ITEMS = 3,
	PERSISTANT_MAP_NAME_LENGTH = 255
};

/* ---------- types */

struct list_widget_parameters
{
	short selected_item_index;
	short unknown_02;
	void *items;
	unsigned short item_count;
};

struct solo_level_data
{
	char const *map_name;
	boolean available;
	boolean completed_on_normal;
	boolean completed_on_hard;
	boolean completed_on_impossible;
};

struct persistant_game_data
{
	char map_name[PERSISTANT_MAP_NAME_LENGTH+1];
	short difficulty;
	char level_index;
	boolean valid;
	boolean corrupted;
};

struct cached_player_profile
{
	long saved_game_file_index;
	struct player_profile profile;
};

struct cached_game_variant
{
	long saved_game_file_index;
	struct game_variant variant;
};

/* ---------- macros */

#define list_widget_parameters(widget) ((struct list_widget_parameters *)(widget)->parameters)
#define text_box_widget_text(widget) (*(wchar_t **)(widget)->parameters)

/* ---------- prototypes */

static boolean widget_event_function_null(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean solo_level_initialize_list_coop(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean solo_level_dispose_list(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean solo_level_set_next_map_name(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean difficulty_set(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean start_new_game(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean pause_game_restart_at_checkpoint(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean pause_game_restart_level(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean pause_game_quit_to_main_menu(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean clear_multiplayer_player_joins(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_wants_to_join_multiplayer_game(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_server_list_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_start_new_server(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_join_game_from_server_list(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_server_list_dispose(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_cancel(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean split_screen_game_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean coop_game_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean main_menu_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_type_menu_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_pick_quick_start_play_stage(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_level_list_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_level_list_dispose(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_level_select(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_profiles_list_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_profiles_list_dispose(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_profile_set_for_game(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean multiplayer_game_swap_teams(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean netgame_join_player(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profiles_list_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profiles_list_dispose(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_set_for_game_3wide(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_set_for_game_1wide(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_begin_editing(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_end_editing(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_set_game_engine(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_name(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_ctf_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_koth_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_slayer_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_oddball_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_racing_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_player_options(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_item_options(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_change_indicator_options(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_game_engine(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_name(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_ctf_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_koth_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_slayer_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_oddball_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_racing_rules(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_player_options(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_item_options(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_initialize_indicator_options(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean playlist_profile_save_changes(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_color_picker_menu_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_color_picker_menu_dispose(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_color_picker_select_color(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_begin_editing(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_end_editing(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_change_name(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_save_changes(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_initialize_controller_settings(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_initialize_advanced_controller_settings(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_change_controller_settings(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean player_profile_change_advanced_controller_settings(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_remove_local_player(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean switch_from_main_menu_to_single_player(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean delete_player_profile_request(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean delete_playlist_profile_request(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean delete_player_profile_final(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean delete_playlist_profile_final(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean cancel_profile_delete(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean create_and_begin_editing_new_gametype_profile(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean create_and_begin_editing_new_player_profile(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_start_faster(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_start_slower(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_server_accept_connections(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_server_defer_game_start(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean network_game_server_allow_game_start(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean disable_widget_if_no_xdemos(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean run_xdemos(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean single_player_reset_controller_choices(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean single_player_set_player1_controller_choice(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean single_player_set_player2_controller_choice(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean display_error_if_no_network_connection(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean start_network_game_if_no_advertised_servers(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean netgame_unjoin_player(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean close_calling_widget_if_not_editing_profile(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean exit_to_xbox_dashboard(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean new_campaign_chosen(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean new_campaign_decision(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean go_back_twice_next_time(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean difficulty_menu_initialize(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean begin_music_fade_out(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean new_campaign_if_no_custom_player_profiles_exist(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);
static boolean solo_level_initialize_list_single_player(struct widget_instance *widget, struct event_record *event, boolean *widget_deleted);

/* ---------- globals */

extern struct cached_player_profile cached_player_profile[SPINNER_LIST_VISIBLE_ITEMS];
extern struct cached_game_variant cached_variant_profile[SPINNER_LIST_VISIBLE_ITEMS];

static ui_widget_event_handler_function event_handler_function_table[NUMBER_OF_UI_WIDGET_EVENT_HANDLER_FUNCTIONS] =
{
	widget_event_function_null,
	widget_event_function_list_widget_goto_next_item,
	widget_event_function_list_widget_goto_previous_item,
	widget_event_function_null,
	widget_event_function_null,
	solo_level_initialize_list_single_player,
	solo_level_initialize_list_coop,
	solo_level_dispose_list,
	solo_level_set_next_map_name,
	difficulty_set,
	start_new_game,
	pause_game_restart_at_checkpoint,
	pause_game_restart_level,
	pause_game_quit_to_main_menu,
	clear_multiplayer_player_joins,
	player_wants_to_join_multiplayer_game,
	network_game_server_list_initialize,
	network_game_start_new_server,
	network_server_list_dispose,
	network_game_cancel,
	network_game_join_game_from_server_list,
	split_screen_game_initialize,
	coop_game_initialize,
	main_menu_initialize,
	multiplayer_type_menu_initialize,
	multiplayer_pick_quick_start_play_stage,
	multiplayer_level_list_initialize,
	multiplayer_level_list_dispose,
	multiplayer_level_select,
	multiplayer_profiles_list_initialize,
	multiplayer_profiles_list_dispose,
	multiplayer_profile_set_for_game,
	multiplayer_game_swap_teams,
	netgame_join_player,
	player_profiles_list_initialize,
	player_profiles_list_dispose,
	player_profile_set_for_game_3wide,
	player_profile_set_for_game_1wide,
	playlist_profile_begin_editing,
	playlist_profile_end_editing,
	playlist_profile_set_game_engine,
	playlist_profile_change_name,
	playlist_profile_change_ctf_rules,
	playlist_profile_change_koth_rules,
	playlist_profile_change_slayer_rules,
	playlist_profile_change_oddball_rules,
	playlist_profile_change_racing_rules,
	playlist_profile_change_player_options,
	playlist_profile_change_item_options,
	playlist_profile_change_indicator_options,
	playlist_profile_initialize_game_engine,
	playlist_profile_initialize_name,
	playlist_profile_initialize_ctf_rules,
	playlist_profile_initialize_koth_rules,
	playlist_profile_initialize_slayer_rules,
	playlist_profile_initialize_oddball_rules,
	playlist_profile_initialize_racing_rules,
	playlist_profile_initialize_player_options,
	playlist_profile_initialize_item_options,
	playlist_profile_initialize_indicator_options,
	playlist_profile_save_changes,
	player_profile_color_picker_menu_initialize,
	player_profile_color_picker_menu_dispose,
	player_profile_color_picker_select_color,
	player_profile_begin_editing,
	player_profile_end_editing,
	player_profile_change_name,
	player_profile_save_changes,
	player_profile_initialize_controller_settings,
	player_profile_initialize_advanced_controller_settings,
	player_profile_change_controller_settings,
	player_profile_change_advanced_controller_settings,
	network_game_remove_local_player,
	switch_from_main_menu_to_single_player,
	delete_player_profile_request,
	delete_playlist_profile_request,
	delete_player_profile_final,
	delete_playlist_profile_final,
	cancel_profile_delete,
	create_and_begin_editing_new_gametype_profile,
	create_and_begin_editing_new_player_profile,
	network_game_start_faster,
	network_game_start_slower,
	network_game_server_accept_connections,
	network_game_server_defer_game_start,
	network_game_server_allow_game_start,
	disable_widget_if_no_xdemos,
	run_xdemos,
	single_player_reset_controller_choices,
	single_player_set_player1_controller_choice,
	single_player_set_player2_controller_choice,
	display_error_if_no_network_connection,
	start_network_game_if_no_advertised_servers,
	netgame_unjoin_player,
	close_calling_widget_if_not_editing_profile,
	exit_to_xbox_dashboard,
	new_campaign_chosen,
	new_campaign_decision,
	go_back_twice_next_time,
	difficulty_menu_initialize,
	begin_music_fade_out,
	new_campaign_if_no_custom_player_profiles_exist
};

static char *event_handler_function_names[NUMBER_OF_UI_WIDGET_EVENT_HANDLER_FUNCTIONS] =
{
	"NULL",
	"list goto next item",
	"list goto previous item",
	"unused",
	"unused",
	"initialize sp level list solo",
	"initialize sp level list coop",
	"dispose sp level list",
	"solo level set map",
	"set difficulty",
	"start new game",
	"pause game restart at checkpoint",
	"pause game restart level",
	"pause game return to main menu",
	"clear multiplayer player joins",
	"join controller to mp game",
	"initialize net game server list",
	"start network game server",
	"dispose net game server list",
	"shutdown network game",
	"net game join from server list",
	"split screen game initialize",
	"coop game initialize",
	"main menu intialize",
	"mp type menu initialize",
	"pick play stage for quick start",
	"mp level list initialize",
	"mp level list dispose",
	"mp level select",
	"mp profiles list initialize",
	"mp profiles list dispose",
	"mp profile set for game",
	"swap player team",
	"net game join player",
	"player profile list initialize",
	"player profile list dispose",
	"3wide plyr prof set for game",
	"1wide plyr prof set for game",
	"mp profile begin editing",
	"mp profile end editing",
	"mp profile set game engine",
	"mp profile change name",
	"mp profile set ctf rules",
	"mp profile set koth rules",
	"mp profile set slayer rules",
	"mp profile set oddball rules",
	"mp profile set racing rules",
	"mp profile set player options",
	"mp profile set item options",
	"mp profile set indicator opts",
	"mp profile init game engine",
	"mp profile init name",
	"mp profile init ctf rules",
	"mp profile init koth rules",
	"mp profile init slayer rules",
	"mp profile init oddball rules",
	"mp profile init racing rules",
	"mp profile init player opts",
	"mp profile init item options",
	"mp profile init indicator opts",
	"mp profile save changes",
	"color picker menu initialize",
	"color picker menu dispose",
	"color picker select color",
	"player profile begin editing",
	"player profile end editing",
	"player profile change name",
	"player profile save changes",
	"plyr prf init cntl settings",
	"plyr prf init adv cntl set",
	"plyr prf save cntl settings",
	"plyr prf save adv cntl set",
	"mp game player quit",
	"main menu switch to solo game",
	"request del player profile",
	"request del playlist profile",
	"final del player profile",
	"final del playlist profile",
	"cancel profile delete",
	"create&edit playlist profile",
	"create&edit player profile",
	"net game speed start",
	"net game delay start",
	"net server accept conx",
	"net server defer start",
	"net server allow start",
	"disable if no xdemos",
	"run xdemos",
	"sp reset controller choices",
	"sp set p1 controller choice",
	"sp set p2 controller choice",
	"error if no network connection",
	"start server if none advertised",
	"net game unjoin player",
	"close if not editing profile",
	"exit to xbox dashboard",
	"new campaign chosen",
	"new campaign decision",
	"pop history stack once",
	"difficulty menu init",
	"begin music fade out",
	"new game if no plyr profiles"
};

struct enum_definition event_handler_functions = { NUMBER_OF_UI_WIDGET_EVENT_HANDLER_FUNCTIONS, event_handler_function_names };

static long selected_saved_game_file_index = NONE;

static char const *solo_level_map_names[NUMBER_OF_SOLO_LEVELS] =
{
	"levels\\a10\\a10",
	"levels\\a30\\a30",
	"levels\\a50\\a50",
	"levels\\b30\\b30",
	"levels\\b40\\b40",
	"levels\\c10\\c10",
	"levels\\c20\\c20",
	"levels\\c40\\c40",
	"levels\\d20\\d20",
	"levels\\d40\\d40"
};

static long last_player1_profile_index = NONE;
static long corrupted_saved_game_warning_profile_index = NONE;

static char *multiplayer_level_map_names[NUMBER_OF_MULTIPLAYER_LEVELS] =
{
	"levels\\test\\beavercreek\\beavercreek",
	"levels\\test\\sidewinder\\sidewinder",
	"levels\\test\\damnation\\damnation",
	"levels\\test\\ratrace\\ratrace",
	"levels\\test\\prisoner\\prisoner",
	"levels\\test\\hangemhigh\\hangemhigh",
	"levels\\test\\chillout\\chillout",
	"levels\\test\\carousel\\carousel",
	"levels\\test\\boardingaction\\boardingaction",
	"levels\\test\\bloodgulch\\bloodgulch",
	"levels\\test\\wizard\\wizard",
	"levels\\test\\putput\\putput",
	"levels\\test\\longest\\longest"
};

static short new_campaign_controller_index = NONE;

static wchar_t new_campaign_profile_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH+1];

struct solo_level_data single_player_level_data[NUMBER_OF_SOLO_LEVELS] = { 0 };
struct persistant_game_data persistant_game_data_info = { 0 };

/* ---------- public code */

boolean ui_widget_event_handler_function_invoke(
	struct widget_instance *widget,
	struct event_record *event,
	short function,
	boolean *widget_deleted)
{
	boolean result;

	match_assert(THIS_FILE, 478, (widget != NULL) && (widget_deleted != NULL));

	if (function >= 0 && (unsigned short)function < NUMBER_OF_UI_WIDGET_EVENT_HANDLER_FUNCTIONS)
	{
		result = event_handler_function_table[function](widget, event, widget_deleted);
		if (!result)
		{
			console_warning("event handler '%s' failed", event_handler_function_names[function]);
		}
	}
	else
	{
		error(_error_silent, "invalid event_handler_function");
		result = FALSE;
	}

	return result;
}

/* ---------- private code */

static boolean widget_event_function_null(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	return TRUE;
}

static boolean solo_level_initialize_list_coop(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	short level[2];
	short difficulty[2];
	struct player_profile profile[2];
	struct ui_widget_definition *definition;
	int i;

	csmemset(single_player_level_data, 0, sizeof(single_player_level_data));
	player_ui_get_active_player_profile(0, &profile[0]);
	player_profile_get_highest_completed_solo_level(&profile[0], &level[0], &difficulty[0]);
	player_ui_get_active_player_profile(1, &profile[1]);
	player_profile_get_highest_completed_solo_level(&profile[1], &level[1], &difficulty[1]);

	for (i = 0; i < NUMBER_OF_SOLO_LEVELS; i++)
	{
		single_player_level_data[i].map_name = solo_level_map_names[i];
		if (profile[0].single_player_map_flags[i] || i == level[0] + 1 ||
			profile[1].single_player_map_flags[i] || i == level[1] + 1 || i == 0)
		{
			int flags = (char)profile[0].single_player_map_flags[i] | (char)profile[1].single_player_map_flags[i];

			single_player_level_data[i].available = TRUE;
			single_player_level_data[i].completed_on_normal = TEST_FLAG(flags, 1);
			single_player_level_data[i].completed_on_hard = TEST_FLAG(flags, 2);
			single_player_level_data[i].completed_on_impossible = TEST_FLAG(flags, 3);
		}
	}

	definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 689, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'solo level list' widget");
	match_vassert(THIS_FILE, 690, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'solo level list' widget");

	list_widget_parameters(widget)->items = single_player_level_data;
	list_widget_parameters(widget)->item_count = NUMBER_OF_SOLO_LEVELS;
	list_widget_parameters(widget)->selected_item_index = PIN(player_ui_get_last_single_player_level_played(0), 0, NUMBER_OF_SOLO_LEVELS - 1);

	return TRUE;
}

static boolean solo_level_dispose_list(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	csmemset(single_player_level_data, 0, sizeof(single_player_level_data));
	list_widget_parameters(widget)->items = NULL;
	list_widget_parameters(widget)->item_count = 0;

	return TRUE;
}

static boolean solo_level_set_next_map_name(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;
	short i;

	match_vassert(THIS_FILE, 724,
		list_widget_parameters(widget)->selected_item_index >= 0 && list_widget_parameters(widget)->selected_item_index < NUMBER_OF_SOLO_LEVELS,
		"I don't think this is the solo level list widget");

	switch (player_spawn_count)
	{
	default:
		error(_error_silent, "invalid player count for single player game");
		break;
	case 1:
		{
			struct player_profile profile;
			short level;
			short difficulty;

			player_ui_get_active_player_profile(0, &profile);
			player_profile_get_highest_completed_solo_level(&profile, &level, &difficulty);
			if (profile.single_player_map_flags[list_widget_parameters(widget)->selected_item_index] ||
				list_widget_parameters(widget)->selected_item_index == level + 1 ||
				list_widget_parameters(widget)->selected_item_index == 0)
			{
				result = TRUE;
			}
			player_ui_remember_player1_profile(FALSE);
		}
	case 2:
		{
			struct player_profile profile;
			short level;
			short difficulty;

			for (i = 0; i <= 1; i++)
			{
				player_ui_get_active_player_profile(i, &profile);
				player_profile_get_highest_completed_solo_level(&profile, &level, &difficulty);
				if (profile.single_player_map_flags[list_widget_parameters(widget)->selected_item_index] ||
					list_widget_parameters(widget)->selected_item_index == level + 1 ||
					list_widget_parameters(widget)->selected_item_index == 0)
				{
					result = TRUE;
					break;
				}
			}
		}
		break;
	}

	if (result == TRUE)
	{
		main_set_map_name(solo_level_map_names[list_widget_parameters(widget)->selected_item_index]);
		main_defer_map_map_change();
	}
	else
	{
		error(_error_silent, "this level is unavailable to you!");
		ui_play_audio_feedback_sound(4);
	}

	return result;
}

static boolean difficulty_set(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	match_vassert(THIS_FILE, 787,
		list_widget_parameters(widget)->selected_item_index >= 0 && list_widget_parameters(widget)->selected_item_index < 4,
		"I don't think this is the difficulty list widget");

	main_set_difficulty(list_widget_parameters(widget)->selected_item_index);
	ui_play_audio_feedback_sound(2);

	return TRUE;
}

static boolean start_new_game(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	main_set_difficulty(1);
	main_set_map_name(solo_level_map_names[0]);
	game_connection_set(0);
	main_menu_switch_to_single_player();
	player_ui_remember_player1_profile(FALSE);

	return TRUE;
}

static boolean pause_game_restart_at_checkpoint(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	main_revert_map();

	return TRUE;
}

static boolean pause_game_restart_level(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	main_reset_map();

	return TRUE;
}

static boolean pause_game_quit_to_main_menu(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	game_state_save_to_persistent_storage();
	main_goto_main_menu();

	return TRUE;
}

static boolean clear_multiplayer_player_joins(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	dispose_global_network_game_client();
	dispose_global_network_game_server();
	player_ui_clear_multiplayer_joins();
	player_ui_clear_multiplayer_variant();

	return TRUE;
}

static boolean player_wants_to_join_multiplayer_game(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	match_vassert(THIS_FILE, 873, widget->local_player_index != NONE, "need a specific local player index when joining a multiplayer game");

	player_ui_local_player_joined_multiplayer_game(widget->local_player_index);

	return TRUE;
}

static boolean network_game_server_list_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;

	dispose_global_network_game_client();
	dispose_global_network_game_server();
	player_ui_clear_multiplayer_variant();

	if (create_global_network_game_client())
	{
		game_connection_set(1);
	}
	else
	{
		error(_error_silent, "failed to create network client to initiate game search");
		result = FALSE;
	}

	return result;
}

static boolean network_game_start_new_server(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;

	dispose_global_network_game_client();
	player_ui_clear_multiplayer_variant();
	network_game_accept_remote_connections(TRUE);

	if (!global_network_game_server_get())
	{
		game_engine_playlist_initialize();
		result = create_global_network_game_server();
		if (result == TRUE)
		{
			network_game_server_pause_countdown(global_network_game_server_get(), TRUE);
			game_engine_playlist_begin();
			game_connection_set(2);
		}
	}

	if (result && !global_network_game_client_get())
	{
		result = create_global_network_game_client();
	}

	if (!result)
	{
		dispose_global_network_game_server();
		dispose_global_network_game_client();
		network_game_accept_remote_connections(FALSE);
		player_ui_clear_multiplayer_variant();
		error(_error_silent, "failed to initiate a multiplayer game server");
	}

	return result;
}

static boolean network_game_join_game_from_server_list(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;

	if (widget->focused_child && list_widget_parameters(widget)->selected_item_index >= 0)
	{
		if (list_widget_parameters(widget)->selected_item_index < list_widget_parameters(widget)->item_count &&
			list_widget_parameters(widget)->items)
		{
			if (list_widget_parameters(widget)->item_count > 0)
			{
				struct advertised_game_data *game = ((struct advertised_game_data **)list_widget_parameters(widget)->items)[list_widget_parameters(widget)->selected_item_index];

				if (game->open == TRUE)
				{
					if (game->platform == 0)
					{
						struct transport_address address = { 0 };

						transport_client_start(game->host_address, game->key, game, 5150, &address);
						if (address.address.ipv4_address && address.port)
						{
							struct network_game_join_parameters parameters;

							parameters.password[0] = 0;
							network_game_generate_join_game_token(parameters.join_token);

							if (network_game_client_initiate_join_game(global_network_game_client_get(), game, &parameters, &address))
							{
								struct widget_instance *topmost_parent = widget_instance_get_topmost_parent(widget);

								if (!ui_widget_load_by_name_or_tag(
									"ui\\shell\\main_menu\\multiplayer_type_select\\connected\\pregame\\connected_pregame_screen",
									NONE,
									NULL,
									NONE,
									topmost_parent->ui_widget_tag_index,
									widget->parent ? widget->parent->ui_widget_tag_index : NONE,
									widget_instance_get_child_index_from_parent(widget)))
								{
									error(_error_silent, "event handler failed to spawn widget");
								}
								else
								{
									game_connection_set(1);
									result = TRUE;
								}
								*widget_deleted = TRUE;
							}
							else
							{
								network_game_abort();
								error(_error_silent, "failed to initiate join game procedures");
							}
						}
						else
						{
							error(_error_silent, "attempted to join a network game with a bogus address");
						}
					}
					else
					{
						error(_error_silent, "attempted to join a network game running on a different platform than the local system");
					}
				}
				else
				{
					error(_error_silent, "attempted to join a closed game");
					ui_play_audio_feedback_sound(4);
				}
			}
			else
			{
				error(_error_silent, "unable to join server: there are no servers in the server list (maybe the server list was disposed?)");
			}
		}
		else
		{
			error(_error_silent, "unable to join server: this doesn't look like a valid server list to me... or the server list has been disposed?");
		}
	}

	return result;
}

static boolean network_server_list_dispose(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	list_widget_parameters(widget)->items = NULL;
	list_widget_parameters(widget)->item_count = 0;

	return TRUE;
}

static boolean network_game_cancel(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	dispose_global_network_game_server();
	dispose_global_network_game_client();
	player_ui_clear_multiplayer_variant();

	return TRUE;
}

static boolean split_screen_game_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;

	network_game_accept_remote_connections(FALSE);

	if (!global_network_game_server_get())
	{
		game_engine_playlist_initialize();
		result = create_global_network_game_server();
		if (result == TRUE)
		{
			game_engine_playlist_begin();
			game_connection_set(2);
		}
	}

	if (result && !global_network_game_client_get())
	{
		result = create_global_network_game_client();
	}

	if (!result)
	{
		dispose_global_network_game_server();
		dispose_global_network_game_client();
		player_ui_clear_multiplayer_variant();
		error(_error_silent, "failed to initiate split screen game networking");
	}

	return result;
}

static boolean coop_game_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	player_spawn_count = 2;

	return TRUE;
}

static boolean main_menu_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	player_ui_clear_multiplayer_joins();
	player_ui_clear_multiplayer_variant();
	dispose_global_network_game_client();
	dispose_global_network_game_server();
	network_game_accept_remote_connections(FALSE);
	player_spawn_count = 1;
	player_ui_end_editing_profile();

	if (!ui_main_menu_music_active())
	{
		ui_start_main_menu_music();
	}

	return TRUE;
}

static boolean multiplayer_type_menu_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	player_spawn_count = 1;

	return TRUE;
}

static boolean multiplayer_pick_quick_start_play_stage(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	game_engine_playlist_initialize();
	game_engine_playlist_next(NULL, NULL, 4);
	network_game_set_quickstart_local();

	return TRUE;
}

static boolean multiplayer_level_list_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct ui_widget_definition *definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	char map_name[256];

	match_vassert(THIS_FILE, 1228, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'multiplayer level list' widget");
	match_vassert(THIS_FILE, 1229, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'multiplayer level list' widget");

	list_widget_parameters(widget)->items = multiplayer_level_map_names;
	list_widget_parameters(widget)->item_count = NUMBER_OF_MULTIPLAYER_LEVELS;

	if (saved_game_file_retrieve_last_used_multiplayer_map(map_name))
	{
		for (list_widget_parameters(widget)->selected_item_index = 0;
			list_widget_parameters(widget)->selected_item_index < NUMBER_OF_MULTIPLAYER_LEVELS;
			list_widget_parameters(widget)->selected_item_index++)
		{
			if (!stricmp(map_name, multiplayer_level_map_names[list_widget_parameters(widget)->selected_item_index]))
			{
				break;
			}
		}
		if (list_widget_parameters(widget)->selected_item_index == NUMBER_OF_MULTIPLAYER_LEVELS)
		{
			list_widget_parameters(widget)->selected_item_index = 0;
		}
	}

	return TRUE;
}

static boolean multiplayer_level_list_dispose(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	list_widget_parameters(widget)->items = NULL;
	list_widget_parameters(widget)->item_count = 0;

	return TRUE;
}

static boolean multiplayer_level_select(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct ui_widget_definition *definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	struct widget_instance *child;
	struct widget_instance *list;
	char const *map_name;
#ifdef DEBUG
	FILE *file;
	char line[64];
#endif
	struct network_game_server *server;
	int i;

	match_vassert(THIS_FILE, 1280, definition->child_widget_references.count == 1, "expected a wrapper widget around the multiplayer level select screen");
	child = widget->children;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, child->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1285,
		definition->type == _widget_type_container && definition->child_widget_references.count == 3,
		"expected the multiplayer level select screen to be a container w/ 3 children");
	child = child->children;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, child->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1288, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'multiplayer level list' widget");
	match_vassert(THIS_FILE, 1289, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'multiplayer level list' widget");
	list = widget->children->children;
	match_vassert(THIS_FILE, 1298,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < NUMBER_OF_MULTIPLAYER_LEVELS,
		"invalid multiplayer level specified from 'multiplayer level list' list widget");

	map_name = multiplayer_level_map_names[list_widget_parameters(list)->selected_item_index];

#ifdef DEBUG
	file = fopen("d:\\map_automation.txt", "r");
	if (file)
	{
		fgets(line, sizeof(line), file);
		line[sizeof(line)-1] = 0;
		csstrtok(line, "\n\r \t");
		map_name = line;
		fclose(file);
	}
#endif

	main_set_multiplayer_map_name(map_name);
	game_engine_override_map_name(map_name);

	server = global_network_game_server_get();
	if (server)
	{
		network_game_server_change_map_name(server, map_name);
	}

	for (i = 0; i < NUMBER_OF_MULTIPLAYER_LEVELS; i++)
	{
		if (!stricmp(map_name, multiplayer_level_map_names[i]))
		{
			saved_game_file_remember_last_used_multiplayer_map(multiplayer_level_map_names[i]);
			break;
		}
	}

	return TRUE;
}

static boolean multiplayer_profiles_list_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct ui_widget_definition *definition;
	long *items;

	selected_saved_game_file_index = NONE;
	csmemset(cached_variant_profile, NONE, sizeof(cached_variant_profile));

	definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1384, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'multiplayer settings list' widget");
	match_vassert(THIS_FILE, 1385, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'multiplayer settings list' widget");

	items = ui_widget_realloc(list_widget_parameters(widget)->items, MAXIMUM_PROFILE_LIST_ITEMS * sizeof(long), THIS_FILE, 1390);
	list_widget_parameters(widget)->items = items;
	if (items)
	{
		long count;
		char path[256];
		unsigned short i;

		count = MAXIMUM_PROFILE_LIST_ITEMS;
		playlist_profiles_enumerate_available_to_local_player_index(0, (unsigned short *)&count, items);
		for (i = (unsigned short)count; i < SPINNER_LIST_VISIBLE_ITEMS; count++, i++)
		{
			items[i] = NONE;
		}
		list_widget_parameters(widget)->item_count = (unsigned short)count;

		if (saved_game_file_retrieve_last_used_multiplayer_variant_directory(path))
		{
			long index = saved_game_file_find_profile_index_for_directory_path(path, 1);

			if (index != NONE)
			{
				for (i = 0; i < (unsigned short)count; i++)
				{
					if (items[i] == index)
					{
						list_widget_parameters(widget)->selected_item_index = i;
						break;
					}
				}
			}
		}
	}

	return TRUE;
}

static boolean multiplayer_profiles_list_dispose(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	if (list_widget_parameters(widget)->items)
	{
		widget_free(list_widget_parameters(widget)->items);
		list_widget_parameters(widget)->items = NULL;
	}
	list_widget_parameters(widget)->item_count = 0;

	return TRUE;
}

static boolean multiplayer_profile_set_for_game(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct ui_widget_definition *definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	struct widget_instance *child;
	struct widget_instance *list;
	long index;

	match_vassert(THIS_FILE, 1465, definition->child_widget_references.count == 1, "expected a wrapper widget around the multiplayer profile select screen");
	child = widget->children;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, child->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1470,
		definition->type == _widget_type_container && definition->child_widget_references.count == 3,
		"expected the multiplayer profile select screen to be a container w/ 3 children");
	child = child->children;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, child->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1473, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'multiplayer profile list' widget");
	match_vassert(THIS_FILE, 1474, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'multiplayer profile list' widget");
	list = widget->children->children;
	match_vassert(THIS_FILE, 1483,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < list_widget_parameters(list)->item_count,
		"invalid multiplayer profile specified from 'multiplayer profile list' list widget");

	index = ((long *)list_widget_parameters(list)->items)[list_widget_parameters(list)->selected_item_index];
	if (index == NONE)
	{
		ui_play_audio_feedback_sound(4);
		result = FALSE;
	}
	else if (!(index & 0x80000000))
	{
		display_error_deferred(_error_warning_saved_game_file_damaged, NONE, TRUE, FALSE);
		ui_play_audio_feedback_sound(4);
		result = FALSE;
	}
	else
	{
		struct game_variant variant;

		if (playlist_profile_get(index, &variant))
		{
			struct network_game_server *server = global_network_game_server_get();
			char path[256];
#ifdef DEBUG
			FILE *file;
#endif

			if (saved_game_file_get_path_to_enclosing_directory(index, path))
			{
				saved_game_file_remember_last_used_multiplayer_variant_directory(path);
			}

#ifdef DEBUG
			file = fopen("d:\\variant_automation.txt", "r");
			if (file)
			{
				char line[128];
				struct game_variant empty_variant;
				struct game_variant automation_variant;

				fgets(line, sizeof(line), file);
				line[sizeof(line)-1] = 0;
				csstrtok(line, "\n\r \t");
				csmemset(&empty_variant, 0, sizeof(empty_variant));
				automation_variant = game_engine_get_variant_by_name(line);
				if (csmemcmp(&automation_variant, &empty_variant, sizeof(automation_variant)))
				{
					variant = automation_variant;
				}
				fclose(file);
			}
#endif

			player_ui_set_game_variant(&variant);
			if (server)
			{
				network_game_server_change_game_variant(server, &variant);
			}
		}
		else
		{
			error(_error_silent, "failed to retrieve user selected game variant");
			result = FALSE;
		}
	}

	return result;
}

static boolean multiplayer_game_swap_teams(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct network_game_data *game;

	match_assert(THIS_FILE, 1572, event);

	game = network_game_get_game();
	if (game && game->variant.universal_variant.teams == TRUE)
	{
		short machine_index = network_game_client_get_local_machine_index();

		if (machine_index != NONE)
		{
			int i;

			for (i = 0; i < 16; i++)
			{
				if (network_player_is_valid(&game->players[i]) &&
					game->players[i].machine_index == machine_index &&
					game->players[i].controller_index == event->controller_index)
				{
					struct network_player player = game->players[i];

					player.team_index = !player.team_index;
					if (!network_game_client_update_local_player_data(global_network_game_client_get(), &player))
					{
						error(_error_silent, "failed to update player's team for multiplayer game");
					}
					break;
				}
			}
		}
	}

	return TRUE;
}

static boolean netgame_join_player(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct network_game_client *client;

	match_assert(THIS_FILE, 1618, event);

	client = global_network_game_client_get();
	if (client)
	{
		short i;

		if (network_game_client_get_state(client, (unsigned short *)&i) == 2)
		{
			struct network_game_data *game = network_game_get_game();
			short machine_index = network_game_client_get_local_machine_index();

			match_assert(THIS_FILE, 1627, game);

			if (machine_index != NONE)
			{
				for (i = 0; i < 16; i++)
				{
					if (network_player_is_valid(&game->players[i]) &&
						game->players[i].machine_index == machine_index &&
						game->players[i].controller_index == event->controller_index)
					{
						goto done;
					}
				}
			}

			if (!network_game_client_add_player(client, event->controller_index))
			{
				network_event("failed to send join request");
			}
		}
	}

done:
	return TRUE;
}

static boolean player_profiles_list_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct ui_widget_definition *definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);

	selected_saved_game_file_index = NONE;
	csmemset(cached_player_profile, NONE, sizeof(cached_player_profile));

	match_vassert(THIS_FILE, 1686, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'player settings list' widget");
	match_vassert(THIS_FILE, 1688,
		definition->child_widget_references.count == 0 || definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS,
		"expected either 1 or 3 list items for 'player settings list' widget");

	list_widget_parameters(widget)->items = ui_widget_realloc(list_widget_parameters(widget)->items, MAXIMUM_PROFILE_LIST_ITEMS * sizeof(long), THIS_FILE, 1693);
	if (list_widget_parameters(widget)->items)
	{
		long count = MAXIMUM_PROFILE_LIST_ITEMS;
		boolean include_create_new = TRUE;
		long index;
		if (definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS)
		{
			include_create_new = FALSE;
		}
		player_profiles_enumerate_available_to_local_player_index(widget->local_player_index, (unsigned short *)&count, list_widget_parameters(widget)->items, include_create_new);

		if (definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS)
		{
			unsigned short i;

			for (i = (unsigned short)count; i < SPINNER_LIST_VISIBLE_ITEMS; count++, i++)
			{
				((long *)list_widget_parameters(widget)->items)[i] = NONE;
			}
		}
		list_widget_parameters(widget)->item_count = (unsigned short)count;

		index = player_ui_get_player1_last_used_profile_index();
		if (index != NONE)
		{
			int i;

			long *items = list_widget_parameters(widget)->items;

			for (i = 0; i < list_widget_parameters(widget)->item_count; i++)
			{
				if (items[i] == index)
				{
					list_widget_parameters(widget)->selected_item_index = i;
					break;
				}
			}
		}
	}

	return TRUE;
}

static boolean player_profiles_list_dispose(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	if (list_widget_parameters(widget)->items)
	{
		widget_free(list_widget_parameters(widget)->items);
		list_widget_parameters(widget)->items = NULL;
	}
	list_widget_parameters(widget)->item_count = 0;

	return TRUE;
}

static boolean player_profile_set_for_game_3wide(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct ui_widget_definition *definition;
	struct widget_instance *list;
	long *items;
	long index;

	match_vassert(THIS_FILE, 1763, event && event->controller_index != NONE, "setting a player profile requires a valid controller index");

	definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1772,
		definition->type == _widget_type_container && definition->child_widget_references.count >= 3,
		"expected the player profile select screen to be a container w/ 3 or more children");
	list = widget->children;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, list->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1775, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'player profile list' widget");
	match_vassert(THIS_FILE, 1776, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'player profile list' widget");
	list = widget->children;
	match_vassert(THIS_FILE, 1784,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < list_widget_parameters(list)->item_count,
		"invalid multiplayer profile specified from 'player profile list' list widget");

	items = list_widget_parameters(list)->items;
	index = items[list_widget_parameters(list)->selected_item_index];
	if (index != NONE)
	{
		if (!(index & 0x80000000))
		{
			display_error_deferred(_error_warning_saved_game_file_damaged, NONE, TRUE, FALSE);
			ui_play_audio_feedback_sound(4);
			*widget_deleted = TRUE;
			result = FALSE;
		}
		else
		{
			struct player_profile profile;

			if (player_profile_get(index, &profile))
			{
				short local_player_index = player_ui_get_single_player_local_player_from_controller(event->controller_index);

				player_ui_set_active_player_profile(
					local_player_index,
					items[list_widget_parameters(list)->selected_item_index],
					&profile);
			}
			else
			{
				error(_error_silent, "failed to retrieve user selected player profile");
				result = FALSE;
			}
		}
	}
	else
	{
		error(_error_silent, "this is not a selectable player profile");
		ui_play_audio_feedback_sound(4);
		result = FALSE;
	}

	return result;
}

static boolean player_profile_set_for_game_1wide(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct ui_widget_definition *definition;
	struct widget_instance *list;
	short controller_index;
	long *items;
	long index;

	match_vassert(THIS_FILE, 1834, event && event->controller_index != NONE, "setting a player profile requires a valid controller index");

	controller_index = event->controller_index;
	for (list = widget->children; list && list->widget_type != _widget_type_spinner_list; list = list->next)
	{
	}
	match_vassert(THIS_FILE, 1838, list, "failed to find the 1-wide spinner list for player profiles (expected it to be a child of this widget)");
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, list->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1845, definition->child_widget_references.count == 0, "expected a code-generated 1-wide spinner list for 'mp player profile list' widget");
	match_vassert(THIS_FILE, 1851,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < list_widget_parameters(list)->item_count,
		"invalid multiplayer profile specified from 'mp player profile list' list widget");

	items = list_widget_parameters(list)->items;
	index = items[list_widget_parameters(list)->selected_item_index];
	if (!(index & 0x80000000))
	{
		display_error_deferred(_error_warning_saved_game_file_damaged, controller_index, TRUE, FALSE);
		ui_play_audio_feedback_sound(4);
		result = FALSE;
	}
	else
	{
		struct player_profile profile;

		if (player_profile_get(index, &profile))
		{
			player_ui_set_active_player_profile(controller_index, items[list_widget_parameters(list)->selected_item_index], &profile);
		}
		else
		{
			error(_error_silent, "failed to retrieve user selected player profile");
			result = FALSE;
		}
	}

	return result;
}

static boolean playlist_profile_begin_editing(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;
	struct ui_widget_definition *definition;
	struct widget_instance *list;
	long index;

	selected_saved_game_file_index = NONE;

	definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1896,
		definition->type == _widget_type_container && definition->child_widget_references.count >= 3,
		"expected the multiplayer profile select screen to be a container w/ 3+ children");
	list = widget->children;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, list->ui_widget_tag_index);
	match_vassert(THIS_FILE, 1899, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'multiplayer profile list' widget");
	match_vassert(THIS_FILE, 1900, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'multiplayer profile list' widget");
	list = widget->children;
	match_vassert(THIS_FILE, 1909,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < list_widget_parameters(list)->item_count,
		"invalid multiplayer profile specified from 'multiplayer profile list' list widget");

	index = ((long *)list_widget_parameters(list)->items)[list_widget_parameters(list)->selected_item_index];
	if (index != NONE)
	{
		if (index & 0x80000000)
		{
			player_ui_begin_editing_profile(index);
			result = TRUE;
		}
		else
		{
			display_error_deferred(_error_warning_saved_game_file_damaged, NONE, TRUE, FALSE);
			ui_play_audio_feedback_sound(4);
		}
	}
	else
	{
		ui_play_audio_feedback_sound(4);
	}

	return result;
}

static boolean playlist_profile_end_editing(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	selected_saved_game_file_index = NONE;
	player_ui_end_editing_profile();

	return TRUE;
}

static boolean playlist_profile_set_game_engine(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;
	struct widget_instance *list = widget->parent;

	match_vassert(THIS_FILE, 1958, list && list->widget_type == _widget_type_column_list, "expected column list for game engine type list");

	if (variant)
	{
		long game_engine_index;

		switch (list_widget_parameters(list)->selected_item_index)
		{
		case 0:
			game_engine_index = _game_engine_ctf;
			break;
		case 1:
			game_engine_index = _game_engine_king;
			break;
		case 2:
			game_engine_index = _game_engine_slayer;
			break;
		case 3:
			game_engine_index = _game_engine_oddball;
			break;
		case 4:
			game_engine_index = _game_engine_race;
			break;
		default:
			error(_error_silent, "unknown game engine option selected");
			game_engine_index = variant->game_engine_index;
			break;
		}

		if (game_engine_index != variant->game_engine_index)
		{
			csmemset(&variant->game_engine_variant, 0, sizeof(variant->game_engine_variant));
		}
		variant->game_engine_index = game_engine_index;
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_change_name(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	if (variant)
	{
		if (!virtual_keyboard_launch(variant->human_readable_game_description, 24, 9))
		{
			error(_error_silent, "failed to invoke virtual keyboard on profile name");
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_change_ctf_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct game_variant *variant = player_ui_get_edit_playlist_profile();

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2040, item, "expected 'assault' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2042, option, "expected 'assault' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.ctf.assault = TRUE;
			break;
		case 1:
			variant->game_engine_variant.ctf.assault = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'assault' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2051, item, "expected 'single flag' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2053, option, "expected 'single flag' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.ctf.single_flag_time = 0;
			break;
		case 1:
			variant->game_engine_variant.ctf.single_flag_time = 1800;
			break;
		case 2:
			variant->game_engine_variant.ctf.single_flag_time = 3600;
			break;
		case 3:
			variant->game_engine_variant.ctf.single_flag_time = 5400;
			break;
		case 4:
			variant->game_engine_variant.ctf.single_flag_time = 9000;
			break;
		case 5:
			variant->game_engine_variant.ctf.single_flag_time = 18000;
			break;
		default:
			error(_error_silent, "unknown option selected in 'single flag' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2066, item, "expected 'flag must reset' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2068, option, "expected 'flag must reset' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.ctf.flag_must_reset = TRUE;
			break;
		case 1:
			variant->game_engine_variant.ctf.flag_must_reset = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'flag must reset' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2077, item, "expected 'flag at home to score' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2079, option, "expected 'flag at home to score' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.ctf.flag_at_home_to_score = TRUE;
			break;
		case 1:
			variant->game_engine_variant.ctf.flag_at_home_to_score = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'flag at home to score' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2088, item, "expected 'captures to win' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2090, option, "expected 'captures to win' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.score_to_win = 1;
			break;
		case 1:
			variant->universal_variant.score_to_win = 3;
			break;
		case 2:
			variant->universal_variant.score_to_win = 5;
			break;
		case 3:
			variant->universal_variant.score_to_win = 10;
			break;
		case 4:
			variant->universal_variant.score_to_win = 15;
			break;
		default:
			error(_error_silent, "unknown option selected in 'captures to win' option spinner list");
			break;
		}

		ui_widgets_pop_stack(widget->local_player_index);
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
	}

	return result;
}

static boolean playlist_profile_change_koth_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct game_variant *variant = player_ui_get_edit_playlist_profile();

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2126, item, "expected 'moving hill' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2128, option, "expected 'moving hill' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.king.moving_hill = TRUE;
			break;
		case 1:
			variant->game_engine_variant.king.moving_hill = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'moving hill' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2137, item, "expected 'score to win' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2139, option, "expected 'score to win' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.score_to_win = 1;
			break;
		case 1:
			variant->universal_variant.score_to_win = 2;
			break;
		case 2:
			variant->universal_variant.score_to_win = 5;
			break;
		case 3:
			variant->universal_variant.score_to_win = 10;
			break;
		case 4:
			variant->universal_variant.score_to_win = 15;
			break;
		default:
			error(_error_silent, "unknown option selected in 'score to win' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2151, item, "expected 'teams' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2153, option, "expected 'teams' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.teams = TRUE;
			break;
		case 1:
			variant->universal_variant.teams = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'teams' option spinner list");
			break;
		}

		ui_widgets_pop_stack(widget->local_player_index);
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_change_slayer_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct game_variant *variant = player_ui_get_edit_playlist_profile();

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2187, item, "expected 'death bonus' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2189, option, "expected 'death bonus' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.slayer.no_death_bonus = FALSE;
			break;
		case 1:
			variant->game_engine_variant.slayer.no_death_bonus = TRUE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'death bonus' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2198, item, "expected 'kill in order' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2200, option, "expected 'kill in order' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.slayer.kill_in_order = TRUE;
			break;
		case 1:
			variant->game_engine_variant.slayer.kill_in_order = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'kill in order' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2209, item, "expected 'kill penalty' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2211, option, "expected 'kill penalty' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.slayer.no_kill_penalty = FALSE;
			break;
		case 1:
			variant->game_engine_variant.slayer.no_kill_penalty = TRUE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'kill penalty' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2220, item, "expected 'kills to win' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2222, option, "expected 'kills to win' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.score_to_win = 5;
			break;
		case 1:
			variant->universal_variant.score_to_win = 10;
			break;
		case 2:
			variant->universal_variant.score_to_win = 15;
			break;
		case 3:
			variant->universal_variant.score_to_win = 25;
			break;
		case 4:
			variant->universal_variant.score_to_win = 50;
			break;
		default:
			error(_error_silent, "unknown option selected in 'kills to win' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2234, item, "expected 'teams' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2236, option, "expected 'teams' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.teams = TRUE;
			break;
		case 1:
			variant->universal_variant.teams = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'teams' option spinner list");
			break;
		}

		ui_widgets_pop_stack(widget->local_player_index);
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_change_oddball_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct game_variant *variant = player_ui_get_edit_playlist_profile();

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2270, item, "expected 'trait with ball' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2272, option, "expected 'trait with ball' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.oddball.trait_with_ball = 0;
			break;
		case 1:
			variant->game_engine_variant.oddball.trait_with_ball = 1;
			break;
		case 2:
			variant->game_engine_variant.oddball.trait_with_ball = 2;
			break;
		case 3:
			variant->game_engine_variant.oddball.trait_with_ball = 3;
			break;
		default:
			error(_error_silent, "unknown option selected in 'trait with ball' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2283, item, "expected 'trait without ball' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2285, option, "expected 'trait without ball' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.oddball.trait_without_ball = 0;
			break;
		case 1:
			variant->game_engine_variant.oddball.trait_without_ball = 1;
			break;
		case 2:
			variant->game_engine_variant.oddball.trait_without_ball = 2;
			break;
		case 3:
			variant->game_engine_variant.oddball.trait_without_ball = 3;
			break;
		default:
			error(_error_silent, "unknown option selected in 'trait without ball' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2296, item, "expected 'speed with ball' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2298, option, "expected 'speed with ball' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.oddball.speed_with_ball = 1;
			break;
		case 1:
			variant->game_engine_variant.oddball.speed_with_ball = 0;
			break;
		case 2:
			variant->game_engine_variant.oddball.speed_with_ball = 2;
			break;
		default:
			error(_error_silent, "unknown option selected in 'speed with ball' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2308, item, "expected 'ball type' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2310, option, "expected 'ball type' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.oddball.oddball_ball_type = 0;
			break;
		case 1:
			variant->game_engine_variant.oddball.oddball_ball_type = 1;
			break;
		case 2:
			variant->game_engine_variant.oddball.oddball_ball_type = 2;
			break;
		default:
			error(_error_silent, "unknown option selected in 'ball type' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2320, item, "expected 'random start' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2322, option, "expected 'random start' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.oddball.random_start = TRUE;
			break;
		case 1:
			variant->game_engine_variant.oddball.random_start = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'random start' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2331, item, "expected 'ball spawn count' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2333, option, "expected 'ball spawn count' option spinner list");
		{
			long index = list_widget_parameters(option)->selected_item_index;

			if (index >= 0 && index <= 15)
			{
				variant->game_engine_variant.oddball.ball_spawn_count = index + 1;
			}
			else
			{
				error(_error_silent, "unknown option selected in 'ball spawn count' option spinner list");
			}
		}

		item = item->next;
		match_vassert(THIS_FILE, 2358, item, "expected 'score to win' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2360, option, "expected 'score to win' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.score_to_win = 1;
			break;
		case 1:
			variant->universal_variant.score_to_win = 2;
			break;
		case 2:
			variant->universal_variant.score_to_win = 5;
			break;
		case 3:
			variant->universal_variant.score_to_win = 10;
			break;
		case 4:
			variant->universal_variant.score_to_win = 15;
			break;
		default:
			error(_error_silent, "unknown option selected in 'score to win' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2372, item, "expected 'teams' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2374, option, "expected 'teams' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.teams = TRUE;
			break;
		case 1:
			variant->universal_variant.teams = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'teams' option spinner list");
			break;
		}

		ui_widgets_pop_stack(widget->local_player_index);
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_change_racing_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct game_variant *variant = player_ui_get_edit_playlist_profile();

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2408, item, "expected 'team scoring' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2410, option, "expected 'team scoring' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.race.team_scoring = 0;
			break;
		case 1:
			variant->game_engine_variant.race.team_scoring = 1;
			break;
		case 2:
			variant->game_engine_variant.race.team_scoring = 2;
			break;
		default:
			error(_error_silent, "unknown option selected in 'team scoring' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2420, item, "expected 'race type' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2422, option, "expected 'race type' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->game_engine_variant.race.race_type = 0;
			break;
		case 1:
			variant->game_engine_variant.race.race_type = 1;
			break;
		case 2:
			variant->game_engine_variant.race.race_type = 2;
			break;
		default:
			error(_error_silent, "unknown option selected in 'race type' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2432, item, "expected 'laps to win' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2434, option, "expected 'laps to win' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.score_to_win = 1;
			break;
		case 1:
			variant->universal_variant.score_to_win = 3;
			break;
		case 2:
			variant->universal_variant.score_to_win = 5;
			break;
		case 3:
			variant->universal_variant.score_to_win = 10;
			break;
		case 4:
			variant->universal_variant.score_to_win = 15;
			break;
		case 5:
			variant->universal_variant.score_to_win = 25;
			break;
		default:
			error(_error_silent, "unknown option selected in 'laps to win' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2447, item, "expected 'teams' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2449, option, "expected 'teams' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.teams = TRUE;
			break;
		case 1:
			variant->universal_variant.teams = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'teams' option spinner list");
			break;
		}

		ui_widgets_pop_stack(widget->local_player_index);
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_change_player_options(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct game_variant *variant = player_ui_get_edit_playlist_profile();

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2483, item, "expected 'number of lives' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2485, option, "expected 'number of lives' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.lives = 0;
			break;
		case 1:
			variant->universal_variant.lives = 1;
			break;
		case 2:
			variant->universal_variant.lives = 3;
			break;
		case 3:
			variant->universal_variant.lives = 5;
			break;
		default:
			error(_error_silent, "unknown option selected in 'number of lives' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2496, item, "expected 'maximum health' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2498, option, "expected 'maximum health' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.health = 0.5f;
			break;
		case 1:
			variant->universal_variant.health = 1.0f;
			break;
		case 2:
			variant->universal_variant.health = 1.5f;
			break;
		case 3:
			variant->universal_variant.health = 2.0f;
			break;
		case 4:
			variant->universal_variant.health = 3.0f;
			break;
		case 5:
			variant->universal_variant.health = 4.0f;
			break;
		default:
			error(_error_silent, "unknown option selected in 'maximum health' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2511, item, "expected 'shields' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2513, option, "expected 'shields' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			SET_FLAG(variant->universal_variant.flags, _no_shields_bit, FALSE);
			break;
		case 1:
			SET_FLAG(variant->universal_variant.flags, _no_shields_bit, TRUE);
			break;
		default:
			error(_error_silent, "unknown option selected in 'shields' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2522, item, "expected 'respawn time' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2524, option, "expected 'respawn time' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.respawn_time = 0;
			break;
		case 1:
			variant->universal_variant.respawn_time = 150;
			break;
		case 2:
			variant->universal_variant.respawn_time = 300;
			break;
		case 3:
			variant->universal_variant.respawn_time = 450;
			break;
		default:
			error(_error_silent, "unknown option selected in 'respawn time' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2535, item, "expected 'respawn time growth' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2537, option, "expected 'respawn time growth' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.respawn_time_growth = 0;
			break;
		case 1:
			variant->universal_variant.respawn_time_growth = 150;
			break;
		case 2:
			variant->universal_variant.respawn_time_growth = 300;
			break;
		case 3:
			variant->universal_variant.respawn_time_growth = 450;
			break;
		default:
			error(_error_silent, "unknown option selected in 'respawn time growth' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2548, item, "expected 'odd man out' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2550, option, "expected 'odd man out' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.odd_man_out = TRUE;
			break;
		case 1:
			variant->universal_variant.odd_man_out = FALSE;
			break;
		default:
			error(_error_silent, "unknown option selected in 'odd man out' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2559, item, "expected 'invisible players' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2561, option, "expected 'invisible players' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			SET_FLAG(variant->universal_variant.flags, _always_invisible_bit, TRUE);
			break;
		case 1:
			SET_FLAG(variant->universal_variant.flags, _always_invisible_bit, FALSE);
			break;
		default:
			error(_error_silent, "unknown option selected in 'invisible players' option spinner list");
			break;
		}

		item = item->next;
		if (item)
		{
			for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
			{
			}
			match_vassert(THIS_FILE, 2574, option, "expected 'suicide penalty' option spinner list");
			switch (list_widget_parameters(option)->selected_item_index)
			{
			case 0:
				variant->universal_variant.suicide_penalty = 0;
				break;
			case 1:
				variant->universal_variant.suicide_penalty = 150;
				break;
			case 2:
				variant->universal_variant.suicide_penalty = 300;
				break;
			case 3:
				variant->universal_variant.suicide_penalty = 450;
				break;
			default:
				error(_error_silent, "unknown option selected in 'suicide penalty' option spinner list");
				break;
			}
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_change_item_options(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct game_variant *variant = player_ui_get_edit_playlist_profile();

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2608, item, "expected 'infinite grenades' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2610, option, "expected 'infinite grenades' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			SET_FLAG(variant->universal_variant.flags, _infinite_grenades_bit, TRUE);
			break;
		case 1:
			SET_FLAG(variant->universal_variant.flags, _infinite_grenades_bit, FALSE);
			break;
		default:
			error(_error_silent, "unknown option selected in 'infinite grenades' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2619, item, "expected 'vehicle set' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2621, option, "expected 'vehicle set' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.vehicle_set = 0;
			break;
		case 1:
			variant->universal_variant.vehicle_set = 1;
			break;
		case 2:
			variant->universal_variant.vehicle_set = 2;
			break;
		case 3:
			variant->universal_variant.vehicle_set = 3;
			break;
		case 4:
			variant->universal_variant.vehicle_set = 4;
			break;
		default:
			error(_error_silent, "unknown option selected in 'vehicle set' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2633, item, "expected 'weapon set' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2635, option, "expected 'weapon set' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.weapon_set = 0;
			break;
		case 1:
			variant->universal_variant.weapon_set = 1;
			break;
		case 2:
			variant->universal_variant.weapon_set = 2;
			break;
		case 3:
			variant->universal_variant.weapon_set = 3;
			break;
		case 4:
			variant->universal_variant.weapon_set = 4;
			break;
		case 5:
			variant->universal_variant.weapon_set = 5;
			break;
		case 6:
			variant->universal_variant.weapon_set = 6;
			break;
		case 7:
			variant->universal_variant.weapon_set = 7;
			break;
		case 8:
			variant->universal_variant.weapon_set = 8;
			break;
		case 9:
			variant->universal_variant.weapon_set = 9;
			break;
		case 10:
			variant->universal_variant.weapon_set = 10;
			break;
		default:
			error(_error_silent, "unknown option selected in 'weapon set' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2654, item, "expected 'starting equipment' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2656, option, "expected 'starting equipment' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			SET_FLAG(variant->universal_variant.flags, _generic_starting_equipment_bit, FALSE);
			break;
		case 1:
			SET_FLAG(variant->universal_variant.flags, _generic_starting_equipment_bit, TRUE);
			break;
		default:
			error(_error_silent, "unknown option selected in 'starting equipment' option spinner list");
			break;
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_change_indicator_options(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct game_variant *variant = player_ui_get_edit_playlist_profile();

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2688, item, "expected 'radar display' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2690, option, "expected 'radar display' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			variant->universal_variant.goal_radar = 0;
			break;
		case 1:
			variant->universal_variant.goal_radar = 1;
			break;
		case 2:
			variant->universal_variant.goal_radar = 2;
			break;
		default:
			error(_error_silent, "unknown option selected in 'radar display' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2700, item, "expected 'other players on radar' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2702, option, "expected 'other players on radar' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			SET_FLAG(variant->universal_variant.flags, _allow_motion_tracker_bit, TRUE);
			break;
		case 1:
			SET_FLAG(variant->universal_variant.flags, _allow_motion_tracker_bit, FALSE);
			break;
		default:
			error(_error_silent, "unknown option selected in 'other players on radar' option spinner list");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2711, item, "expected 'friends on screen' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2713, option, "expected 'friends on screen' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			SET_FLAG(variant->universal_variant.flags, _allow_friendly_navpoints_bit, TRUE);
			break;
		case 1:
			SET_FLAG(variant->universal_variant.flags, _allow_friendly_navpoints_bit, FALSE);
			break;
		default:
			error(_error_silent, "unknown option selected in 'friends on screen' option spinner list");
			break;
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_game_engine(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 2738, widget->widget_type == _widget_type_column_list, "expected a column list for the list of available game engines");

	if (variant)
	{
		switch (variant->game_engine_index)
		{
		case _game_engine_king:
			list_widget_parameters(widget)->selected_item_index = 1;
			break;
		case _game_engine_slayer:
			list_widget_parameters(widget)->selected_item_index = 2;
			break;
		case _game_engine_oddball:
			list_widget_parameters(widget)->selected_item_index = 3;
			break;
		case _game_engine_race:
			list_widget_parameters(widget)->selected_item_index = 4;
			break;
		case _game_engine_ctf:
			list_widget_parameters(widget)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(widget)->selected_item_index = 0;
			break;
		}
		widget->focused_child = widget_instance_get_nth_child(widget, list_widget_parameters(widget)->selected_item_index);
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_name(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 2770, widget->widget_type == _widget_type_text_box, "expected text box widget for profile name");

	if (variant)
	{
		wchar_t *name = ui_widget_realloc(text_box_widget_text(widget), 256, THIS_FILE, 2774);

		text_box_widget_text(widget) = name;
		if (name)
		{
			ustrncpy(name, variant->human_readable_game_description, 127);
			text_box_widget_text(widget)[127] = 0;
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_ctf_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 2797, widget->widget_type == _widget_type_column_list, "expected column list for multiplayer game settings widget");

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2805, item, "expected 'assault' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2807, option, "expected 'assault' option spinner list");
		switch (variant->game_engine_variant.ctf.assault)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2816, item, "expected 'single flag' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2818, option, "expected 'single flag' option spinner list");
		switch (variant->game_engine_variant.ctf.single_flag_time)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1800:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 3600:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 5400:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 9000:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		case 18000:
			list_widget_parameters(option)->selected_item_index = 5;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2831, item, "expected 'flag must reset' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2833, option, "expected 'flag must reset' option spinner list");
		switch (variant->game_engine_variant.ctf.flag_must_reset)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2842, item, "expected 'flag at home to score' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2844, option, "expected 'flag at home to score' option spinner list");
		switch (variant->game_engine_variant.ctf.flag_at_home_to_score)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2853, item, "expected 'captures to win' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2855, option, "expected 'captures to win' option spinner list");
		switch (variant->universal_variant.score_to_win)
		{
		case 1:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 5:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 10:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 15:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_koth_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 2883, widget->widget_type == _widget_type_column_list, "expected column list for multiplayer game settings widget");

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2891, item, "expected 'moving hill' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2893, option, "expected 'moving hill' option spinner list");
		switch (variant->game_engine_variant.king.moving_hill)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2902, item, "expected 'score to win' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2904, option, "expected 'score to win' option spinner list");
		switch (variant->universal_variant.score_to_win)
		{
		case 1:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 5:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 10:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 15:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2916, item, "expected 'teams' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2918, option, "expected 'teams' option spinner list");
		switch (variant->universal_variant.teams)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_slayer_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 2943, widget->widget_type == _widget_type_column_list, "expected column list for multiplayer game settings widget");

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 2951, item, "expected 'death bonus' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2953, option, "expected 'death bonus' option spinner list");
		switch (variant->game_engine_variant.slayer.no_death_bonus)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2962, item, "expected 'kill in order' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2964, option, "expected 'kill in order' option spinner list");
		switch (variant->game_engine_variant.slayer.kill_in_order)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2973, item, "expected 'kill penalty' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2975, option, "expected 'kill penalty' option spinner list");
		switch (variant->game_engine_variant.slayer.no_kill_penalty)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2984, item, "expected 'kills to win' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 2986, option, "expected 'kills to win' option spinner list");
		switch (variant->universal_variant.score_to_win)
		{
		case 5:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 10:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 15:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 25:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 50:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 2998, item, "expected 'teams' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3000, option, "expected 'teams' option spinner list");
		switch (variant->universal_variant.teams)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_oddball_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3025, widget->widget_type == _widget_type_column_list, "expected column list for multiplayer game settings widget");

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3033, item, "expected 'trait with ball' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3035, option, "expected 'trait with ball' option spinner list");
		switch (variant->game_engine_variant.oddball.trait_with_ball)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3046, item, "expected 'trait without ball' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3048, option, "expected 'trait without ball' option spinner list");
		switch (variant->game_engine_variant.oddball.trait_without_ball)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3059, item, "expected 'speed with ball' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3061, option, "expected 'speed with ball' option spinner list");
		switch (variant->game_engine_variant.oddball.speed_with_ball)
		{
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 0:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3071, item, "expected 'ball type' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3073, option, "expected 'ball type' option spinner list");
		switch (variant->game_engine_variant.oddball.oddball_ball_type)
		{
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3083, item, "expected 'random start' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3085, option, "expected 'random start' option spinner list");
		switch (variant->game_engine_variant.oddball.random_start)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3094, item, "expected 'ball spawn count' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3096, option, "expected 'ball spawn count' option spinner list");
		if (variant->game_engine_variant.oddball.ball_spawn_count > 0 && variant->game_engine_variant.oddball.ball_spawn_count <= 16)
		{
			list_widget_parameters(option)->selected_item_index = (short)variant->game_engine_variant.oddball.ball_spawn_count - 1;
		}
		else
		{
			list_widget_parameters(option)->selected_item_index = 0;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3121, item, "expected 'score to win' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3123, option, "expected 'score to win' option spinner list");
		switch (variant->universal_variant.score_to_win)
		{
		case 1:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 5:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 10:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 15:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3135, item, "expected 'teams' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3137, option, "expected 'teams' option spinner list");
		switch (variant->universal_variant.teams)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_racing_rules(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3162, widget->widget_type == _widget_type_column_list, "expected column list for multiplayer game settings widget");

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3170, item, "expected 'team scoring' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3172, option, "expected 'team scoring' option spinner list");
		switch (variant->game_engine_variant.race.team_scoring)
		{
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3182, item, "expected 'race type' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3184, option, "expected 'race type' option spinner list");
		switch (variant->game_engine_variant.race.race_type)
		{
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3194, item, "expected 'laps to win' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3196, option, "expected 'laps to win' option spinner list");
		switch (variant->universal_variant.score_to_win)
		{
		case 1:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 5:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 10:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 15:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		case 25:
			list_widget_parameters(option)->selected_item_index = 5;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3209, item, "expected 'teams' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3211, option, "expected 'teams' option spinner list");
		switch (variant->universal_variant.teams)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_player_options(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3237, widget->widget_type == _widget_type_column_list, "expected column list for multiplayer game settings widget");

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3245, item, "expected 'number of lives' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3247, option, "expected 'number of lives' option spinner list");
		switch (variant->universal_variant.lives)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 5:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3258, item, "expected 'maximum health' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3260, option, "expected 'maximum health' option spinner list");
		switch (-(long)(variant->universal_variant.health * -10.0f))
		{
		case 5:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 10:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 15:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 20:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 30:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		case 40:
			list_widget_parameters(option)->selected_item_index = 5;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3273, item, "expected 'shields' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3275, option, "expected 'shields' option spinner list");
		switch (TEST_FLAG(variant->universal_variant.flags, _no_shields_bit))
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3285, item, "expected 'respawn time' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3287, option, "expected 'respawn time' option spinner list");
		switch (variant->universal_variant.respawn_time)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 150:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 300:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 450:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3298, item, "expected 'respawn time growth' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3300, option, "expected 'respawn time growth' option spinner list");
		switch (variant->universal_variant.respawn_time_growth)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 150:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 300:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 450:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3311, item, "expected 'odd man out' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3313, option, "expected 'odd man out' option spinner list");
		switch (variant->universal_variant.odd_man_out)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3322, item, "expected 'invisible players' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3324, option, "expected 'invisible players' option spinner list");
		switch (TEST_FLAG(variant->universal_variant.flags, _always_invisible_bit))
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3335, item, "expected 'suicide penalty' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		switch (variant->universal_variant.suicide_penalty)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 150:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 300:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 450:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_item_options(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3366, widget->widget_type == _widget_type_column_list, "expected column list for multiplayer game settings widget");

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3374, item, "expected 'infinite grenades' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3376, option, "expected 'infinite grenades' option spinner list");
		switch (TEST_FLAG(variant->universal_variant.flags, _infinite_grenades_bit))
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3386, item, "expected 'vehicle set' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3388, option, "expected 'vehicle set' option spinner list");
		switch (variant->universal_variant.vehicle_set)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 4:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3400, item, "expected 'weapon set' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3402, option, "expected 'weapon set' option spinner list");
		switch (variant->universal_variant.weapon_set)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 4:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		case 5:
			list_widget_parameters(option)->selected_item_index = 5;
			break;
		case 6:
			list_widget_parameters(option)->selected_item_index = 6;
			break;
		case 7:
			list_widget_parameters(option)->selected_item_index = 7;
			break;
		case 8:
			list_widget_parameters(option)->selected_item_index = 8;
			break;
		case 9:
			list_widget_parameters(option)->selected_item_index = 9;
			break;
		case 10:
			list_widget_parameters(option)->selected_item_index = 10;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3421, item, "expected 'starting equipment' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3423, option, "expected 'starting equpiment' option spinner list");
		switch (TEST_FLAG(variant->universal_variant.flags, _generic_starting_equipment_bit))
		{
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_initialize_indicator_options(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct game_variant *variant = player_ui_get_edit_playlist_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3450, widget->widget_type == _widget_type_column_list, "expected column list for multiplayer game settings widget");

	if (variant)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3458, item, "expected 'radar display' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3460, option, "expected 'radar display' option spinner list");
		switch (variant->universal_variant.goal_radar)
		{
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3470, item, "expected 'other players on radar' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3472, option, "expected 'other players on radar' option spinner list");
		switch (TEST_FLAG(variant->universal_variant.flags, _allow_motion_tracker_bit))
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3482, item, "expected 'friends on screen' item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3484, option, "expected 'friends on screen' option spinner list");
		switch (TEST_FLAG(variant->universal_variant.flags, _allow_friendly_navpoints_bit))
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

	}
	else
	{
		error(_error_silent, "failed to retrieve editable game variant");
		result = FALSE;
	}

	return result;
}

static boolean playlist_profile_save_changes(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;

	match_assert(THIS_FILE, 3510, event);

	if (player_ui_edit_profile_is_dirty())
	{
		if (player_ui_edit_profile_is_default_profile() && !player_ui_edit_profile_name_is_dirty())
		{
			if (!player_ui_prompt_user_to_rename_edit_profile())
			{
				error(_error_silent, "failed to prompt user to rename profile");
			}
		}
		else
		{
			result = player_ui_save_profile();
			if (!result)
			{
				error(_error_silent, "failed to save changes to multiplayer playlist profile");
			}
		}
	}
	else
	{
		error(_error_silent, "no changes to playlist profile detected; not saving to disk");
		player_ui_end_editing_profile();
		ui_widget_delete(widget_instance_get_topmost_parent(widget));
		*widget_deleted = TRUE;
	}

	return result;
}

static boolean player_profile_color_picker_menu_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	unsigned short color_count = player_profile_number_of_available_primary_colors();
	struct player_profile *profile = player_ui_get_edit_player_profile();
	struct ui_widget_definition *definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	byte *items;

	match_vassert(THIS_FILE, 3576, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'player color picker list' widget");
	match_vassert(THIS_FILE, 3577, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'player color picker list' widget");

	items = ui_widget_realloc(list_widget_parameters(widget)->items, color_count, THIS_FILE, 3581);
	list_widget_parameters(widget)->items = items;
	if (items)
	{
		int i;

		for (i = 0; i < color_count; i++)
		{
			((byte *)list_widget_parameters(widget)->items)[i] = i;
		}
		list_widget_parameters(widget)->item_count = color_count;
	}

	if (profile)
	{
		profile->primary_color_index = PIN(profile->primary_color_index, 0, color_count - 1);
		list_widget_parameters(widget)->selected_item_index = profile->primary_color_index;
	}
	else
	{
		error(_error_silent, "failed to find editing player profile");
	}

	return TRUE;
}

static boolean player_profile_color_picker_menu_dispose(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	if (list_widget_parameters(widget)->items)
	{
		widget_free(list_widget_parameters(widget)->items);
		list_widget_parameters(widget)->items = NULL;
	}

	return TRUE;
}

static boolean player_profile_color_picker_select_color(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct widget_instance *list = widget->focused_child;
	struct player_profile *profile = player_ui_get_edit_player_profile();
	boolean result = TRUE;
	struct ui_widget_definition *definition;

	match_vassert(THIS_FILE, 3630, list && list->widget_type == _widget_type_spinner_list, "expected the color select screen to contain a spinner list for the color picker");

	definition = tag_get(UI_WIDGET_DEFINITION_TAG, list->ui_widget_tag_index);
	match_vassert(THIS_FILE, 3637, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'player color picker list' widget");
	match_vassert(THIS_FILE, 3638, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'player color picker list' widget");
	match_vassert(THIS_FILE, 3644,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < (unsigned short)player_profile_number_of_available_primary_colors(),
		"invalid player profile color index specified");

	if (profile)
	{
		profile->primary_color_index = list_widget_parameters(list)->selected_item_index;
	}
	else
	{
		error(_error_silent, "failed to set player profile color because no profile is currently being edited");
		result = FALSE;
	}

	return result;
}

static boolean player_profile_begin_editing(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;
	struct ui_widget_definition *definition;
	struct widget_instance *list;
	long index;

	match_vassert(THIS_FILE, 3667, widget->widget_type == _widget_type_container, "expected the player profile select screen to be a container widget");

	list = widget->children;
	selected_saved_game_file_index = NONE;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, list->ui_widget_tag_index);
	match_vassert(THIS_FILE, 3677, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'player profile list' widget");
	match_vassert(THIS_FILE, 3678, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'player profile list' widget");
	list = widget->children;
	match_vassert(THIS_FILE, 3687,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < list_widget_parameters(list)->item_count,
		"invalid player profile specified from 'player profile list' list widget");

	index = ((long *)list_widget_parameters(list)->items)[list_widget_parameters(list)->selected_item_index];
	if (index != NONE)
	{
		if (index & 0x80000000)
		{
			player_ui_begin_editing_profile(index);
			result = TRUE;
		}
		else
		{
			display_error_deferred(_error_warning_saved_game_file_damaged, NONE, TRUE, FALSE);
			ui_play_audio_feedback_sound(4);
		}
	}
	else
	{
		ui_play_audio_feedback_sound(4);
	}

	return result;
}

static boolean player_profile_end_editing(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	selected_saved_game_file_index = NONE;
	player_ui_end_editing_profile();

	return TRUE;
}

static boolean player_profile_change_name(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct player_profile *profile = player_ui_get_edit_player_profile();
	boolean result = TRUE;

	if (profile)
	{
		if (!virtual_keyboard_launch(profile->player_name, 24, 8))
		{
			error(_error_silent, "failed to invoke virtual keyboard on player profile name");
			result = FALSE;
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable player profile");
		result = FALSE;
	}

	return result;
}

static boolean player_profile_save_changes(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;

	match_assert(THIS_FILE, 3759, event);

	if (player_ui_edit_profile_is_dirty())
	{
		result = player_ui_save_profile();
		if (result)
		{
			goto done;
		}
		error(_error_silent, "failed to save changes to player profile");
	}
	else
	{
		error(_error_silent, "no changes to player profile detected; not saving to disk");
	}

	player_ui_end_editing_profile();
	ui_widget_delete(widget_instance_get_topmost_parent(widget));
	*widget_deleted = TRUE;

done:
	return result;
}

static boolean player_profile_initialize_controller_settings(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct player_profile *profile = player_ui_get_edit_player_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3793, widget->widget_type == _widget_type_column_list, "expected column list for controller settings widget");

	if (profile)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3801, item, "expected 'joystick config' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3803, option, "expected 'joystick config' option spinner list");
		switch (profile->controller_settings.joystick_preset)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3814, item, "expected 'button config' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3816, option, "expected 'button config' option spinner list");
		switch (profile->controller_settings.button_preset)
		{
		case 0:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case 1:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case 2:
			list_widget_parameters(option)->selected_item_index = 2;
			break;
		case 3:
			list_widget_parameters(option)->selected_item_index = 3;
			break;
		case 4:
			list_widget_parameters(option)->selected_item_index = 4;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable player profile");
		result = FALSE;
	}

	return result;
}

static boolean player_profile_initialize_advanced_controller_settings(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct player_profile *profile = player_ui_get_edit_player_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3844, widget->widget_type == _widget_type_column_list, "expected column list for advanced controller settings widget");

	if (profile)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3852, item, "expected 'invert joystick' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3854, option, "expected 'invert joystick' option spinner list");
		switch (profile->controller_settings.invert_look)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3863, item, "expected 'look sensitivity' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3865, option, "expected 'look sensitivity' option spinner list");
		if (profile->controller_settings.look_sensitivity > 0 && profile->controller_settings.look_sensitivity <= 10)
		{
			list_widget_parameters(option)->selected_item_index = (short)profile->controller_settings.look_sensitivity - 1;
		}
		else
		{
			list_widget_parameters(option)->selected_item_index = 0;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3884, item, "expected 'controller vibration' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3886, option, "expected 'controller vibration' option spinner list");
		switch (profile->controller_settings.vibration_disabled)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3895, item, "expected 'flight stick controls' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3897, option, "expected 'flight stick controls' option spinner list");
		switch (profile->controller_settings.flight_stick_aircraft_controls)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3906, item, "expected 'autocenter' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3908, option, "expected 'autocenter' option spinner list");
		switch (profile->controller_settings.autocenter)
		{
		case TRUE:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		case FALSE:
			list_widget_parameters(option)->selected_item_index = 1;
			break;
		default:
			list_widget_parameters(option)->selected_item_index = 0;
			break;
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable player profile");
		result = FALSE;
	}

	return result;
}

static boolean player_profile_change_controller_settings(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct player_profile *profile = player_ui_get_edit_player_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3933, widget->widget_type == _widget_type_column_list, "expected column list for controller settings widget");

	if (profile)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3941, item, "expected 'joystick config' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3943, option, "expected 'joystick config' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			profile->controller_settings.joystick_preset = 0;
			break;
		case 1:
			profile->controller_settings.joystick_preset = 1;
			break;
		case 2:
			profile->controller_settings.joystick_preset = 2;
			break;
		case 3:
			profile->controller_settings.joystick_preset = 3;
			break;
		default:
			error(_error_silent, "unknown option selected for joystick config");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 3954, item, "expected 'button config' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3956, option, "expected 'button config' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			profile->controller_settings.button_preset = 0;
			break;
		case 1:
			profile->controller_settings.button_preset = 1;
			break;
		case 2:
			profile->controller_settings.button_preset = 2;
			break;
		case 3:
			profile->controller_settings.button_preset = 3;
			break;
		case 4:
			profile->controller_settings.button_preset = 4;
			break;
		default:
			error(_error_silent, "unknown button config option selected");
			break;
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable player profile");
		result = FALSE;
	}

	return result;
}

static boolean player_profile_change_advanced_controller_settings(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct player_profile *profile = player_ui_get_edit_player_profile();
	boolean result = TRUE;

	match_vassert(THIS_FILE, 3984, widget->widget_type == _widget_type_column_list, "expected column list for advanced controller settings widget");

	if (profile)
	{
		struct widget_instance *item;
		struct widget_instance *option;

		item = widget->children;
		match_vassert(THIS_FILE, 3992, item, "expected 'invert joystick' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 3994, option, "expected 'invert joystick' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 1:
			profile->controller_settings.invert_look = FALSE;
			break;
		case 0:
			profile->controller_settings.invert_look = TRUE;
			break;
		default:
			error(_error_silent, "unknown option selected for invert joystick");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 4003, item, "expected 'look sensitivity' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 4005, option, "expected 'look sensitivity' option spinner list");
		{
			long index = list_widget_parameters(option)->selected_item_index;

			if (index >= 0 && index <= 9)
			{
				profile->controller_settings.look_sensitivity = (byte)list_widget_parameters(option)->selected_item_index + 1;
			}
			else
			{
				error(_error_silent, "unknown option selected for look sensitivity");
			}
		}

		item = item->next;
		match_vassert(THIS_FILE, 4024, item, "expected 'controller vibration' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 4026, option, "expected 'controller vibration' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 0:
			profile->controller_settings.vibration_disabled = FALSE;
			break;
		case 1:
			profile->controller_settings.vibration_disabled = TRUE;
			break;
		default:
			error(_error_silent, "unknown option selected for controller vibration");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 4035, item, "expected 'flight stick controls' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 4037, option, "expected 'flight stick controls' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 1:
			profile->controller_settings.flight_stick_aircraft_controls = FALSE;
			break;
		case 0:
			profile->controller_settings.flight_stick_aircraft_controls = TRUE;
			break;
		default:
			error(_error_silent, "unknown option selected for controller flight_stick_aircraft_controls");
			break;
		}

		item = item->next;
		match_vassert(THIS_FILE, 4046, item, "expected 'autocenter' list item");
		for (option = item->children; option && option->widget_type != _widget_type_spinner_list; option = option->next)
		{
		}
		match_vassert(THIS_FILE, 4048, option, "expected 'autocenter' option spinner list");
		switch (list_widget_parameters(option)->selected_item_index)
		{
		case 1:
			profile->controller_settings.autocenter = FALSE;
			break;
		case 0:
			profile->controller_settings.autocenter = TRUE;
			break;
		default:
			error(_error_silent, "unknown option selected for controller autocenter");
			break;
		}
	}
	else
	{
		error(_error_silent, "failed to retrieve editable player profile");
		result = FALSE;
	}

	return result;
}

static boolean network_game_remove_local_player(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	match_vassert(THIS_FILE, 4073,
		event && event->controller_index >= 0 && event->controller_index < 4,
		"valid controller index required to remove player from network game");

	network_game_client_local_player_quit(event->controller_index);

	return TRUE;
}

static boolean switch_from_main_menu_to_single_player(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	game_connection_set(0);
	main_menu_switch_to_single_player();
	player_ui_remember_player1_profile(FALSE);

	return TRUE;
}

static boolean delete_player_profile_request(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;
	struct ui_widget_definition *definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	struct widget_instance *list;

	match_vassert(THIS_FILE, 4111,
		definition->type == _widget_type_container && definition->child_widget_references.count >= 3,
		"expected the multiplayer profile select screen to be a container w/ 3+ children");
	list = widget->children;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, list->ui_widget_tag_index);
	match_vassert(THIS_FILE, 4114, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'multiplayer profile list' widget");
	match_vassert(THIS_FILE, 4115, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'multiplayer profile list' widget");
	list = widget->children;
	match_vassert(THIS_FILE, 4124,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < list_widget_parameters(list)->item_count,
		"invalid multiplayer profile specified from 'multiplayer profile list' list widget");

	selected_saved_game_file_index = ((long *)list_widget_parameters(list)->items)[list_widget_parameters(list)->selected_item_index];
	if (selected_saved_game_file_index != NONE)
	{
		result = TRUE;
	}
	else
	{
		ui_play_audio_feedback_sound(4);
	}

	return result;
}

static boolean delete_playlist_profile_request(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;
	struct ui_widget_definition *definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	struct widget_instance *list;

	match_vassert(THIS_FILE, 4157,
		definition->type == _widget_type_container && definition->child_widget_references.count >= 3,
		"expected the playlist profile select screen to be a container w/ 3+ children");
	list = widget->children;
	definition = tag_get(UI_WIDGET_DEFINITION_TAG, list->ui_widget_tag_index);
	match_vassert(THIS_FILE, 4160, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'playlist profile list' widget");
	match_vassert(THIS_FILE, 4161, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'playlist profile list' widget");
	list = widget->children;
	match_vassert(THIS_FILE, 4169,
		list_widget_parameters(list)->selected_item_index >= 0 && list_widget_parameters(list)->selected_item_index < list_widget_parameters(list)->item_count,
		"invalid multiplayer profile specified from 'multiplayer profile list' list widget");

	selected_saved_game_file_index = ((long *)list_widget_parameters(list)->items)[list_widget_parameters(list)->selected_item_index];
	if (selected_saved_game_file_index != NONE)
	{
		if (selected_saved_game_file_index & 0x40000000)
		{
			display_error_deferred(_error_cannot_delete_default_game_settings, NONE, TRUE, FALSE);
			ui_play_audio_feedback_sound(4);
		}
		else
		{
			result = TRUE;
		}
	}
	else
	{
		ui_play_audio_feedback_sound(4);
	}

	return result;
}

static boolean delete_player_profile_final(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;

	if (!(selected_saved_game_file_index & 0x40000000))
	{
		if (!(selected_saved_game_file_index & 0xf))
		{
			player_profile_delete(selected_saved_game_file_index);
			result = TRUE;
		}
		else
		{
			error(_error_silent, "#0x%08lX is not a player profile index", selected_saved_game_file_index);
		}
	}
	else
	{
		error(_error_silent, "sorry, you are not allowed to delete default player profiles");
		result = FALSE;
	}

	return result;
}

static boolean delete_playlist_profile_final(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;

	if ((selected_saved_game_file_index & 0xf) == 1)
	{
		playlist_profile_delete(selected_saved_game_file_index);
		result = TRUE;
	}
	else
	{
		error(_error_silent, "#0x%08lX is not a playlist profile index", selected_saved_game_file_index);
	}

	return result;
}

static boolean cancel_profile_delete(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	selected_saved_game_file_index = NONE;

	return TRUE;
}

static boolean create_and_begin_editing_new_gametype_profile(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;
	wchar_t name[128];

	match_vassert(THIS_FILE, 4272,
		event->controller_index >= 0 && event->controller_index < 4,
		"creating a new profile requires a valid local player index");

	saved_game_file_get_useable_untitled_profile_name(name);
	if (name[0])
	{
		long index = playlist_profile_new(widget->local_player_index, name);

		if (index != NONE)
		{
			struct game_variant *variant;

			player_ui_begin_editing_profile(index);
			variant = player_ui_get_edit_playlist_profile();
			if (variant)
			{
				struct game_variant default_variant = build_game_variant_slayer();

				csmemcpy(variant, &default_variant, sizeof(default_variant));
				variant->flags = 0;
				ustrncpy(variant->human_readable_game_description, name, 11);
				variant->human_readable_game_description[11] = 0;
				result = virtual_keyboard_launch(variant->human_readable_game_description, 24, 9);
				if (result == TRUE)
				{
					char path[256];

					if (saved_game_file_get_path_to_enclosing_directory(index, path))
					{
						saved_game_file_remember_last_used_multiplayer_variant_directory(path);
					}
				}
			}
			else
			{
				error(_error_silent, "failed to retrieve editable game variant profile!");
				player_ui_end_editing_profile();
			}
		}
		else
		{
			error(_error_silent, "failed to create a new multiplayer game type profile");
		}
	}
	else
	{
		error(_error_silent, "unable to create a new untitled profile");
	}

	if (!result)
	{
		display_error_deferred(_error_unable_to_create_multiplayer_game_file, NONE, TRUE, FALSE);
		ui_play_audio_feedback_sound(4);
	}

	return result;
}

static boolean create_and_begin_editing_new_player_profile(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;
	short controller_index = event->controller_index;
	wchar_t name[128];

	if (controller_index == NONE)
	{
		controller_index = 0;
	}

	saved_game_file_get_useable_untitled_profile_name(name);
	if (name[0])
	{
		long index = player_profile_new(controller_index, name);

		if (index != NONE)
		{
			struct player_profile *profile;

			player_ui_begin_editing_profile(index);
			profile = player_ui_get_edit_player_profile();
			if (profile)
			{
				ustrncpy(profile->player_name, name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
				profile->player_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
				result = virtual_keyboard_launch(profile->player_name, 24, 8);
			}
			else
			{
				error(_error_silent, "failed to retrieve editable player profile!");
				player_ui_end_editing_profile();
			}
		}
		else
		{
			error(_error_silent, "failed to create a new player profile");
		}
	}
	else
	{
		error(_error_silent, "unable to create a new untitled profile");
	}

	if (!result)
	{
		display_error_deferred(_error_unable_to_create_player_profile, NONE, TRUE, FALSE);
		ui_play_audio_feedback_sound(4);
	}

	return result;
}

static boolean network_game_start_faster(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct network_game_client *client = global_network_game_client_get();

	if (client)
	{
		struct network_game_data *game = network_game_client_get_game(client);
		short machine_index = network_game_client_get_machine_index(client);
		int i;

		for (i = 0; i < 16; i++)
		{
			if (network_player_is_valid(&game->players[i]) &&
				game->players[i].machine_index == machine_index &&
				game->players[i].controller_index == event->controller_index)
			{
				if (!network_game_client_request_start_time_change(client, TRUE))
				{
					error(_error_silent, "network_game_client_request_start_time_change() failed");
				}
				break;
			}
		}
	}

	return TRUE;
}

static boolean network_game_start_slower(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct network_game_client *client = global_network_game_client_get();

	if (client)
	{
		struct network_game_data *game = network_game_client_get_game(client);
		short machine_index = network_game_client_get_machine_index(client);
		int i;

		for (i = 0; i < 16; i++)
		{
			if (network_player_is_valid(&game->players[i]) &&
				game->players[i].machine_index == machine_index &&
				game->players[i].controller_index == event->controller_index)
			{
				if (!network_game_client_request_start_time_change(client, FALSE))
				{
					error(_error_silent, "network_game_client_request_start_time_change() failed");
				}
				break;
			}
		}
	}

	return TRUE;
}

static boolean network_game_server_accept_connections(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct network_game_server *server = global_network_game_server_get();

	if (server)
	{
		network_game_server_open_game(server);
	}

	return TRUE;
}

static boolean network_game_server_defer_game_start(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct network_game_server *server = global_network_game_server_get();

	if (server)
	{
		network_game_server_pause_countdown(server, TRUE);
	}

	return TRUE;
}

static boolean network_game_server_allow_game_start(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct network_game_server *server = global_network_game_server_get();

	if (server)
	{
		network_game_server_pause_countdown(server, FALSE);
	}

	return TRUE;
}

static boolean disable_widget_if_no_xdemos(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	if (!xbox_demos_available())
	{
		widget->never_receive_events = TRUE;
		widget->visible = FALSE;
	}

	return TRUE;
}

static boolean run_xdemos(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	main_run_demos();

	return TRUE;
}

static boolean single_player_reset_controller_choices(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	player_ui_reset_single_player_local_player_controllers();

	return TRUE;
}

static boolean single_player_set_player1_controller_choice(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	match_assert(THIS_FILE, 4537, event != NULL);

	player_ui_set_single_player_local_player_controller(0, event->controller_index);

	return TRUE;
}

static boolean single_player_set_player2_controller_choice(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result;
	short controller_index;

	match_assert(THIS_FILE, 4551, event != NULL);

	controller_index = event->controller_index;
	if (controller_index == player_ui_get_single_player_local_player_controller(0))
	{
		display_error(_error_controller_coop_controller_conflict, NONE, TRUE, FALSE);
		*widget_deleted = TRUE;
		result = FALSE;
	}
	else
	{
		player_ui_set_single_player_local_player_controller(1, controller_index);
		result = TRUE;
	}

	return result;
}

static boolean display_error_if_no_network_connection(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean network_available = transport_network_available();

	match_assert(THIS_FILE, 4575, event);

	if (!network_available)
	{
		display_error(_error_network_connected_play_no_network, event->controller_index, TRUE, TRUE);
	}

	return network_available;
}

static boolean start_network_game_if_no_advertised_servers(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;

	match_vassert(THIS_FILE, 4593, widget->widget_type == _widget_type_column_list, "expected a column list for server list");

	if (list_widget_parameters(widget)->item_count == 0)
	{
		struct network_game_client *client = global_network_game_client_get();
		unsigned short flags;

		if (client && network_game_client_get_state(client, &flags) == 0)
		{
			result = network_game_start_new_server(widget, event, widget_deleted);
		}
	}
	else
	{
		error(_error_silent, "not attempting to start a new server; there are other servers available");
	}

	return result;
}

static boolean netgame_unjoin_player(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = TRUE;
	struct network_game_client *client = global_network_game_client_get();

	if (client)
	{
		unsigned short flags;

		if (network_game_client_get_state(client, &flags) == 2)
		{
			struct network_game_data *game = network_game_client_get_game(client);
			struct network_player *player = NULL;
			short machine_index = network_game_client_get_local_machine_index();
			long local_player_count = 0;

			if (machine_index != NONE)
			{
				int i;

				for (i = 0; i < 16; i++)
				{
					if (network_player_is_valid(&game->players[i]) &&
						game->players[i].machine_index == machine_index)
					{
						local_player_count++;
						if (game->players[i].controller_index == event->controller_index)
						{
							match_vassert(THIS_FILE, 4646, player == NULL, "duplicate player registered in game");
							player = &game->players[i];
						}
					}
				}

				if (local_player_count > 0)
				{
					if (player)
					{
						if (!network_game_client_request_remove_player(client, player))
						{
							error(_error_silent, "failed to request player removal");
						}
						player_ui_clear_multiplayer_autojoin_for_local_player(player->controller_index);
					}
					if (local_player_count == 1)
					{
						if (global_network_game_server_get() &&
							network_game_should_accept_remote_connections() == TRUE)
						{
							struct network_game_server *server = global_network_game_server_get();

							if (server)
							{
								network_game_server_pause_countdown(server, local_player_count);
							}
						}
						else
						{
							dispose_global_network_game_client();
							dispose_global_network_game_server();
						}
						result = TRUE;
						player_ui_autojoin_players_to_next_multiplayer_game();
					}
					else
					{
						result = FALSE;
					}
				}
			}
		}
		else
		{
			error(_error_silent, "can't request player removal from netgame_unjoin_player() unless we are in pregame");
		}
	}

	return result;
}

static boolean close_calling_widget_if_not_editing_profile(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result;

	if (!player_ui_get_edit_player_profile() && !player_ui_get_edit_playlist_profile())
	{
		struct widget_instance *topmost_parent = widget_instance_get_topmost_parent(widget);

		error(_error_silent, "closing widget '%s' because no saved game file is being edited", topmost_parent->name);
		result = FALSE;
		topmost_parent->milliseconds_to_auto_close = 1;
		topmost_parent->visible = FALSE;
	}
	else
	{
		result = TRUE;
	}

	return result;
}

static boolean exit_to_xbox_dashboard(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	xbox_dashboard_launch();

	return FALSE;
}

static boolean new_campaign_chosen(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	wchar_t name[128];

	match_assert(THIS_FILE, 4741, event);

	saved_game_file_get_useable_untitled_profile_name(name);
	ustrncpy(new_campaign_profile_name, name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
	new_campaign_profile_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
	new_campaign_controller_index = event->controller_index;

	if (!virtual_keyboard_launch(new_campaign_profile_name, 24, 8))
	{
		error(_error_silent, "failed to invoke the virtual keyboard for a new campaign profile name");
	}

	return TRUE;
}

static boolean new_campaign_decision(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result = FALSE;

	if (new_campaign_controller_index != NONE)
	{
		if (virtual_keyboard_last_exit_saved_text())
		{
			if (new_campaign_profile_name[0])
			{
				long index;

				player_ui_set_single_player_local_player_controller(0, new_campaign_controller_index);
				index = player_profile_new(new_campaign_controller_index, new_campaign_profile_name);
				if (index == NONE)
				{
					wchar_t name[128];

					saved_game_file_get_useable_untitled_profile_name(name);
					ustrncpy(new_campaign_profile_name, name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
					new_campaign_profile_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
					index = player_profile_new(new_campaign_controller_index, new_campaign_profile_name);
				}

				if (index != NONE)
				{
					struct player_profile profile;

					if (player_profile_get(index, &profile))
					{
						player_ui_set_active_player_profile(0, index, &profile);
						main_set_map_name(solo_level_map_names[0]);
						main_defer_map_map_change();
						result = TRUE;
					}
					else
					{
						error(_error_silent, "failed to retrieve newly created player profile");
						main_goto_main_menu();
						display_error_deferred(_error_unable_to_create_player_profile, NONE, TRUE, FALSE);
						ui_play_audio_feedback_sound(4);
					}
				}
				else
				{
					error(_error_silent, "failed to create new player profile");
					main_goto_main_menu();
					display_error_deferred(_error_unable_to_create_player_profile, NONE, TRUE, FALSE);
					ui_play_audio_feedback_sound(4);
				}
			}
			else
			{
				error(_error_silent, "can't create a new profile with an empty name");
				ui_play_audio_feedback_sound(4);
			}
		}
		new_campaign_controller_index = NONE;
	}

	return result;
}

static boolean go_back_twice_next_time(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	ui_widgets_pop_stack(widget->local_player_index);

	return TRUE;
}

static boolean difficulty_menu_initialize(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct widget_instance *item;

	match_vassert(THIS_FILE, 4860, widget->widget_type == _widget_type_column_list, "expected column list for difficulty menu widget");

	if (persistant_game_data_info.valid == TRUE &&
		!stricmp(persistant_game_data_info.map_name, main_get_map_name()))
	{
		item = widget_instance_get_nth_child(widget, persistant_game_data_info.difficulty);
		match_vassert(THIS_FILE, 4865, item, "failed to find 'difficulty' menu item");
		list_widget_parameters(widget)->selected_item_index = persistant_game_data_info.difficulty;
		widget->focused_child = item;
	}
	else
	{
		item = widget_instance_get_nth_child(widget, 1);
		match_vassert(THIS_FILE, 4871, item, "failed to find 'difficulty' menu item");
		widget->focused_child = item;
		list_widget_parameters(widget)->selected_item_index = 1;
	}

	return TRUE;
}

static boolean begin_music_fade_out(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	if (ui_main_menu_music_active())
	{
		ui_stop_main_menu_music();
	}

	return TRUE;
}

static boolean new_campaign_if_no_custom_player_profiles_exist(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	boolean result;
	long count = 1;
	long index;

	player_profiles_enumerate_available_to_local_player_index(NONE, (unsigned short *)&count, &index, FALSE);
	if ((short)count > 0)
	{
		result = TRUE;
	}
	else
	{
		result = FALSE;
		new_campaign_chosen(widget, event, widget_deleted);
	}

	return result;
}

static boolean solo_level_initialize_list_single_player(
	struct widget_instance *widget,
	struct event_record *event,
	boolean *widget_deleted)
{
	struct player_profile profile;
	short level;
	short difficulty;
	struct ui_widget_definition *definition;
	long profile_index;
	int i;

	if (player_spawn_count >= 2)
	{
		csmemset(&persistant_game_data_info, 0, sizeof(persistant_game_data_info));
		solo_level_initialize_list_coop(widget, event, widget_deleted);
		return TRUE;
	}

	profile_index = player_ui_get_active_player_profile_index(0);
	csmemset(single_player_level_data, 0, sizeof(single_player_level_data));

	if (profile_index != last_player1_profile_index)
	{
		csmemset(&persistant_game_data_info, 0, sizeof(persistant_game_data_info));
		persistant_game_data_info.valid = game_state_test_persistent_storage(
			persistant_game_data_info.map_name,
			&persistant_game_data_info.difficulty,
			&persistant_game_data_info.corrupted);
		last_player1_profile_index = profile_index;
	}
	player_ui_get_active_player_profile(0, &profile);
	player_profile_get_highest_completed_solo_level(&profile, &level, &difficulty);

	for (i = 0; i < NUMBER_OF_SOLO_LEVELS; i++)
	{
		single_player_level_data[i].map_name = solo_level_map_names[i];
		if (profile.single_player_map_flags[i] || i == level + 1 || i == 0)
		{
			int flags = (char)profile.single_player_map_flags[i];

			single_player_level_data[i].available = TRUE;
			single_player_level_data[i].completed_on_normal = TEST_FLAG(flags, 1);
			single_player_level_data[i].completed_on_hard = TEST_FLAG(flags, 2);
			single_player_level_data[i].completed_on_impossible = TEST_FLAG(flags, 3);
		}
	}

	definition = tag_get(UI_WIDGET_DEFINITION_TAG, widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 603, definition->type == _widget_type_spinner_list, "expected a spinner list widget for 'solo level list' widget");
	match_vassert(THIS_FILE, 604, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS, "expected 3 list items for 'solo level list' widget");

	list_widget_parameters(widget)->items = single_player_level_data;
	list_widget_parameters(widget)->item_count = NUMBER_OF_SOLO_LEVELS;
	list_widget_parameters(widget)->selected_item_index = PIN(player_ui_get_last_single_player_level_played(0), 0, NUMBER_OF_SOLO_LEVELS - 1);

	if (persistant_game_data_info.valid == TRUE)
	{
		persistant_game_data_info.map_name[PERSISTANT_MAP_NAME_LENGTH] = 0;
		for (i = 0; i < NUMBER_OF_SOLO_LEVELS; i++)
		{
			if (!stricmp(persistant_game_data_info.map_name, solo_level_map_names[i]))
			{
				persistant_game_data_info.level_index = (char)i;
				persistant_game_data_info.difficulty = PIN(persistant_game_data_info.difficulty, 0, 3);
				break;
			}
		}
		if (i == NUMBER_OF_SOLO_LEVELS)
		{
			persistant_game_data_info.valid = FALSE;
		}
	}
	else if (persistant_game_data_info.corrupted == TRUE)
	{
		profile_index = player_ui_get_active_player_profile_index(0);

		if (profile_index != NONE)
		{
			if (corrupted_saved_game_warning_profile_index == NONE)
			{
				display_error_deferred(_error_saved_game_state_corrupt, NONE, TRUE, FALSE);
				corrupted_saved_game_warning_profile_index = profile_index;
			}
			else
			{
				corrupted_saved_game_warning_profile_index = NONE;
			}
		}
	}

	return TRUE;
}

void reset_last_player1_profile_index(void)
{
	last_player1_profile_index = NONE;
}
