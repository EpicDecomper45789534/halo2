/*
UI_WIDGET_GAME_DATA_INPUT_FUNCTIONS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include <stdlib.h>
#include <string.h>

#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "bungie_net/network/transport_endpoint_set_winsock.h"
#include "interface/hud_messaging.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "interface/ui_widget_game_data_input_functions.h"
#include "main/main.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "networking/network_messages.h"
#include "networking/network_server_manager.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/playlist_profile.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\ui_widget_game_data_input_functions.c"

enum
{
	NUMBER_OF_GAME_DATA_INPUT_FUNCTIONS = 41,
	NUMBER_OF_SOLO_LEVELS = 10,
	SPINNER_LIST_VISIBLE_ITEMS = 3,
	MAXIMUM_LOCAL_PLAYER_COUNT = 4,
	NUMBER_OF_ADVERTISED_GAMES = 9,
	PERSISTANT_MAP_NAME_LENGTH = 255,
	BUILD_NUMBER_TEXT_LENGTH = 64
};

/* ---------- types */

struct list_widget_parameters
{
	short selected_item_index;
	short unknown_02;
	void *items;
	unsigned short item_count;
	short unknown_0A;
	struct widget_instance *extended_description;
};

struct text_box_widget_parameters
{
	wchar_t *text;
	short string_list_index;
	short unknown_06;
	long unknown_08;
	long unknown_0C;
	wchar_t *extra_text;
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

struct advertised_game
{
	byte unknown_00[0x30];
	wchar_t name[18];
	char map_name[128];
	short game_engine_index;
	short unknown_d6;
	unsigned short number_of_players;
	short unknown_da;
	short score_to_win;
	short platform;
	boolean open;
	byte unknown_e1;
	boolean teams_enabled;
	boolean oddball_uses_score_time;
};

/* ---------- macros */

#define list_parameters(widget) ((struct list_widget_parameters *)(widget)->parameters)
#define text_parameters(widget) ((struct text_box_widget_parameters *)(widget)->parameters)
#define animation_frame_index(widget) ((widget)->animation_data.current_frame_index)

/* ---------- prototypes */
static void widget_function_null(struct widget_instance *widget);
static void settings_menu_update_extended_description(struct widget_instance *widget);
static void playlist_settings_menu_update_extended_description(struct widget_instance *widget);
static void playlist_gametype_select_menu_update_extended_description(struct widget_instance *widget);
static void multiplayer_type_menu_update_extended_description(struct widget_instance *widget);
static void difficulty_select_menu_update_extended_description(struct widget_instance *widget);
static void set_textbox_to_build_number(struct widget_instance *widget);
static void server_list_menu_update(struct widget_instance *widget);
static void network_pregame_status_screen_update(struct widget_instance *widget);
static void splitscreen_pregame_status_screen_update(struct widget_instance *widget);
static void netgame_prejoin_players(struct widget_instance *widget);
static void player_profile_edit_select_menu_update_extended_description(struct widget_instance *widget);
static void game_options_menu_update_text_desc(struct widget_instance *widget);
static void solo_game_objective_text(struct widget_instance *widget);
static void game_options_menu_update_pic_desc(struct widget_instance *widget);
static void main_menu_animation_fakery(struct widget_instance *widget);
static void get_active_player_profile_display_name(struct widget_instance *widget);
static void get_editable_player_profile_display_name(struct widget_instance *widget);
static void get_editable_playlist_profile_display_name(struct widget_instance *widget);
static void get_active_player_profile_color_index(struct widget_instance *widget);
static void multiplayer_game_set_text_box_for_map_name(struct widget_instance *widget);
static void multiplayer_game_set_text_box_for_game_ruleset(struct widget_instance *widget);
static void multiplayer_game_set_text_box_for_teams_noteams(struct widget_instance *widget);
static void multiplayer_game_set_text_box_for_score_limit(struct widget_instance *widget);
static void multiplayer_game_set_text_box_for_score_limit_type(struct widget_instance *widget);
static void multiplayer_game_set_bitmap_for_map(struct widget_instance *widget);
static void multiplayer_game_set_bitmap_for_ruleset(struct widget_instance *widget);
static void multiplayer_game_set_text_box_for_number_of_players(struct widget_instance *widget);
static void multiplayer_edit_profile_set_ruleset_textbox_string_index(struct widget_instance *widget);
static void system_link_status_check(struct widget_instance *widget);
static void multiplayer_game_directions(struct widget_instance *widget);
static void teams_no_teams_mp_game_bitmap_update(struct widget_instance *widget);
static void warn_if_difficulty_will_nuke_saved_game(struct widget_instance *widget);
static void dim_if_no_system_link_cable(struct widget_instance *widget);
static void spinner_list_3wide_determine_displayed_item_indices(struct widget_instance *widget, int *displayed_item_indices);
static void player_profile_update_cache_for_nwide_list(long *saved_game_file_indices, int count);
static void variant_profile_update_cache_for_nwide_list(long *saved_game_file_indices, int count);
static int __cdecl list_indices_sort_proc(void const *a, void const *b);
static int filter_invalid_list_indices(long *indices, int count);
static void solo_level_select_list_update_displayed_items(struct widget_instance *widget);
static void mutliplayer_settings_select_list_update_displayed_items(struct widget_instance *widget);
static void player_profile_3wide_list_update(struct widget_instance *widget);
static void player_profile_1wide_list_update(struct widget_instance *widget);
static void player_profile_color_picker_update(struct widget_instance *widget);
static void mp_level_select_list_update_displayed_items(struct widget_instance *widget);

/* ---------- globals */

extern struct solo_level_data single_player_level_data[NUMBER_OF_SOLO_LEVELS];
extern struct persistant_game_data persistant_game_data_info;
extern struct cached_player_profile cached_player_profile[SPINNER_LIST_VISIBLE_ITEMS];
extern struct cached_game_variant cached_variant_profile[SPINNER_LIST_VISIBLE_ITEMS];

static void (*game_data_input_functions[NUMBER_OF_GAME_DATA_INPUT_FUNCTIONS])(struct widget_instance *) =
{
	widget_function_null,
	settings_menu_update_extended_description,
	widget_function_null,
	playlist_settings_menu_update_extended_description,
	playlist_gametype_select_menu_update_extended_description,
	multiplayer_type_menu_update_extended_description,
	solo_level_select_list_update_displayed_items,
	difficulty_select_menu_update_extended_description,
	set_textbox_to_build_number,
	server_list_menu_update,
	network_pregame_status_screen_update,
	splitscreen_pregame_status_screen_update,
	netgame_prejoin_players,
	mutliplayer_settings_select_list_update_displayed_items,
	player_profile_3wide_list_update,
	player_profile_edit_select_menu_update_extended_description,
	player_profile_1wide_list_update,
	game_options_menu_update_text_desc,
	solo_game_objective_text,
	player_profile_color_picker_update,
	game_options_menu_update_pic_desc,
	main_menu_animation_fakery,
	mp_level_select_list_update_displayed_items,
	get_active_player_profile_display_name,
	get_editable_player_profile_display_name,
	get_editable_playlist_profile_display_name,
	get_active_player_profile_color_index,
	multiplayer_game_set_text_box_for_map_name,
	multiplayer_game_set_text_box_for_game_ruleset,
	multiplayer_game_set_text_box_for_teams_noteams,
	multiplayer_game_set_text_box_for_score_limit,
	multiplayer_game_set_text_box_for_score_limit_type,
	multiplayer_game_set_bitmap_for_map,
	multiplayer_game_set_bitmap_for_ruleset,
	multiplayer_game_set_text_box_for_number_of_players,
	multiplayer_edit_profile_set_ruleset_textbox_string_index,
	system_link_status_check,
	multiplayer_game_directions,
	teams_no_teams_mp_game_bitmap_update,
	warn_if_difficulty_will_nuke_saved_game,
	dim_if_no_system_link_cable,
};

static wchar_t build_number_text[BUILD_NUMBER_TEXT_LENGTH];
static struct advertised_game *server_list_games[NUMBER_OF_ADVERTISED_GAMES];

static byte const network_pregame_controller_frames[MAXIMUM_NETWORK_MACHINE_COUNT][3] =
{
	{ 3, 4, 5 },
	{ 6, 7, 8 },
	{ 9, 10, 11 },
	{ 12, 13, 14 }
};

static byte const splitscreen_pregame_controller_frames[MAXIMUM_LOCAL_PLAYER_COUNT][3] =
{
	{ 3, 5, 4 },
	{ 6, 8, 7 },
	{ 9, 11, 10 },
	{ 12, 14, 13 }
};

/* ---------- public code */

void ui_widget_game_data_function_invoke(
	struct widget_instance *widget,
	short function)
{
	match_assert(THIS_FILE, 266, widget);

	if (function >= 0 && function < NUMBEROF(game_data_input_functions))
	{
		game_data_input_functions[function](widget);
	}
	else
	{
		error(_error_silent, "invalid game_data_input_reference_function");
	}
}

/* ---------- private code */

static void widget_function_null(
	struct widget_instance *widget)
{
}

static void settings_menu_update_extended_description(
	struct widget_instance *widget)
{
	struct ui_widget_definition *definition = tag_get('DeLa', list_parameters(widget)->extended_description->ui_widget_tag_index);
	struct widget_instance *picture;
	struct widget_instance *text;
	struct widget_instance *child;
	short index;

	match_vassert(THIS_FILE, 300, widget->focused_child && list_parameters(widget)->extended_description,
		"invalid widget trying to update its extended list description");
	match_vassert(THIS_FILE, 301, definition->child_widget_references.count == 2,
		"this doesn't look like the settings select widget to me");

	picture = list_parameters(widget)->extended_description->children;
	text = picture->next;

	index = 0;
	for (child = widget->children; child && child != widget->focused_child; child = child->next)
	{
		index++;
	}

	if (index != NONE)
	{
		match_vassert(THIS_FILE, 312, picture->widget_type == _widget_type_container,
			"expected a container widget for the settings select list extended description pic");
		match_vassert(THIS_FILE, 313, text->widget_type == _widget_type_text_box,
			"expected a text box widget for the settings select list extended description text");

		animation_frame_index(picture) = index;
		text_parameters(text)->string_list_index = index;
	}
}

static void playlist_settings_menu_update_extended_description(
	struct widget_instance *widget)
{
	struct widget_instance *child;
	short index;

	match_vassert(THIS_FILE, 333, widget && widget->focused_child && list_parameters(widget)->extended_description,
		"invalid widget trying to update its extended list description");

	index = 0;
	for (child = widget->children; child && child != widget->focused_child; child = child->next)
	{
		index++;
	}

	if (index != NONE)
	{
		struct ui_widget_definition *definition = tag_get('DeLa', list_parameters(widget)->extended_description->ui_widget_tag_index);

		match_vassert(THIS_FILE, 347, definition->child_widget_references.count == 2,
			"expected a container widget w/ 2 children for the playlist settings list extended description");

		child = list_parameters(widget)->extended_description->children;
		text_parameters(child)->string_list_index = index;
		animation_frame_index(child->next) = index;
	}
}

static void playlist_gametype_select_menu_update_extended_description(
	struct widget_instance *widget)
{
	struct widget_instance *child;
	short index;

	match_vassert(THIS_FILE, 371, widget && widget->focused_child && list_parameters(widget)->extended_description,
		"invalid widget trying to update its extended list description");

	index = 0;
	for (child = widget->children; child && child != widget->focused_child; child = child->next)
	{
		index++;
	}

	if (index != NONE)
	{
		struct ui_widget_definition *definition = tag_get('DeLa', list_parameters(widget)->extended_description->ui_widget_tag_index);

		match_vassert(THIS_FILE, 385, definition->child_widget_references.count == 2,
			"expected a container widget w/ 2 children for the playlist settings list extended description");

		child = list_parameters(widget)->extended_description->children;
		text_parameters(child)->string_list_index = index;
		animation_frame_index(child->next) = index;
	}
}

static void multiplayer_type_menu_update_extended_description(
	struct widget_instance *widget)
{
	struct widget_instance *child;
	short index;

	match_vassert(THIS_FILE, 422, widget && widget->focused_child && list_parameters(widget)->extended_description && list_parameters(widget)->extended_description->children && list_parameters(widget)->extended_description->children->next,
		"invalid widget trying to update its extended list description");

	index = 0;
	for (child = widget->children; child && child != widget->focused_child; child = child->next)
	{
		index++;
	}

	if (index != NONE)
	{
		animation_frame_index(list_parameters(widget)->extended_description->children) = index;
		text_parameters(list_parameters(widget)->extended_description->children->next)->string_list_index = index;
	}
}

static void difficulty_select_menu_update_extended_description(
	struct widget_instance *widget)
{
	struct ui_widget_definition *definition = tag_get('DeLa', list_parameters(widget)->extended_description->ui_widget_tag_index);
	struct widget_instance *picture;
	struct widget_instance *text;
	struct widget_instance *child;
	short index;

	match_vassert(THIS_FILE, 567, widget->focused_child && list_parameters(widget)->extended_description,
		"invalid widget trying to update its extended list description");
	match_vassert(THIS_FILE, 568, definition->child_widget_references.count == 2,
		"this doesn't look like the difficulty select widget to me");

	picture = list_parameters(widget)->extended_description->children;
	text = picture->next;

	index = 0;
	for (child = widget->children; child && child != widget->focused_child; child = child->next)
	{
		index++;
	}

	if (index != NONE)
	{
		match_vassert(THIS_FILE, 579, picture->widget_type == _widget_type_container,
			"expected a container widget for the difficulty list extended description pic");
		match_vassert(THIS_FILE, 580, text->widget_type == _widget_type_text_box,
			"expected a text box widget for the difficulty list extended description text");

		animation_frame_index(picture) = index;
		text_parameters(text)->string_list_index = index;
	}
}

static void set_textbox_to_build_number(
	struct widget_instance *widget)
{
	if (!build_number_text[0])
	{
		ascii_to_wide("01.09.25.2247", build_number_text, sizeof(build_number_text));
	}

	if (!text_parameters(widget)->text)
	{
		text_parameters(widget)->text = ui_widget_realloc(NULL, BUILD_NUMBER_TEXT_LENGTH*sizeof(wchar_t), THIS_FILE, 606);
		if (text_parameters(widget)->text)
		{
			csmemset(text_parameters(widget)->text, 0, BUILD_NUMBER_TEXT_LENGTH*sizeof(wchar_t));
		}
	}

	if (text_parameters(widget)->text)
	{
		ustrncpy(text_parameters(widget)->text, build_number_text, BUILD_NUMBER_TEXT_LENGTH-1);
		text_parameters(widget)->text[BUILD_NUMBER_TEXT_LENGTH-1] = 0;
	}
}

static void server_list_menu_update(
	struct widget_instance *widget)
{
	struct network_game_client *client = global_network_game_client_get();
	int count = 0;

	csmemset(server_list_games, 0, sizeof(server_list_games));

	if (client)
	{
		struct ui_widget_definition *definition = tag_get('DeLa', widget->ui_widget_tag_index);
		struct advertised_game *games = (struct advertised_game *)network_game_client_get_available_games(client);
		struct widget_instance *child;
		unsigned long elapsed;
		int i;

		match_vassert(THIS_FILE, 663, definition->type == _widget_type_column_list && definition->child_widget_references.count == NUMBER_OF_ADVERTISED_GAMES,
			"this doesn't look like the net game server list widget");

		for (i = 0; i < NUMBER_OF_ADVERTISED_GAMES; i++)
		{
			if (network_game_client_advertised_game_is_valid((struct advertised_game_data *)&games[i]) && games[i].platform == 0 && games[i].open)
			{
				server_list_games[count++] = &games[i];
			}
		}
		for (i = 0; i < NUMBER_OF_ADVERTISED_GAMES; i++)
		{
			if (network_game_client_advertised_game_is_valid((struct advertised_game_data *)&games[i]) && games[i].platform == 0 && !games[i].open)
			{
				server_list_games[count++] = &games[i];
			}
		}

		list_parameters(widget)->selected_item_index = MIN(list_parameters(widget)->selected_item_index, count-1);
		list_parameters(widget)->items = server_list_games;
		list_parameters(widget)->item_count = (unsigned short)count;

		for (child = widget->children, i = 0; child && i < count; child = child->next, i++)
		{
			text_parameters(child)->text = ui_widget_realloc(text_parameters(child)->text, 32*sizeof(wchar_t), THIS_FILE, 709);
			if (text_parameters(child)->text)
			{
				if (server_list_games[i]->open == TRUE)
				{
					ustrncpy(text_parameters(child)->text, server_list_games[i]->name, 31);
				}
				else
				{
					long text_list = tag_loaded('ustr', "ui\\multiplayer_game_text");
					wchar_t *game_text = unicode_string_list_get_string(text_list, 19);

					usnprintf(text_parameters(child)->text, 31, L"%s %s", game_text, server_list_games[i]->name);
				}
				text_parameters(child)->text[31] = 0;
			}
		}

		if (count > 0 && list_parameters(widget)->selected_item_index < 0)
		{
			list_parameters(widget)->selected_item_index = 0;
		}

		elapsed = system_milliseconds() - widget->creation_time;
		definition = tag_get('DeLa', list_parameters(widget)->extended_description->ui_widget_tag_index);
		match_vassert(THIS_FILE, 759, definition->child_widget_references.count == 5,
			"this doesn't look like the server list extended description widget");

		{
			struct widget_instance *game_engine_picture = list_parameters(widget)->extended_description->children;
			struct widget_instance *map_picture = game_engine_picture->next;
			struct widget_instance *info = map_picture->next;
			struct widget_instance *open_text = info->children;
			struct widget_instance *status_text = info->next;
			struct widget_instance *map_text;
			struct widget_instance *ruleset_text;
			struct widget_instance *teams_text;
			struct widget_instance *players_text;
			struct widget_instance *score_text;
			struct widget_instance *score_type_text;

			match_vassert(THIS_FILE, 767, open_text && open_text->widget_type == _widget_type_text_box,
				"expected 'open/closed game' textbox");
			map_text = open_text->next;
			match_vassert(THIS_FILE, 769, map_text && map_text->widget_type == _widget_type_text_box,
				"expected 'map name' textbox");
			ruleset_text = map_text->next;
			match_vassert(THIS_FILE, 771, ruleset_text && ruleset_text->widget_type == _widget_type_text_box,
				"expected 'ruleset' textbox");
			teams_text = ruleset_text->next;
			match_vassert(THIS_FILE, 773, teams_text && teams_text->widget_type == _widget_type_text_box,
				"expected 'teams on/off' textbox");
			players_text = teams_text->next;
			match_vassert(THIS_FILE, 775, players_text && players_text->widget_type == _widget_type_text_box,
				"expected 'number of players' textbox");
			score_text = players_text->next;
			match_vassert(THIS_FILE, 777, score_text && score_text->widget_type == _widget_type_text_box,
				"expected 'score limit' textbox");
			score_type_text = score_text->next;
			match_vassert(THIS_FILE, 779, score_type_text && score_type_text->widget_type == _widget_type_text_box,
				"expected 'score limit type' textbox");

			if (list_parameters(widget)->selected_item_index >= 0)
			{
				struct advertised_game *game = server_list_games[list_parameters(widget)->selected_item_index];
				char *map_name;

				switch (game->game_engine_index)
				{
				case 1:
					animation_frame_index(game_engine_picture) = 0;
					break;
				case 2:
					animation_frame_index(game_engine_picture) = 2;
					break;
				case 3:
					animation_frame_index(game_engine_picture) = 3;
					break;
				case 4:
					animation_frame_index(game_engine_picture) = 1;
					break;
				case 5:
					animation_frame_index(game_engine_picture) = 4;
					break;
				default:
					animation_frame_index(game_engine_picture) = 5;
					break;
				}

				map_name = game->map_name;
				if (strstr(map_name, "beavercreek"))
				{
					animation_frame_index(map_picture) = 0;
				}
				else if (strstr(map_name, "sidewinder"))
				{
					animation_frame_index(map_picture) = 1;
				}
				else if (strstr(map_name, "damnation"))
				{
					animation_frame_index(map_picture) = 2;
				}
				else if (strstr(map_name, "ratrace"))
				{
					animation_frame_index(map_picture) = 3;
				}
				else if (strstr(map_name, "prisoner"))
				{
					animation_frame_index(map_picture) = 4;
				}
				else if (strstr(map_name, "hangemhigh"))
				{
					animation_frame_index(map_picture) = 5;
				}
				else if (strstr(map_name, "chillout"))
				{
					animation_frame_index(map_picture) = 6;
				}
				else if (strstr(map_name, "carousel"))
				{
					animation_frame_index(map_picture) = 7;
				}
				else if (strstr(map_name, "boardingaction"))
				{
					animation_frame_index(map_picture) = 8;
				}
				else if (strstr(map_name, "bloodgulch"))
				{
					animation_frame_index(map_picture) = 9;
				}
				else if (strstr(map_name, "wizard"))
				{
					animation_frame_index(map_picture) = 10;
				}
				else if (strstr(map_name, "putput"))
				{
					animation_frame_index(map_picture) = 11;
				}
				else if (strstr(map_name, "longest"))
				{
					animation_frame_index(map_picture) = 12;
				}
				else
				{
					animation_frame_index(map_picture) = 13;
				}

				text_parameters(open_text)->string_list_index = game->open == TRUE ? 20 : 21;
				text_parameters(map_text)->string_list_index = animation_frame_index(map_picture);
				switch (game->game_engine_index)
				{
				case 1:
					text_parameters(ruleset_text)->string_list_index = 3;
					break;
				case 2:
					text_parameters(ruleset_text)->string_list_index = 4;
					break;
				case 3:
					text_parameters(ruleset_text)->string_list_index = 5;
					break;
				case 4:
					text_parameters(ruleset_text)->string_list_index = 6;
					break;
				case 5:
					text_parameters(ruleset_text)->string_list_index = 7;
					break;
				default:
					text_parameters(ruleset_text)->string_list_index = 8;
					break;
				}
				text_parameters(teams_text)->string_list_index = game->teams_enabled == TRUE ? 12 : 13;

				text_parameters(players_text)->text = ui_widget_realloc(text_parameters(players_text)->text, 4*sizeof(wchar_t), THIS_FILE, 868);
				if (text_parameters(players_text)->text)
				{
					usnprintf(text_parameters(players_text)->text, 3, L"%d", game->number_of_players);
					text_parameters(players_text)->text[3] = 0;
				}

				text_parameters(score_text)->text = ui_widget_realloc(text_parameters(score_text)->text, 4*sizeof(wchar_t), THIS_FILE, 873);
				if (text_parameters(score_text)->text)
				{
					usnprintf(text_parameters(score_text)->text, 3, L"%d", game->score_to_win);
					text_parameters(score_text)->text[3] = 0;
				}

				switch (game->game_engine_index)
				{
				case 1:
					text_parameters(score_type_text)->string_list_index = 22;
					break;
				case 2:
					text_parameters(score_type_text)->string_list_index = 24;
					break;
				case 3:
					text_parameters(score_type_text)->string_list_index = game->oddball_uses_score_time == TRUE ? 24 : 23;
					break;
				case 4:
					text_parameters(score_type_text)->string_list_index = 23;
					break;
				case 5:
					text_parameters(score_type_text)->string_list_index = 25;
					break;
				default:
					text_parameters(score_type_text)->string_list_index = 1;
					break;
				}

				text_parameters(status_text)->string_list_index = 2;
				status_text->visible = FALSE;

				if (!widget->focused_child)
				{
					list_parameters(widget)->selected_item_index = 0;
					widget->focused_child = widget->children;
				}
			}
			else
			{
				animation_frame_index(game_engine_picture) = 5;
				animation_frame_index(map_picture) = 13;
				text_parameters(open_text)->string_list_index = 1;
				text_parameters(map_text)->string_list_index = 14;
				text_parameters(ruleset_text)->string_list_index = 1;
				text_parameters(teams_text)->string_list_index = 1;
				text_parameters(players_text)->text = ui_widget_realloc(text_parameters(players_text)->text, 4*sizeof(wchar_t), THIS_FILE, 931);
				if (text_parameters(players_text)->text)
				{
					text_parameters(players_text)->text[0] = 0;
				}
				text_parameters(score_text)->text = ui_widget_realloc(text_parameters(score_text)->text, 4*sizeof(wchar_t), THIS_FILE, 935);
				if (text_parameters(score_text)->text)
				{
					text_parameters(score_text)->text[0] = 0;
				}
				text_parameters(score_type_text)->string_list_index = 1;
				text_parameters(status_text)->string_list_index = elapsed >= 1000;
				status_text->visible = TRUE;
			}
		}
	}
}

static void network_pregame_status_screen_update(
	struct widget_instance *widget)
{
	struct network_game_data *game = network_game_get_game();
	struct ui_widget_definition *definition = tag_get('DeLa', widget->ui_widget_tag_index);

	match_vassert(THIS_FILE, 1020, definition->child_widget_references.count == 6,
		"this doesn't look like the net pregame status screen to me");

	if (game)
	{
		short machine_index = network_game_client_get_machine_index(global_network_game_client_get());
		struct widget_instance *status = widget->children;
		struct widget_instance *first = status->next;
		struct widget_instance *second = first->next;
		struct widget_instance *third = second->next;
		struct widget_instance *label = third->next;
		struct widget_instance *time_text = label->next;

		text_parameters(time_text)->text = ui_widget_realloc(text_parameters(time_text)->text, 16*sizeof(wchar_t), THIS_FILE, 1035);
		if (text_parameters(time_text)->text)
		{
			short seconds = network_game_client_get_seconds_to_game_start(global_network_game_client_get());
			boolean waiting_for_machines = global_network_game_server_get() && game->machine_count < 2;

			ustrncpy(text_parameters(time_text)->text, L"-:--", 15);
			label->visible = TRUE;
			text_parameters(label)->string_list_index = 0;
			time_text->visible = TRUE;

			if (seconds == 0)
			{
				text_parameters(label)->string_list_index = 1;
			}
			else if (seconds > 0)
			{
				if (seconds < 60)
				{
					usnprintf(text_parameters(time_text)->text, 15, L"0:%02d", seconds);
				}
				else if (seconds < 3600)
				{
					usnprintf(text_parameters(time_text)->text, 15, L"%02d:%02d", seconds / 60, seconds - (seconds / 60)*60);
				}
				else
				{
					int hours = seconds / 3600;
					int minutes = (seconds - hours*3600) / 60;

					usnprintf(text_parameters(time_text)->text, 15, L"%d:%02d:%02d", hours, minutes, seconds - (hours*60 + minutes)*60);
				}
			}
			else if (waiting_for_machines || game->variant.universal_variant.teams == TRUE)
			{
				label->visible = FALSE;
				time_text->visible = FALSE;
			}
			text_parameters(time_text)->text[15] = 0;
		}

		definition = tag_get('DeLa', status->ui_widget_tag_index);
		match_vassert(THIS_FILE, 1100, definition->child_widget_references.count == 6,
			"this doesn't look like the net pregame status screen to me");

		{
			struct widget_instance *title_text = status->children;
			struct widget_instance *local_picture = title_text->next;
			struct widget_instance *rows[MAXIMUM_LOCAL_PLAYER_COUNT];
			struct widget_instance *machine_rows[MAXIMUM_NETWORK_MACHINE_COUNT-1];
			boolean local_machine_found = FALSE;
			wchar_t *name = L"?";
			int player_indices[MAXIMUM_LOCAL_PLAYER_COUNT];
			int machine_indices[MAXIMUM_NETWORK_MACHINE_COUNT-1];
			int count;
			int i;
			int j;

			rows[0] = local_picture->next;
			rows[1] = rows[0]->next;
			rows[2] = rows[1]->next;
			rows[3] = rows[2]->next;

			for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
			{
				if (&game->machines[i] && game->machines[i].machine_index >= 0 && game->machines[i].machine_index < MAXIMUM_NETWORK_MACHINE_COUNT &&
					game->machines[i].machine_index == machine_index)
				{
					struct network_machine *machine = network_game_client_get_machine(global_network_game_client_get());

					if (machine && machine->name[0])
					{
						name = machine->name;
						local_machine_found = TRUE;
					}
				}
			}
			csmemset(player_indices, NONE, sizeof(player_indices));
			count = 0;
			for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
			{
				if (network_player_is_valid(&game->players[i]) && game->players[i].machine_index == machine_index)
				{
					player_indices[game->players[i].controller_index] = i;
					if (++count == MAXIMUM_LOCAL_PLAYER_COUNT)
					{
						break;
					}
				}
			}
			{
				int length = ustrlen(name);

				text_parameters(title_text)->text = ui_widget_realloc(text_parameters(title_text)->text, (word)(length*sizeof(wchar_t)+sizeof(wchar_t)), THIS_FILE, 1147);
				if (text_parameters(title_text)->text)
				{
					ustrncpy(text_parameters(title_text)->text, name, length);
					text_parameters(title_text)->text[length] = 0;
				}
			}
			animation_frame_index(local_picture) = local_machine_found != FALSE;

			for (i = 0; i < MAXIMUM_LOCAL_PLAYER_COUNT; i++)
			{
				struct widget_instance *controller_picture;
				struct widget_instance *name_text;
				struct widget_instance *team_list;

				definition = tag_get('DeLa', rows[i]->ui_widget_tag_index);
				match_vassert(THIS_FILE, 1157, definition->child_widget_references.count == 3,
					"this doesn't look like the net pregame status screen to me");
				controller_picture = rows[i]->children;
				match_vassert(THIS_FILE, 1163, controller_picture && controller_picture->widget_type == _widget_type_container,
					"expected container widget for local player controller bitmap");
				name_text = controller_picture->next;
				match_vassert(THIS_FILE, 1165, name_text && name_text->widget_type == _widget_type_text_box,
					"expected a text box for local player name field");
				team_list = name_text->next;
				match_vassert(THIS_FILE, 1167, team_list && team_list->widget_type == _widget_type_spinner_list,
					"expected a spinner list for local player team display");
				if (!game->variant.universal_variant.teams)
				{
					widget_instance_set_visibility_recursive(team_list, FALSE);
				}
				else
				{
					widget_instance_set_visibility_recursive(team_list, TRUE);
				}

				if (player_indices[i] == NONE)
				{
					animation_frame_index(controller_picture) = 0;
					text_parameters(name_text)->text = ui_widget_realloc(text_parameters(name_text)->text, sizeof(wchar_t), THIS_FILE, 1181);
					if (text_parameters(name_text)->text)
					{
						text_parameters(name_text)->text[0] = 0;
					}
					list_parameters(team_list)->selected_item_index = 2;
				}
				else
				{
					struct network_player *player = &game->players[player_indices[i]];
					int length = ustrlen(player->name);

					text_parameters(name_text)->text = ui_widget_realloc(text_parameters(name_text)->text, (word)(length*sizeof(wchar_t)+sizeof(wchar_t)), THIS_FILE, 1190);
					if (text_parameters(name_text)->text)
					{
						ustrncpy(text_parameters(name_text)->text, game->players[player_indices[i]].name, length);
						text_parameters(name_text)->text[length] = 0;
					}

					if (!game->variant.universal_variant.teams)
					{
						animation_frame_index(controller_picture) = 1;
					}
					else
					{
						switch (game->players[player_indices[i]].team_index)
						{
						case 0:
							animation_frame_index(controller_picture) = network_pregame_controller_frames[i][2];
							list_parameters(team_list)->selected_item_index = 0;
							break;
						case 1:
							animation_frame_index(controller_picture) = network_pregame_controller_frames[i][1];
							list_parameters(team_list)->selected_item_index = 1;
							break;
						default:
							animation_frame_index(controller_picture) = network_pregame_controller_frames[i][0];
							list_parameters(team_list)->selected_item_index = 2;
							break;
						}
					}
				}
			}

			machine_rows[0] = first;
			machine_rows[1] = second;
			machine_rows[2] = third;
			csmemset(machine_indices, NONE, sizeof(machine_indices));
			j = 0;
			for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
			{
				if (&game->machines[i] && game->machines[i].machine_index >= 0 && game->machines[i].machine_index < MAXIMUM_NETWORK_MACHINE_COUNT &&
					game->machines[i].machine_index != machine_index)
				{
					match_assert(THIS_FILE, 1236, j<(MAXIMUM_NETWORK_MACHINE_COUNT-1));
					machine_indices[j++] = i;
				}
			}

			for (j = 0; j < MAXIMUM_NETWORK_MACHINE_COUNT-1; j++)
			{
				struct widget_instance *picture;
				struct widget_instance *machine_text;
				struct widget_instance *icon;
				int k;

				definition = tag_get('DeLa', machine_rows[j]->ui_widget_tag_index);
				match_vassert(THIS_FILE, 1245, definition->child_widget_references.count == 6,
					"this doesn't look like the net pregame status screen to me");
				picture = machine_rows[j]->children;
				machine_text = picture->next;

				if (machine_indices[j] == NONE)
				{
					animation_frame_index(picture) = 0;
					text_parameters(machine_text)->text = ui_widget_realloc(text_parameters(machine_text)->text, sizeof(wchar_t), THIS_FILE, 1255);
					if (text_parameters(machine_text)->text)
					{
						text_parameters(machine_text)->text[0] = 0;
					}
					icon = machine_text->next;
					for (k = 0; k < MAXIMUM_LOCAL_PLAYER_COUNT && icon; k++)
					{
						animation_frame_index(icon) = 2;
						icon = icon->next;
					}
				}
				else
				{
					int length;

					animation_frame_index(picture) = 1;
					length = ustrlen(game->machines[machine_indices[j]].name);
					text_parameters(machine_text)->text = ui_widget_realloc(text_parameters(machine_text)->text, (word)(length*sizeof(wchar_t)+sizeof(wchar_t)), THIS_FILE, 1268);
					if (text_parameters(machine_text)->text)
					{
						ustrncpy(text_parameters(machine_text)->text, game->machines[machine_indices[j]].name, length);
						text_parameters(machine_text)->text[length] = 0;
					}

					csmemset(player_indices, NONE, sizeof(player_indices));
					for (k = 0; k < MAXIMUM_NETWORK_PLAYER_COUNT; k++)
					{
						if (network_player_is_valid(&game->players[k]) &&
							game->players[k].machine_index == game->machines[machine_indices[j]].machine_index)
						{
							player_indices[game->players[k].controller_index] = k;
						}
					}

					icon = machine_text->next;
					if (icon)
					{
						for (k = 0; k < MAXIMUM_LOCAL_PLAYER_COUNT; k++)
						{
							if (player_indices[k] == NONE)
							{
								animation_frame_index(icon) = 2;
							}
							else if (!game->variant.universal_variant.teams)
							{
								animation_frame_index(icon) = network_pregame_controller_frames[k][0];
							}
							else
							{
								switch (game->players[player_indices[k]].team_index)
								{
								case 0:
									animation_frame_index(icon) = network_pregame_controller_frames[k][2];
									break;
								case 1:
									animation_frame_index(icon) = network_pregame_controller_frames[k][1];
									break;
								default:
									animation_frame_index(icon) = network_pregame_controller_frames[k][0];
									break;
								}
							}
							icon = icon->next;
						}
					}
				}
			}
		}
	}
}

static void splitscreen_pregame_status_screen_update(
	struct widget_instance *widget)
{
	struct network_game_data *game = network_game_get_game();
	struct ui_widget_definition *definition = tag_get('DeLa', widget->ui_widget_tag_index);

	match_vassert(THIS_FILE, 1360, definition->child_widget_references.count == 3,
		"this doesn't look like the net pregame status screen to me");

	if (game)
	{
		short machine_index = network_game_client_get_machine_index(global_network_game_client_get());
		struct widget_instance *status = widget->children;
		struct widget_instance *label = status->next;
		struct widget_instance *time_text = label->next;

		text_parameters(time_text)->text = ui_widget_realloc(text_parameters(time_text)->text, 16*sizeof(wchar_t), THIS_FILE, 1372);
		if (text_parameters(time_text)->text)
		{
			short seconds = network_game_client_get_seconds_to_game_start(global_network_game_client_get());

			ustrncpy(text_parameters(time_text)->text, L"-:--", 15);
			label->visible = TRUE;
			text_parameters(label)->string_list_index = 0;
			time_text->visible = TRUE;

			if (seconds == 0)
			{
				text_parameters(label)->string_list_index = 1;
			}
			else if (seconds > 0)
			{
				if (seconds < 60)
				{
					usnprintf(text_parameters(time_text)->text, 15, L"0:%02d", seconds);
				}
				else if (seconds < 3600)
				{
					usnprintf(text_parameters(time_text)->text, 15, L"%02d:%02d", seconds / 60, seconds - (seconds / 60)*60);
				}
				else
				{
					int hours = seconds / 3600;
					int minutes = (seconds - hours*3600) / 60;

					usnprintf(text_parameters(time_text)->text, 15, L"%d:%02d:%02d", hours, minutes, seconds - (hours*60 + minutes)*60);
				}
			}
			else if (game->player_count < 2 || game->variant.universal_variant.teams == TRUE)
			{
				label->visible = FALSE;
				time_text->visible = FALSE;
			}
			text_parameters(time_text)->text[15] = 0;
		}

		definition = tag_get('DeLa', status->ui_widget_tag_index);
		match_vassert(THIS_FILE, 1426, definition->child_widget_references.count == 6,
			"this doesn't look like the net pregame status screen to me");

		{
			struct widget_instance *title_text = status->children;
			struct widget_instance *local_picture = title_text->next;
			struct widget_instance *rows[MAXIMUM_LOCAL_PLAYER_COUNT];
			boolean local_machine_found = FALSE;
			wchar_t *name = L"?";
			int player_indices[MAXIMUM_LOCAL_PLAYER_COUNT];
			int count;
			int i;

			rows[0] = local_picture->next;
			rows[1] = rows[0]->next;
			rows[2] = rows[1]->next;
			rows[3] = rows[2]->next;

			for (i = 0; i < MAXIMUM_NETWORK_MACHINE_COUNT; i++)
			{
				if (&game->machines[i] && game->machines[i].machine_index >= 0 && game->machines[i].machine_index < MAXIMUM_NETWORK_MACHINE_COUNT &&
					game->machines[i].machine_index == machine_index)
				{
					struct network_machine *machine = network_game_client_get_machine(global_network_game_client_get());

					if (machine && machine->name[0])
					{
						name = machine->name;
						local_machine_found = TRUE;
					}
					break;
				}
			}
			csmemset(player_indices, NONE, sizeof(player_indices));
			count = 0;
			for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
			{
				if (network_player_is_valid(&game->players[i]) && game->players[i].machine_index == machine_index)
				{
					player_indices[game->players[i].controller_index] = i;
					if (++count == MAXIMUM_LOCAL_PLAYER_COUNT)
					{
						break;
					}
				}
			}
			{
				int length = ustrlen(name);

				text_parameters(title_text)->text = ui_widget_realloc(text_parameters(title_text)->text, (word)(length*sizeof(wchar_t)+sizeof(wchar_t)), THIS_FILE, 1474);
				if (text_parameters(title_text)->text)
				{
					ustrncpy(text_parameters(title_text)->text, name, length);
					text_parameters(title_text)->text[length] = 0;
				}
			}
			animation_frame_index(local_picture) = local_machine_found != FALSE;

			for (i = 0; i < MAXIMUM_LOCAL_PLAYER_COUNT; i++)
			{
				struct widget_instance *controller_picture;
				struct widget_instance *name_text;
				struct widget_instance *team_list;

				definition = tag_get('DeLa', rows[i]->ui_widget_tag_index);
				match_vassert(THIS_FILE, 1484, definition->child_widget_references.count == 3,
					"this doesn't look like the net pregame status screen to me");
				controller_picture = rows[i]->children;
				name_text = controller_picture->next;
				team_list = name_text->next;
				if (!game->variant.universal_variant.teams)
				{
					widget_instance_set_visibility_recursive(team_list, FALSE);
				}

				if (player_indices[i] == NONE)
				{
					animation_frame_index(controller_picture) = 0;
					text_parameters(name_text)->text = ui_widget_realloc(text_parameters(name_text)->text, sizeof(wchar_t), THIS_FILE, 1499);
					if (text_parameters(name_text)->text)
					{
						text_parameters(name_text)->text[0] = 0;
					}
					list_parameters(team_list)->selected_item_index = 0;
				}
				else
				{
					struct network_player *player = &game->players[player_indices[i]];
					int length = ustrlen(player->name);

					text_parameters(name_text)->text = ui_widget_realloc(text_parameters(name_text)->text, (word)(length*sizeof(wchar_t)+sizeof(wchar_t)), THIS_FILE, 1508);
					if (text_parameters(name_text)->text)
					{
						ustrncpy(text_parameters(name_text)->text, game->players[player_indices[i]].name, length);
						text_parameters(name_text)->text[length] = 0;
					}

					if (!game->variant.universal_variant.teams)
					{
						animation_frame_index(controller_picture) = 1;
					}
					else
					{
						switch (game->players[player_indices[i]].team_index)
						{
						case 0:
							animation_frame_index(controller_picture) = splitscreen_pregame_controller_frames[i][1];
							list_parameters(team_list)->selected_item_index = 0;
							break;
						case 1:
							animation_frame_index(controller_picture) = splitscreen_pregame_controller_frames[i][2];
							list_parameters(team_list)->selected_item_index = 1;
							break;
						default:
							animation_frame_index(controller_picture) = splitscreen_pregame_controller_frames[i][0];
							list_parameters(team_list)->selected_item_index = 0;
							break;
						}
					}
				}
			}
		}
	}
}

static void netgame_prejoin_players(
	struct widget_instance *widget)
{
	struct network_game_client *client = global_network_game_client_get();

	if (client)
	{
		short i;

		if (network_game_client_get_state(client, (unsigned short *)&i) == 2)
		{
			struct network_game_data *game = network_game_get_game();
			boolean wants_to_play[MAXIMUM_LOCAL_PLAYER_COUNT];

			match_assert(THIS_FILE, 1556, game);

			for (i = 0; i < MAXIMUM_LOCAL_PLAYER_COUNT; i++)
			{
				wants_to_play[i] = player_ui_local_player_wants_to_play_multiplayer(i);
			}
			for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
			{
				if (network_player_is_valid(&game->players[i]) && network_game_player_is_local(&game->players[i]))
				{
					wants_to_play[game->players[i].controller_index] = FALSE;
				}
			}
			for (i = 0; i < MAXIMUM_LOCAL_PLAYER_COUNT; i++)
			{
				if (wants_to_play[i])
				{
					if (!network_game_client_add_player(client, i))
					{
						network_event("failed to send join request");
					}
				}
			}
		}
	}
}

static void player_profile_edit_select_menu_update_extended_description(
	struct widget_instance *widget)
{
	struct widget_instance *child;
	short index;

	match_vassert(THIS_FILE, 2102, widget && widget->focused_child && list_parameters(widget)->extended_description,
		"invalid widget trying to update its extended list description");

	index = 0;
	for (child = widget->children; child && child != widget->focused_child; child = child->next)
	{
		index++;
	}

	if (index != NONE)
	{
		struct ui_widget_definition *definition = tag_get('DeLa', list_parameters(widget)->extended_description->ui_widget_tag_index);

		match_vassert(THIS_FILE, 2116, definition->child_widget_references.count == 2,
			"expected a container widget w/ 2 children for the player profile edit settings list extended description");

		child = list_parameters(widget)->extended_description->children;
		text_parameters(child)->string_list_index = index;
		animation_frame_index(child->next) = index;
	}
}

static void game_options_menu_update_text_desc(
	struct widget_instance *widget)
{
	struct widget_instance *extended_description;
	int index;

	match_vassert(THIS_FILE, 2293, widget->widget_type == _widget_type_column_list,
		"expected column list for multiplayer game options list");
	match_vassert(THIS_FILE, 2296, list_parameters(widget)->extended_description && list_parameters(widget)->extended_description->widget_type == _widget_type_text_box,
		"expected a text box for multiplayer game options list extended description");

	{
		struct ui_widget_definition *definition = tag_get('DeLa', widget->ui_widget_tag_index);

		match_vassert(THIS_FILE, 2302, definition->child_widget_references.count > 0,
			"expected some list items for multiplayer game settings list");
	}

	extended_description = list_parameters(widget)->extended_description;
	if (widget->focused_child)
	{
		struct widget_instance *child;

		index = 0;
		for (child = widget->children; child; child = child->next)
		{
			struct widget_instance *spinner = child->children;

			while (spinner && spinner->widget_type != _widget_type_spinner_list)
			{
				spinner = spinner->next;
			}
			match_vassert(THIS_FILE, 2316, spinner,
				"expected a spinner list somewhere in the multiplayer game options settings list item makeup");

			if (child == widget->focused_child)
			{
				index += list_parameters(spinner)->selected_item_index;
				break;
			}
			index += list_parameters(spinner)->item_count;
		}
	}

	text_parameters(extended_description)->string_list_index = index;
}

static void solo_game_objective_text(
	struct widget_instance *widget)
{
	unsigned short *objective = hud_messaging_get_objective();
	int length = objective && objective[0] ? ustrlen(objective) : 0;

	match_vassert(THIS_FILE, 2340, widget->widget_type == _widget_type_text_box,
		"expected a text box for objective text");

	if (length > 0)
	{
		text_parameters(widget)->text = ui_widget_realloc(text_parameters(widget)->text, (word)(length*sizeof(wchar_t)+sizeof(wchar_t)), THIS_FILE, 2344);
		if (text_parameters(widget)->text)
		{
			ustrncpy(text_parameters(widget)->text, objective, length);
			text_parameters(widget)->text[length] = 0;
		}
	}
}

static void game_options_menu_update_pic_desc(
	struct widget_instance *widget)
{
	struct widget_instance *extended_description;
	int index;

	match_vassert(THIS_FILE, 2432, widget->widget_type == _widget_type_column_list,
		"expected column list for game options list");
	match_vassert(THIS_FILE, 2435, list_parameters(widget)->extended_description && list_parameters(widget)->extended_description->widget_type == _widget_type_container,
		"expected a picture (container) for game options list extended description");

	{
		struct ui_widget_definition *definition = tag_get('DeLa', widget->ui_widget_tag_index);

		match_vassert(THIS_FILE, 2440, definition->child_widget_references.count > 0,
			"expected some list items for game settings list");
	}

	extended_description = list_parameters(widget)->extended_description;
	if (widget->focused_child)
	{
		struct widget_instance *child;

		index = 0;
		for (child = widget->children; child; child = child->next)
		{
			struct widget_instance *spinner = child->children;

			while (spinner && spinner->widget_type != _widget_type_spinner_list)
			{
				spinner = spinner->next;
			}
			match_vassert(THIS_FILE, 2454, spinner,
				"expected a spinner list somewhere in the multiplayer game options settings list item makeup");

			if (child == widget->focused_child)
			{
				index += list_parameters(spinner)->selected_item_index;
				break;
			}
			index += list_parameters(spinner)->item_count;
		}
	}

	animation_frame_index(extended_description) = index;
}

static void main_menu_animation_fakery(
	struct widget_instance *widget)
{
	match_vassert(THIS_FILE, 2475, widget->widget_type == _widget_type_column_list,
		"expected column list for main menu options list");
	match_vassert(THIS_FILE, 2478, list_parameters(widget)->extended_description && list_parameters(widget)->extended_description->widget_type == _widget_type_container,
		"expected a picture (container) for main menu options list extended description");

	animation_frame_index(list_parameters(widget)->extended_description) = list_parameters(widget)->selected_item_index;
	animation_frame_index(list_parameters(widget)->extended_description) = MAX(0, animation_frame_index(list_parameters(widget)->extended_description));
}

static void get_active_player_profile_display_name(
	struct widget_instance *widget)
{
	struct player_profile profile;

	match_vassert(THIS_FILE, 2540, widget->widget_type == _widget_type_text_box,
		"expected a text box widget for profile display name");
	match_vassert(THIS_FILE, 2542, widget->local_player_index >= 0 && widget->local_player_index < MAXIMUM_LOCAL_PLAYER_COUNT,
		"profile display name requires a valid local player index");

	player_ui_get_active_player_profile(widget->local_player_index, &profile);
	text_parameters(widget)->text = ui_widget_realloc(text_parameters(widget)->text, (MAXIMUM_PLAYER_PROFILE_NAME_LENGTH+1)*sizeof(wchar_t), THIS_FILE, 2544);
	if (text_parameters(widget)->text)
	{
		ustrncpy(text_parameters(widget)->text, profile.player_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
		text_parameters(widget)->text[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
	}
}

static void get_editable_player_profile_display_name(
	struct widget_instance *widget)
{
	struct player_profile *profile;

	match_vassert(THIS_FILE, 2558, widget->widget_type == _widget_type_text_box,
		"expected a text box widget for profile display name");
	match_vassert(THIS_FILE, 2560, widget->local_player_index >= 0 && widget->local_player_index < MAXIMUM_LOCAL_PLAYER_COUNT,
		"profile display name requires a valid local player index");

	profile = player_ui_get_edit_player_profile();
	if (profile)
	{
		text_parameters(widget)->text = ui_widget_realloc(text_parameters(widget)->text, (MAXIMUM_PLAYER_PROFILE_NAME_LENGTH+1)*sizeof(wchar_t), THIS_FILE, 2564);
		if (text_parameters(widget)->text)
		{
			ustrncpy(text_parameters(widget)->text, profile->player_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
			text_parameters(widget)->text[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
		}
	}
}

static void get_editable_playlist_profile_display_name(
	struct widget_instance *widget)
{
	struct game_variant *variant;

	match_vassert(THIS_FILE, 2579, widget->widget_type == _widget_type_text_box,
		"expected a text box widget for profile display name");
	match_vassert(THIS_FILE, 2581, widget->local_player_index >= 0 && widget->local_player_index < MAXIMUM_LOCAL_PLAYER_COUNT,
		"profile display name requires a valid local player index");

	variant = player_ui_get_edit_playlist_profile();
	if (variant)
	{
		text_parameters(widget)->text = ui_widget_realloc(text_parameters(widget)->text, (MAXIMUM_PLAYER_PROFILE_NAME_LENGTH+1)*sizeof(wchar_t), THIS_FILE, 2585);
		if (text_parameters(widget)->text)
		{
			ustrncpy(text_parameters(widget)->text, variant->human_readable_game_description, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
			text_parameters(widget)->text[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
		}
	}
	else
	{
		error(_error_silent, "not currently editing a game variant");
	}
}

static void get_active_player_profile_color_index(
	struct widget_instance *widget)
{
	struct player_profile profile;

	match_vassert(THIS_FILE, 2605, widget->local_player_index >= 0 && widget->local_player_index < MAXIMUM_LOCAL_PLAYER_COUNT,
		"profile color picture requires a valid local player index");

	player_ui_get_active_player_profile(widget->local_player_index, &profile);
	animation_frame_index(widget) = PIN(profile.primary_color_index, 0, (word)player_profile_number_of_available_primary_colors()-1);
}

static void multiplayer_game_set_text_box_for_map_name(
	struct widget_instance *widget)
{
	struct network_game_data *game;

	match_vassert(THIS_FILE, 2617, widget->widget_type == _widget_type_text_box,
		"expected text box widget for mp game settings text");

	game = network_game_get_game();
	if (game)
	{
		char *map_name = game->map.name;

		if (strstr(map_name, "beavercreek"))
		{
			text_parameters(widget)->string_list_index = 0;
		}
		else if (strstr(map_name, "sidewinder"))
		{
			text_parameters(widget)->string_list_index = 1;
		}
		else if (strstr(map_name, "damnation"))
		{
			text_parameters(widget)->string_list_index = 2;
		}
		else if (strstr(map_name, "ratrace"))
		{
			text_parameters(widget)->string_list_index = 3;
		}
		else if (strstr(map_name, "prisoner"))
		{
			text_parameters(widget)->string_list_index = 4;
		}
		else if (strstr(map_name, "hangemhigh"))
		{
			text_parameters(widget)->string_list_index = 5;
		}
		else if (strstr(map_name, "chillout"))
		{
			text_parameters(widget)->string_list_index = 6;
		}
		else if (strstr(map_name, "carousel"))
		{
			text_parameters(widget)->string_list_index = 7;
		}
		else if (strstr(map_name, "boardingaction"))
		{
			text_parameters(widget)->string_list_index = 8;
		}
		else if (strstr(map_name, "bloodgulch"))
		{
			text_parameters(widget)->string_list_index = 9;
		}
		else if (strstr(map_name, "wizard"))
		{
			text_parameters(widget)->string_list_index = 10;
		}
		else if (strstr(map_name, "putput"))
		{
			text_parameters(widget)->string_list_index = 11;
		}
		else
		{
			text_parameters(widget)->string_list_index = strstr(map_name, "longest") ? 12 : 13;
		}
	}
	else
	{
		error(_error_silent, "no network game");
	}
}

static void multiplayer_game_set_text_box_for_game_ruleset(
	struct widget_instance *widget)
{
	struct network_game_data *game;

	match_vassert(THIS_FILE, 2649, widget->widget_type == _widget_type_text_box,
		"expected text box widget for mp game settings text");

	game = network_game_get_game();
	if (game)
	{
		struct game_variant *variant = &game->variant;

		switch (variant->game_engine_index)
		{
		case 1:
			if (variant->game_engine_variant.ctf.assault == TRUE)
			{
				text_parameters(widget)->string_list_index = variant->game_engine_variant.ctf.single_flag_time ? 28 : 29;
			}
			else
			{
				text_parameters(widget)->string_list_index = variant->game_engine_variant.ctf.single_flag_time ? 30 : 3;
			}
			break;
		case 2:
			text_parameters(widget)->string_list_index = 4;
			break;
		case 3:
			switch (variant->game_engine_variant.oddball.oddball_ball_type)
			{
			case 1:
				text_parameters(widget)->string_list_index = 31;
				break;
			case 2:
				text_parameters(widget)->string_list_index = 32;
				break;
			default:
				text_parameters(widget)->string_list_index = 5;
				break;
			}
			break;
		case 4:
			text_parameters(widget)->string_list_index = 6;
			break;
		case 5:
			switch (variant->game_engine_variant.race.race_type)
			{
			case 2:
				text_parameters(widget)->string_list_index = 33;
				break;
			default:
				text_parameters(widget)->string_list_index = 7;
				break;
			}
			break;
		default:
			text_parameters(widget)->string_list_index = 8;
			break;
		}
	}
	else
	{
		error(_error_silent, "no network game");
	}
}

static void multiplayer_game_set_text_box_for_teams_noteams(
	struct widget_instance *widget)
{
	struct network_game_data *game;

	match_vassert(THIS_FILE, 2730, widget->widget_type == _widget_type_text_box,
		"expected text box widget for mp game settings text");

	game = network_game_get_game();
	if (game)
	{
		text_parameters(widget)->string_list_index = game->variant.universal_variant.teams == TRUE ? 12 : 13;
	}
	else
	{
		error(_error_silent, "no network game");
	}
}

static void multiplayer_game_set_text_box_for_score_limit(
	struct widget_instance *widget)
{
	struct network_game_data *game;

	match_vassert(THIS_FILE, 2755, widget->widget_type == _widget_type_text_box,
		"expected text box widget for mp game settings text");

	game = network_game_get_game();
	if (game)
	{
		text_parameters(widget)->text = ui_widget_realloc(text_parameters(widget)->text, 8*sizeof(wchar_t), THIS_FILE, 2760);
		if (text_parameters(widget)->text)
		{
			usnprintf(text_parameters(widget)->text, 7, L"%d", game->variant.universal_variant.score_to_win);
			text_parameters(widget)->text[7] = 0;
		}
	}
	else
	{
		error(_error_silent, "no network game");
	}
}

static void multiplayer_game_set_text_box_for_score_limit_type(
	struct widget_instance *widget)
{
	struct network_game_data *game;

	match_vassert(THIS_FILE, 2780, widget->widget_type == _widget_type_text_box,
		"expected text box widget for mp game settings text");

	game = network_game_get_game();
	if (game)
	{
		struct game_variant *variant = &game->variant;

		switch (variant->game_engine_index)
		{
		case 1:
			text_parameters(widget)->string_list_index = 22;
			break;
		case 2:
			text_parameters(widget)->string_list_index = 24;
			break;
		case 3:
			text_parameters(widget)->string_list_index = variant->game_engine_variant.oddball.oddball_ball_type == 2 ? 24 : 23;
			break;
		case 4:
			text_parameters(widget)->string_list_index = 23;
			break;
		case 5:
			text_parameters(widget)->string_list_index = 25;
			break;
		default:
			text_parameters(widget)->string_list_index = 24;
			break;
		}
	}
	else
	{
		error(_error_silent, "no network game");
	}
}

static void multiplayer_game_set_bitmap_for_map(
	struct widget_instance *widget)
{
	struct network_game_data *game;

	match_vassert(THIS_FILE, 2825, widget->widget_type == _widget_type_container,
		"expected container widget for mp game settings bitmap");

	game = network_game_get_game();
	if (game)
	{
		char *map_name = game->map.name;

		if (strstr(map_name, "beavercreek"))
		{
			animation_frame_index(widget) = 0;
		}
		else if (strstr(map_name, "sidewinder"))
		{
			animation_frame_index(widget) = 1;
		}
		else if (strstr(map_name, "damnation"))
		{
			animation_frame_index(widget) = 2;
		}
		else if (strstr(map_name, "ratrace"))
		{
			animation_frame_index(widget) = 3;
		}
		else if (strstr(map_name, "prisoner"))
		{
			animation_frame_index(widget) = 4;
		}
		else if (strstr(map_name, "hangemhigh"))
		{
			animation_frame_index(widget) = 5;
		}
		else if (strstr(map_name, "chillout"))
		{
			animation_frame_index(widget) = 6;
		}
		else if (strstr(map_name, "carousel"))
		{
			animation_frame_index(widget) = 7;
		}
		else if (strstr(map_name, "boardingaction"))
		{
			animation_frame_index(widget) = 8;
		}
		else if (strstr(map_name, "bloodgulch"))
		{
			animation_frame_index(widget) = 9;
		}
		else if (strstr(map_name, "wizard"))
		{
			animation_frame_index(widget) = 10;
		}
		else if (strstr(map_name, "putput"))
		{
			animation_frame_index(widget) = 11;
		}
		else
		{
			animation_frame_index(widget) = strstr(map_name, "longest") ? 12 : 13;
		}
	}
	else
	{
		error(_error_silent, "no network game");
	}
}

static void multiplayer_game_set_bitmap_for_ruleset(
	struct widget_instance *widget)
{
	struct network_game_data *game;

	match_vassert(THIS_FILE, 2856, widget->widget_type == _widget_type_container,
		"expected container widget for mp game settings bitmap");

	game = network_game_get_game();
	if (game)
	{
		switch (game->variant.game_engine_index)
		{
		case 1:
			animation_frame_index(widget) = 0;
			break;
		case 2:
			animation_frame_index(widget) = 2;
			break;
		case 3:
			animation_frame_index(widget) = 3;
			break;
		case 4:
			animation_frame_index(widget) = 1;
			break;
		case 5:
			animation_frame_index(widget) = 4;
			break;
		default:
			animation_frame_index(widget) = 5;
			break;
		}
	}
	else
	{
		error(_error_silent, "no network game");
	}
}

static void multiplayer_game_set_text_box_for_number_of_players(
	struct widget_instance *widget)
{
	struct network_game_data *game;

	match_vassert(THIS_FILE, 2894, widget->widget_type == _widget_type_text_box,
		"expected text box widget for mp game settings text");

	game = network_game_get_game();
	if (game)
	{
		text_parameters(widget)->text = ui_widget_realloc(text_parameters(widget)->text, 4*sizeof(wchar_t), THIS_FILE, 2902);
		if (text_parameters(widget)->text)
		{
			usnprintf(text_parameters(widget)->text, 3, L"%d", game->player_count);
			text_parameters(widget)->text[3] = 0;
		}
	}
	else
	{
		error(_error_silent, "no network game");
	}
}

static void multiplayer_edit_profile_set_ruleset_textbox_string_index(
	struct widget_instance *widget)
{
	struct game_variant *variant;

	match_vassert(THIS_FILE, 2921, widget->widget_type == _widget_type_text_box,
		"expected a text box widget for mp profile edit ruleset text widget");

	variant = player_ui_get_edit_playlist_profile();
	if (variant)
	{
		switch (variant->game_engine_index)
		{
		case 1:
			text_parameters(widget)->string_list_index = 3;
			break;
		case 2:
			text_parameters(widget)->string_list_index = 4;
			break;
		case 3:
			text_parameters(widget)->string_list_index = 5;
			break;
		case 4:
			text_parameters(widget)->string_list_index = 6;
			break;
		case 5:
			text_parameters(widget)->string_list_index = 7;
			break;
		default:
			text_parameters(widget)->string_list_index = 8;
			break;
		}
	}
	else
	{
		error(_error_silent, "not currently editing a game variant");
	}
}

static void system_link_status_check(
	struct widget_instance *widget)
{
	if (!transport_network_available() && !network_game_is_splitscreen_local())
	{
		display_error_when_main_menu_loaded(6);
		main_goto_main_menu();
		error(_error_silent, "network connection went down!");
	}
}

static void multiplayer_game_directions(
	struct widget_instance *widget)
{
	struct network_game_data *game = network_game_get_game();
	struct network_game_server *server = global_network_game_server_get();

	match_vassert(THIS_FILE, 2989, widget->widget_type == _widget_type_text_box,
		"expected text box widget for team game directions");

	if (server && !network_game_is_splitscreen_local() && game && game->machine_count < 2)
	{
		text_parameters(widget)->string_list_index = 34;
		widget->visible = TRUE;
	}
	else if (server && network_game_is_splitscreen_local() && game && game->player_count < 2)
	{
		text_parameters(widget)->string_list_index = 35;
		widget->visible = TRUE;
	}
	else if (game && game->variant.universal_variant.teams == TRUE &&
		network_game_client_get_seconds_to_game_start(global_network_game_client_get()) < 0)
	{
		int team_counts[2] = { 0, 0 };
		int i;

		for (i = 0; i < MAXIMUM_NETWORK_PLAYER_COUNT; i++)
		{
			if (network_player_is_valid(&game->players[i]))
			{
				switch (game->players[i].team_index)
				{
				case 0:
					team_counts[0]++;
					break;
				case 1:
					team_counts[1]++;
					break;
				}
			}
		}

		if (team_counts[0] && team_counts[1])
		{
			text_parameters(widget)->string_list_index = 26;
		}
		else
		{
			text_parameters(widget)->string_list_index = 27;
		}
		widget->visible = TRUE;
	}
	else
	{
		widget->visible = FALSE;
	}
}

static void teams_no_teams_mp_game_bitmap_update(
	struct widget_instance *widget)
{
	struct network_game_data *game = network_game_get_game();

	match_vassert(THIS_FILE, 3068, widget->widget_type == _widget_type_container,
		"expected a container bitmap for mp pregame header widget");

	if (game)
	{
		animation_frame_index(widget) = game->variant.universal_variant.teams != TRUE;
	}
}

static void warn_if_difficulty_will_nuke_saved_game(
	struct widget_instance *widget)
{
	struct widget_instance *list = widget->children;
	struct widget_instance *warning;

	match_vassert(THIS_FILE, 3103, list && list->widget_type == _widget_type_column_list,
		"this doesn't look like the difficulty list widget");
	warning = list->next;
	match_vassert(THIS_FILE, 3107, warning && warning->widget_type == _widget_type_text_box,
		"this doesn't look like the difficulty list widget (expected warning text box)");

	if (persistant_game_data_info.valid == TRUE &&
		!_stricmp(persistant_game_data_info.map_name, main_get_map_name()))
	{
		warning->visible = list_parameters(list)->selected_item_index != persistant_game_data_info.difficulty;
	}
	else
	{
		warning->visible = FALSE;
	}
}

static void dim_if_no_system_link_cable(
	struct widget_instance *widget)
{
	match_vassert(THIS_FILE, 3132, widget->widget_type == _widget_type_text_box,
		"expected a text box widget for system link menu text item");

	widget->alpha_modifier = transport_network_available() ? 1.0f : 0.333f;
}

static void spinner_list_3wide_determine_displayed_item_indices(
	struct widget_instance *widget,
	int *displayed_item_indices)
{
	if (widget->focused_child == widget->children)
	{
		displayed_item_indices[0] = list_parameters(widget)->selected_item_index;
		displayed_item_indices[1] = displayed_item_indices[0] + 1;
		if (displayed_item_indices[1] == list_parameters(widget)->item_count)
		{
			displayed_item_indices[1] = 0;
		}
		displayed_item_indices[2] = displayed_item_indices[1] + 1;
		if (displayed_item_indices[2] == list_parameters(widget)->item_count)
		{
			displayed_item_indices[2] = 0;
		}
	}
	else if (widget->focused_child == widget->children->next)
	{
		displayed_item_indices[1] = list_parameters(widget)->selected_item_index;
		displayed_item_indices[0] = displayed_item_indices[1] - 1;
		if (displayed_item_indices[0] < 0)
		{
			displayed_item_indices[0] = list_parameters(widget)->item_count - 1;
		}
		displayed_item_indices[2] = displayed_item_indices[1] + 1;
		if (displayed_item_indices[2] == list_parameters(widget)->item_count)
		{
			displayed_item_indices[2] = 0;
		}
	}
	else
	{
		displayed_item_indices[2] = list_parameters(widget)->selected_item_index;
		displayed_item_indices[1] = displayed_item_indices[2] - 1;
		if (displayed_item_indices[1] < 0)
		{
			displayed_item_indices[1] = list_parameters(widget)->item_count - 1;
		}
		displayed_item_indices[0] = displayed_item_indices[1] - 1;
		if (displayed_item_indices[0] < 0)
		{
			displayed_item_indices[0] = list_parameters(widget)->item_count - 1;
		}
	}

	if (displayed_item_indices[0] >= list_parameters(widget)->item_count)
	{
		displayed_item_indices[0] = NONE;
	}
	if (displayed_item_indices[1] >= list_parameters(widget)->item_count)
	{
		displayed_item_indices[1] = NONE;
	}
	if (displayed_item_indices[2] >= list_parameters(widget)->item_count)
	{
		displayed_item_indices[2] = NONE;
	}
}

static void player_profile_update_cache_for_nwide_list(
	long *saved_game_file_indices,
	int count)
{
	boolean used[SPINNER_LIST_VISIBLE_ITEMS] = { FALSE };
	int i;
	int j;

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (cached_player_profile[i].saved_game_file_index != NONE)
		{
			for (j = 0; j < count; j++)
			{
				if (cached_player_profile[i].saved_game_file_index == saved_game_file_indices[j])
				{
					used[i] = TRUE;
					break;
				}
			}
		}
	}

	for (j = 0; j < count; j++)
	{
		if (saved_game_file_indices[j] != NONE)
		{
			for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
			{
				if (saved_game_file_indices[j] == cached_player_profile[i].saved_game_file_index)
				{
					break;
				}
			}

			if (i == SPINNER_LIST_VISIBLE_ITEMS)
			{
				for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
				{
					if (used[i] != TRUE)
					{
						break;
					}
					match_vassert(THIS_FILE, 3234, i < SPINNER_LIST_VISIBLE_ITEMS,
						"not enough cache profiles");
				}

				if (player_profile_get(saved_game_file_indices[j], &cached_player_profile[i].profile))
				{
					cached_player_profile[i].saved_game_file_index = saved_game_file_indices[j];
					used[i] = TRUE;
				}
				else
				{
					error(_error_silent, "failed to cache player profile");
				}
			}
		}
	}
}

static void variant_profile_update_cache_for_nwide_list(
	long *saved_game_file_indices,
	int count)
{
	boolean used[SPINNER_LIST_VISIBLE_ITEMS] = { FALSE };
	int i;
	int j;

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (cached_variant_profile[i].saved_game_file_index != NONE)
		{
			for (j = 0; j < count; j++)
			{
				if (cached_variant_profile[i].saved_game_file_index == saved_game_file_indices[j])
				{
					used[i] = TRUE;
					break;
				}
			}
		}
	}

	for (j = 0; j < count; j++)
	{
		if (saved_game_file_indices[j] != NONE)
		{
			for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
			{
				if (saved_game_file_indices[j] == cached_variant_profile[i].saved_game_file_index)
				{
					break;
				}
			}

			if (i == SPINNER_LIST_VISIBLE_ITEMS)
			{
				for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
				{
					if (used[i] != TRUE)
					{
						break;
					}
					match_vassert(THIS_FILE, 3285, i < SPINNER_LIST_VISIBLE_ITEMS,
						"not enough cache profiles");
				}

				if (playlist_profile_get(saved_game_file_indices[j], &cached_variant_profile[i].variant))
				{
					cached_variant_profile[i].saved_game_file_index = saved_game_file_indices[j];
					used[i] = TRUE;
				}
				else
				{
					error(_error_silent, "failed to cache playlist profile");
				}
			}
		}
	}
}

static int __cdecl list_indices_sort_proc(
	void const *a,
	void const *b)
{
	long index_a = *(long const *)a;
	long index_b = *(long const *)b;

	if (index_a == NONE)
	{
		if (index_b != index_a)
		{
			return 1;
		}
	}
	else if (index_b == NONE)
	{
		return NONE;
	}

	return 0;
}

static int filter_invalid_list_indices(
	long *indices,
	int count)
{
	int i;

	qsort(indices, count, sizeof(long), list_indices_sort_proc);
	for (i = 0; i < count; i++)
	{
		if (indices[i] == NONE)
		{
			break;
		}
	}

	return i;
}

static void solo_level_select_list_update_displayed_items(
	struct widget_instance *widget)
{
	struct player_profile profile;
	short highest_level;
	short highest_difficulty;
	int displayed_item_indices[SPINNER_LIST_VISIBLE_ITEMS];
	struct ui_widget_definition *definition;
	int i;

	player_ui_get_active_player_profile(0, &profile);
	player_profile_get_highest_completed_solo_level(&profile, &highest_level, &highest_difficulty);

	definition = tag_get('DeLa', widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 480, definition->type == _widget_type_spinner_list,
		"expected a spinner list for 'level select' widget");
	match_vassert(THIS_FILE, 481, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS,
		"expected 3 children (list items) for 'level select' widget");

	spinner_list_3wide_determine_displayed_item_indices(widget, displayed_item_indices);

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (displayed_item_indices[i] != NONE)
		{
			struct widget_instance *item = widget_instance_get_nth_child(widget, i);
			struct widget_instance *name_text = item->children;
			struct widget_instance *map_picture = name_text->next;
			struct widget_instance *description_text = map_picture->next;
			struct widget_instance *normal_picture = description_text->next;
			struct widget_instance *hard_picture = normal_picture->next;
			struct widget_instance *impossible_picture = hard_picture->next;

			definition = tag_get('DeLa', item->ui_widget_tag_index);
			match_vassert(THIS_FILE, 502, definition->child_widget_references.count,
				"expected 3 children in solo level list item (name, pic, desc)");
			definition = tag_get('DeLa', name_text->ui_widget_tag_index);
			match_vassert(THIS_FILE, 504, definition->type == _widget_type_text_box,
				"expected a text box widget for the list item's first child (map name)");
			definition = tag_get('DeLa', map_picture->ui_widget_tag_index);
			match_vassert(THIS_FILE, 506, definition->type == _widget_type_container,
				"expected a container widget for the list item's second child (map pic)");
			definition = tag_get('DeLa', description_text->ui_widget_tag_index);
			match_vassert(THIS_FILE, 508, definition->type == _widget_type_text_box,
				"expected a text box widget for the list item's third child (map description)");

			animation_frame_index(normal_picture) = 1;
			animation_frame_index(hard_picture) = 2;
			animation_frame_index(impossible_picture) = 3;

			match_vassert(THIS_FILE, 516, (displayed_item_indices[i]>=0) && (displayed_item_indices[i]<NUMBER_OF_SOLO_LEVELS),
				"(displayed_item_index[i]>=0) && (displayed_item_index[i]<NUMBER_OF_SINGLE_PLAYER_LEVELS)");

			if (single_player_level_data[displayed_item_indices[i]].available == FALSE &&
				single_player_level_data[displayed_item_indices[i]].completed_on_normal == FALSE &&
				single_player_level_data[displayed_item_indices[i]].completed_on_hard == FALSE &&
				single_player_level_data[displayed_item_indices[i]].completed_on_impossible == FALSE)
			{
				text_parameters(name_text)->string_list_index = NUMBER_OF_SOLO_LEVELS;
				animation_frame_index(map_picture) = NUMBER_OF_SOLO_LEVELS;
				text_parameters(description_text)->string_list_index = NUMBER_OF_SOLO_LEVELS;
				normal_picture->visible = FALSE;
				hard_picture->visible = FALSE;
				impossible_picture->visible = FALSE;
			}
			else
			{
				text_parameters(name_text)->string_list_index = (short)displayed_item_indices[i];
				animation_frame_index(map_picture) = (short)displayed_item_indices[i];
				text_parameters(description_text)->string_list_index = (short)displayed_item_indices[i];
				if (persistant_game_data_info.valid == TRUE && displayed_item_indices[i] == persistant_game_data_info.level_index)
				{
					text_parameters(description_text)->string_list_index = 11;
				}
				normal_picture->visible = single_player_level_data[displayed_item_indices[i]].completed_on_normal;
				hard_picture->visible = single_player_level_data[displayed_item_indices[i]].completed_on_hard;
				impossible_picture->visible = single_player_level_data[displayed_item_indices[i]].completed_on_impossible;
			}
		}
	}
}

static void mutliplayer_settings_select_list_update_displayed_items(
	struct widget_instance *widget)
{
	long description_list = tag_loaded('ustr', "ui\\shell\\strings\\game_variant_descriptions");
	struct ui_widget_definition *definition = tag_get('DeLa', widget->ui_widget_tag_index);
	int displayed_item_indices[SPINNER_LIST_VISIBLE_ITEMS];
	long saved_game_file_indices[SPINNER_LIST_VISIBLE_ITEMS];
	int i;

	match_vassert(THIS_FILE, 1661, definition->type == _widget_type_spinner_list,
		"expected a spinner list for 'multiplayer settings select' widget");
	match_vassert(THIS_FILE, 1662, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS,
		"expected 3 children (list items) for 'multiplayer settings select' widget");

	spinner_list_3wide_determine_displayed_item_indices(widget, displayed_item_indices);

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (displayed_item_indices[i] != NONE)
		{
			saved_game_file_indices[i] = ((long *)list_parameters(widget)->items)[displayed_item_indices[i]];
		}
		else
		{
			saved_game_file_indices[i] = NONE;
		}
	}
	variant_profile_update_cache_for_nwide_list(saved_game_file_indices, SPINNER_LIST_VISIBLE_ITEMS);

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (displayed_item_indices[i] != NONE)
		{
			struct widget_instance *item = widget_instance_get_nth_child(widget, i);
			struct widget_instance *name_text = item->children;
			struct widget_instance *map_picture = name_text->next;
			struct widget_instance *description_text = map_picture->next;
			struct widget_instance *locked_picture = description_text->next;
			struct game_variant *variant = NULL;
			long saved_game_file_index;

			definition = tag_get('DeLa', item->ui_widget_tag_index);
			match_vassert(THIS_FILE, 1694, definition->child_widget_references.count,
				"expected 3 children in multiplayer settings list item (name, pic, desc)");
			definition = tag_get('DeLa', name_text->ui_widget_tag_index);
			match_vassert(THIS_FILE, 1696, definition->type == _widget_type_text_box,
				"expected a text box widget for the list item's first child (map name)");
			definition = tag_get('DeLa', map_picture->ui_widget_tag_index);
			match_vassert(THIS_FILE, 1698, definition->type == _widget_type_container,
				"expected a container widget for the list item's second child (map pic)");
			definition = tag_get('DeLa', description_text->ui_widget_tag_index);
			match_vassert(THIS_FILE, 1700, definition->type == _widget_type_text_box,
				"expected a text box widget for the list item's third child (map description)");

			saved_game_file_index = ((long *)list_parameters(widget)->items)[displayed_item_indices[i]];
			if (saved_game_file_index != NONE)
			{
				int j;

				for (j = 0; j < SPINNER_LIST_VISIBLE_ITEMS; j++)
				{
					if (cached_variant_profile[j].saved_game_file_index == saved_game_file_index)
					{
						variant = &cached_variant_profile[j].variant;
						break;
					}
				}
			}
			locked_picture->visible = FALSE;

			if (variant)
			{
				text_parameters(name_text)->text = ui_widget_realloc(text_parameters(name_text)->text, 128*sizeof(wchar_t), THIS_FILE, 1722);
				if (text_parameters(name_text)->text)
				{
					ustrncpy(text_parameters(name_text)->text, variant->human_readable_game_description, 127);
					text_parameters(name_text)->text[127] = 0;
				}
				animation_frame_index(map_picture) = 5;
				text_parameters(description_text)->text = ui_widget_realloc(text_parameters(description_text)->text, 256*sizeof(wchar_t), THIS_FILE, 1729);
				if (text_parameters(description_text)->text)
				{
					text_parameters(description_text)->text[0] = 0;
				}

				if (variant->flags & 1)
				{
					int string_index = (variant->flags >> 8) + 10;

					switch (variant->game_engine_index)
					{
					case 1:
						animation_frame_index(map_picture) = 0;
						break;
					case 2:
						animation_frame_index(map_picture) = 2;
						break;
					case 3:
						animation_frame_index(map_picture) = 3;
						break;
					case 4:
						animation_frame_index(map_picture) = 1;
						break;
					case 5:
						animation_frame_index(map_picture) = 4;
						break;
					}

					if (description_list != NONE && text_parameters(description_text)->text)
					{
						ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, string_index), 255);
						text_parameters(description_text)->text[255] = 0;
					}
					locked_picture->visible = TRUE;
				}
				else
				{
					switch (variant->game_engine_index)
					{
					case 1:
						animation_frame_index(map_picture) = 0;
						if (description_list != NONE && text_parameters(description_text)->text)
						{
							if (variant->universal_variant.teams == TRUE)
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 1), 255);
							}
							else
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 0), 255);
							}
							text_parameters(description_text)->text[255] = 0;
						}
						break;
					case 2:
						animation_frame_index(map_picture) = 2;
						if (description_list != NONE && text_parameters(description_text)->text)
						{
							if (variant->universal_variant.teams == TRUE)
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 3), 255);
							}
							else
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 2), 255);
							}
							text_parameters(description_text)->text[255] = 0;
						}
						break;
					case 3:
						animation_frame_index(map_picture) = 3;
						if (description_list != NONE && text_parameters(description_text)->text)
						{
							if (variant->universal_variant.teams == TRUE)
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 5), 255);
							}
							else
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 4), 255);
							}
							text_parameters(description_text)->text[255] = 0;
						}
						break;
					case 4:
						animation_frame_index(map_picture) = 1;
						if (description_list != NONE && text_parameters(description_text)->text)
						{
							if (variant->universal_variant.teams == TRUE)
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 7), 255);
							}
							else
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 6), 255);
							}
							text_parameters(description_text)->text[255] = 0;
						}
						break;
					case 5:
						animation_frame_index(map_picture) = 4;
						if (description_list != NONE && text_parameters(description_text)->text)
						{
							if (variant->universal_variant.teams == TRUE)
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 9), 255);
							}
							else
							{
								ustrncpy(text_parameters(description_text)->text, unicode_string_list_get_string(description_list, 8), 255);
							}
							text_parameters(description_text)->text[255] = 0;
						}
						break;
					}
				}
			}
			else
			{
				text_parameters(name_text)->text = ui_widget_realloc(text_parameters(name_text)->text, 128*sizeof(wchar_t), THIS_FILE, 1873);
				if (text_parameters(name_text)->text)
				{
					text_parameters(name_text)->text[0] = 0;
				}
				animation_frame_index(map_picture) = 5;
				text_parameters(description_text)->text = ui_widget_realloc(text_parameters(description_text)->text, 256*sizeof(wchar_t), THIS_FILE, 1878);
				if (text_parameters(description_text)->text)
				{
					long label_list = tag_loaded('ustr', "ui\\shell\\main_menu\\player_profiles_select\\profile_description_labels");
					unsigned short *label;

					text_parameters(description_text)->text[0] = 0;
					if (label_list != NONE)
					{
						label = unicode_string_list_get_string(label_list, 5);
						ustrncpy(text_parameters(description_text)->text, label, 255);
						text_parameters(description_text)->text[255] = 0;
					}
				}
			}
		}
	}
}

static void player_profile_3wide_list_update(
	struct widget_instance *widget)
{
	int displayed_item_indices[SPINNER_LIST_VISIBLE_ITEMS] = { NONE, NONE, NONE };
	long saved_game_file_indices[SPINNER_LIST_VISIBLE_ITEMS];
	struct ui_widget_definition *definition = tag_get('DeLa', widget->ui_widget_tag_index);
	int i;

	match_vassert(THIS_FILE, 1930, definition->type == _widget_type_spinner_list,
		"expected a spinner list for 'player settings select' widget");
	match_vassert(THIS_FILE, 1931, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS,
		"expected 3 children (list items) for 'player settings select' widget");

	spinner_list_3wide_determine_displayed_item_indices(widget, displayed_item_indices);

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (displayed_item_indices[i] != NONE)
		{
			saved_game_file_indices[i] = ((long *)list_parameters(widget)->items)[displayed_item_indices[i]];
		}
		else
		{
			saved_game_file_indices[i] = NONE;
		}
	}
	player_profile_update_cache_for_nwide_list(saved_game_file_indices, SPINNER_LIST_VISIBLE_ITEMS);

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (displayed_item_indices[i] != NONE)
		{
			struct widget_instance *item = widget_instance_get_nth_child(widget, i);
			struct widget_instance *name_text;
			struct widget_instance *color_picture;
			struct widget_instance *description;
			struct widget_instance *empty_label;
			struct widget_instance *level_label;
			struct widget_instance *level_text;
			struct widget_instance *skill_label;
			struct widget_instance *skill_text;
			struct widget_instance *controls_label;
			struct widget_instance *controls_text;
			struct player_profile *profile = NULL;
			long saved_game_file_index;

			match_vassert(THIS_FILE, 1967, item && item->widget_type == _widget_type_container,
				"expected profile item description container widget");
			name_text = item->children;
			match_vassert(THIS_FILE, 1970, name_text && name_text->widget_type == _widget_type_text_box,
				"expected a text box widget for profile name");
			color_picture = name_text->next;
			match_vassert(THIS_FILE, 1973, color_picture && color_picture->widget_type == _widget_type_container,
				"expected a container widget for the profile color picture");
			description = color_picture->next;
			match_vassert(THIS_FILE, 1976, description && description->widget_type == _widget_type_container,
				"expected a container widget for the profile description fields");
			empty_label = description->children;
			match_vassert(THIS_FILE, 1979, empty_label && empty_label->widget_type == _widget_type_text_box,
				"expected a text box widget for the 'empty profile' label");
			level_label = empty_label->next;
			match_vassert(THIS_FILE, 1982, level_label && level_label->widget_type == _widget_type_text_box,
				"expected a text box widget for the current level label");
			level_text = level_label->next;
			match_vassert(THIS_FILE, 1985, level_text && level_text->widget_type == _widget_type_text_box,
				"expected a text box widget for the current level text field");
			skill_label = level_text->next;
			match_vassert(THIS_FILE, 1988, skill_label && skill_label->widget_type == _widget_type_text_box,
				"expected a text box widget for the current skill level label");
			skill_text = skill_label->next;
			match_vassert(THIS_FILE, 1991, skill_text && skill_text->widget_type == _widget_type_text_box,
				"expected a text box widget for the profile's current skill level text field");
			controls_label = skill_text->next;
			match_vassert(THIS_FILE, 1994, controls_label && controls_label->widget_type == _widget_type_text_box,
				"expected a text box widget for the controls label");
			controls_text = controls_label->next;
			match_vassert(THIS_FILE, 1997, controls_text && controls_text->widget_type == _widget_type_text_box,
				"expected a text box widget for the controls text field");

			saved_game_file_index = ((long *)list_parameters(widget)->items)[displayed_item_indices[i]];
			if (saved_game_file_index != NONE)
			{
				int j;

				for (j = 0; j < SPINNER_LIST_VISIBLE_ITEMS; j++)
				{
					if (cached_player_profile[j].saved_game_file_index == saved_game_file_index)
					{
						profile = &cached_player_profile[j].profile;
						break;
					}
				}
			}

			if (profile)
			{
				name_text->visible = TRUE;
				empty_label->visible = FALSE;
				level_label->visible = TRUE;
				level_text->visible = TRUE;
				skill_label->visible = TRUE;
				skill_text->visible = TRUE;
				controls_label->visible = TRUE;
				controls_text->visible = TRUE;

				text_parameters(name_text)->text = ui_widget_realloc(text_parameters(name_text)->text, (MAXIMUM_PLAYER_PROFILE_NAME_LENGTH+1)*sizeof(wchar_t), THIS_FILE, 2023);
				if (text_parameters(name_text)->text)
				{
					if (profile->flags & 1)
					{
						int default_name_index = profile->flags >> 8;
						long default_names = tag_loaded('ustr', "ui\\shell\\strings\\default_player_profile_names");
						wchar_t *default_name = default_names != NONE ? unicode_string_list_get_string(default_names, default_name_index) : L"<unknown>";

						ustrncpy(text_parameters(name_text)->text, default_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
						text_parameters(name_text)->text[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
					}
					else
					{
						ustrncpy(text_parameters(name_text)->text, profile->player_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
						text_parameters(name_text)->text[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
					}
				}

				animation_frame_index(color_picture) = PIN(profile->primary_color_index, 0, (word)player_profile_number_of_available_primary_colors()-1);

				if (profile->flags & 1)
				{
					level_text->visible = FALSE;
					skill_text->visible = FALSE;
				}
				else
				{
					short level;
					short difficulty;

					player_profile_get_highest_completed_solo_level(profile, &level, &difficulty);
					text_parameters(level_text)->string_list_index = MIN(level+1, 9);
					text_parameters(skill_text)->string_list_index = difficulty;
					text_parameters(controls_text)->string_list_index = profile->controller_settings.invert_look == TRUE;
				}
			}
			else
			{
				name_text->visible = FALSE;
				animation_frame_index(color_picture) = player_profile_number_of_available_primary_colors();
				empty_label->visible = TRUE;
				level_label->visible = FALSE;
				level_text->visible = FALSE;
				skill_label->visible = FALSE;
				skill_text->visible = FALSE;
				controls_label->visible = FALSE;
				controls_text->visible = FALSE;
			}
		}
	}
}

static void player_profile_1wide_list_update(
	struct widget_instance *widget)
{
	for (;;)
	{
		struct ui_widget_definition *definition;
		struct widget_instance *picture;
		struct widget_instance *description_text;
		struct player_profile *profile;
		long saved_game_file_index;

		match_vassert(THIS_FILE, 2142, widget->parent,
			"expected qtr-screen profile select list to be wrapped in a container widget");
		definition = tag_get('DeLa', widget->ui_widget_tag_index);
		match_vassert(THIS_FILE, 2148, definition->type == _widget_type_spinner_list,
			"expected a spinner list for 'mp player settings select' widget");
		match_vassert(THIS_FILE, 2149, definition->child_widget_references.count == 0,
			"expected 0 children (1-wide spinner) for 'mp player settings select' widget");
		definition = tag_get('DeLa', widget->parent->ui_widget_tag_index);
		match_vassert(THIS_FILE, 2151, definition->child_widget_references.count == 3,
			"expected qtr-screen profile select wrapper screen to have 3 child widgets (pic, description, list... in that order)");
		picture = widget->parent->children;
		description_text = picture->next;
		match_vassert(THIS_FILE, 2157, widget == description_text->next,
			"expected qtr-screen profile select wrapper screen to have 3 child widgets (pic, description, list... in that order)");
		match_vassert(THIS_FILE, 2159, list_parameters(widget)->selected_item_index >= 0 && list_parameters(widget)->selected_item_index < list_parameters(widget)->item_count,
			"qtr-screen profile list has invalid list item index");
		match_vassert(THIS_FILE, 2162, list_parameters(widget)->selected_item_index >= 0 && list_parameters(widget)->selected_item_index < list_parameters(widget)->item_count,
			"invalid list item index");

		saved_game_file_index = ((long *)list_parameters(widget)->items)[list_parameters(widget)->selected_item_index];
		player_profile_update_cache_for_nwide_list(&saved_game_file_index, 1);

		profile = NULL;
		if (saved_game_file_index != NONE)
		{
			int j;

			for (j = 0; j < SPINNER_LIST_VISIBLE_ITEMS; j++)
			{
				if (cached_player_profile[j].saved_game_file_index == saved_game_file_index)
				{
					profile = &cached_player_profile[j].profile;
					break;
				}
			}
		}

		if (!profile && list_parameters(widget)->item_count > 0)
		{
			list_parameters(widget)->item_count = (unsigned short)filter_invalid_list_indices(list_parameters(widget)->items, list_parameters(widget)->item_count);
			list_parameters(widget)->selected_item_index = PIN(list_parameters(widget)->selected_item_index, 0, list_parameters(widget)->item_count-1);
			continue;
		}

		if (profile)
		{
			text_parameters(widget)->extra_text = ui_widget_realloc(text_parameters(widget)->extra_text, (MAXIMUM_PLAYER_PROFILE_NAME_LENGTH+1)*sizeof(wchar_t), THIS_FILE, 2182);
			if (text_parameters(widget)->extra_text)
			{
				if (profile->flags & 1)
				{
					int default_name_index = profile->flags >> 8;
					long default_names = tag_loaded('ustr', "ui\\shell\\strings\\default_player_profile_names");
					wchar_t *default_name = L"";

					if (default_names != NONE)
					{
						default_name = unicode_string_list_get_string(default_names, default_name_index);
					}
					ustrncpy(text_parameters(widget)->extra_text, default_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
					text_parameters(widget)->extra_text[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
				}
				else
				{
					ustrncpy(text_parameters(widget)->extra_text, profile->player_name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
					text_parameters(widget)->extra_text[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
				}

				animation_frame_index(picture) = PIN(profile->primary_color_index, 0, (word)player_profile_number_of_available_primary_colors()-1);

				text_parameters(description_text)->text = ui_widget_realloc(text_parameters(description_text)->text, 256*sizeof(wchar_t), THIS_FILE, 2204);
				if (text_parameters(description_text)->text)
				{
					if (profile->flags & 1)
					{
						long joystick_list = tag_loaded('ustr', "ui\\shell\\main_menu\\player_profiles_select\\joystick_set_defaults_descriptions");
						long button_list = tag_loaded('ustr', "ui\\shell\\main_menu\\player_profiles_select\\button_set_long_descriptions");

						if (joystick_list != NONE && button_list != NONE)
						{
							unsigned short *joystick_description = unicode_string_list_get_string(joystick_list, profile->controller_settings.joystick_preset);
							unsigned short *button_description = unicode_string_list_get_string(button_list, profile->controller_settings.button_preset);

							usnprintf(text_parameters(description_text)->text, 255, L"%s%hs%s",
								joystick_description,
								"\r\n",
								button_description);
						}
						else
						{
							text_parameters(description_text)->text[0] = 0;
						}
						text_parameters(description_text)->text[255] = 0;
					}
					else
					{
						long joystick_list = tag_loaded('ustr', "ui\\shell\\main_menu\\player_profiles_select\\joystick_set_short_descriptions");
						long button_list = tag_loaded('ustr', "ui\\shell\\main_menu\\player_profiles_select\\button_set_short_descriptions");

						if (joystick_list != NONE && button_list != NONE)
						{
							unsigned short *joystick_description = unicode_string_list_get_string(joystick_list, profile->controller_settings.joystick_preset);
							unsigned short *button_description = unicode_string_list_get_string(button_list, profile->controller_settings.button_preset);

							usnprintf(text_parameters(description_text)->text, 255, L"%s%hs%s",
								joystick_description,
								"\r\n",
								button_description);
						}
						text_parameters(description_text)->text[255] = 0;
					}
				}
			}
		}
		else
		{
			text_parameters(widget)->extra_text = ui_widget_realloc(text_parameters(widget)->extra_text, 2*sizeof(wchar_t), THIS_FILE, 2258);
			if (text_parameters(widget)->extra_text)
			{
				text_parameters(widget)->extra_text[0] = 0;
			}
			animation_frame_index(picture) = 0;
			text_parameters(description_text)->text = ui_widget_realloc(text_parameters(description_text)->text, 2*sizeof(wchar_t), THIS_FILE, 2263);
			if (text_parameters(description_text)->text)
			{
				text_parameters(description_text)->text[0] = 0;
			}
		}
		break;
	}
}

static void player_profile_color_picker_update(
	struct widget_instance *widget)
{
	struct ui_widget_definition *definition;
	int displayed_item_indices[SPINNER_LIST_VISIBLE_ITEMS];
	int i;

	match_vassert(THIS_FILE, 2372, list_parameters(widget)->items,
		"no list items associated with color picker!");
	definition = tag_get('DeLa', widget->ui_widget_tag_index);
	match_vassert(THIS_FILE, 2377, definition->type == _widget_type_spinner_list,
		"expected a spinner list for 'player color picker' widget");
	match_vassert(THIS_FILE, 2378, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS,
		"expected 3 children (list items) for 'player color picker' widget");

	spinner_list_3wide_determine_displayed_item_indices(widget, displayed_item_indices);

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (displayed_item_indices[i] != NONE)
		{
			struct widget_instance *item = widget_instance_get_nth_child(widget, i);
			struct widget_instance *name_text = item->children;
			struct widget_instance *color_picture = name_text->next;
			short color_index;

			definition = tag_get('DeLa', item->ui_widget_tag_index);
			match_vassert(THIS_FILE, 2395, definition->child_widget_references.count == 2,
				"expected 2 children in player color picker list item (name, pic)");
			definition = tag_get('DeLa', name_text->ui_widget_tag_index);
			match_vassert(THIS_FILE, 2397, definition->type == _widget_type_text_box,
				"expected a text box widget for the list item's first child (color name)");
			definition = tag_get('DeLa', color_picture->ui_widget_tag_index);
			match_vassert(THIS_FILE, 2399, definition->type == _widget_type_container,
				"expected a container widget for the list item's second child (color pic)");

			color_index = ((byte *)list_parameters(widget)->items)[displayed_item_indices[i]];
			text_parameters(name_text)->string_list_index = color_index;
			animation_frame_index(color_picture) = color_index;
		}
	}
}

static void mp_level_select_list_update_displayed_items(
	struct widget_instance *widget)
{
	struct ui_widget_definition *definition = tag_get('DeLa', widget->ui_widget_tag_index);
	int displayed_item_indices[SPINNER_LIST_VISIBLE_ITEMS];
	int i;

	match_vassert(THIS_FILE, 2495, definition->type == _widget_type_spinner_list,
		"expected a spinner list for 'level select' widget");
	match_vassert(THIS_FILE, 2496, definition->child_widget_references.count == SPINNER_LIST_VISIBLE_ITEMS,
		"expected 3 children (list items) for 'level select' widget");

	spinner_list_3wide_determine_displayed_item_indices(widget, displayed_item_indices);

	for (i = 0; i < SPINNER_LIST_VISIBLE_ITEMS; i++)
	{
		if (displayed_item_indices[i] != NONE)
		{
			struct widget_instance *item = widget_instance_get_nth_child(widget, i);
			struct widget_instance *name_text = item->children;
			struct widget_instance *map_picture = name_text->next;
			struct widget_instance *description_text = map_picture->next;
			short level_index;

			definition = tag_get('DeLa', item->ui_widget_tag_index);
			match_vassert(THIS_FILE, 2514, definition->child_widget_references.count,
				"expected 3 children in solo level list item (name, pic, desc)");
			definition = tag_get('DeLa', name_text->ui_widget_tag_index);
			match_vassert(THIS_FILE, 2516, definition->type == _widget_type_text_box,
				"expected a text box widget for the list item's first child (map name)");
			definition = tag_get('DeLa', map_picture->ui_widget_tag_index);
			match_vassert(THIS_FILE, 2518, definition->type == _widget_type_container,
				"expected a container widget for the list item's second child (map pic)");
			definition = tag_get('DeLa', description_text->ui_widget_tag_index);
			match_vassert(THIS_FILE, 2520, definition->type == _widget_type_text_box,
				"expected a text box widget for the list item's third child (map description)");

			level_index = (short)displayed_item_indices[i];
			text_parameters(name_text)->string_list_index = level_index;
			animation_frame_index(map_picture) = level_index;
			text_parameters(description_text)->string_list_index = level_index;
		}
	}
}
