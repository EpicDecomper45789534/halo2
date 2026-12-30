/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_list.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_globals.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_rumble.h"
#include "game/players.h"
#include "input/input.h"
#include "interface/hud_messaging.h"
#include "interface/hud_definitions.h"
#include "interface/interface.h"
#include "interface/hud_nav_points.h"
#include "interface/ui_widget.h"
#include "interface/player_ui.h"
#include "saved_games/player_profile.h"
#include "interface/hud.h"
#include "text/font_group.h"
#include "units/unit_definitions.h"
#include "math/real_math_types.h"
#include "cache/predicted_resources.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_groups.h"
#include "game/aim_assist.h"
#include "interface/terminal.h"
#include "rasterizer/rasterizer.h"
#include "game/game_allegiance.h"
#include "physics/physics.h"
#include "sound/game_sound.h"
#include "effects/player_effects.h"
#include "main/console.h"
#include "objects/damage_effect_definitions.h"
#include "physics/collision_features.h"
#include "items/equipment_definitions.h"
#include "bitmaps/bitmap_group.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_client_manager.h"
#include "networking/network_game_globals.h"
#include "networking/network_server_manager.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "text/draw_string.h"
#include "text/unicode.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\game_engine.c"

/* statistic_buffer.place */
#define STATISTIC_BUFFER_PLACE_TIED_FLAG 0x80000000

enum
{
	_game_engine_vehicles_none = 1
};

/* universal_variant.goal_radar */
enum
{
	_radar_motion_tracker = 0,
	_radar_nav_point
};

enum
{
	_netgame_flag_ctf_flag = 0,
	_netgame_flag_oddball_ball_spawn = 2,
	_netgame_flag_race_track = 3,
	_netgame_flag_race_vehicle = 4,
	_netgame_flag_teleporter_source = 6,
	_netgame_flag_teleporter_target,
	_netgame_flag_hill
};

enum
{
	_game_engine_mode_active = 0,
	_game_engine_mode_postgame_delay,
	_game_engine_mode_postgame_rasterize_delay,
	_game_engine_mode_postgame_rasterize
};

/* game_engine_place.flags */
enum
{
	_place_tied = 0,
	_place_all_tied,
	_place_two_groups,
	_place_team
};

enum
{
	_postgame_statistic_ranking = 0,
	_postgame_statistic_custom,
	_postgame_statistic_kills,
	_postgame_statistic_assists,
	_postgame_statistic_deaths
};

enum
{
	_netgame_starting_equipment_flag_no_grenades_bit = 0,
	_netgame_starting_equipment_flag_plasma_grenades_bit
};

enum
{
	_game_trait_extra_damage = 2,
	_game_trait_damage_resistant
};

enum
{
	_netgame_equipment_type_all_games = 12,
	_netgame_equipment_type_all_but_ctf,
	_netgame_equipment_type_all_but_ctf_and_race
};

/* netgame equipment */
enum
{
	_netgame_equipment_float_bit = 0
};

enum
{
	_game_trait_invisible = 1
};

/* The messages of a game engine begin after these. */
enum
{
	game_engine_message_welcome = 0,
	game_engine_message_killed_by_unknown,
	game_engine_message_killed_by_biped,
	game_engine_message_killed_by_vehicle,
	game_engine_message_killed_by_player,
	game_engine_message_killed_by_friendly_fire,
	game_engine_message_killed_by_self,
	game_engine_message_double_kill,
	game_engine_message_killed_enemy,
	game_engine_message_triple_kill,
	game_engine_message_multi_kill,
	game_engine_message_five_kills_in_row,
	game_engine_message_ten_kills_in_a_row,
	game_engine_message_killed_friendly,
	game_engine_message_multi_kill_with_score,
	game_engine_message_triple_kill_with_score,
	game_engine_message_double_kill_with_score,
	game_engine_message_ten_kills_in_a_row_with_score,
	game_engine_message_five_kills_in_row_with_score,
	game_engine_message_killed_enemy_with_score,
	game_engine_message_odd_man_out = 23,
	game_engine_message_out_of_lives,
	game_engine_message_respawn_timer,
	game_engine_message_waiting_for_space_to_clear,
	game_engine_message_player_quit_self,
	game_engine_message_quit,
	game_engine_message_press_back_for_score
};

/* game_engine_globals.flags */
enum
{
	_game_engine_disable_dynamic_light_bit = 0,
	_game_engine_disable_integrated_lights_bit,
	_game_engine_5_or_more_players_bit,
	_game_engine_9_or_more_players_bit,
	_game_engine_game_over_sound_disabled_bit
};

/* weapon_datum.weapon.flags */
enum
{
	_weapon_must_be_readied_bit = 3,
	_weapon_multiplayer_in_inventory_bit = 5
};

/* ---------- types */

struct game_engine_globals
{
	long flags;
	long current_team_to_add;
	real game_ending_timer;
	real post_game_options_fade;
	long mode;
	real score_alpha[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
};

/* ---------- prototypes */


boolean multiple_teams_alive(void);
boolean team_has_players(long team_index);
long game_engine_did_player_win_default(long player_index);
void game_engine_post_rasterize_post_game(void);
static void initialize_player_multiplayer_data(long player_index);
static void game_engine_build_lighting(void);
static boolean is_place_tied(struct statistic_buffer const *buffer);
static long place_get_position(struct statistic_buffer const *buffer);
static unsigned short *get_place_string(struct statistic_buffer const *buffer);
static void drawline(unsigned short const *string, short justification, long line);
static void get_selected_color(real_argb_color *selected_color);
static boolean find_closest_player_callback(long object_index, void *data);
static boolean can_delete_item(long item_index);
static void game_engine_update_purge(void);
static void update_weapon_inventory(long weapon_index);
static void game_engine_update_weapons(void);
static long item_collection_get_total(struct item_collection_definition *item_collection);
static boolean game_engine_player_is_odd_man_out(long player_index);
void game_engine_press_start_to_begin(void);
static boolean nearby_vehicle(long player_index, struct scenario_player *starting_location);
static boolean goal_matches_player(long player_index, long goal_index, struct player_datum *player);
static boolean game_engine_infinite_grenades_internal(void);
static void netgame_flag_verify_no_team_duplicates(short type, char const *string);
static void netgame_flag_verify_team_range(short type, short minimum_team, short maximum_team, char const *string);
static void rasterize_in_game_score_draw_line(unsigned short const *text, boolean hilite, real_argb_color *color, long line);
static boolean test_any_gamepad_button(long button_index);
static void game_engine_predict_resources(void);
static long adjust_score_for_ranking(long player_index, long score);
static struct statistic_buffer game_engine_get_player_place(long player_index);
static long select_players_to_display(long player_index, struct statistic_buffer *out_statistic_buffer, long statistic, long maximum_count);
static long find_closest_player_index(long player_index);
static void internal_rasterize_target_name(long player_index);
static boolean internal_rasterize_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size);
static long random_item(long item_collection_index);
static long game_engine_get_type(void);
static boolean match_game_type(long game_engine_type, long count, short const *game_type);
static void game_engine_update_item_spawn(void);
static void game_engine_update_player_no_shield(long player_index);
static boolean multiplayer_message_internal(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size);
static void multiplayer_message(long player_index, long message, long message_data);
static void game_show_score_one_player(long player_index, long message, long message_data);
static void handle_custom_starting_equipment(long unit_index, long *frag_count, long *plasma_count);
static void game_engine_update_teleporter(long player_index);
static real game_engine_get_friendly_bonus(long player_index, struct scenario_player *starting_location);
static real default_starting_location_rate_function(long player_index, struct scenario_player *starting_location);
static long game_engine_did_team_win(long team_index);
static void netgame_flag_verify_team_exists(short type, short team_index, char const *string);
static void netgame_verify_spawn_points(short game_type, short team_index, short count, char const *string);
static void netgame_verify_equipment(short game_type, char const *string);
static void game_engine_verify_current_map(void);
static void game_engine_generate_title_string(long player_index, unsigned short *title_string);
static void game_engine_post_rasterize_in_game(void);
static void game_engine_rasterize_in_game_score(long player_index, real alpha);

/* ---------- globals */

struct game_engine_globals game_engine_globals;
long timeout_for_endgame_sound;
char global_stage[64];

static struct game_variant global_stage_variant;

short debug_player_color = NONE;
struct netgame_goal global_goal[MAXIMUM_NETGAME_GOALS] = { 0 };
struct game_variant global_variant = { 0 };
struct game_engine *game_engine = NULL;

static unsigned short *place_strings[] =
{
	L"1st",
	L"2nd",
	L"3rd",
	L"4th",
	L"5th",
	L"6th",
	L"7th",
	L"8th",
	L"9th",
	L"10th",
	L"11th",
	L"12th",
	L"13th",
	L"14th",
	L"15th",
	L"16th"
};


struct game_variant *global_autogenerate_list = NULL;
long global_autogenerate_count = 0;
/* ---------- code */

__inline long game_globals_get_weapon(struct game_globals *globals, long index)
{
	return TAG_BLOCK_GET_ELEMENT(&globals->weapon_list, index, struct tag_reference)->index;
}

long game_engine_get_team_score(long team_index)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (player->team_index == team_index)
		{
			return game_engine->get_score(iterator.index, _get_score_team);
		}
	}

	return 0;
}

real linear_to_non_linear_alpha(real linear_alpha)
{
	real non_linear_alpha = (real)pow(linear_alpha, 1.9f);

	return non_linear_alpha;
}

void game_engine_dispose(void)
{
	if (game_engine)
	{
		if (game_engine->dispose)
		{
			game_engine->dispose();
		}

		game_engine = NULL;
	}
}

static void initialize_player_multiplayer_data(long player_index)
{
	struct player_datum *player = player_get(player_index);

	player->multiplayer.state_message = NONE;
	player->multiplayer.state_message_data = NONE;
	player->multiplayer.speed_multiplier = 1.0f;
	player->multiplayer.teleporter_index = NONE;
	player->multiplayer.player_display_index = NONE;
	csmemset(&player->statistics.multiplayer_statistics, 0, sizeof(long));
}

static void game_engine_build_lighting(void)
{
	long player_count = 0;
	long vehicle_count = 0;

	{
		struct data_iterator iterator;

		data_iterator_new(&iterator, player_data);

		while (data_iterator_next(&iterator))
		{
			player_count++;
		}
	}

	if (global_variant.universal_variant.vehicle_set != _game_engine_vehicles_none)
	{
		if (global_variant.game_engine_index == _game_engine_race)
		{
			struct scenario *scenario = global_scenario_get();
			short netgame_flag_index;

			for (netgame_flag_index = 0; netgame_flag_index < scenario->netgame_flags.count; netgame_flag_index++)
			{
				struct scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, struct scenario_netgame_flag);

				if (netgame_flag->type == _netgame_flag_race_vehicle)
				{
					vehicle_count++;
				}
			}

			vehicle_count = MIN(vehicle_count, player_count);
		}
		else
		{
			struct object_iterator vehicle_iterator;

			object_iterator_new(&vehicle_iterator, _object_mask_vehicle, 0);

			while (object_iterator_next(&vehicle_iterator))
			{
				vehicle_count++;
			}
		}
	}

	if (player_count > 8 && vehicle_count >= 2)
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_disable_dynamic_light_bit, TRUE);
	}
	else if (player_count >= 13)
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_disable_dynamic_light_bit, TRUE);
	}

	if (player_count > 4 || vehicle_count >= 4 || TEST_FLAG(game_engine_globals.flags, _game_engine_disable_dynamic_light_bit))
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_disable_integrated_lights_bit, TRUE);
	}

	if (player_count >= 5)
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_5_or_more_players_bit, TRUE);
	}

	if (player_count >= 9)
	{
		SET_FLAG(game_engine_globals.flags, _game_engine_9_or_more_players_bit, TRUE);
	}
}

void game_engine_dispose_from_old_map(void)
{
	if (game_engine && game_engine->dispose_from_old_map)
	{
		game_engine->dispose_from_old_map();
	}
}

void game_engine_game_ending(void)
{
	if (game_engine && game_engine->game_ending)
	{
		game_engine->game_ending();
	}
}

void game_engine_game_starting(void)
{
	if (game_engine)
	{
		if (game_engine->game_starting)
		{
			game_engine->game_starting();
		}

		game_engine_build_lighting();
	}
}

long players_in_game(void)
{
	long player_count = 0;
	struct data_iterator iterator;

	data_iterator_new(&iterator, player_data);

	while (data_iterator_next(&iterator))
	{
		player_count++;
	}

	return player_count;
}

void game_engine_statistics_append(struct game_statistics *permanent_statistics, struct game_statistics *statistics)
{
	if (game_engine && game_engine->statistics_append)
	{
		game_engine->statistics_append(permanent_statistics, statistics);
	}
}

void game_engine_handle_client_message(long player_index, void *encoded_message, short encoded_message_size)
{
	if (game_engine && game_engine->handle_client_message)
	{
		game_engine->handle_client_message(player_index, encoded_message, encoded_message_size);
	}
}

void game_engine_handle_server_message(void *encoded_message, short encoded_message_size)
{
	if (game_engine && game_engine->handle_server_message)
	{
		game_engine->handle_server_message(encoded_message, encoded_message_size);
	}
}

int __cdecl sort_statistic_buffer(void const *element_1, void const *element_2)
{
	struct statistic_buffer const *buffer_1 = (struct statistic_buffer const *)element_1;
	struct statistic_buffer const *buffer_2 = (struct statistic_buffer const *)element_2;
	long result = 0;

	if (buffer_1->score > buffer_2->score)
	{
		result = -1;
	}
	else if (buffer_2->score > buffer_1->score)
	{
		result = 1;
	}

	return result;
}

int __cdecl sort_statistic_buffer_ranking(void const *element_1, void const *element_2)
{
	struct statistic_buffer const *buffer_1 = (struct statistic_buffer const *)element_1;
	struct statistic_buffer const *buffer_2 = (struct statistic_buffer const *)element_2;
	long result = 0;

	if (buffer_1->custom > buffer_2->custom)
	{
		result = -1;
	}
	else if (buffer_2->custom > buffer_1->custom)
	{
		result = 1;
	}
	else if (buffer_1->kills > buffer_2->kills)
	{
		result = -1;
	}
	else if (buffer_2->kills > buffer_1->kills)
	{
		result = 1;
	}
	else if (buffer_1->deaths > buffer_2->deaths)
	{
		result = 1;
	}
	else if (buffer_2->deaths > buffer_1->deaths)
	{
		result = -1;
	}
	else if (buffer_1->assists > buffer_2->assists)
	{
		result = -1;
	}
	else if (buffer_2->assists > buffer_1->assists)
	{
		result = 1;
	}

	return result;
}

static boolean is_place_tied(struct statistic_buffer const *buffer)
{
	boolean tied = (buffer->place & STATISTIC_BUFFER_PLACE_TIED_FLAG) > 0;

	return tied;
}

static long place_get_position(struct statistic_buffer const *buffer)
{
	return buffer->place & ~STATISTIC_BUFFER_PLACE_TIED_FLAG;
}

static unsigned short *get_place_string(struct statistic_buffer const *buffer)
{
	return place_strings[buffer->place & MASK(7)];
}

static void drawline(unsigned short const *string, short justification, long line)
{
	rectangle2d bounds = render.camera.window_bounds;

	offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
	bounds.y0 = (short)(line * 18);
	bounds.y1 = (short)(line * 18 + 26);
	draw_string_set_format(NONE, justification, 0);
	rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, string);
}

static void get_selected_color(real_argb_color *selected_color)
{
	selected_color->red = 0.98f;
	selected_color->green = 0.96f;
	selected_color->blue = 0.96f;
	selected_color->alpha = 1.0f;
}

void get_postgame_hilite_colors(real_argb_color *normal, real_argb_color *column_hilite, real_argb_color *winner)
{
	normal->red = 117.0f / 255.0f;
	normal->green = 186.0f / 255.0f;
	normal->blue = 1.0f;
	normal->alpha = 1.0f;
	column_hilite->red = 1.0f;
	column_hilite->green = 1.0f;
	column_hilite->blue = 0.0f;
	column_hilite->alpha = 1.0f;
	get_selected_color(winner);
}

static boolean find_closest_player_callback(long object_index, void *data)
{
	long ignore_player_index = *(long *)data;
	boolean result = FALSE;
	struct object_datum *object = (struct object_datum *)object_get_and_verify_type(object_index, NONE);

	if (!TEST_FLAG(object->object.flags, 0) &&
		TEST_FLAG(_object_mask_biped, object->object.type) &&
		!TEST_FLAG(object->object.damage_flags, _object_dead_bit))
	{
		if (player_index_from_unit_index(object_index) != ignore_player_index)
		{
			result = TRUE;
		}
	}

	return result;
}

void game_engine_post_rasterize_objects(void)
{
	if (game_engine && game_engine->post_rasterize)
	{
		game_engine->post_rasterize();
	}
}

static boolean can_delete_item(long item_index)
{
	struct weapon_datum *weapon = weapon_try_and_get(item_index);
	boolean can_delete = TRUE;

	if (weapon && weapon_is_flag(item_index))
	{
		can_delete = FALSE;
	}

	return can_delete;
}

static void game_engine_update_purge(void)
{
	long death_age = game_time_get() - 30 * TICKS_PER_SECOND;

	{
		struct object_iterator item_iterator;
		struct item_datum *item;

		object_iterator_new(&item_iterator, _object_mask_item, 0);

		while ((item = (struct item_datum *)object_iterator_next(&item_iterator)) != NULL)
		{
			item = item_get(item_iterator.index);

			if (item->item.last_owned_time < death_age &&
				!TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit) &&
				can_delete_item(item_iterator.index))
			{
				object_delete(item_iterator.index);
			}
		}
	}

	{
		struct object_iterator biped_iterator;

		object_iterator_new(&biped_iterator, _object_mask_biped, 0);

		while (object_iterator_next(&biped_iterator))
		{
			struct object_datum *object = (struct object_datum *)object_get_and_verify_type(biped_iterator.index, NONE);

			if (object->object.idle_ticks > 30 * TICKS_PER_SECOND && TEST_FLAG(object->object.damage_flags, _object_dead_bit))
			{
				object_delete(biped_iterator.index);
			}
		}
	}
}

static void update_weapon_inventory(long weapon_index)
{
	struct weapon_datum *weapon;
	boolean is_attached;
	boolean in_inventory;

	match_assert(THIS_FILE, 1932, weapon_index != NONE);
	match_assert(THIS_FILE, 1933, weapon_is_flag(weapon_index));

	weapon = weapon_get(weapon_index);
	is_attached = weapon->object.parent_object_index != NONE;
	in_inventory = TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit);

	if (!is_attached && !in_inventory && TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_in_inventory_bit))
	{
		SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_in_inventory_bit, FALSE);

		if (game_engine->weapon_drop)
		{
			game_engine->weapon_drop(weapon_index);
		}
	}
}

static void game_engine_update_weapons(void)
{
	struct object_iterator item_iterator;

	match_assert(THIS_FILE, 1962, NULL != game_engine);

	object_iterator_new(&item_iterator, _object_mask_item, 0);

	while (object_iterator_next(&item_iterator))
	{
		struct item_datum *item = item_get(item_iterator.index);

		if (TEST_FLAG(item->item.flags, _item_in_unit_inventory_bit))
		{
			item->object.scale = 1.0f;
		}
		else
		{
			struct item_definition *definition = item_definition_get(item->definition_index);

			item->object.scale = definition->item.scale != 0.0f ? definition->item.scale : 1.0f;
			match_assert(THIS_FILE, 1984, (item->object.scale >= 0.5f) && (item->object.scale <= 3.f));
		}

		if (game_engine->weapon_update)
		{
			struct weapon_datum *weapon = weapon_try_and_get(item_iterator.index);

			if (weapon && weapon_is_flag(item_iterator.index))
			{
				update_weapon_inventory(item_iterator.index);
				game_engine->weapon_update(item_iterator.index, weapon);
			}
		}
	}
}

static long item_collection_get_total(struct item_collection_definition *item_collection)
{
	long item_count = item_collection->permutations.count;
	struct item_permutation_definition *item_permutations = (struct item_permutation_definition *)item_collection->permutations.address;
	long total = 0;
	long index;

	for (index = 0; index < item_count; index++)
	{
		total += item_permutations[index].weight;
	}

	return total;
}

void game_engine_load_stage(char const *map_name, long unused)
{
	if (!map_name || csstrcmp(global_stage, map_name))
	{
		main_set_multiplayer_map_name(global_stage);
	}

	game_set_game_variant(&global_stage_variant);

	if (!network_game_is_active())
	{
		main_reset_map();
	}
}

void game_engine_playlist_begin(void)
{
	main_set_multiplayer_map_name(global_stage);
	game_set_game_variant(&global_stage_variant);

	if (!network_game_is_active())
	{
		main_reset_map();
	}
}

boolean game_engine_get_current_stage(struct game_variant *variant, char *map_name)
{
	match_assert(THIS_FILE, 2202, variant && map_name);
	csmemcpy(variant, &global_stage_variant, sizeof(*variant));
	csstrncpy(map_name, global_stage, 63);
	map_name[63] = 0;

	return TRUE;
}

void game_engine_end_game(void)
{
	if (game_engine_globals.mode == _game_engine_mode_active)
	{
		game_engine_globals.mode = _game_engine_mode_postgame_delay;
		game_engine_globals.game_ending_timer = 7.0f;
		game_engine_play_multiplayer_sound(_multiplayer_sound_game_over);
		ui_widgets_close_all();
	}
}

boolean game_engine_allow_pick_up(long unit_index, long weapon_index)
{
	boolean result = TRUE;

	if (game_engine && game_engine->allow_pick_up)
	{
		result = game_engine->allow_pick_up(unit_index, weapon_index);
	}

	return result;
}

void game_engine_player_damaged_player(long killing_player_index, long dead_player_index, boolean friendly_fire)
{
	match_assert(THIS_FILE, 2466, dead_player_index != NONE);

	if (game_engine && game_engine->player_damaged_player)
	{
		game_engine->player_damaged_player(killing_player_index, dead_player_index, friendly_fire);
	}
}

static boolean game_engine_player_is_odd_man_out(long player_index)
{
	struct player_datum *player = player_get(player_index);
	boolean result = FALSE;

	if (global_variant.universal_variant.odd_man_out && player->unit_index == NONE)
	{
		struct data_iterator iterator;
		struct player_datum *other;

		result = TRUE;
		data_iterator_new(&iterator, player_data);

		while ((other = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
		{
			if (other->unit_index == NONE && other != player)
			{
				if (other->multiplayer.time_of_death > player->multiplayer.time_of_death)
				{
					result = FALSE;
				}
				else if (other->multiplayer.time_of_death == player->multiplayer.time_of_death &&
					DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index) < DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index))
				{
					result = FALSE;
				}
			}
		}
	}

	return result;
}

boolean game_engine_player_is_out_of_lives(long player_index)
{
	boolean result = FALSE;

	if (global_variant.universal_variant.lives > 0)
	{
		struct player_datum *player = player_get(player_index);

		if (player->unit_index == NONE && player->statistics.deaths >= global_variant.universal_variant.lives)
		{
			result = TRUE;
		}
	}

	return result;
}

boolean game_engine_should_spawn_player(long player_index)
{
	boolean result = FALSE;

	if (game_engine)
	{
		struct player_datum *player = player_get(player_index);

		if (player->quit_out_of_game == TRUE)
		{
			result = FALSE;
		}
		else if (player->statistics.deaths == 0)
		{
			result = TRUE;
		}
		else if (game_engine_player_is_out_of_lives(player_index))
		{
			result = FALSE;
		}
		else if (game_engine_player_is_odd_man_out(player_index))
		{
			result = FALSE;
		}
		else if (game_engine_globals.mode == _game_engine_mode_postgame_rasterize || game_engine_globals.mode == _game_engine_mode_postgame_rasterize_delay)
		{
			result = FALSE;
		}
		else if (player->respawn_timer > 0)
		{
			if (player->local_player_index != NONE)
			{
				if (player->respawn_timer == 3 * TICKS_PER_SECOND)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_for_respawn);
				}
				else if (player->respawn_timer == 2 * TICKS_PER_SECOND)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_for_respawn);
				}
				else if (player->respawn_timer == TICKS_PER_SECOND)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_for_respawn);
				}
				else if (player->respawn_timer == 1)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_respawn);
				}
			}

			player->respawn_timer--;
			result = player->respawn_timer == 0;
		}
		else
		{
			result = TRUE;
		}

		if (result && game_time_get() > 3 && game_time_get() % 32 != DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index) % 32)
		{
			result = FALSE;
		}
	}

	return result;
}

long game_engine_player_get_team_index(long player_index)
{
	long team_index = 1;

	match_assert(THIS_FILE, 2959, game_engine);

	if (!game_engine->player_get_team_index)
	{
		team_index = player_get(player_index)->local_player_index % 2;
	}

	return team_index;
}

void game_engine_prespawn_player_update(long player_index)
{
	if (game_engine)
	{
		if (game_engine->prespawn_player_update)
		{
			game_engine->prespawn_player_update(player_index);
		}
		else
		{
			struct player_datum *player = player_get(player_index);

			player->team_index = player->local_player_index % 2;
		}
	}
}

boolean game_engine_running(void)
{
	boolean running = game_engine != NULL;

	return running;
}

boolean game_engine_can_score(void)
{
	boolean result = TRUE;

	if (game_engine)
	{
		result = game_engine_globals.mode == _game_engine_mode_active;
	}

	return result;
}

boolean game_engine_force_single_screen(void)
{
	boolean result = FALSE;

	if (game_engine && game_engine_globals.mode >= _game_engine_mode_postgame_rasterize_delay && game_engine_globals.mode <= _game_engine_mode_postgame_rasterize)
	{
		result = TRUE;
	}

	return result;
}

real get_blink_alpha(void)
{
	long blink_period = 2700;
	long time = system_milliseconds() % blink_period;
	real phase = (real)(time * 3.14159265358979 * (1.0f / blink_period));
	real alpha = (real)sin(phase);

	return alpha;
}

void game_engine_press_start_to_begin(void)
{
}

static boolean nearby_vehicle(long player_index, struct scenario_player *starting_location)
{
	struct player_datum *player = player_get(player_index);
	unsigned long type_flags = _object_mask_unit | _object_mask_item | _object_mask_control;
	long object_indices[16];
	struct location location;
	short object_count;
	short object_index;

	scenario_location_from_point(&location, &starting_location->position);
	object_count = objects_in_sphere(0, type_flags, &location, &starting_location->position, 0.1f, object_indices, NUMBEROF(object_indices));

	for (object_index = 0; object_index < object_count; object_index++)
	{
		struct object_datum *object = object_get(object_indices[object_index]);

		match_assert(THIS_FILE, 3683, object);

		if (object->object.type == _object_type_vehicle)
		{
			struct vehicle_datum *vehicle = vehicle_get(object_indices[object_index]);

			match_assert(THIS_FILE, 3688, vehicle);

			if (vehicle)
			{
				return TRUE;
			}

			break;
		}
	}

	return FALSE;
}

void game_engine_rasterize_message(unsigned short const *string, real alpha)
{
	long font = local_player_count() ? hud_globals->messaging.multi_player_font.index : hud_globals->messaging.single_player_font.index;
	rectangle2d bounds = render.camera.window_bounds;
	real_argb_color color;
	long terminal_font = interface_get_tag_index(_interface_font_terminal);

	draw_string_set_draw_mode(terminal_font, NONE, 0, 0, global_real_argb_white);
	color.alpha = alpha;
	color.red = 117.0f / 255.0f;
	color.green = 186.0f / 255.0f;
	color.blue = 1.0f;
	offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
	bounds.y1 = (bounds.y1 + 5 * bounds.y0) / 6 + 9;
	bounds.y0 = bounds.y1 - 15;
	draw_string_set_draw_mode(font, NONE, 2, FLAG(3), &color);
	draw_string_set_color(&color);
	rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, string);
	draw_string_set_format(NONE, 0, 0);
	draw_string_set_tab_stops(NULL, 0);
}

boolean game_engine_picking_up(long unit_index, long weapon_index)
{
	boolean allow_pick_up = TRUE;

	if (game_engine)
	{
		struct weapon_datum *weapon = weapon_try_and_get(weapon_index);

		if (weapon && weapon_is_flag(weapon_index))
		{
			if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_in_inventory_bit))
			{
				SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_in_inventory_bit, FALSE);

				if (game_engine->weapon_drop)
				{
					game_engine->weapon_drop(weapon_index);
				}
			}

			SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_in_inventory_bit, TRUE);

			if (game_engine->weapon_pickup)
			{
				long player_index = player_index_from_unit_index(unit_index);

				allow_pick_up = game_engine->weapon_pickup(weapon_index, player_index);
			}

			match_assert(THIS_FILE, 3794, !allow_pick_up || !TEST_FLAG(weapon->weapon.flags, _weapon_must_be_readied_bit) || !unit_has_weapon_with_flag(unit_index, _weapon_must_be_readied_bit));
		}
	}

	return allow_pick_up;
}

static boolean goal_matches_player(long player_index, long goal_index, struct player_datum *player)
{
	boolean result = FALSE;

	if (game_engine_running())
	{
		struct netgame_goal *goal = &global_goal[goal_index];

		if (game_engine->goal_matches_player)
		{
			if (goal->in_use)
			{
				result = game_engine->goal_matches_player(player_index, goal_index);
			}
		}
		else if (goal->in_use &&
			(goal->player_index == NONE || player_index == goal->player_index) &&
			(goal->team_index == NONE || player->team_index == goal->team_index) &&
			(goal->ignore_player_index == NONE || player_index != goal->ignore_player_index))
		{
			result = TRUE;
		}
	}

	return result;
}

short game_engine_player_get_custom_motion_sensor_positions(long player_index, real_point2d *positions, char *goal_indices, short maximum_count)
{
	short count = 0;

	if (game_engine && global_variant.universal_variant.goal_radar == _radar_motion_tracker && player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);
		long goal_index;

		for (goal_index = 0; goal_index < MAXIMUM_NETGAME_GOALS; goal_index++)
		{
			if (goal_matches_player(player_index, goal_index, player) && count < maximum_count)
			{
				goal_indices[count] = (char)goal_index;
				positions[count] = *(real_point2d *)&global_goal[goal_index].position;
				count++;
			}
		}
	}

	return count;
}

long get_flag_definition_index(void)
{
	struct scenario *scenario = global_scenario_get();
	struct game_globals *game_globals = scenario_get_game_globals();
	struct game_globals_multiplayer_information *multiplayer = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information);

	return multiplayer->flag.index;
}

long get_ball_definition_index(void)
{
	struct scenario *scenario = global_scenario_get();
	struct game_globals *game_globals = scenario_get_game_globals();
	struct game_globals_multiplayer_information *multiplayer = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information);

	return multiplayer->ball.index;
}

void game_engine_switch_to_postgame(void)
{
	if (game_engine_globals.mode == _game_engine_mode_active)
	{
		if (global_network_game_server_get())
		{
			game_engine_globals.mode = _game_engine_mode_postgame_delay;
			game_engine_globals.game_ending_timer = 7.0f;
		}
		else
		{
			game_engine_globals.mode = _game_engine_mode_postgame_rasterize;
		}
	}
}

struct game_variant *game_engine_get_variant(void)
{
	return &global_variant;
}

boolean game_engine_get_goal_in_use(short goal_index)
{
	return global_goal[goal_index].in_use;
}

real_point3d game_engine_get_goal_position(short index)
{
	match_assert(THIS_FILE, 3932, global_goal[index].in_use);

	return global_goal[index].position;
}

void game_engine_set_goal_position(short goal_index, real_point3d const *position, real vertical_offset, char const *descriptor, long player_index, short team_index, long ignore_player_index)
{
	global_goal[goal_index].ignore_player_index = ignore_player_index;
	global_goal[goal_index].nav_index = find_nav_point(descriptor);
	global_goal[goal_index].in_use = TRUE;
	global_goal[goal_index].position = *position;
	global_goal[goal_index].position.z += 0.63f + vertical_offset;
	global_goal[goal_index].team_index = team_index;
	global_goal[goal_index].player_index = player_index;
}

void game_engine_clear_goal_position(short goal_index)
{
	csmemset(&global_goal[goal_index], 0, sizeof(global_goal[goal_index]));
}

void game_engine_render_nav_points(short local_player_index)
{
	if (game_engine && global_variant.universal_variant.goal_radar == _radar_nav_point && local_player_index != NONE)
	{
		long player_index = local_player_get_player_index(local_player_index);

		if (player_index != NONE)
		{
			struct player_datum *player = player_get(player_index);

			if (player->unit_index != NONE)
			{
				real_point3d head_position;
				long goal_index;

				unit_get_head_position(player->unit_index, &head_position);

				for (goal_index = 0; goal_index < MAXIMUM_NETGAME_GOALS; goal_index++)
				{
					if (goal_matches_player(player_index, goal_index, player))
					{
						custom_render_nav_point(local_player_index, &global_goal[goal_index].position, global_goal[goal_index].nav_index, hud_get_nav_point_render_type(local_player_index, &head_position, &global_goal[goal_index].position, NONE));
					}
				}
			}
		}
	}
}

static boolean game_engine_infinite_grenades_internal(void)
{
	boolean result = FALSE;

	if (!TEST_FLAG(game_engine_globals.flags, _game_engine_5_or_more_players_bit))
	{
		result = TEST_FLAG(global_variant.universal_variant.flags, _infinite_grenades_bit);
	}

	return result;
}

boolean game_engine_infinite_grenades(long player_index)
{
	boolean result = FALSE;

	if (game_engine_running() && player_index != NONE)
	{
		result = game_engine_infinite_grenades_internal();
	}

	return result;
}

boolean game_engine_has_teams(void)
{
	boolean result = FALSE;

	if (game_engine_running())
	{
		result = global_variant.universal_variant.teams;
	}

	return result;
}

boolean game_engine_display_team_indicators(void)
{
	boolean result = FALSE;

	if (game_engine_running())
	{
		result = TEST_FLAG(global_variant.universal_variant.flags, _allow_friendly_navpoints_bit) && global_variant.universal_variant.teams;
	}

	return result;
}

boolean game_engine_has_shield(long player_index)
{
	boolean result = TRUE;

	if (game_engine_running() && player_index != NONE)
	{
		result = !TEST_FLAG(global_variant.universal_variant.flags, _no_shields_bit);
	}

	return result;
}

long weapon_definition_index_to_list_index(long definition_index)
{
	struct game_globals *game_globals = scenario_get_game_globals();
	struct tag_reference *references = game_globals->weapon_list.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->weapon_list, 0, struct tag_reference) : NULL;
	long result = NONE;
	long index;

	for (index = 0; index < game_globals->weapon_list.count; index++)
	{
		if (definition_index == references[index].index)
		{
			result = index;
			break;
		}
	}

	return result;
}

long list_index_to_weapon_definition_index(long list_index)
{
	long result = NONE;

	if (list_index != NONE)
	{
		result = game_globals_get_weapon(scenario_get_game_globals(), list_index);
	}

	return result;
}

long game_engine_remap_vehicle(long definition_index)
{
	long result = definition_index;

	if (game_engine)
	{
		struct game_globals *game_globals = scenario_get_game_globals();
		struct game_globals_multiplayer_information *multiplayer = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information);
		struct tag_reference *warthog = TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 0, struct tag_reference);
		struct tag_reference *ghost = TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 1, struct tag_reference);
		struct tag_reference *scorpion = TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 2, struct tag_reference);

		if (result != warthog->index && result != ghost->index && result != scorpion->index)
		{
			result = NONE;
		}

		switch (global_variant.universal_variant.vehicle_set)
		{
		case 1:
			result = NONE;
			break;

		case 2:
			if (TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 0, struct tag_reference)->index != result)
			{
				result = NONE;
			}

			break;

		case 3:
			if (TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 1, struct tag_reference)->index != result)
			{
				result = NONE;
			}

			break;

		case 4:
			if (TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 2, struct tag_reference)->index != result)
			{
				result = NONE;
			}

			break;
		}
	}

	return result;
}

long game_engine_remap_weapon(long definition_index)
{
	long list_index = weapon_definition_index_to_list_index(definition_index);

	if (list_index != 10 && list_index != 11 && list_index != NONE)
	{
		if (list_index == 1)
		{
			list_index = 7;
		}

		switch (global_variant.universal_variant.weapon_set)
		{
		case 1:
			switch (list_index)
			{
			case 3:
			case 4:
			case 6:
			case 7:
				list_index = 5;
				break;

			default:
				list_index = 4;
				break;
			}

			break;

		case 2:
			switch (list_index)
			{
			case 3:
			case 4:
			case 6:
			case 7:
				list_index = 6;
				break;

			default:
				list_index = 0;
				break;
			}

			break;

		case 3:
			if (list_index >= 3 && list_index <= 5)
			{
				list_index = 5;
			}
			else
			{
				list_index = 6;
			}

			break;

		case 4:
			if (list_index != 4 && list_index != 9)
			{
				list_index = 9;
			}

			break;

		case 5:
			if (list_index == 4)
			{
				list_index = 0;
			}
			else if (list_index == 9)
			{
				list_index = 8;
			}

			break;

		case 6:
			list_index = 7;
			break;

		case 7:
			list_index = 8;
			break;

		case 8:
			switch (list_index)
			{
			case 0:
			case 3:
			case 4:
			case 9:
				list_index = 8;
				break;
			}

			break;

		case 9:
			switch (list_index)
			{
			case 3:
				list_index = 0;
				break;

			case 5:
				list_index = 4;
				break;

			case 6:
				list_index = 0;
				break;
			}

			break;
		}

		definition_index = list_index_to_weapon_definition_index(list_index);
	}

	return definition_index;
}

boolean game_engine_man_out(long player_index)
{
	struct player_datum *player = player_get(player_index);
	boolean result = player->quit_out_of_game || game_engine_player_is_out_of_lives(player_index) || game_engine_player_is_odd_man_out(player_index);

	return result;
}

void game_engine_state_message(long player_index, long message, long message_data)
{
	struct player_datum *player = player_get(player_index);

	player->multiplayer.state_message = message;
	player->multiplayer.state_message_data = message_data;
}

real_rgb_color game_engine_player_get_change_color(long player_index)
{
	struct player_datum *player = player_get(player_index);
	real_rgb_color color;

	if (global_variant.universal_variant.teams)
	{
		if (player->team_index == 0)
		{
			color = *global_real_rgb_red;
		}
		else
		{
			color = *global_real_rgb_blue;
		}
	}
	else
	{
		long color_index = player->network_player_data.primary_color_index;

#ifdef DEBUG
		if (debug_player_color != NONE)
		{
			color_index = debug_player_color;
		}
#endif

		color = player_profile_get_rgb_color(color_index);
	}

	return color;
}

boolean game_engine_player_has_flag(long player_index)
{
	boolean result = FALSE;

	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);
		long unit_index = player->unit_index;

		if (unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(unit_index);
			long index;

			for (index = 0; index < MAXIMUM_WEAPONS_PER_UNIT; index++)
			{
				long weapon_index = unit->unit.weapon_object_indices[index];

				if (weapon_index != NONE && weapon_is_flag(weapon_index))
				{
					result = TRUE;
					break;
				}
			}
		}
	}

	return result;
}

void game_engine_player_depower_active_camo(long player_index)
{
	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(player->unit_index);

			if (TEST_FLAG(unit->unit.flags, _unit_active_camouflaged_bit))
			{
				unit->unit.active_camouflage = 0.5f;
			}
		}
	}
}

unsigned short *get_place_name(struct game_engine_place place)
{
	enum
	{
		maximum_places = 32,
		_place_name_even = 2 * maximum_places,
		_place_name_winning,
		_place_name_losing,
		_place_name_tied
	};

	unsigned short *place_names[] =
	{
		L"first place",
		L"second place",
		L"third place",
		L"fourth place",
		L"fifth place",
		L"sixth place",
		L"seventh place",
		L"eighth place",
		L"9th place",
		L"10th place",
		L"11th place",
		L"12th place",
		L"13th place",
		L"14th place",
		L"15th place",
		L"16th place",
		L"17th place",
		L"18th place",
		L"19th place",
		L"20th place",
		L"21st place",
		L"22nd place",
		L"23rd place",
		L"24th place",
		L"25th place",
		L"26th place",
		L"27th place",
		L"28th place",
		L"29th place",
		L"30th place",
		L"31st place",
		L"32st place",
		L"tied for first place",
		L"tied for second place",
		L"tied for third place",
		L"tied for fourth place",
		L"tied for fifth place",
		L"tied for sixth place",
		L"tied for seventh place",
		L"tied for eighth place",
		L"tied for 9th place",
		L"tied for 10th place",
		L"tied for 11th place",
		L"tied for 12th place",
		L"tied for 13th place",
		L"tied for 14th place",
		L"tied for 15th place",
		L"tied for 16th place",
		L"tied for 17th place",
		L"tied for 18th place",
		L"tied for 19th place",
		L"tied for 20th place",
		L"tied for 21st place",
		L"tied for 22nd place",
		L"tied for 23rd place",
		L"tied for 24th place",
		L"tied for 25th place",
		L"tied for 26th place",
		L"tied for 27th place",
		L"tied for 28th place",
		L"tied for 29th place",
		L"tied for 30th place",
		L"tied for 31st place",
		L"tied for 32st place",
		L"even",
		L"winning",
		L"losing",
		L"tied"
	};
	long lookup_index = NONE;

	match_assert(THIS_FILE, 4751, place.place < maximum_places);

	if (TEST_FLAG(place.flags, _place_two_groups) && TEST_FLAG(place.flags, _place_tied))
	{
		lookup_index = _place_name_tied;
	}
	else if (TEST_FLAG(place.flags, _place_two_groups) && place.place == 0)
	{
		lookup_index = _place_name_winning;
	}
	else if (TEST_FLAG(place.flags, _place_two_groups) && place.place == 1)
	{
		lookup_index = _place_name_losing;
	}
	else if (TEST_FLAG(place.flags, _place_all_tied))
	{
		lookup_index = _place_name_even;
	}
	else if (TEST_FLAG(place.flags, _place_tied))
	{
		lookup_index = place.place + maximum_places;
	}
	else
	{
		lookup_index = place.place;
	}

	match_assert(THIS_FILE, 4778, NONE != lookup_index);

	return place_names[lookup_index];
}

struct game_engine_place game_engine_get_place(long player_index, enum get_score_type type)
{
	struct game_engine_place place;
	struct player_datum *this_player = player_get(player_index);
	boolean all_tied = TRUE;
	boolean tied = FALSE;
	long group_count = 1;

	place.place = 0;
	place.flags = 0;

	if (game_engine->get_score)
	{
		unsigned long compared_teams = 0;
		long score = game_engine->get_score(player_index, type);
		struct data_iterator iterator;
		struct player_datum *other_player;

		data_iterator_new(&iterator, player_data);

		while ((other_player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
		{
			boolean different_group = type == _get_score_team ? other_player->team_index != this_player->team_index : iterator.index != player_index;

			if (different_group && type == _get_score_team)
			{
				if (!TEST_FLAG(compared_teams, other_player->team_index))
				{
					SET_FLAG(compared_teams, other_player->team_index, TRUE);
					different_group = TRUE;
				}
				else
				{
					different_group = FALSE;
				}
			}

			if (different_group)
			{
				long other_score = game_engine->get_score(iterator.index, type);

				group_count++;

				if (other_score != score)
				{
					all_tied = FALSE;
				}

				if (other_score > score)
				{
					place.place += 1;
				}
				else if (other_score == score)
				{
					tied = TRUE;
				}
			}
		}
	}

	match_assert(THIS_FILE, 4847, (!all_tied || (tied)) || (1 == group_count));

	all_tied &= tied;
	SET_FLAG(place.flags, _place_team, type == _get_score_team);
	SET_FLAG(place.flags, _place_tied, tied);
	SET_FLAG(place.flags, _place_all_tied, all_tied);
	SET_FLAG(place.flags, _place_two_groups, group_count == 2);

	return place;
}

boolean game_engine_hud_draw_motion_sensor(long player_index)
{
	boolean result = TRUE;

	if (game_engine_running())
	{
		boolean goal_radar;

		result = FALSE;
		result |= TEST_FLAG(global_variant.universal_variant.flags, _allow_motion_tracker_bit);
		goal_radar = global_variant.universal_variant.goal_radar == _radar_motion_tracker;

		if (global_variant.game_engine_index == _game_engine_slayer && !global_variant.game_engine_variant.slayer.kill_in_order)
		{
			goal_radar = FALSE;
		}

		result |= goal_radar;
	}

	return result;
}

boolean game_engine_test_flag(long flag)
{
	boolean result = FALSE;

	if (game_engine_running() && game_engine->test_flag)
	{
		result = game_engine->test_flag(flag);
	}

	return result;
}

boolean game_engine_test_trait(long player_index, long trait)
{
	boolean result = FALSE;

	if (game_engine_running() && game_engine->test_trait)
	{
		result = game_engine->test_trait(player_index, trait);
	}

	return result;
}

static void netgame_flag_verify_no_team_duplicates(short type, char const *string)
{
	struct scenario *scenario = global_scenario_get();
	short index;

	for (index = 0; index < scenario->netgame_flags.count; index++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, index, struct scenario_netgame_flag);

		if (type == flag->type)
		{
			short other_index;

			for (other_index = index + 1; other_index < scenario->netgame_flags.count; other_index++)
			{
				struct scenario_netgame_flag *other_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, other_index, struct scenario_netgame_flag);

				if (type == other_flag->type && other_flag->team_index == flag->team_index)
				{
					error(_error_silent, string, other_flag->team_index);
				}
			}
		}
	}
}

static void netgame_flag_verify_team_range(short type, short minimum_team, short maximum_team, char const *string)
{
	struct scenario *scenario = global_scenario_get();
	short index;

	for (index = 0; index < scenario->netgame_flags.count; index++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, index, struct scenario_netgame_flag);

		if (type == flag->type && (flag->team_index < minimum_team || flag->team_index > maximum_team))
		{
			error(_error_silent, string, flag->team_index);
		}
	}
}

void game_engine_playlist_next(char *map_name, struct game_variant *variant, long playlist_type)
{
	char const *multiplayer_map_name;
	struct game_variant game_variant;

	csstrcpy(global_stage, "levels\\test\\carousel\\carousel");
	multiplayer_map_name = main_get_multiplayer_map_name();

	if (multiplayer_map_name && *multiplayer_map_name)
	{
		csstrncpy(global_stage, multiplayer_map_name, 63);
		global_stage[63] = 0;
	}

	if (player_ui_game_variant_specified(&game_variant))
	{
		csmemcpy(&global_stage_variant, &game_variant, sizeof(global_stage_variant));
	}
}

struct game_variant build_game_variant_slayer(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.goal_radar = 0;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 0;
	variant.game_engine_index = _game_engine_slayer;
	variant.universal_variant.respawn_time_growth = 0;
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	variant.universal_variant.score_to_win = 15;
	variant.universal_variant.suicide_penalty = 300;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.slayer.no_death_bonus = FALSE;
	variant.game_engine_variant.slayer.no_kill_penalty = FALSE;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.slayer.kill_in_order = FALSE;
	variant.flags = 1;

	return variant;
}

struct game_variant build_game_variant_slayer_pro(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_slayer;
	variant.universal_variant.goal_radar = 0;
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.vehicle_set = 2;
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 25;
	variant.game_engine_variant.slayer.no_death_bonus = TRUE;
	variant.game_engine_variant.slayer.no_kill_penalty = TRUE;
	variant.flags = 1;
	variant.universal_variant.suicide_penalty = 450;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.slayer.kill_in_order = FALSE;

	return variant;
}

struct game_variant build_game_variant_elimination(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.goal_radar = 0;
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 0;
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 25;
	variant.universal_variant.suicide_penalty = 300;
	variant.game_engine_index = _game_engine_slayer;
	variant.universal_variant.lives = 1;
	variant.flags = 1;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.slayer.no_death_bonus = FALSE;
	variant.game_engine_variant.slayer.no_kill_penalty = FALSE;
	variant.game_engine_variant.slayer.kill_in_order = FALSE;
	variant.universal_variant.vehicle_set = 2;

	return variant;
}

struct game_variant build_game_variant_phantoms(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.health = 1.0f;
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	variant.universal_variant.goal_radar = 1;
	variant.game_engine_index = _game_engine_slayer;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.game_engine_variant.slayer.no_death_bonus = TRUE;
	variant.game_engine_variant.slayer.no_kill_penalty = TRUE;
	variant.universal_variant.respawn_time_growth = 0;
	variant.game_engine_variant.slayer.kill_in_order = TRUE;
	variant.universal_variant.respawn_time = 150;
	variant.universal_variant.vehicle_set = 2;
	variant.flags = 1;
	variant.universal_variant.score_to_win = 10;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.suicide_penalty = 150;

	return variant;
}

struct game_variant build_game_variant_endurance(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.goal_radar = 0;
	variant.universal_variant.health = 1.0f;
	variant.game_engine_index = _game_engine_slayer;
	variant.universal_variant.odd_man_out = TRUE;
	variant.universal_variant.lives = 5;
	variant.universal_variant.respawn_time = 0;
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	variant.universal_variant.respawn_time_growth = 300;
	variant.universal_variant.suicide_penalty = 300;
	variant.universal_variant.score_to_win = 10;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.slayer.no_death_bonus = FALSE;
	variant.flags = 1;
	variant.game_engine_variant.slayer.no_kill_penalty = FALSE;
	variant.game_engine_variant.slayer.kill_in_order = FALSE;
	variant.universal_variant.vehicle_set = 2;

	return variant;
}

struct game_variant build_game_variant_rockets(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.health = 1.0f;
	variant.game_engine_index = _game_engine_slayer;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	SET_FLAG(variant.universal_variant.flags, 0, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, TRUE);
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 25;
	variant.universal_variant.suicide_penalty = 300;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.vehicle_set = 2;
	variant.flags = 1;
	variant.universal_variant.weapon_set = 6;
	variant.game_engine_variant.slayer.no_death_bonus = FALSE;
	variant.game_engine_variant.slayer.no_kill_penalty = FALSE;
	variant.game_engine_variant.slayer.kill_in_order = FALSE;

	return variant;
}

struct game_variant build_game_variant_snipers(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.health = 1.0f;
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, TRUE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 0, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.game_engine_index = _game_engine_slayer;
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.respawn_time_growth = 150;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.score_to_win = 15;
	variant.universal_variant.suicide_penalty = 300;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 4;
	variant.game_engine_variant.slayer.no_death_bonus = FALSE;
	variant.game_engine_variant.slayer.no_kill_penalty = FALSE;
	variant.game_engine_variant.slayer.kill_in_order = FALSE;
	variant.universal_variant.vehicle_set = 2;
	variant.flags = 1;

	return variant;
}

struct game_variant build_game_variant_team_slayer(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.goal_radar = 0;
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	variant.universal_variant.health = 1.0f;
	variant.game_engine_index = _game_engine_slayer;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.respawn_time = 300;
	variant.universal_variant.suicide_penalty = 300;
	variant.universal_variant.score_to_win = 50;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.slayer.no_death_bonus = FALSE;
	variant.game_engine_variant.slayer.no_kill_penalty = FALSE;
	variant.universal_variant.teams = TRUE;
	variant.game_engine_variant.slayer.kill_in_order = FALSE;
	variant.flags = 1;
	variant.universal_variant.vehicle_set = 2;

	return variant;
}

struct game_variant build_game_variant_oddball(void)
{
	struct game_variant variant = { 0 };

	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	variant.universal_variant.respawn_time = 150;
	variant.game_engine_index = _game_engine_oddball;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.vehicle_set = 1;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 2;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.oddball.ball_spawn_count = 1;
	variant.universal_variant.suicide_penalty = 150;
	variant.game_engine_variant.oddball.ball_spawn_delay = TRUE;
	variant.game_engine_variant.oddball.random_start = FALSE;
	variant.game_engine_variant.oddball.oddball_ball_type = 0;
	variant.game_engine_variant.oddball.trait_with_ball = 0;
	variant.game_engine_variant.oddball.trait_without_ball = 0;
	variant.game_engine_variant.oddball.speed_with_ball = 0;
	variant.flags = 1;

	return variant;
}

struct game_variant build_game_variant_team_oddball(void)
{
	struct game_variant variant;

	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, TRUE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.teams = TRUE;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.oddball.ball_spawn_delay = FALSE;
	variant.game_engine_variant.oddball.random_start = FALSE;
	variant.game_engine_variant.oddball.oddball_ball_type = 0;
	variant.game_engine_variant.oddball.trait_with_ball = 0;
	variant.game_engine_variant.oddball.trait_without_ball = 0;
	variant.game_engine_variant.oddball.speed_with_ball = 0;
	variant.game_engine_index = _game_engine_oddball;
	variant.universal_variant.vehicle_set = 1;
	variant.game_engine_variant.oddball.ball_spawn_count = 1;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.respawn_time = 300;
	variant.universal_variant.score_to_win = 2;
	variant.flags = 1;
	variant.universal_variant.suicide_penalty = 150;

	return variant;
}

struct game_variant build_game_variant_reverse_tag(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_oddball;
	variant.universal_variant.respawn_time = 150;
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.score_to_win = 2;
	variant.universal_variant.vehicle_set = 1;
	variant.game_engine_variant.oddball.ball_spawn_count = 1;
	variant.game_engine_variant.oddball.ball_spawn_delay = TRUE;
	variant.universal_variant.teams = FALSE;
	variant.game_engine_variant.oddball.oddball_ball_type = 1;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.oddball.random_start = FALSE;
	variant.game_engine_variant.oddball.trait_with_ball = 0;
	variant.game_engine_variant.oddball.trait_without_ball = 0;
	variant.game_engine_variant.oddball.speed_with_ball = 0;
	variant.universal_variant.suicide_penalty = 150;
	variant.flags = 1;

	return variant;
}

struct game_variant build_game_variant_accumulation(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_oddball;
	variant.universal_variant.goal_radar = 2;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.respawn_time = 150;
	variant.universal_variant.suicide_penalty = 150;
	variant.universal_variant.vehicle_set = 1;
	variant.game_engine_variant.oddball.oddball_ball_type = 1;
	variant.universal_variant.score_to_win = 5;
	variant.universal_variant.teams = FALSE;
	variant.flags = 1;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.oddball.ball_spawn_count = 16;
	variant.game_engine_variant.oddball.ball_spawn_delay = FALSE;
	variant.game_engine_variant.oddball.random_start = FALSE;
	variant.game_engine_variant.oddball.trait_with_ball = 0;
	variant.game_engine_variant.oddball.trait_without_ball = 0;

	return variant;
}

struct game_variant build_game_variant_juggernaut(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_oddball;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	variant.universal_variant.respawn_time = 150;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 10;
	variant.universal_variant.goal_radar = 1;
	variant.game_engine_variant.oddball.ball_spawn_count = 1;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.suicide_penalty = 150;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.oddball.ball_spawn_delay = FALSE;
	variant.game_engine_variant.oddball.random_start = FALSE;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.oddball.trait_with_ball = 2;
	variant.game_engine_variant.oddball.oddball_ball_type = 2;
	variant.flags = 1;
	variant.game_engine_variant.oddball.trait_without_ball = 0;

	return variant;
}

struct game_variant build_game_variant_stalker(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.goal_radar = 0;
	variant.universal_variant.vehicle_set = 2;
	SET_FLAG(variant.universal_variant.flags, 0, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.respawn_time = 150;
	variant.universal_variant.lives = 0;
	variant.universal_variant.suicide_penalty = 150;
	variant.universal_variant.odd_man_out = FALSE;
	variant.game_engine_variant.oddball.ball_spawn_count = 1;
	variant.game_engine_index = _game_engine_oddball;
	variant.game_engine_variant.oddball.trait_with_ball = 1;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 10;
	variant.universal_variant.teams = FALSE;
	variant.flags = 1;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.oddball.ball_spawn_delay = FALSE;
	variant.game_engine_variant.oddball.trait_without_ball = 3;
	variant.game_engine_variant.oddball.oddball_ball_type = 2;
	variant.game_engine_variant.oddball.random_start = FALSE;
	variant.game_engine_variant.oddball.speed_with_ball = 2;

	return variant;
}

struct game_variant build_game_variant_king(void)
{
	struct game_variant variant = { 0 };

	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	variant.universal_variant.goal_radar = 1;
	variant.game_engine_index = _game_engine_king;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 150;
	variant.universal_variant.score_to_win = 2;
	variant.universal_variant.suicide_penalty = 150;
	variant.universal_variant.respawn_time_growth = 0;
	variant.flags = 1;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.king.moving_hill = FALSE;

	return variant;
}

struct game_variant build_game_variant_king_pro(void)
{
	struct game_variant variant = { 0 };

	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 5, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	variant.game_engine_index = _game_engine_king;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.score_to_win = 2;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 300;
	variant.universal_variant.respawn_time_growth = 0;
	variant.flags = 1;
	variant.universal_variant.suicide_penalty = 450;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.king.moving_hill = FALSE;

	return variant;
}

struct game_variant build_game_variant_crazy_king(void)
{
	struct game_variant variant = { 0 };

	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	variant.game_engine_index = _game_engine_king;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	variant.universal_variant.score_to_win = 2;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.respawn_time_growth = 0;
	variant.game_engine_variant.king.moving_hill = TRUE;
	variant.flags = 1;
	variant.universal_variant.suicide_penalty = 150;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 2;

	return variant;
}

struct game_variant build_game_variant_team_king(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_king;
	variant.universal_variant.health = 1.0f;
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.score_to_win = 2;
	variant.universal_variant.teams = TRUE;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.game_engine_variant.king.moving_hill = TRUE;
	variant.flags = 1;
	variant.universal_variant.respawn_time = 300;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.suicide_penalty = 150;
	variant.universal_variant.vehicle_set = 2;
	variant.universal_variant.weapon_set = 0;

	return variant;
}

struct game_variant build_game_variant_ctf(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_ctf;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 300;
	variant.universal_variant.goal_radar = 1;
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 3;
	variant.universal_variant.suicide_penalty = 150;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.ctf.assault = FALSE;
	variant.game_engine_variant.ctf.flag_at_home_to_score = FALSE;
	variant.game_engine_variant.ctf.flag_must_reset = FALSE;
	variant.game_engine_variant.ctf.reset_on_capture = FALSE;
	variant.universal_variant.teams = TRUE;
	variant.flags = 1;
	variant.game_engine_variant.ctf.single_flag_time = 0;

	return variant;
}

struct game_variant build_game_variant_ctf_pro(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_ctf;
	variant.universal_variant.health = 1.0f;
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.teams = TRUE;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 300;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 3;
	variant.game_engine_variant.ctf.flag_at_home_to_score = TRUE;
	variant.universal_variant.suicide_penalty = 450;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.ctf.assault = FALSE;
	variant.game_engine_variant.ctf.flag_must_reset = FALSE;
	variant.game_engine_variant.ctf.reset_on_capture = FALSE;
	variant.game_engine_variant.ctf.single_flag_time = 0;
	variant.flags = 1;

	return variant;
}

struct game_variant build_game_variant_invasion(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.health = 1.0f;
	variant.game_engine_index = _game_engine_ctf;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.lives = 5;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 3;
	variant.universal_variant.suicide_penalty = 150;
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	variant.universal_variant.teams = TRUE;
	variant.game_engine_variant.ctf.assault = TRUE;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.ctf.flag_at_home_to_score = FALSE;
	variant.flags = 1;
	variant.game_engine_variant.ctf.flag_must_reset = FALSE;
	variant.game_engine_variant.ctf.reset_on_capture = FALSE;
	variant.game_engine_variant.ctf.single_flag_time = 0;

	return variant;
}

struct game_variant build_game_variant_iron_ctf(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.health = 2.0f;
	variant.universal_variant.lives = 0;
	variant.game_engine_index = _game_engine_ctf;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 450;
	variant.universal_variant.goal_radar = 1;
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.teams = TRUE;
	variant.universal_variant.score_to_win = 3;
	variant.universal_variant.suicide_penalty = 150;
	variant.game_engine_variant.ctf.flag_must_reset = TRUE;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 4;
	variant.game_engine_variant.ctf.assault = FALSE;
	variant.flags = 1;
	variant.game_engine_variant.ctf.flag_at_home_to_score = FALSE;
	variant.game_engine_variant.ctf.reset_on_capture = FALSE;
	variant.game_engine_variant.ctf.single_flag_time = 0;

	return variant;
}

struct game_variant build_game_variant_race(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_race;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 3;
	variant.universal_variant.suicide_penalty = 300;
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.race.race_type = 0;
	variant.game_engine_variant.race.team_scoring = 0;
	variant.flags = 1;

	return variant;
}

struct game_variant build_game_variant_rally(void)
{
	struct game_variant variant = { 0 };

	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	variant.universal_variant.goal_radar = 1;
	variant.game_engine_index = _game_engine_race;
	variant.universal_variant.health = 1.0f;
	variant.universal_variant.vehicle_set = 2;
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.game_engine_variant.race.race_type = 2;
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.score_to_win = 15;
	variant.universal_variant.suicide_penalty = 300;
	variant.flags = 1;
	variant.universal_variant.teams = FALSE;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.race.team_scoring = 0;

	return variant;
}

struct game_variant build_game_variant_team_race(void)
{
	struct game_variant variant = { 0 };

	variant.game_engine_index = _game_engine_race;
	variant.universal_variant.health = 1.0f;
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	variant.universal_variant.lives = 0;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.teams = TRUE;
	variant.universal_variant.score_to_win = 3;
	variant.flags = 1;
	variant.universal_variant.suicide_penalty = 300;
	variant.universal_variant.weapon_set = 0;
	variant.universal_variant.vehicle_set = 2;
	variant.game_engine_variant.race.race_type = 0;
	variant.game_engine_variant.race.team_scoring = 0;

	return variant;
}

struct game_variant build_game_variant_team_rally(void)
{
	struct game_variant variant = { 0 };

	variant.universal_variant.health = 1.0f;
	variant.universal_variant.lives = 0;
	variant.game_engine_index = _game_engine_race;
	SET_FLAG(variant.universal_variant.flags, 2, FALSE);
	SET_FLAG(variant.universal_variant.flags, 3, FALSE);
	SET_FLAG(variant.universal_variant.flags, 4, FALSE);
	SET_FLAG(variant.universal_variant.flags, 5, FALSE);
	SET_FLAG(variant.universal_variant.flags, 0, TRUE);
	SET_FLAG(variant.universal_variant.flags, 1, TRUE);
	variant.universal_variant.goal_radar = 1;
	variant.universal_variant.odd_man_out = FALSE;
	variant.universal_variant.score_to_win = 5;
	variant.universal_variant.respawn_time = 0;
	variant.universal_variant.vehicle_set = 2;
	variant.universal_variant.respawn_time_growth = 0;
	variant.universal_variant.suicide_penalty = 300;
	variant.universal_variant.weapon_set = 0;
	variant.game_engine_variant.race.team_scoring = 0;
	variant.game_engine_variant.race.race_type = 2;
	variant.universal_variant.teams = TRUE;
	variant.flags = 1;

	return variant;
}

void game_engine_override_map_name(char const *map_name)
{
	if (map_name && *map_name)
	{
		csstrncpy(global_stage, map_name, 63);
	}
}

void game_engine_override_game_variant(struct game_variant const *variant)
{
	if (variant)
	{
		csmemcpy(&global_stage_variant, variant, sizeof(global_stage_variant));
	}
}

static void rasterize_in_game_score_draw_line(unsigned short const *text, boolean hilite, real_argb_color *color, long line)
{
	rectangle2d bounds = render.camera.window_bounds;
	boolean split_screen = local_player_count() > 1;
	long font = hud_get_font_index();
	short split_screen_tab_stops[3];
	short normal_tab_stops[3];
	short const *tab_stops;

	split_screen_tab_stops[0] = 80;
	split_screen_tab_stops[1] = 125;
	split_screen_tab_stops[2] = 200;
	normal_tab_stops[0] = 130;
	normal_tab_stops[1] = 195;
	normal_tab_stops[2] = 315;
	tab_stops = bounds.x1 - bounds.x0 > 320 ? normal_tab_stops : split_screen_tab_stops;

	if (line)
	{
		draw_string_set_tab_stops(tab_stops, NUMBEROF(normal_tab_stops));
	}
	else
	{
		draw_string_set_tab_stops(NULL, 0);
	}

	offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);

	if (font != NONE)
	{
		struct font_header *header = (struct font_header *)tag_get('font', font);
		long line_height = header->leading_height;
		long first_line = split_screen ? 4 : 8;

		if (!split_screen)
		{
			line_height += header->descending_height;
			line_height += header->ascending_height;
		}

		if (hilite)
		{
			color->red += 0.4f;
			color->green += 0.4f;
			color->blue += 0.4f;

			if (color->red > 1.0f)
			{
				color->red = 1.0f;
			}

			if (color->green > 1.0f)
			{
				color->green = 1.0f;
			}

			if (color->blue > 1.0f)
			{
				color->blue = 1.0f;
			}
		}

		line += first_line;
		bounds.y0 = (short)(line * line_height);
		bounds.y1 = (short)((line + 1) * line_height);
		draw_string_set_draw_mode(font, NONE, 0, 0, color);
		rasterizer_draw_unicode_string(&bounds, NULL, NULL, 0, text);
	}

	draw_string_set_tab_stops(NULL, 0);
}

boolean game_engine_hud_draw_messages(long player_index)
{
	boolean result = TRUE;

	if (game_engine_running() && player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (player->local_player_index != NONE)
		{
			if (game_engine_globals.score_alpha[player->local_player_index] > 0.0f)
			{
				result = FALSE;
			}
		}
	}

	return result;
}

boolean game_engine_player_has_stealth_weapon(long player_index)
{
	boolean result = FALSE;

	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);
		long unit_index = player->unit_index;

		if (unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(unit_index);
			long current_weapon_index = unit->unit.current_weapon_index;

			if (current_weapon_index != NONE)
			{
				long weapon_index = unit->unit.weapon_object_indices[current_weapon_index];

				if (weapon_index != NONE)
				{
					struct weapon_datum *weapon = weapon_get(weapon_index);

					if (weapon->definition_index != NONE)
					{
						struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

						result = TEST_FLAG(definition->weapon.flags, _weapon_does_not_depower_active_camo_bit);
					}
				}
			}
		}
	}

	return result;
}

void game_engine_weapon_fired(long player_index)
{
	if (game_engine_running() && player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			long unit_index = player->unit_index;
			struct unit_datum *unit = unit_get(unit_index);
			long weapon_index = unit_inventory_get_weapon(unit_index, unit_get(unit_index)->unit.current_weapon_index);
			real minimum_active_camouflage = 0.05f;
			real active_camo_ding = 0.1f;

			if (game_engine_player_has_stealth_weapon(player_index))
			{
				active_camo_ding = 0.0f;
			}
			else if (weapon_index != NONE)
			{
				struct weapon_datum *weapon = weapon_get(weapon_index);
				struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

				if (0.0f != definition->weapon.active_camo_ding)
				{
					active_camo_ding = definition->weapon.active_camo_ding;
				}
			}

			if (unit->unit.active_camouflage >= minimum_active_camouflage)
			{
				unit->unit.cause_for_camo_regrowth = 1;
				unit->unit.active_camouflage -= active_camo_ding;
				unit->unit.active_camouflage = MAX(minimum_active_camouflage, unit->unit.active_camouflage);
			}
		}
	}
}

static boolean test_any_gamepad_button(long button_index)
{
	boolean pressed = FALSE;
	long gamepad_index;

	for (gamepad_index = 0; gamepad_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; gamepad_index++)
	{
		struct gamepad_state const *gamepad = input_get_gamepad_state((short)gamepad_index);

		if (gamepad && gamepad->button_frames[button_index])
		{
			pressed = TRUE;
			break;
		}
	}

	return pressed;
}

void ticks_to_unicode_time_string(long ticks, long buffer_size, unsigned short *buffer)
{
	unsigned short minutes_buffer[64];
	unsigned short seconds_buffer[64];
	long total_seconds = ticks / TICKS_PER_SECOND;
	long minutes = total_seconds / 60;
	long remaining_seconds = total_seconds - minutes * 60;

	if (minutes == 0)
	{
		usnprintf(minutes_buffer, NUMBEROF(minutes_buffer), L" ");
	}
	else
	{
		usnprintf(minutes_buffer, NUMBEROF(minutes_buffer), L"%d", minutes);
	}

	if (remaining_seconds <= 9)
	{
		usnprintf(seconds_buffer, NUMBEROF(seconds_buffer), L"0%d", remaining_seconds);
	}
	else
	{
		usnprintf(seconds_buffer, NUMBEROF(seconds_buffer), L"%d", remaining_seconds);
	}

	usnprintf(buffer, buffer_size, L"%s:%s", minutes_buffer, seconds_buffer);
}

void game_engine_flag_reset(long weapon_index, real_point3d const *position)
{
	if (weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(weapon_index);

		object_set_position(weapon_index, position, global_forward3d, global_up3d);
		object_reset(weapon_index);
		SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_in_inventory_bit, FALSE);
		weapon->item.last_owned_time = game_time_get();
		weapon->item.ignore_object_index = NONE;
	}
}

void game_engine_variant_cleanup(struct game_variant *variant)
{
	struct game_variant old_variant = *variant;

	variant->human_readable_game_description[NUMBEROF(variant->human_readable_game_description) - 1] = 0;
	variant->game_engine_index = PIN(variant->game_engine_index, _game_engine_ctf, _game_engine_race);
	variant->universal_variant.teams = variant->universal_variant.teams != FALSE;
	variant->universal_variant.odd_man_out = variant->universal_variant.odd_man_out != FALSE;
	variant->universal_variant.respawn_time_growth = MAX(variant->universal_variant.respawn_time_growth, 0);
	variant->universal_variant.respawn_time = MAX(variant->universal_variant.respawn_time, 0);
	variant->universal_variant.suicide_penalty = MAX(variant->universal_variant.suicide_penalty, 0);
	variant->universal_variant.lives = MAX(variant->universal_variant.lives, 0);
	variant->universal_variant.health = PIN(variant->universal_variant.health, 0.25f, 4.0f);
	variant->universal_variant.weapon_set = PIN(variant->universal_variant.weapon_set, 0, 10);
	variant->universal_variant.vehicle_set = PIN(variant->universal_variant.vehicle_set, 0, 4);

	switch (variant->game_engine_index)
	{
	case _game_engine_ctf:
		variant->game_engine_variant.ctf.assault = variant->game_engine_variant.ctf.assault != FALSE;
		variant->game_engine_variant.ctf.reset_on_capture = variant->game_engine_variant.ctf.reset_on_capture != FALSE;
		variant->game_engine_variant.ctf.flag_must_reset = variant->game_engine_variant.ctf.flag_must_reset != FALSE;
		variant->universal_variant.teams = TRUE;
		variant->game_engine_variant.ctf.flag_at_home_to_score = variant->game_engine_variant.ctf.flag_at_home_to_score != FALSE;
		variant->game_engine_variant.ctf.single_flag_time = FLOOR(variant->game_engine_variant.ctf.single_flag_time, 0);
		break;

	case _game_engine_slayer:
		variant->game_engine_variant.slayer.no_death_bonus = variant->game_engine_variant.slayer.no_death_bonus != FALSE;
		variant->game_engine_variant.slayer.no_kill_penalty = variant->game_engine_variant.slayer.no_kill_penalty != FALSE;
		variant->game_engine_variant.slayer.kill_in_order = variant->game_engine_variant.slayer.kill_in_order != FALSE;
		break;
	}

	if (csmemcmp(&old_variant, variant, sizeof(*variant)))
	{
		struct game_variant temporary_variant;

		csmemcpy(&temporary_variant, &old_variant, sizeof(temporary_variant));
		csmemcpy(&temporary_variant, variant, sizeof(temporary_variant));
		error(_error_silent, "NETGAME CODE FAILURE: game_engine_variant_cleanup changed the variant");
	}
}

boolean game_engine_allow_pause(void)
{
	return game_engine_globals.mode == _game_engine_mode_active;
}

static void game_engine_predict_resources(void)
{
	struct game_globals *game_globals = scenario_get_game_globals();
	struct game_globals_multiplayer_information *multiplayer = TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information);

	switch (global_variant.universal_variant.vehicle_set)
	{
	case 2:
		object_definition_predict(TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 0, struct tag_reference)->index);
		break;

	case 3:
		object_definition_predict(TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 1, struct tag_reference)->index);
		break;

	case 4:
		object_definition_predict(TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 2, struct tag_reference)->index);
		break;

	default:
		object_definition_predict(TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 0, struct tag_reference)->index);
		object_definition_predict(TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 1, struct tag_reference)->index);
		object_definition_predict(TAG_BLOCK_GET_ELEMENT(&multiplayer->vehicles, 2, struct tag_reference)->index);
		break;
	}

	object_definition_predict(game_globals_get_weapon(scenario_get_game_globals(), 12));
	object_definition_predict(game_globals_get_weapon(scenario_get_game_globals(), 13));

	if (global_variant.game_engine_index == _game_engine_oddball)
	{
		object_definition_predict(game_globals_get_weapon(scenario_get_game_globals(), 10));
	}

	if (global_variant.game_engine_index == _game_engine_ctf)
	{
		object_definition_predict(game_globals_get_weapon(scenario_get_game_globals(), 11));
	}

	{
		long weapons[10];
		long index;

		weapons[0] = game_globals_get_weapon(scenario_get_game_globals(), 0);
		weapons[1] = game_globals_get_weapon(scenario_get_game_globals(), 1);
		weapons[2] = game_globals_get_weapon(scenario_get_game_globals(), 2);
		weapons[3] = game_globals_get_weapon(scenario_get_game_globals(), 3);
		weapons[4] = game_globals_get_weapon(scenario_get_game_globals(), 4);
		weapons[5] = game_globals_get_weapon(scenario_get_game_globals(), 5);
		weapons[6] = game_globals_get_weapon(scenario_get_game_globals(), 6);
		weapons[7] = game_globals_get_weapon(scenario_get_game_globals(), 7);
		weapons[8] = game_globals_get_weapon(scenario_get_game_globals(), 8);
		weapons[9] = game_globals_get_weapon(scenario_get_game_globals(), 9);

		for (index = 0; index < (long)NUMBEROF(weapons); index++)
		{
			object_definition_predict(game_engine_remap_weapon(weapons[index]));
		}
	}
}

boolean game_engine_draw_object_in_motion_sensor(long object_index)
{
	boolean result = TRUE;

	if (game_engine_running())
	{
		result = TEST_FLAG(global_variant.universal_variant.flags, _allow_motion_tracker_bit);
	}

	return result;
}

boolean game_engine_allow_dynamic_lighting(void)
{
	boolean result = TRUE;

	if (game_engine_running())
	{
		result = !TEST_FLAG(game_engine_globals.flags, _game_engine_disable_dynamic_light_bit);
	}

	return result;
}

boolean game_engine_allow_integrated_lights(long object_index)
{
	boolean result = TRUE;

	if (game_engine_running())
	{
		result = !TEST_FLAG(game_engine_globals.flags, _game_engine_disable_integrated_lights_bit);
	}

	return result;
}

boolean game_engine_force_autopickup(long unit_index, long weapon_index)
{
	boolean result = FALSE;

	if (game_engine_running() && global_variant.game_engine_index == _game_engine_ctf && weapon_is_flag(weapon_index))
	{
		result = TRUE;
	}

	return result;
}

void game_engine_initialize(struct game_variant const *variant)
{
	csmemset(&game_engine_globals, 0, sizeof(game_engine_globals));
	game_engine_globals.mode = _game_engine_mode_active;

	if (variant && variant->game_engine_index)
	{
		global_variant = *variant;
		game_engine_variant_cleanup(&global_variant);
		game_engine = game_engines[variant->game_engine_index];
	}
}

boolean multiple_teams_alive(void)
{
	boolean result = FALSE;

	if (players_in_game() <= 1)
	{
		return TRUE;
	}
	else
	{
		long team_index = NONE;
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);

		while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
		{
			boolean player_active;

			if (player->quit_out_of_game)
			{
				player_active = FALSE;
			}
			else
			{
				player_active = player->unit_index != NONE || (!game_engine_player_is_odd_man_out(iterator.index) && !game_engine_player_is_out_of_lives(iterator.index));
			}

			if (player_active)
			{
				match_assert(THIS_FILE, 445, player->team_index != NONE);

				if (player->team_index != team_index)
				{
					if (team_index == NONE)
					{
						team_index = player->team_index;
					}
					else
					{
						result = TRUE;
						break;
					}
				}
			}
		}
	}

	return result;
}

boolean team_has_players(long team_index)
{
	boolean result = FALSE;

	if (players_in_game() <= 1)
	{
		result = TRUE;
	}
	else
	{
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);

		while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
		{
			boolean player_active;

			if (player->quit_out_of_game)
			{
				player_active = FALSE;
			}
			else
			{
				player_active = player->unit_index != NONE || (!game_engine_player_is_odd_man_out(iterator.index) && !game_engine_player_is_out_of_lives(iterator.index));
			}

			if (player_active)
			{
				match_assert(THIS_FILE, 502, player->team_index != NONE);

				if (player->team_index == team_index)
				{
					result = TRUE;
				}

				break;
			}
		}
	}

	return result;
}

boolean game_engine_should_end_game(void)
{
	boolean result = FALSE;

	if (game_engine && !multiple_teams_alive())
	{
		result = TRUE;
	}

	return result;
}

static long adjust_score_for_ranking(long player_index, long score)
{
	struct player_datum *player;
	long flags = 0;

	match_assert(THIS_FILE, 668, player_index!=NONE);
	player = player_get(player_index);

	if (score < -1000)
	{
		score = -1000;
	}

	score += 1000;

	if (player->statistics.deaths < game_engine_get_variant()->universal_variant.lives)
	{
		flags |= FLAG(30);
	}

	if (!player->quit_out_of_game)
	{
		flags |= FLAG(29);
	}

	return score | flags;
}

long populate_statistic_buffer(struct statistic_buffer *statistic_buffer, long statistic, boolean inverse)
{
	long player_count = 0;
	boolean invert_rating = statistic == _postgame_statistic_deaths ? !inverse : inverse;
	struct data_iterator iterator;
	long buffer_index;

	data_iterator_new(&iterator, player_data);

	while (data_iterator_next(&iterator))
	{
		match_assert(THIS_FILE, 711, player_count < MULTIPLAYER_MAXIMUM_PLAYERS);

		if (player_count < MULTIPLAYER_MAXIMUM_PLAYERS)
		{
			statistic_buffer[player_count].player_index = iterator.index;
			player_count++;
		}
	}

	for (buffer_index = 0; buffer_index < player_count; buffer_index++)
	{
		long player_index = statistic_buffer[buffer_index].player_index;
		struct player_datum *player = player_get(player_index);

		switch (statistic)
		{
		case _postgame_statistic_ranking:
			statistic_buffer[buffer_index].custom = 0;

			if (game_engine->get_score)
			{
				statistic_buffer[buffer_index].custom = adjust_score_for_ranking(player_index, game_engine->get_score(player_index, _get_score_individual));
			}

			statistic_buffer[buffer_index].kills = player->statistics.kills[0];
			statistic_buffer[buffer_index].assists = player->statistics.assists[0];
			statistic_buffer[buffer_index].deaths = player->statistics.deaths;
			break;

		case _postgame_statistic_custom:
			statistic_buffer[buffer_index].score = 0;

			if (game_engine->get_score)
			{
				statistic_buffer[buffer_index].score = adjust_score_for_ranking(player_index, game_engine->get_score(player_index, _get_score_individual));
			}

			break;

		case _postgame_statistic_kills:
			statistic_buffer[buffer_index].score = player->statistics.kills[0];
			break;

		case _postgame_statistic_assists:
			statistic_buffer[buffer_index].score = player->statistics.assists[0];
			break;

		case _postgame_statistic_deaths:
			statistic_buffer[buffer_index].score = player->statistics.deaths;
			break;

		default:
			match_unreachable(THIS_FILE, 764);
			break;
		}

		if (invert_rating)
		{
			statistic_buffer[buffer_index].score = -statistic_buffer[buffer_index].score;
		}
	}

	if (statistic == _postgame_statistic_ranking)
	{
		qsort(statistic_buffer, player_count, sizeof(*statistic_buffer), sort_statistic_buffer_ranking);
	}
	else
	{
		qsort(statistic_buffer, player_count, sizeof(*statistic_buffer), sort_statistic_buffer);
	}

	{
		long place;

		for (place = 0; place < player_count; place++)
		{
			if (place && !sort_statistic_buffer_ranking(&statistic_buffer[place - 1], &statistic_buffer[place]))
			{
				statistic_buffer[place - 1].place |= STATISTIC_BUFFER_PLACE_TIED_FLAG;
				statistic_buffer[place].place = statistic_buffer[place - 1].place;
			}
			else
			{
				statistic_buffer[place].place = place;
			}
		}
	}

	return player_count;
}

static struct statistic_buffer game_engine_get_player_place(long player_index)
{
	struct statistic_buffer statistic_buffer[MULTIPLAYER_MAXIMUM_PLAYERS];
	long place = 0;

	populate_statistic_buffer(statistic_buffer, _postgame_statistic_ranking, FALSE);

	while (statistic_buffer[place].player_index != player_index)
	{
		place++;
		match_assert(THIS_FILE, 857, place<MULTIPLAYER_MAXIMUM_PLAYERS);
	}

	return statistic_buffer[place];
}

long postgame_statistic_get_rating(long player_index, long statistic, boolean inverse)
{
	struct statistic_buffer statistic_buffer[MULTIPLAYER_MAXIMUM_PLAYERS];
	long player_count = populate_statistic_buffer(statistic_buffer, statistic, inverse);
	long rating = 0;

	if (statistic_buffer[0].player_index != player_index)
	{
		long place;

		for (place = 1; place < player_count; place++)
		{
			if (statistic_buffer[place - 1].score != statistic_buffer[place].score)
			{
				rating++;
			}

			if (statistic_buffer[place].player_index == player_index)
			{
				break;
			}
		}
	}

	return rating;
}

static long select_players_to_display(long player_index, struct statistic_buffer *out_statistic_buffer, long statistic, long maximum_count)
{
	struct statistic_buffer statistic_buffer[MULTIPLAYER_MAXIMUM_PLAYERS];
	boolean inverse = FALSE;
	long player_count = populate_statistic_buffer(statistic_buffer, statistic, inverse);
	boolean debug = rasterizer_debug_options.pad3 == 'E';
	long local_player_count = 0;
	long index;

	if (debug)
	{
		terminal_printf(global_real_argb_white, "player_count=%d, maxcount=%d", player_count, maximum_count);
	}

	for (index = 0; index < player_count; index++)
	{
		struct player_datum *player = player_get(statistic_buffer[index].player_index);

		if (player->local_player_index != NONE)
		{
			local_player_count++;
		}
	}

	if (player_count > maximum_count)
	{
		struct statistic_buffer outside_range[4];
		long outside_local_player_count = 0;

		for (index = maximum_count; index < player_count; index++)
		{
			struct player_datum *player = player_get(statistic_buffer[index].player_index);

			if (player && player->local_player_index != NONE)
			{
				if (debug)
				{
					terminal_printf(global_real_argb_white, "found local player");
				}

				outside_range[outside_local_player_count] = statistic_buffer[index];
				outside_local_player_count++;
			}
		}

		{
			long outside_index;

			for (outside_index = 0; outside_index < outside_local_player_count; outside_index++)
			{
				long buffer_index;

				for (buffer_index = maximum_count - 1; buffer_index >= 0; buffer_index--)
				{
					struct player_datum *player = player_get(statistic_buffer[buffer_index].player_index);

					if (player->local_player_index == NONE)
					{
						csmemmove(&statistic_buffer[buffer_index], &statistic_buffer[buffer_index + 1], (byte *)&statistic_buffer[maximum_count] - (byte *)&statistic_buffer[buffer_index + 1]);
						statistic_buffer[maximum_count - 1] = outside_range[outside_index];
						break;
					}
				}
			}
		}
	}

	csmemcpy(out_statistic_buffer, statistic_buffer, sizeof(*statistic_buffer) * MIN(maximum_count, player_count));

	return MIN(maximum_count, player_count);
}

static long find_closest_player_index(long player_index)
{
	struct player_datum *player = player_get(player_index);
	long result = NONE;

	if (player->local_player_index != NONE && player_control_get_autoaim_level(player->local_player_index) > 0.0f)
	{
		result = player_control_get_target_object_index(player->local_player_index);
	}

	if (result == NONE)
	{
		real_point3d position;
		real_vector3d direction;
		long object_indices[32];
		long object_count;
		long index;

		unit_get_camera_position(player->unit_index, &position);
		player_control_get_facing_direction(player->local_player_index, &direction);
		object_count = find_objects_from_point_vector(&position, &direction, find_closest_player_callback, &player_index, NUMBEROF(object_indices), object_indices);

		for (index = 0; index < object_count; index++)
		{
			long object_index = object_indices[index];
			struct unit_datum *unit = unit_get(object_index);
			real distance_squared;

			distance_squared = distance_squared3d(&position, &unit->object.position);

			if (unit->unit.active_camouflage < 1.0f || player->multiplayer.player_display_index == player_index_from_unit_index(object_index))
			{
				real_point3d target_position;
				real_vector3d target_direction;
				real target_distance;
				real target_angle;

				if (autoaim_compute_target(object_indices[index], &position, &direction, player->unit_index, &target_position, &target_direction, &target_distance, &target_angle) &&
					fabs(target_angle) < 0.13083334f && distance_squared < 400.0f && distance_squared < 900.0f)
				{
					result = object_indices[index];
				}
			}
		}
	}

	if (result != NONE)
	{
		result = player_index_from_unit_index(result);
	}

	return result;
}

static void internal_rasterize_target_name(long player_index)
{
	struct player_datum *player = player_get(player_index);
	long new_player_index = NONE;
	long maximum_display_count = 15;
	long display_fade_count = 10;

	if (player->local_player_index != NONE && player->unit_index != NONE)
	{
		new_player_index = find_closest_player_index(player_index);

		if (new_player_index == player_index)
		{
			new_player_index = NONE;
		}
	}

	if (player->multiplayer.player_display_index != new_player_index)
	{
		if (player->multiplayer.player_display_count > 0)
		{
			player->multiplayer.player_display_count--;
		}

		if (!player->multiplayer.player_display_count)
		{
			player->multiplayer.player_display_index = new_player_index;
		}
	}
	else if (player->multiplayer.player_display_count < maximum_display_count)
	{
		player->multiplayer.player_display_count++;
	}

	if (player->multiplayer.player_display_index != NONE)
	{
		struct player_datum *target_player = player_get(player->multiplayer.player_display_index);
		unsigned short buffer[MAXIMUM_PLAYER_NAME_LENGTH] = L"";
		long display_count = MIN(display_fade_count, player->multiplayer.player_display_count);
		real alpha;

		ustrncpy(buffer, target_player->name, NUMBEROF(buffer) - 1);
		buffer[NUMBEROF(buffer) - 1] = 0;
		alpha = linear_to_non_linear_alpha(display_count / (real)display_fade_count);
		alpha *= 0.5f;
		game_engine_rasterize_message(buffer, alpha);
	}
}

static boolean internal_rasterize_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size)
{
	boolean result = TRUE;
	struct player_datum *player = player_get(player_index);
	long score = 0;
	struct player_datum *message_player;

	if (game_engine_test_flag(_game_engine_show_kills_with_score_bit))
	{
		switch (message)
		{
		case game_engine_message_multi_kill:
			message = game_engine_message_multi_kill_with_score;
			break;

		case game_engine_message_triple_kill:
			message = game_engine_message_triple_kill_with_score;
			break;

		case game_engine_message_double_kill:
			message = game_engine_message_double_kill_with_score;
			break;

		case game_engine_message_ten_kills_in_a_row:
			message = game_engine_message_ten_kills_in_a_row_with_score;
			break;

		case game_engine_message_five_kills_in_row:
			message = game_engine_message_five_kills_in_row_with_score;
			break;

		case game_engine_message_killed_enemy:
			message = game_engine_message_killed_enemy_with_score;
			break;
		}

		switch (message)
		{
		case game_engine_message_multi_kill_with_score:
		case game_engine_message_triple_kill_with_score:
		case game_engine_message_double_kill_with_score:
		case game_engine_message_ten_kills_in_a_row_with_score:
		case game_engine_message_five_kills_in_row_with_score:
		case game_engine_message_killed_enemy_with_score:
			score = game_engine->get_score(player_index, _get_score_team);
			break;
		}
	}

	switch (message)
	{
	case game_engine_message_welcome:
		usnprintf(buffer, buffer_size, L"Welcome %s", player->name);
		break;

	case game_engine_message_killed_by_unknown:
		usnprintf(buffer, buffer_size, L"%s died", player->name);
		break;

	case game_engine_message_killed_by_biped:
		usnprintf(buffer, buffer_size, L"%s was killed by the guardians", player->name);
		break;

	case game_engine_message_killed_by_vehicle:
		usnprintf(buffer, buffer_size, L"%s was killed by a vehicle", player->name);
		break;

	case game_engine_message_killed_by_player:
		message_player = player_get(message_data);
		usnprintf(buffer, buffer_size, L"%s was killed by %s", player->name, message_player->name);
		break;

	case game_engine_message_killed_by_friendly_fire:
		message_player = player_get(message_data);
		usnprintf(buffer, buffer_size, L"%s was betrayed by %s", player->name, message_player->name);
		break;

	case game_engine_message_quit:
		message_player = player_get(message_data);
		usnprintf(buffer, buffer_size, L"%s quit", message_player->name);
		break;

	case game_engine_message_killed_by_self:
		message_player = player_get(message_data);
		usnprintf(buffer, buffer_size, L"%s committed suicide", player->name);
		break;

	case game_engine_message_killed_friendly:
		message_player = player_get(message_data);
		usnprintf(buffer, buffer_size, L"You betrayed %s", message_player->name);
		break;

	case game_engine_message_multi_kill:
		usnprintf(buffer, buffer_size, L"Killtacular!");
		game_engine_play_multiplayer_sound(_multiplayer_sound_killtacular_kill);
		break;

	case game_engine_message_triple_kill:
		usnprintf(buffer, buffer_size, L"Triple Kill!");
		game_engine_play_multiplayer_sound(_multiplayer_sound_triple_kill);
		break;

	case game_engine_message_double_kill:
		usnprintf(buffer, buffer_size, L"Double Kill!");
		game_engine_play_multiplayer_sound(_multiplayer_sound_double_kill);
		break;

	case game_engine_message_ten_kills_in_a_row:
		usnprintf(buffer, buffer_size, L"Running Riot!");
		game_engine_play_multiplayer_sound(_multiplayer_sound_running_riot);
		break;

	case game_engine_message_five_kills_in_row:
		usnprintf(buffer, buffer_size, L"You are on a killing spree!");
		game_engine_play_multiplayer_sound(_multiplayer_sound_killing_spree);
		break;

	case game_engine_message_killed_enemy:
		message_player = player_get(message_data);
		usnprintf(buffer, buffer_size, L"You killed %s", message_player->name);
		break;

	case game_engine_message_multi_kill_with_score:
		usnprintf(buffer, buffer_size, L"Killtacular! (%d)", score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_killtacular_kill);
		break;

	case game_engine_message_triple_kill_with_score:
		usnprintf(buffer, buffer_size, L"Triple Kill! (%d)", score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_triple_kill);
		break;

	case game_engine_message_double_kill_with_score:
		usnprintf(buffer, buffer_size, L"Double Kill! (%d)", score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_double_kill);
		break;

	case game_engine_message_ten_kills_in_a_row_with_score:
		usnprintf(buffer, buffer_size, L"Running Riot! (%d)", score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_running_riot);
		break;

	case game_engine_message_five_kills_in_row_with_score:
		usnprintf(buffer, buffer_size, L"You are on a killing spree! (%d)", score);
		game_engine_play_multiplayer_sound(_multiplayer_sound_killing_spree);
		break;

	case game_engine_message_killed_enemy_with_score:
		message_player = player_get(message_data);
		usnprintf(buffer, buffer_size, L"You killed %s (%d)", message_player->name, score);
		break;

	case game_engine_message_odd_man_out:
		usnprintf(buffer, buffer_size, L"You are the odd man out");
		break;

	case game_engine_message_out_of_lives:
		usnprintf(buffer, buffer_size, L"You are out of lives");
		break;

	case game_engine_message_respawn_timer:
		usnprintf(buffer, buffer_size, L"Rejoin in %d", message_data);
		break;

	case game_engine_message_waiting_for_space_to_clear:
		usnprintf(buffer, buffer_size, L"Waiting for space to clear");
		break;

	case game_engine_message_player_quit_self:
		usnprintf(buffer, buffer_size, L"You quit out of the game");
		break;

	case game_engine_message_press_back_for_score:
		usnprintf(buffer, buffer_size, L"Hold BACK for score");
		break;

	default:
		result = FALSE;
		break;
	}

	buffer[buffer_size - 1] = 0;

	return result;
}

static long random_item(long item_collection_index)
{
	long result = NONE;
	struct item_collection_definition *collection_definition = item_collection_definition_get(item_collection_index);
	long item_count = collection_definition->permutations.count;
	long remaining = random_range(0, (short)item_collection_get_total(collection_definition));
	struct item_permutation_definition *item_permutations = (struct item_permutation_definition *)collection_definition->permutations.address;
	long index;

	for (index = 0; index < item_count; index++)
	{
		remaining = (long)(remaining - item_permutations[index].weight);

		if (remaining < 0)
		{
			result = item_permutations[index].item.index;
			break;
		}
	}

	return result;
}

static long game_engine_get_type(void)
{
	long type = NONE;

	if (game_engine_running())
	{
		type = game_engine->type;
	}

	return type;
}

static boolean match_game_type(long game_engine_type, long count, short const *game_type)
{
	boolean result;
	long game_type_index;

	if (game_engine_running())
	{
		result = FALSE;

		for (game_type_index = 0; game_type_index < count; game_type_index++)
		{
			result |= game_type[game_type_index] == game_engine_type;

			if (game_type[game_type_index] == _netgame_equipment_type_all_games)
			{
				result |= TRUE;
			}
			else if (game_type[game_type_index] == _netgame_equipment_type_all_but_ctf)
			{
				result |= game_engine_type != _game_engine_ctf;
			}
			else if (game_type[game_type_index] == _netgame_equipment_type_all_but_ctf_and_race)
			{
				result |= game_engine_type != _game_engine_ctf && game_engine_type != _game_engine_race;
			}
		}
	}
	else
	{
		result = TRUE;

		for (game_type_index = 0; game_type_index < count; game_type_index++)
		{
			result &= game_type[game_type_index] == _game_engine_none;
		}
	}

	return result;
}

static void game_engine_update_item_spawn(void)
{
	struct scenario *scenario = global_scenario_get();
	short netgame_equipment_index;

	for (netgame_equipment_index = 0; netgame_equipment_index < scenario->netgame_equipment.count; netgame_equipment_index++)
	{
		struct scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_equipment, netgame_equipment_index, struct scenario_netgame_equipment);

		if (match_game_type(game_engine_get_type(), NUMBEROF(equipment->game_type), equipment->game_type))
		{
			long spawn_ticks = 30 * TICKS_PER_SECOND;

			if (equipment->spawn_time)
			{
				spawn_ticks = equipment->spawn_time * TICKS_PER_SECOND;
			}
			else if (equipment->item_collection.index != NONE)
			{
				struct item_collection_definition *item_collection = item_collection_definition_get(equipment->item_collection.index);

				if (item_collection->spawn_time)
				{
					spawn_ticks = item_collection->spawn_time * TICKS_PER_SECOND;
				}
			}

			if (game_time_get() % spawn_ticks == 0)
			{
				long item_definition_index = random_item(equipment->item_collection.index);
				struct object_placement_data placement_data;
				long item_index;

				object_placement_data_new(&placement_data, item_definition_index, NONE);
				placement_data.position = equipment->position;
				item_index = object_new(&placement_data);

				if (item_index != NONE)
				{
					struct item_datum *item = item_get(item_index);

					object_set_garbage(item_index, FALSE);

					if (TEST_FLAG(equipment->flags, _netgame_equipment_float_bit))
					{
						SET_FLAG(item->object.flags, _object_at_rest_bit, TRUE);
					}

					item->item.last_owned_time += spawn_ticks - 30 * TICKS_PER_SECOND;
				}
			}
		}
	}
}

static void game_engine_update_player_no_shield(long player_index)
{
	if (!game_engine_has_shield(player_index))
	{
		struct player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(player->unit_index);

			unit->object.shield_vitality = 0.0f;
			unit->object.maximum_shield_vitality = 0.0f;
		}
	}
}

void game_engine_update_player_always_invis(long player_index)
{
	if (game_engine_running())
	{
		if (TEST_FLAG(global_variant.universal_variant.flags, _always_invisible_bit) || game_engine_test_trait(player_index, _game_trait_invisible))
		{
			struct player_datum *player = player_get(player_index);

			if (player->unit_index != NONE)
			{
				player_handle_powerup_minor(player_index, _player_powerup_active_camouflage, 15);
			}
		}
	}
}

void game_engine_update_non_deterministic(real seconds_elapsed)
{
	if (game_engine)
	{
		switch (game_engine_globals.mode)
		{
		case _game_engine_mode_postgame_rasterize:
			rumble_clear_all_now();
			game_engine_globals.post_game_options_fade += seconds_elapsed;

			if (game_engine_globals.post_game_options_fade > 1.0f)
			{
				game_engine_globals.post_game_options_fade = 1.0f;
			}

			if (test_any_gamepad_button(_gamepad_analog_button_a) || test_any_gamepad_button(_gamepad_binary_button_start))
			{
				if (global_network_game_server_get())
				{
					network_game_server_reset_to_pregame(global_network_game_server_get());
				}
			}
			else if (test_any_gamepad_button(_gamepad_analog_button_b) || test_any_gamepad_button(_gamepad_binary_button_back))
			{
				network_game_abort();
			}

			break;

		case _game_engine_mode_postgame_rasterize_delay:
			rumble_clear_all_now();
			game_engine_globals.game_ending_timer -= seconds_elapsed;

			if (game_engine_globals.game_ending_timer <= 0.0f)
			{
				game_engine_globals.mode = _game_engine_mode_postgame_rasterize;
			}

			break;
		}
	}
}

static boolean multiplayer_message_internal(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size)
{
	boolean result = FALSE;

	if (game_engine->display_score)
	{
		result = game_engine->display_score(player_index, message, message_data, buffer, buffer_size);
	}

	if (!result)
	{
		result = internal_rasterize_score(player_index, message, message_data, buffer, buffer_size);
	}

	return result;
}

static void multiplayer_message(long player_index, long message, long message_data)
{
	struct player_datum *player = player_get(player_index);

	if (player->local_player_index != NONE)
	{
		unsigned short buffer[1024];
		long buffer_length = NUMBEROF(buffer);
		boolean success = multiplayer_message_internal(player_index, message, message_data, buffer, buffer_length);

		if (success)
		{
			buffer[buffer_length - 1] = 0;
			hud_print_message(player->local_player_index, buffer);
		}
	}
}

static void game_show_score_one_player(long player_index, long message, long message_data)
{
	if (message != NONE)
	{
		multiplayer_message(player_index, message, message_data);
	}
}

void game_show_score_team(long team_index, long message)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (player->team_index == team_index)
		{
			game_show_score_one_player(iterator.index, message, NONE);
		}
	}
}

void game_show_score_you_ally_enemy(long player_index, long you_message, long ally_message, long enemy_message, long message_data)
{
	struct player_datum *player = player_get(player_index);
	struct data_iterator iterator;
	struct player_datum *other_player;

	match_assert(THIS_FILE, 2712, NONE != player_index);

	data_iterator_new(&iterator, player_data);

	while ((other_player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (iterator.index == player_index)
		{
			game_show_score_one_player(iterator.index, you_message, message_data);
		}
		else if (game_team_is_enemy((short)player->team_index, (short)other_player->team_index))
		{
			game_show_score_one_player(iterator.index, enemy_message, message_data);
		}
		else
		{
			game_show_score_one_player(iterator.index, ally_message, message_data);
		}
	}
}

void game_show_score_extended(long player_index, long message, long message_data)
{
	if (player_index != NONE)
	{
		game_show_score_one_player(player_index, message, message_data);
	}
	else
	{
		struct data_iterator iterator;

		data_iterator_new(&iterator, player_data);

		while (data_iterator_next(&iterator))
		{
			game_show_score_one_player(iterator.index, message, message_data);
		}
	}
}

void game_show_score(long player_index, long message)
{
	game_show_score_extended(player_index, message, NONE);
}

long find_netgame_flags(real_point3d const *position, real minimum_distance, real maximum_distance, short type, short team_index, long maximum_count, long *flag_indices)
{
	real minimum_distance_squared = minimum_distance * minimum_distance;
	long count = 0;
	struct scenario *scenario = global_scenario_get();
	short flag_index;

	for (flag_index = 0; flag_index < scenario->netgame_flags.count; flag_index++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, struct scenario_netgame_flag);

		if (type != NONE && type != flag->type)
		{
			continue;
		}

		if (team_index != NONE && team_index != flag->team_index)
		{
			continue;
		}

		if (position && minimum_distance >= 0.0f && distance_squared3d(&flag->position, position) > minimum_distance_squared)
		{
			continue;
		}

		if (position && maximum_distance > 0.0f && fabs(flag->position.z - position->z) > maximum_distance)
		{
			continue;
		}

		if (count < maximum_count)
		{
			flag_indices[count] = flag_index;
			count++;
		}
	}

	return count;
}

long find_netgame_flag(real_point3d const *position, real minimum_distance, real maximum_distance, short type, short team_index)
{
	long flag_index = NONE;

	find_netgame_flags(position, minimum_distance, maximum_distance, type, team_index, 1, &flag_index);

	return flag_index;
}

static void handle_custom_starting_equipment(long unit_index, long *frag_count, long *plasma_count)
{
	struct scenario *scenario = global_scenario_get();
	long starting_equipment_index;

	for (starting_equipment_index = 0; starting_equipment_index < scenario->scenario_starting_equipment.count; starting_equipment_index++)
	{
		struct scenario_starting_equipment *starting_equipment = TAG_BLOCK_GET_ELEMENT(&scenario->scenario_starting_equipment, starting_equipment_index, struct scenario_starting_equipment);

		if (match_game_type(game_engine_get_type(), NUMBEROF(starting_equipment->game_type), starting_equipment->game_type))
		{
			boolean first = TRUE;
			long item_collection_index;

			for (item_collection_index = 0; item_collection_index < 5; item_collection_index++)
			{
				if (starting_equipment->item_collection[item_collection_index].index != NONE)
				{
					long definition_index = random_item(starting_equipment->item_collection[item_collection_index].index);
					struct object_placement_data placement_data;
					long object_index;

					object_placement_data_new(&placement_data, definition_index, NONE);
					object_index = object_new(&placement_data);

					if (object_index != NONE)
					{
						struct item_datum *item = item_get(object_index);

						if (first || !unit_has_weapon_definition_index(unit_index, item->definition_index))
						{
							unit_add_weapon_to_inventory(unit_index, object_index, first ? _unit_add_weapon_as_only_weapon : _unit_add_weapon_normally);
							first = FALSE;
						}
						else
						{
							object_delete(object_index);
						}
					}
				}
			}

			if (TEST_FLAG(starting_equipment->flags, _netgame_starting_equipment_flag_no_grenades_bit))
			{
				*frag_count = 0;
				*plasma_count = 0;
			}

			if (TEST_FLAG(starting_equipment->flags, _netgame_starting_equipment_flag_plasma_grenades_bit))
			{
				*plasma_count += *frag_count;
				*frag_count = 0;
			}

			break;
		}
	}
}

void game_engine_postspawn_player_update(long player_index)
{
	if (game_engine)
	{
		if (game_engine->postspawn_player_update)
		{
			game_engine->postspawn_player_update(player_index);
		}
		else
		{
			struct player_datum *player = player_get(player_index);
			long unit_index = player->unit_index;
			long frag_count;
			long plasma_count;
			long frag_grenade_maximum_count;
			long plasma_grenade_maximum_count;

			{
				struct game_globals_grenade *frag_grenade = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, _unit_grenade_human_fragmentation, struct game_globals_grenade);
				struct game_globals_grenade *plasma_grenade = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->grenades, _unit_grenade_covenant_plasma, struct game_globals_grenade);

				frag_grenade_maximum_count = frag_grenade->maximum_count;
				plasma_grenade_maximum_count = plasma_grenade->maximum_count;
			}

			if (TEST_FLAG(game_engine_globals.flags, _game_engine_9_or_more_players_bit))
			{
				frag_grenade_maximum_count = 1;
				plasma_grenade_maximum_count = 1;
			}
			else if (TEST_FLAG(game_engine_globals.flags, _game_engine_5_or_more_players_bit))
			{
				frag_grenade_maximum_count = 2;
				plasma_grenade_maximum_count = 2;
			}

			frag_count = frag_grenade_maximum_count;
			plasma_count = 0;

			if (!TEST_FLAG(global_variant.universal_variant.flags, _generic_starting_equipment_bit))
			{
				handle_custom_starting_equipment(unit_index, &frag_count, &plasma_count);
			}

			if (game_engine_infinite_grenades_internal())
			{
				frag_count = frag_grenade_maximum_count;
				plasma_count = plasma_grenade_maximum_count;
			}

			if (unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);

				switch (global_variant.universal_variant.weapon_set)
				{
				case 10:
					if (!game_engine_infinite_grenades_internal())
					{
						frag_count = 0;
						plasma_count = 0;
					}

					break;

				case 9:
					frag_count += plasma_count;
					plasma_count = 0;
					break;

				case 3:
					plasma_count += frag_count;
					frag_count = 0;
					break;
				}

				frag_count = MIN(frag_count, frag_grenade_maximum_count);
				plasma_count = MIN(plasma_count, plasma_grenade_maximum_count);
				unit->unit.grenade_counts[_unit_grenade_human_fragmentation] = (char)frag_count;
				unit->unit.grenade_counts[_unit_grenade_covenant_plasma] = (char)plasma_count;
			}
		}
	}
}

real game_engine_get_damage_multiplier(long attacker_player_index, long defender_player_index)
{
	real multiplier = 1.0f;

	if (game_engine)
	{
		multiplier = 1.0f / PIN(global_variant.universal_variant.health, 0.25f, 4.0f);
	}

	if (attacker_player_index != NONE && defender_player_index != NONE && game_engine)
	{
		if (game_engine_test_trait(attacker_player_index, _game_trait_extra_damage))
		{
			multiplier *= 1.5f;
		}

		if (game_engine_test_trait(defender_player_index, _game_trait_damage_resistant))
		{
			multiplier *= 0.5f;
		}
	}

	return multiplier;
}

static void game_engine_update_teleporter(long player_index)
{
	static long blocked_message_delay = 0;
	static short fade_function = 0;
	static short screen_flash_type = 6;
	static real max_intensity = 1.0f;
	static real alpha = 0.5f;
	static real red = 0.35f;
	static real green = 1.0f;
	static real blue = 0.35f;
	static real duration = 1.0f;

	struct scenario *scenario = global_scenario_get();
	struct player_datum *player = player_get(player_index);
	real teleport_radius = 0.5f;
	real reset_radius = 1.0f;
	struct unit_datum *unit;
	long source_flag_index;

	if (player->unit_index == NONE)
	{
		return;
	}

	unit = unit_get(player->unit_index);

	if (player->multiplayer.teleporter_index != NONE)
	{
		struct scenario_netgame_flag *teleporter_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, player->multiplayer.teleporter_index, struct scenario_netgame_flag);

		if (distance_squared3d(&teleporter_flag->position, &unit->object.position) > reset_radius * reset_radius)
		{
			player->multiplayer.teleporter_index = NONE;
		}
	}

	source_flag_index = find_netgame_flag(&unit->object.position, teleport_radius, 0.0f, _netgame_flag_teleporter_source, NONE);

	if (source_flag_index != NONE && source_flag_index != player->multiplayer.teleporter_index)
	{
		struct scenario_netgame_flag *source_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, source_flag_index, struct scenario_netgame_flag);
		long target_flag_index = find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_teleporter_target, source_flag->team_index);

		if (target_flag_index != NONE)
		{
			struct scenario_netgame_flag *target_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, target_flag_index, struct scenario_netgame_flag);
			struct unit_datum *unit = unit_get(player->unit_index);
			real_vector3d forward = unit->object.forward;
			real angle;

			{
				struct player_datum *player = player_get(player_index);
				real our_width;
				real our_height;
				real_point3d our_position;
				struct collision_feature_list features;

				biped_get_physics_pill(player->unit_index, &our_position, &our_height, &our_width);
				our_position = target_flag->position;

				if (collision_get_features_in_sphere(0x200380, &our_position, 2.0f * our_width + our_height, our_height, our_width, NONE, &features))
				{
					struct collision_plane collision;

					if (collision_features_test_point(&features, &our_position, &collision))
					{
						if (collision.object_index != NONE)
						{
							struct object_datum *object = object_get(collision.object_index);

							if (TEST_FLAG(_object_mask_unit, object->object.type))
							{
								struct unit_datum *blocking_unit = unit_get(collision.object_index);

								if (blocking_unit->unit.player_index != NONE)
								{
									struct player_datum *blocking_player = player_get(blocking_unit->unit.player_index);

									blocking_player->is_blocking_teleporter = TRUE;
									blocking_player->telefrag_timeout++;
								}
							}
						}

						if (blocked_message_delay > 0)
						{
							blocked_message_delay--;
						}
						else
						{
							blocked_message_delay = 4 * TICKS_PER_SECOND;
							hud_print_message(unit_get_local_player_index(player->unit_index), L"Teleporter is blocked");
						}

						return;
					}
				}
			}

			if (player->local_player_index != NONE)
			{
				game_engine_play_multiplayer_sound(_multiplayer_sound_teleporter_activate);
			}

			if (player->local_player_index != NONE)
			{
				struct screen_flash_definition screen_flash = { 0 };

				screen_flash.fade_function = fade_function;
				screen_flash.type = screen_flash_type;
				screen_flash.priority = 2;
				screen_flash.duration = duration;
				screen_flash.max_intensity = max_intensity;
				screen_flash.zero_scale_factor = 0.0f;
				screen_flash.screen_flash_color.alpha = alpha;
				screen_flash.screen_flash_color.red = red;
				screen_flash.screen_flash_color.green = green;
				screen_flash.screen_flash_color.blue = blue;
				player_effect_screen_flash(player_index, &screen_flash, 1.0f);
			}

			angle = arctangent(forward.j, forward.i) + target_flag->facing - source_flag->facing;
			forward.i = cosine(angle);
			forward.j = sine(angle);
			normalize3d(&forward);
			object_set_position(player->unit_index, &target_flag->position, &forward, NULL);

			if (player->local_player_index != NONE)
			{
				player_control_set_facing(player->local_player_index, &forward);
			}

			player->multiplayer.teleporter_index = find_netgame_flag(&unit->object.position, reset_radius, 0.0f, _netgame_flag_teleporter_source, NONE);
		}
		else
		{
			console_printf(FALSE, "failed to teleport %d", source_flag->team_index);
		}
	}
}

real game_engine_get_distance_rating_for_spawn(long player_index, struct scenario_player *starting_location)
{
	boolean teams = game_engine_running() ? global_variant.universal_variant.teams : FALSE;
	struct player_datum *player_to_spawn = player_get(player_index);
	real rating = 1.0f;
	real minimum_distance = 0.25f;
	real near_distance = 1.0f;
	real enemy_minimum_distance = 2.0f;
	real enemy_maximum_distance = 5.0f;
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (player->unit_index != NONE)
		{
			real_point3d player_position;
			real distance;

			object_get_origin(player->unit_index, &player_position);
			distance = distance3d(&player_position, &starting_location->position);

			if (teams && player->team_index == player_to_spawn->team_index && distance > minimum_distance)
			{
				continue;
			}

			if (distance < minimum_distance)
			{
				rating = 0.0f;
			}
			else if (distance < near_distance)
			{
				rating *= 0.1f;
			}

			if (player->team_index != player_to_spawn->team_index)
			{
				if (distance < enemy_minimum_distance)
				{
					rating = 0.0f;
				}
				else if (!(distance > enemy_maximum_distance))
				{
					rating *= (distance - enemy_minimum_distance) / (enemy_maximum_distance - enemy_minimum_distance);
				}
			}
		}
	}

	return rating;
}

static real game_engine_get_friendly_bonus(long player_index, struct scenario_player *starting_location)
{
	struct player_datum *player_to_spawn = player_get(player_index);
	real rating = 1.0f;
	real friendly_count = 0.0f;
	struct data_iterator iterator;
	struct player_datum *other_player;

	data_iterator_new(&iterator, player_data);

	while ((other_player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (player_to_spawn->team_index == other_player->team_index && other_player->unit_index != NONE)
		{
			real minimum_distance = 1.0f;
			real maximum_distance = 6.0f;
			real_point3d player_position;
			real distance;

			object_get_origin(other_player->unit_index, &player_position);
			distance = distance3d(&player_position, &starting_location->position);

			if (distance >= minimum_distance && distance <= maximum_distance)
			{
				real bonus = 1.0f - (distance - minimum_distance) / (maximum_distance - minimum_distance);

				bonus = (real)pow(bonus, 0.6f);
				friendly_count += bonus;
			}
		}
	}

	friendly_count = MIN(friendly_count, 3.0f);
	friendly_count *= 3.0f;
	friendly_count += 1.0f;
	rating *= friendly_count;

	return rating;
}

static real default_starting_location_rate_function(long player_index, struct scenario_player *starting_location)
{
	struct player_datum *player_to_spawn = player_get(player_index);
	real rating = 1.0f;

	if (game_engine_running() && game_engine_test_flag(0) && player_to_spawn->team_index != starting_location->team_index)
	{
		rating = 0.0f;
	}
	else
	{
		rating *= game_engine_get_distance_rating_for_spawn(player_index, starting_location);
	}

	if (game_engine_running() && rating > 0.0f && game_engine_has_teams())
	{
		rating *= game_engine_get_friendly_bonus(player_index, starting_location);
	}

	if (game_engine_running() && game_engine->starting_location_rating)
	{
		rating *= game_engine->starting_location_rating(player_index, starting_location);
	}

	return rating;
}

real game_engine_get_starting_location_rating(long player_index, struct scenario_player *starting_location)
{
	if (!match_game_type(game_engine_get_type(), NUMBEROF(starting_location->game_type), starting_location->game_type))
	{
		return 0.0f;
	}

	if (nearby_vehicle(player_index, starting_location))
	{
		return 0.0f;
	}

	return default_starting_location_rate_function(player_index, starting_location);
}

struct game_variant game_engine_get_variant_by_name(char const *name)
{
	struct game_variant variant;

	csmemset(&variant, 0, sizeof(variant));

	if (!csstrcmp(name, "race"))
	{
		variant = build_game_variant_race();
	}
	else if (!csstrcmp(name, "team_race"))
	{
		variant = build_game_variant_team_race();
	}
	else if (!csstrcmp(name, "rally"))
	{
		variant = build_game_variant_rally();
	}
	else if (!csstrcmp(name, "slayer"))
	{
		variant = build_game_variant_slayer();
	}
	else if (!csstrcmp(name, "team_slayer"))
	{
		variant = build_game_variant_team_slayer();
	}
	else if (!csstrcmp(name, "elimination"))
	{
		variant = build_game_variant_elimination();
	}
	else if (!csstrcmp(name, "stalker"))
	{
		variant = build_game_variant_stalker();
	}
	else if (!csstrcmp(name, "team_oddball"))
	{
		variant = build_game_variant_team_oddball();
	}
	else if (!csstrcmp(name, "accumulation"))
	{
		variant = build_game_variant_accumulation();
	}
	else if (!csstrcmp(name, "oddball"))
	{
		variant = build_game_variant_oddball();
	}
	else if (!csstrcmp(name, "ctf"))
	{
		variant = build_game_variant_ctf();
	}
	else if (!csstrcmp(name, "ironctf"))
	{
		variant = build_game_variant_iron_ctf();
	}
	else if (!csstrcmp(name, "king"))
	{
		variant = build_game_variant_king();
	}
	else if (!csstrcmp(name, "team_king"))
	{
		variant = build_game_variant_team_king();
	}

	return variant;
}

long game_engine_remap_equipment(long definition_index)
{
	struct equipment_definition *equipment_definition = definition_index == NONE ? NULL : equipment_definition_get(definition_index);
	long list_index = weapon_definition_index_to_list_index(definition_index);
	long result = definition_index;

	if (list_index != 12 && list_index != 13)
	{
		if (equipment_definition)
		{
			if (equipment_definition->equipment.powerup_type == 2)
			{
				if (TEST_FLAG(global_variant.universal_variant.flags, _no_shields_bit))
				{
					result = NONE;
				}
			}
			else if (equipment_definition->equipment.powerup_type == 3)
			{
				if (TEST_FLAG(global_variant.universal_variant.flags, _always_invisible_bit))
				{
					result = NONE;
				}
			}
		}
	}
	else
	{
		switch (global_variant.universal_variant.weapon_set)
		{
		case 10:
			list_index = NONE;
			break;

		case 9:
			list_index = 12;
			break;

		case 3:
			list_index = 13;
			break;
		}

		if (game_engine_infinite_grenades_internal())
		{
			list_index = NONE;
		}

		if (TEST_FLAG(game_engine_globals.flags, _game_engine_9_or_more_players_bit))
		{
			if (real_seed_random(get_global_random_seed_address()) > 0.3f)
			{
				list_index = NONE;
			}
		}
		else if (TEST_FLAG(game_engine_globals.flags, _game_engine_5_or_more_players_bit))
		{
			if (real_seed_random(get_global_random_seed_address()) > 0.55f)
			{
				list_index = NONE;
			}
		}

		result = list_index_to_weapon_definition_index(list_index);
	}
	return result;
}

long game_engine_remap_object_definition(long definition_index)
{
	long result = definition_index;

	if (game_engine && definition_index != NONE)
	{
		struct object_definition *definition = (struct object_definition *)tag_get('obje', definition_index);

		if (definition->object.type == _object_type_vehicle)
		{
			result = game_engine_remap_vehicle(definition_index);
		}
		else if (definition->object.type == _object_type_weapon)
		{
			result = game_engine_remap_weapon(definition_index);
		}
		else if (definition->object.type == _object_type_equipment)
		{
			result = game_engine_remap_equipment(definition_index);
		}
	}

	return result;
}

boolean game_engine_get_state_message(long player_index, unsigned short *buffer, long buffer_length)
{
	boolean result = FALSE;

	if (game_engine_running())
	{
		struct player_datum *player = player_get(player_index);

		switch (player->multiplayer.state_message)
		{
		case game_engine_message_odd_man_out:
		case game_engine_message_out_of_lives:
		case game_engine_message_respawn_timer:
		case game_engine_message_waiting_for_space_to_clear:
			player->multiplayer.state_message = NONE;
			break;
		}

		if (player->unit_index == NONE)
		{
			long message;
			long message_data = 0;

			if (player->quit_out_of_game == TRUE)
			{
				message = game_engine_message_player_quit_self;
			}
			else if (game_engine_player_is_out_of_lives(player_index))
			{
				message = game_engine_message_out_of_lives;
			}
			else if (game_engine_player_is_odd_man_out(player_index))
			{
				message = game_engine_message_odd_man_out;
			}
			else if (player->respawn_timer > 0)
			{
				message = game_engine_message_respawn_timer;
				message_data = player->respawn_timer / TICKS_PER_SECOND;
			}
			else
			{
				message = game_engine_message_waiting_for_space_to_clear;
			}

			result = multiplayer_message_internal(player_index, message, message_data, buffer, buffer_length);
		}
		else if (game_time_get() < 15 * TICKS_PER_SECOND)
		{
			result = multiplayer_message_internal(player_index, game_engine_message_press_back_for_score, NONE, buffer, buffer_length);
		}
		else if (player->multiplayer.state_message != NONE)
		{
			result = multiplayer_message_internal(player_index, player->multiplayer.state_message, player->multiplayer.state_message_data, buffer, buffer_length);
		}
	}

	return result;
}

long game_engine_did_player_win_default(long player_index)
{
	long result = 0;

	if (global_variant.universal_variant.teams)
	{
		long team0_score = game_engine_get_team_score(0);
		long team1_score = game_engine_get_team_score(1);
		struct player_datum *player = player_get(player_index);
		long winning_team;

		if (multiple_teams_alive())
		{
			winning_team = team0_score == team1_score ? NONE : team0_score <= team1_score;
		}
		else
		{
			winning_team = !team_has_players(0);
		}

		if (winning_team != NONE)
		{
			result = player->team_index == winning_team;
		}
		else
		{
			result = NONE;
		}
	}
	else
	{
		struct statistic_buffer place = game_engine_get_player_place(player_index);

		if (is_place_tied(&place) && place_get_position(&place) == 0)
		{
			result = NONE;
		}
		else if (place_get_position(&place) == 0)
		{
			result = 1;
		}
		else
		{
			result = 0;
		}
	}

	return result;
}

long game_engine_did_player_win(long player_index)
{
	long result = 0;

	if (game_engine_running())
	{
		if (game_engine->did_player_win)
		{
			result = game_engine->did_player_win(player_index);
		}
		else
		{
			result = game_engine_did_player_win_default(player_index);
		}
	}

	return result;
}

static long game_engine_did_team_win(long team_index)
{
	long result = 0;
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (player->team_index == team_index)
		{
			result = game_engine_did_player_win(iterator.index);
			break;
		}
	}

	return result;
}

static void netgame_flag_verify_team_exists(short type, short team_index, char const *string)
{
	long flag_index = find_netgame_flag(NULL, 0.0f, 0.0f, type, team_index);

	if (flag_index == NONE)
	{
		error(_error_silent, string, team_index);
	}
}

static void netgame_verify_spawn_points(short game_type, short team_index, short count, char const *string)
{
	short location_count = player_get_starting_location_count();
	long found_count = 0;
	short starting_location_index;

	for (starting_location_index = 0; starting_location_index < location_count; starting_location_index++)
	{
		struct scenario_player *starting_location = player_get_starting_location(starting_location_index);

		if (match_game_type(game_type, NUMBEROF(starting_location->game_type), starting_location->game_type))
		{
			found_count++;
		}
	}

	if (found_count < count)
	{
		error(_error_silent, string, found_count, count);
	}
}

static void netgame_verify_equipment(short game_type, char const *string)
{
	long count = 0;
	struct scenario *scenario = global_scenario_get();
	short netgame_equipment_index;

	for (netgame_equipment_index = 0; netgame_equipment_index < scenario->netgame_equipment.count; netgame_equipment_index++)
	{
		struct scenario_netgame_equipment *equipment = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_equipment, netgame_equipment_index, struct scenario_netgame_equipment);

		if (match_game_type(game_type, NUMBEROF(equipment->game_type), equipment->game_type))
		{
			count++;
		}
	}

	if (!count)
	{
		error(_error_silent, string);
	}
}

static void game_engine_verify_current_map(void)
{
	netgame_flag_verify_team_exists(_netgame_flag_ctf_flag, 0, "NETGAME MAP FAILURE: missing ctf flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_ctf_flag, 1, "NETGAME MAP FAILURE: missing ctf flag [team %d]");
	netgame_flag_verify_no_team_duplicates(_netgame_flag_ctf_flag, "NETGAME MAP FAILURE: duplicate ctf flag [team %d]");
	netgame_flag_verify_team_range(_netgame_flag_ctf_flag, 0, 1, "NETGAME MAP FAILURE: ctf flag out of range [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_hill, 0, "NETGAME MAP FAILURE: missing hill flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_hill, 1, "NETGAME MAP FAILURE: missing hill flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_oddball_ball_spawn, 0, "NETGAME MAP FAILURE: missing oddball flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_oddball_ball_spawn, 1, "NETGAME MAP FAILURE: missing oddball flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_race_track, 0, "NETGAME MAP FAILURE: missing race flag [team %d]");
	netgame_flag_verify_team_exists(_netgame_flag_race_track, 1, "NETGAME MAP FAILURE: missing race flag [team %d]");
	netgame_flag_verify_no_team_duplicates(_netgame_flag_race_track, "NETGAME MAP FAILURE: duplicate race track flag [team %d]");
	netgame_verify_spawn_points(_game_engine_ctf, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for ctf team 0 (%d/%d)");
	netgame_verify_spawn_points(_game_engine_ctf, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for ctf team 1 (%d/%d)");
	netgame_verify_spawn_points(_game_engine_slayer, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for slayer %d/%d");
	netgame_verify_spawn_points(_game_engine_oddball, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for oddball %d/%d");
	netgame_verify_spawn_points(_game_engine_king, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for king %d/%d");
	netgame_verify_spawn_points(_game_engine_race, 0, 4, "NETGAME MAP FAILURE: failed to find enough spawn points for race %d/%d");
	netgame_verify_equipment(_game_engine_ctf, "NETGAME MAP FAILURE: failed to find any equipment for ctf");
	netgame_verify_equipment(_game_engine_slayer, "NETGAME MAP FAILURE: failed to find any equipment for slayer");
	netgame_verify_equipment(_game_engine_oddball, "NETGAME MAP FAILURE: failed to find any equipment for oddball");
	netgame_verify_equipment(_game_engine_king, "NETGAME MAP FAILURE: failed to find any equipment for king");
	netgame_verify_equipment(_game_engine_race, "NETGAME MAP FAILURE: failed to find any equipment for race");
}

void game_engine_playlist_initialize(void)
{
	game_engine_playlist_next(NULL, NULL, 2);
}

void game_engine_initialize_for_new_map(void)
{
	if (game_engine)
	{
		game_engine_verify_current_map();
		game_engine_intialize_queued_sounds();
		csmemset(global_goal, 0, sizeof(global_goal));
		game_engine_globals.current_team_to_add = 0;
		timeout_for_endgame_sound = 0;

		if (game_engine->initialize_for_new_map && !game_engine->initialize_for_new_map())
		{
			error(_error_silent, "failed to initialize custome game engine for new map, reverting to default game engine");
			game_engine_dispose();
		}

		game_engine_predict_resources();
	}
}

void game_engine_player_added(long player_index)
{
	initialize_player_multiplayer_data(player_index);

	if (game_engine)
	{
		struct player_datum *player = player_get(player_index);

		if (global_variant.universal_variant.teams)
		{
			if (global_network_game_client_get())
			{
				player->team_index = player->network_player_data.team_index % 2;
			}
			else
			{
				player->network_player_data.team_index = (char)game_engine_globals.current_team_to_add;
				player->team_index = (char)game_engine_globals.current_team_to_add;
				game_engine_globals.current_team_to_add = (game_engine_globals.current_team_to_add + 1) % 2;
			}
		}
		else
		{
			player->network_player_data.team_index = (char)game_engine_globals.current_team_to_add;
			player->team_index = (char)game_engine_globals.current_team_to_add;
			game_engine_globals.current_team_to_add++;
		}

		game_show_score(player_index, game_engine_message_welcome);

		if (game_engine->player_added)
		{
			game_engine->player_added(player_index);
		}
	}
}

static void game_engine_generate_title_string(long player_index, unsigned short *title_string)
{
	struct player_datum *player = player_get(player_index);
	unsigned short lives_string[40];

	match_assert(THIS_FILE, 867, title_string);

	usprintf(lives_string, L"");

	if (global_variant.universal_variant.lives > 0)
	{
		long lives = global_variant.universal_variant.lives - player_get(player_index)->statistics.deaths;

		switch (lives)
		{
		case 0:
			usprintf(lives_string, L"(no lives)");
			break;

		case 1:
			usprintf(lives_string, L"(1 life)");
			break;

		default:
			usprintf(lives_string, L"(%d lives)", lives);
			break;
		}
	}

	if (game_engine_globals.mode == _game_engine_mode_postgame_delay)
	{
		long result = game_engine_did_player_win(player_index);
		boolean teams = game_engine_has_teams();

		switch (result)
		{
		case 1:
			if (teams)
			{
				usprintf(title_string, L"Your team won");
			}
			else
			{
				usprintf(title_string, L"You won");
			}

			break;

		case 0:
			if (teams)
			{
				usprintf(title_string, L"Your team lost");
			}
			else
			{
				usprintf(title_string, L"You lost");
			}

			break;

		case NONE:
			usprintf(title_string, L"Game ends in a draw");
			break;
		}
	}
	else if (game_engine_has_teams())
	{
		unsigned short red_score_string[8];
		unsigned short blue_score_string[8];
		long red_score;
		long blue_score;

		game_engine->get_team_score_string(0, red_score_string);
		game_engine->get_team_score_string(1, blue_score_string);
		red_score = game_engine_get_team_score(0);
		blue_score = game_engine_get_team_score(1);

		if (red_score > blue_score)
		{
			usprintf(title_string, L"Red leads Blue %s to %s %s", red_score_string, blue_score_string, lives_string);
		}
		else if (red_score < blue_score)
		{
			usprintf(title_string, L"Blue leads Red %s to %s %s", blue_score_string, red_score_string, lives_string);
		}
		else
		{
			usprintf(title_string, L"Teams tied at %s %s", blue_score_string, lives_string);
		}
	}
	else
	{
		struct statistic_buffer place = game_engine_get_player_place(player_index);
		unsigned short score_string[256];

		game_engine->get_score_string(player_index, score_string);

		if (is_place_tied(&place))
		{
			usprintf(title_string, L"Tied for %s place with %s %s", place_strings[place_get_position(&place) & 0x7f], score_string, lives_string);
		}
		else
		{
			usprintf(title_string, L"In %s place with %s %s", place_strings[place_get_position(&place) & 0x7f], score_string, lives_string);
		}
	}
}

void game_engine_update(void)
{
	if (game_engine)
	{
		game_engine_update_multiplayer_sound();
		game_engine_update_purge();
		game_engine_update_weapons();
		game_engine_update_item_spawn();

		{
			struct data_iterator iterator;

			data_iterator_new(&iterator, player_data);

			while (data_iterator_next(&iterator))
			{
				game_engine_update_player_no_shield(iterator.index);
				game_engine_update_player_always_invis(iterator.index);
				game_engine_update_teleporter(iterator.index);

				if (game_engine->player_update)
				{
					game_engine->player_update(iterator.index);
				}
			}
		}

		if (game_engine->update)
		{
			game_engine->update();
		}

		switch (game_engine_globals.mode)
		{
		case _game_engine_mode_active:
			if (game_engine_should_end_game())
			{
				game_engine_end_game();
			}

			break;

		case _game_engine_mode_postgame_delay:
			if (game_engine_globals.game_ending_timer <= 2.0f && !TEST_FLAG(game_engine_globals.flags, _game_engine_game_over_sound_disabled_bit))
			{
				sound_class_set_gain("", 0.0f, TICKS_PER_SECOND);
				sound_class_set_gain("ambient_nature", 0.2f, TICKS_PER_SECOND);
				sound_class_set_gain("ambient_machinery", 0.2f, TICKS_PER_SECOND);
				sound_class_set_gain("ambient_computers", 0.2f, TICKS_PER_SECOND);
				SET_FLAG(game_engine_globals.flags, _game_engine_game_over_sound_disabled_bit, TRUE);
			}

			game_engine_globals.game_ending_timer -= 1.0f / TICKS_PER_SECOND;

			if (game_engine_globals.game_ending_timer <= 0.0f)
			{
				game_engine_globals.post_game_options_fade = 0.0f;
				game_engine_globals.mode = _game_engine_mode_postgame_rasterize_delay;
				game_engine_globals.game_ending_timer = 5.0f;

				{
					struct data_iterator iterator;
					struct player_datum *player;

					data_iterator_new(&iterator, player_data);

					while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
					{
						if (player->unit_index != NONE)
						{
							unit_kill(player->unit_index);
						}

						if (player->local_player_index != NONE)
						{
							rumble_player_clear(player->local_player_index);
						}
					}
				}

				{
					struct object_iterator iterator;

					object_iterator_new(&iterator, _object_mask_vehicle, 0);

					while (object_iterator_next(&iterator))
					{
						object_delete(iterator.index);
					}
				}

				if (global_network_game_server_get())
				{
					network_game_server_switch_to_postgame(global_network_game_server_get());
				}
			}

			break;

		case _game_engine_mode_postgame_rasterize_delay:
		case _game_engine_mode_postgame_rasterize:
			break;

		default:
			match_unreachable(THIS_FILE, 2437);
			break;
		}
	}
}

void game_engine_player_killed(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire)
{
	struct player_datum *dead_player = player_get(dead_player_index);
	boolean suicide;
	boolean valid_players;
	boolean legitimate_kill;

	match_assert(THIS_FILE, 2483, dead_player_index != NONE);

	if (!game_engine)
	{
		return;
	}

	dead_player->multiplayer.time_of_death = game_time_get();

	if (game_engine->player_killed_player)
	{
		game_engine->player_killed_player(killing_player_index, killing_object_index, dead_player_index, friendly_fire);
	}

	suicide = killing_player_index == dead_player_index;
	valid_players = killing_player_index != NONE && dead_player_index != NONE;
	legitimate_kill = !friendly_fire && valid_players && !suicide;
	dead_player->respawn_timer = dead_player->respawn_penalty + global_variant.universal_variant.respawn_time;

	if (global_variant.universal_variant.respawn_time_growth > 0)
	{
		dead_player->respawn_penalty += global_variant.universal_variant.respawn_time_growth;
		dead_player->respawn_penalty = MIN(dead_player->respawn_penalty, 5 * global_variant.universal_variant.respawn_time_growth);

		if (legitimate_kill && killing_player_index != NONE)
		{
			struct player_datum *killing_player = player_get(killing_player_index);

			killing_player->respawn_penalty -= global_variant.universal_variant.respawn_time_growth;
			killing_player->respawn_penalty = MAX(killing_player->respawn_penalty, 0);
		}
	}

	if (!legitimate_kill)
	{
		dead_player->respawn_timer += global_variant.universal_variant.suicide_penalty;
	}

	dead_player->respawn_timer = MAX(dead_player->respawn_timer, 3 * TICKS_PER_SECOND);

	{
		struct player_datum *player = player_get(dead_player_index);
		long message;

		if (player->quit_out_of_game)
		{
			game_show_score_extended(NONE, game_engine_message_quit, dead_player_index);
		}
		else
		{
			if (killing_player_index == NONE)
			{
				if (killing_object_index == NONE)
				{
					message = game_engine_message_killed_by_unknown;
				}
				else
				{
					struct object_datum *killing_object = object_get(killing_object_index);
					struct unit_datum *killing_unit = (struct unit_datum *)object_try_and_get_and_verify_type(killing_object_index, _object_mask_unit);

					switch (killing_object->object.type)
					{
					case _object_type_biped:
						message = game_engine_message_killed_by_biped;
						break;

					case _object_type_vehicle:
						message = game_engine_message_killed_by_vehicle;
						break;

					default:
						message = game_engine_message_killed_by_unknown;
						break;
					}
				}
			}
			else if (killing_player_index == dead_player_index)
			{
				message = game_engine_message_killed_by_self;
			}
			else if (friendly_fire)
			{
				message = game_engine_message_killed_by_friendly_fire;
			}
			else
			{
				message = game_engine_message_killed_by_player;
			}

			game_show_score_extended(dead_player_index, message, killing_player_index);

			if (message == game_engine_message_killed_by_friendly_fire)
			{
				game_show_score_extended(killing_player_index, game_engine_message_killed_friendly, dead_player_index);
			}
			else if (message == game_engine_message_killed_by_player)
			{
				struct player_datum *killing_player = player_get(killing_player_index);
				long killing_message;

				if (killing_player->statistics.multiple_kills >= 4)
				{
					killing_message = game_engine_message_multi_kill;
				}
				else if (killing_player->statistics.multiple_kills == 3)
				{
					killing_message = game_engine_message_triple_kill;
				}
				else if (killing_player->statistics.multiple_kills == 2)
				{
					killing_message = game_engine_message_double_kill;
				}
				else if (killing_player->statistics.kills_in_a_row == 5)
				{
					killing_message = game_engine_message_five_kills_in_row;
				}
				else if (killing_player->statistics.kills_in_a_row % 5 == 0)
				{
					killing_message = game_engine_message_ten_kills_in_a_row;
				}
				else
				{
					killing_message = game_engine_message_killed_enemy;
				}

				game_show_score_extended(killing_player_index, killing_message, dead_player_index);
			}
		}
	}
}

void game_engine_nonplayer_post_rasterize(void)
{
	if (game_engine)
	{
		switch (game_engine_globals.mode)
		{
		case _game_engine_mode_active:
		case _game_engine_mode_postgame_delay:
			break;

		case _game_engine_mode_postgame_rasterize_delay:
		case _game_engine_mode_postgame_rasterize:
		{
			rectangle2d window;
			long local_player_index;

			game_engine_post_rasterize_post_game();
			window.x0 = 0;
			window.x1 = 640;
			window.y0 = 0;
			window.y1 = 480;

			for (local_player_index = 0; local_player_index < 4; local_player_index++)
			{
				render_ui_widgets_postgame((short)local_player_index, &window);
				rumble_player_clear((short)local_player_index);
			}

			break;
		}

		default:
			match_unreachable(THIS_FILE, 3509);
			break;
		}
	}
}

static void game_engine_post_rasterize_in_game(void)
{
	long local_player_index = render.local_player_index;
	long player_index = local_player_get_player_index(local_player_index);
	struct player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 1778, NONE != local_player_index);
	match_assert(THIS_FILE, 1779, NULL != game_engine);

	if (game_engine && player)
	{
		internal_rasterize_target_name(player_index);
	}

	{
		real fade_time_in_seconds = 0.5f;
		real alpha_delta = 1.0f / (fade_time_in_seconds * TICKS_PER_SECOND);
		struct gamepad_state const *gamepad = input_get_gamepad_state(local_player_index);
		real alpha = game_engine_globals.score_alpha[local_player_index];
		boolean back_button_pressed = gamepad && gamepad->button_frames[_gamepad_binary_button_back];
		boolean postgame_delay = game_engine_globals.mode == _game_engine_mode_postgame_delay;

		if (back_button_pressed || postgame_delay)
		{
			alpha += alpha_delta;
		}
		else
		{
			alpha -= alpha_delta;
		}

		alpha = PIN(alpha, 0.0f, 1.0f);

		if (alpha > 0.0f)
		{
			real non_linear_alpha = (real)pow(alpha, 1.9f);

			game_engine_rasterize_in_game_score(player_index, non_linear_alpha);
		}

		game_engine_globals.score_alpha[local_player_index] = alpha;
	}
}

void game_engine_post_rasterize(void)
{
	if (game_engine)
	{
		switch (game_engine_globals.mode)
		{
		case _game_engine_mode_active:
		case _game_engine_mode_postgame_delay:
			game_engine_post_rasterize_in_game();
			break;

		case _game_engine_mode_postgame_rasterize_delay:
		case _game_engine_mode_postgame_rasterize:
			game_engine_post_rasterize_post_game();
			break;

		default:
			match_unreachable(THIS_FILE, 1849);
			break;
		}
	}
}

static void game_engine_rasterize_in_game_score(long player_index, real alpha)
{
	unsigned short title_string[80];
	struct statistic_buffer statistic_buffer[6];
	long count;
	boolean has_teams = game_engine_has_teams();

	game_engine_generate_title_string(player_index, title_string);
	count = select_players_to_display(player_index, statistic_buffer, _postgame_statistic_ranking, NUMBEROF(statistic_buffer));

	{
		real_argb_color color;

		color.alpha = alpha;
		color.red = 0.7f;
		color.green = 0.7f;
		color.blue = 0.7f;
		rasterize_in_game_score_draw_line(title_string, FALSE, &color, 0);
	}

	{
		unsigned short buffer[256];
		unsigned short custom_buffer[256];
		long index;

		{
			real_argb_color color;

			color.red = 0.5f;
			color.green = 0.5f;
			color.blue = 0.5f;
			color.alpha = alpha;
			game_engine->get_score_header_string(custom_buffer);
			usprintf(buffer, L"\t%s\t%s\t%s", L"Place", L"Name", custom_buffer);
			rasterize_in_game_score_draw_line(buffer, FALSE, &color, 1);
		}

		for (index = 0; index < count; index++)
		{
			long statistic_player_index = statistic_buffer[index].player_index;
			boolean hilite = player_index == statistic_player_index;

			if (datum_try_and_get(player_data, statistic_player_index))
			{
				real_argb_color color;
				real_argb_color team_colors[2];
				struct player_datum *player;
				unsigned short const *status_string;

				color = hud_get_text_color();
				player = player_get(statistic_player_index);
				team_colors[0].alpha = alpha;
				team_colors[0].red = 0.6f;
				team_colors[0].green = 0.3f;
				team_colors[0].blue = 0.3f;
				team_colors[1].alpha = alpha;
				team_colors[1].red = 0.3f;
				team_colors[1].green = 0.3f;
				team_colors[1].blue = 0.6f;
				color.alpha = alpha;
				game_engine->get_score_string(statistic_player_index, custom_buffer);

				if (game_engine_player_is_out_of_lives(statistic_player_index))
				{
					status_string = L"Dead";
				}
				else if (player->quit_out_of_game)
				{
					status_string = L"Quit";
				}
				else
				{
					status_string = custom_buffer;
				}

				usprintf(buffer, L"\t%s\t%s\t%s", get_place_string(&statistic_buffer[index]), player->name, status_string);
				rasterize_in_game_score_draw_line(buffer, hilite, has_teams ? &team_colors[PIN(player->team_index, 0, 1)] : &color, index + 2);
			}
		}
	}
}

void game_engine_post_rasterize_post_game(void)
{
	if (game_engine)
	{
		short tab_stops[6] = { 50, 125, 250, 350, 410, 500 };
		real_argb_color normal_color;
		real_argb_color column_hilite_color;
		real_argb_color winner_color;
		struct hud_globals_definition *hud_definition;
		rectangle2d screen_bounds;

		get_postgame_hilite_colors(&normal_color, &column_hilite_color, &winner_color);
		draw_string_set_draw_mode(hud_globals->messaging.multi_player_font.index, NONE, 2, 8, &normal_color);
		draw_string_set_color(&normal_color);
		draw_string_set_format(NONE, 0, 0);
		hud_definition = (struct hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, interface_get_tag_index(_interface_hud_globals));
		screen_bounds.x0 = 0;
		screen_bounds.y0 = 0;
		screen_bounds.x1 = 640;
		screen_bounds.y1 = 480;

		if (bitmap_group_try_and_get_bitmap(hud_definition->carnage_report_bitmap.index, 0))
		{
			draw_bitmap_in_rect(bitmap_group_try_and_get_bitmap(hud_definition->carnage_report_bitmap.index, 0), &screen_bounds, &screen_bounds, NULL, NONE, NULL, TRUE);
		}

		if (global_variant.universal_variant.teams)
		{
			short team_tab_stops[6] = { 50, 200, 300, 350, 410, 500 };
			long team_order[2] = { 0, 1 };
			unsigned short const *team_formats[2] = { L"\tRed Team\t%s", L"\tBlue Team\t%s" };
			unsigned short buffer[256];
			unsigned short score_string[256];
			long index;

			if (!game_engine_did_team_win(0))
			{
				team_order[0] = 1;
				team_order[1] = 0;
			}

			draw_string_set_tab_stops(team_tab_stops, NUMBEROF(team_tab_stops));

			for (index = 0; index < 2; index++)
			{
				long team_index = team_order[index];

				game_engine->get_team_score_string(team_index, score_string);
				usprintf(buffer, team_formats[team_index], score_string);
				drawline(buffer, 0, index + 4);
			}
		}

		{
			unsigned short buffer[256];
			unsigned short score_string[256];
			struct statistic_buffer statistic_buffer[12];
			long count;
			long index;

			game_engine->get_score_header_string(score_string);
			usprintf(buffer, L"\t%s\t%s\t%s\t%s\t%s\t%s", L"Place", L"Name", score_string, L"Kills", L"Assists", L"Deaths");
			draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
			drawline(buffer, 0, 7);
			count = select_players_to_display(NONE, statistic_buffer, _postgame_statistic_ranking, NUMBEROF(statistic_buffer));

			for (index = 0; index < count; index++)
			{
				long player_index = statistic_buffer[index].player_index;
				struct player_datum *player = player_get(player_index);
				long line = index + 8;

				draw_string_set_color(player->local_player_index != NONE ? &column_hilite_color : &normal_color);
				draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
				usprintf(buffer, L" \t%s", get_place_string(&statistic_buffer[index]));
				drawline(buffer, 0, line);
				draw_string_set_color(&normal_color);

				if (global_variant.universal_variant.teams)
				{
					real_argb_color team_colors[2];

					team_colors[0].red = 0.8f;
					team_colors[0].green = 0.4f;
					team_colors[0].blue = 0.4f;
					team_colors[0].alpha = 1.0f;
					team_colors[1].red = 0.4f;
					team_colors[1].green = 0.4f;
					team_colors[1].blue = 0.8f;
					team_colors[1].alpha = 1.0f;
					draw_string_set_color(&team_colors[PIN(player->team_index, 0, 1)]);
				}

				usprintf(buffer, L" \t \t%s", player->name);
				drawline(buffer, 0, line);
				draw_string_set_color(&normal_color);

				if (!postgame_statistic_get_rating(player_index, _postgame_statistic_custom, FALSE))
				{
					draw_string_set_color(&winner_color);
				}

				game_engine->get_score_string(player_index, score_string);
				usprintf(buffer, L" \t \t \t%s", score_string);
				drawline(buffer, 0, line);
				draw_string_set_color(&normal_color);

				if (!postgame_statistic_get_rating(player_index, _postgame_statistic_kills, FALSE))
				{
					draw_string_set_color(&winner_color);
				}

				usprintf(buffer, L" \t \t \t \t%d", player->statistics.kills[0]);
				drawline(buffer, 0, line);
				draw_string_set_color(&normal_color);

				if (!postgame_statistic_get_rating(player_index, _postgame_statistic_assists, FALSE))
				{
					draw_string_set_color(&winner_color);
				}

				usprintf(buffer, L" \t \t \t \t \t%d", player->statistics.assists[0]);
				drawline(buffer, 0, line);
				draw_string_set_color(&normal_color);

				if (!postgame_statistic_get_rating(player_index, _postgame_statistic_deaths, FALSE))
				{
					draw_string_set_color(&winner_color);
				}

				usprintf(buffer, L" \t \t \t \t \t \t%d", player->statistics.deaths);
				drawline(buffer, 0, line);
				draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
			}
		}

		{
			rectangle2d bounds = render.camera.window_bounds;
			real_argb_color color;

			bounds.y0 = 410;
			bounds.x0 = 70;
			offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			draw_string_set_tab_stops(NULL, 0);
			color = normal_color;
			color.alpha = game_engine_globals.post_game_options_fade;
			draw_string_set_color(&color);

			if (global_network_game_server_get())
			{
				bounds.x0 = 380;
				draw_string_and_hack_in_icons(&bounds, NULL, NULL, 0, L"\t%b-button =quit    %a-button =pick game", FALSE);
			}
			else
			{
				bounds.x0 = 520;
				draw_string_and_hack_in_icons(&bounds, NULL, NULL, 0, L"\t%b-button =quit", FALSE);
			}
		}
	}
}
