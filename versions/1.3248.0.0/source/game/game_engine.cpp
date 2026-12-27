#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_mission_dialogue.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "devices/devices.h"
#include "effects/contrails.h"
#include "effects/decals.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_ctf.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_juggernaut.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_engine_scoring.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/hud.h"
#include "interface/new_hud.h"
#include "interface/new_hud_draw.h"
#include "interface/new_hud_waypoints.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_text.h"
#include "items/item_definitions.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "main/console.h"
#include "main/level_definitions.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/online/online_strings.h"
#include "networking/online/voice_xbox.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/damage_reporting.h"
#include "objects/lights.h"
#include "objects/object_placement.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_text.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "simulation/simulation.h"
#include "sound/game_sound.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/text_group.h"
#include "text/unicode.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine.cpp"

enum e_netgame_equipment_classification
{
	_netgame_equipment_classification_weapon = 0,
	_netgame_equipment_classification_primary_light_land_vehicle,
	_netgame_equipment_classification_secondary_light_land_vehicle,
	_netgame_equipment_classification_primary_heavy_land_vehicle,
	_netgame_equipment_classification_primary_flying_vehicle,
	_netgame_equipment_classification_secondary_heavy_land_vehicle,
	_netgame_equipment_classification_primary_turret_vehicle,
	_netgame_equipment_classification_secondary_turret_vehicle,
	_netgame_equipment_classification_grenade,
	_netgame_equipment_classification_powerup,
	k_number_of_netgame_equipment_classifications
};

enum e_netgame_equipment_flags
{
	_netgame_equipment_levitate_bit = 0,
	_netgame_equipment_destroy_existing_on_new_spawn_bit
};

enum e_netgame_equipment_respawn_timer_starts
{
	_respawn_timer_starts_on_pick_up = 0,
	_respawn_timer_starts_on_body_depletion
};

enum e_score_emblem_type
{
	_score_emblem_type_alive = 0,
	_score_emblem_type_dead,
	_score_emblem_type_inactive
};

enum
{
	_game_engine_all = 12,
	_game_engine_all_non_team,
	_game_engine_all_normal
};

enum
{
	k_maximum_round_index = 31
};

/* the character of the round time in the texts, see user_interface_text.cpp */
static e_utf32 const k_round_time_left_utf_character = (e_utf32)0xe423;

/* ---------- types */

struct s_player_state_data
{
	long current_state_index;
	long current_state_timer;
	long current_state_response_index;
};

struct s_user_talker_data
{
	c_static_array<short, k_maximum_players> talking_ticks;
};

struct s_local_game_engine_globals
{
	c_static_array<byte, k_number_of_users> scoreboard_fade_ticks;
	byte round_or_game_over_timer;
	c_static_array<real, k_number_of_users> scoreboard_scroll_offsets;
	c_static_array<s_player_state_data, k_number_of_users> user_player_state_data;
	c_static_array<s_user_talker_data, k_number_of_users> user_talker_data;
};

struct s_score_data
{
	static long const k_title_string_size = 80;
	static long const k_name_string_size = 20;
	static long const k_header_string_size = 20;
	static long const k_score_string_size = 6;
	static long const k_netstat_string_size = 2;

	template<long k_string_length>
	struct s_block
	{
		rectangle2d bounds;
		bool centered;
		rectangle2d text_bounds;
		real_argb_color background_color;
		real_argb_color text_color;
		long player_index;
		union
		{
			wchar_t text[k_string_length];
			word emblem_type;
			word bar_count;
		};
		bool valid;
	};

	struct s_team_row
	{
		s_block<k_score_string_size> place;
		s_block<k_name_string_size> name;
		s_block<k_score_string_size> rounds;
		s_block<k_score_string_size> score;
	};

	struct s_player_row
	{
		s_block<k_score_string_size> place;
		s_block<k_score_string_size> emblem;
		s_block<k_name_string_size> name;
		s_block<k_score_string_size> rounds;
		s_block<k_score_string_size> score;
		s_block<k_netstat_string_size> netstats;
		bool local_player;
	};

	long title_separation;
	long block_separation;
	long row_height;
	long place_width;
	long emblem_width;
	long wins_width;
	long score_width;
	long netstat_width;
	long width_total;
	bool show_score;
	bool show_team_rounds;
	bool show_player_rounds;
	s_block<k_title_string_size> title;
	s_block<k_header_string_size> header_place;
	s_block<k_header_string_size> header_name;
	s_block<k_header_string_size> header_rounds;
	s_block<k_header_string_size> header_score;
	s_block<k_header_string_size> header_netstats;
	s_team_row team_rows[k_multiplayer_team_count];
	long team_row_count;
	s_player_row player_rows[k_maximum_players];
	long player_row_count;
};

/* ---------- prototypes */

void game_engine_build_allowable_team_designators(void);
bool game_engine_validate_team_designator_for_new_map(long team_designator);
void game_engine_build_teams(void);
static void game_engine_build_initial_teams(void);
void game_engine_player_connecting_to_game(long player_index, bool connecting);
static void game_engine_recompute_active_teams(void);
void game_engine_initialize_for_new_game(void);
void game_engine_initialize_for_new_round(void);
static void game_engine_reset_player_unit_timers_for_new_round(void);
void game_engine_count_initial_players(void);
void game_engine_initialize_state(void);
void game_engine_game_ending(void);
real linear_to_non_linear_alpha(real alpha);
long players_in_game(void);
bool game_engine_player_is_playing(long player_index);
bool team_has_players(long team_index);
bool game_engine_should_end_round(long *winner_index, bool *end_game_instead_of_round);
void get_living_or_connecting_team_count(long *living_or_connecting_player_index, long *input_living_team_count, long *input_playing_team_count);
void game_engine_build_lighting(void);
bool game_engine_are_teams_tied(void);
bool game_engine_are_players_tied(void);
void get_postgame_hilite_colors(real_argb_color *normal, real_argb_color *column_hilite, real_argb_color *winner);
static void get_selected_color(real_argb_color *selected_color);
void game_engine_draw_name_on_player(long player_index, real alpha);
real game_engine_get_player_name_alpha(long player_index, long other_player_index);
void game_engine_garbage_collect_for_round_switch(void);
bool game_engine_vehicle_has_passengers(long vehicle_index);
void game_engine_update_player_always_invis(long player_index);
long game_engine_choose_winner_index(void);
void game_engine_end_game_external(void);
void game_engine_recompute_team_score(long team_index, long player_adjustment);
void game_engine_end_round_internal(bool suppress_round_end_message);
void game_engine_end_game(void);
void game_engine_update_player(long player_index);
void game_engine_update_player_no_shield(long player_index);
void game_engine_update_test_end_round(void);
void game_engine_update_team(long team_index);
void game_engine_update_time(void);
void game_engine_update_player_speeds(void);
void game_engine_update_after_game_update_state(void);
void game_engine_update_score_and_standing(void);
short game_engine_get_next_shot_id(void);
void game_engine_inherit_respawn_timer(long dead_player_index, long current_respawn_time, long minimum_respawn_time);
bool game_engine_player_is_out_to_force_even_teams(long player_index);
void game_engine_reset_player_respawn_timers(void);
void game_engine_reset_stats_for_round_switch(void);
static s_multiplayer_weapon_tracker *game_engine_multiplayer_weapon_get_internal(long weapon_index);
void game_engine_multiplayer_weapon_drop_internal(long weapon_index, long unit_index);
#ifdef DEBUG
void game_engine_multiplayer_weapons_verify(void);
#else
#define game_engine_multiplayer_weapons_verify() ((void)0)
#endif
void game_engine_rasterize_message(wchar_t const *message, real alpha, real_point2d const *position);
bool game_engine_scoring_allowed(void);
long weapon_definition_index_to_list_index(long definition_index);
long list_index_to_weapon_definition_index(long list_index);
void game_engine_update_player_states(void);
void game_engine_update_player_netdebug_state(void);
long game_engine_get_player_state_index(long player_index);
void game_engine_get_winning_status(long player_index, bool *winning, bool *tied);
bool game_engine_player_is_nearby(real_point3d const *point, real distance);
void game_engine_set_desired_state(long state_index);
bool game_engine_test_trait(long player_index, long trait);
long in_game_score_get_header_name_width(s_score_data *score_data);
long in_game_score_get_team_name_width(s_score_data *score_data);
long in_game_score_get_player_name_width(s_score_data *score_data);
void game_engine_rasterize_in_game_score(long player_index, real alpha);
void in_game_score_render_outline(s_score_data const *score_data, s_score_data::s_player_row const *player_row);
void build_in_game_score_data(long player_index, s_score_data *score_data, real alpha);
void game_engine_generate_title_string(long player_index, long string_length, wchar_t *string);
void build_rectangle_from_origin_and_offset(point2d const *origin, long x, long y, long width, long height, rectangle2d *rectangle);
void build_team_row(point2d const *origin, real alpha, wchar_t const *team_name, long place, long rounds, long score, real_rgb_color const *team_color, bool inactive, s_score_data::s_team_row *team_row, s_score_data *score_data);
void build_player_row(point2d const *origin, real alpha, long player_index, wchar_t const *player_name, long place, long rounds, long score, bool left_game, bool dead, bool no_team, real_rgb_color const *player_color, bool dimmed, s_score_data::s_player_row *player_row, s_score_data *score_data);
real alpha_to_row_alpha(real alpha, long row_index, long row_count);
void seconds_to_unicode_time_string(long seconds, c_static_wchar_string<512> *buffer);
void game_engine_predict_resources(void);
bool game_engine_nearby_player_running_towards_object(long object_index);
bool game_engine_is_team_designator_valid(long team_designator);
long game_engine_next_valid_team(long team_index);
long game_engine_round_time_get(void);
long game_engine_compare_scores(long score_a, long score_b);
long game_engine_compare_players(long player_index_a, long player_index_b, bool full_compare);
long game_engine_compare_teams(long team_index_a, long team_index_b, bool full_compare);
void game_engine_get_in_game_string(string_id string, c_static_wchar_string<512> *text);
void game_engine_update_player_target(long player_index);
long game_engine_get_time_left_in_ticks(bool inside_update);
void update_player_waypoint_data(long player_index);
long game_engine_object_get_emblem_player(long object_index);
real game_engine_get_user_fade_to_black_amount(long user_index);
static real game_engine_get_scoreboard_alpha(long user_index);
void game_engine_update_talkers(void);
void game_engine_update_performance_throttles(long player_count);

/* ---------- globals */

s_game_engine_globals *game_engine_globals;
s_local_game_engine_globals local_game_engine_globals;
real_point3d global_invalid_dead_point = { 0.0f, 0.0f, 500.0f };
static short game_engine_next_shot_id = 42;

static real const k_item_garbage_collection_seconds[k_garbage_collect_speed_count] = { 30.0f, 30.0f };
static real const k_dead_biped_garbage_collection_rest_seconds[k_garbage_collect_speed_count] = { 30.0f, 5.0f };
static real const k_dead_biped_garbage_collection_seconds[k_garbage_collect_speed_count] = { 90.0f, 15.0f };
static real const k_vehicle_garbage_collection_rest_seconds[k_garbage_collect_speed_count] = { 15.0f, 5.0f };
static real const k_vehicle_garbage_collection_seconds[k_garbage_collect_speed_count] = { 90.0f, 10.0f };
static real const k_default_spawn_time = 30.0f;
static real const k_minimum_respawn_seconds = 1.0f;
static real const k_waypoint_action_seconds = 0.5f;
static real const k_scoreboard_fade_seconds = 0.25f;

/* ---------- code */

void game_engine_initialize(void);

void game_engine_dispose(void);

void game_engine_initialize_for_new_map(void);

/* the name is a guess */
void game_engine_count_initial_players(void);

void game_engine_build_valid_team_mapping(void)
{
	long team_count = 0;
	long valid_team_count = 0;

	match_assert(THIS_FILE, 430, current_game_engine());
	match_assert(THIS_FILE, 431, game_engine_has_teams());
	match_assert(THIS_FILE, 432, game_is_authoritative());

	long next_unassigned_team;
	long primary_team_index = current_game_engine()->get_primary_team_index();
	if (primary_team_index != NONE)
	{
		match_assert(THIS_FILE, 439, primary_team_index>=0 && primary_team_index<k_multiplayer_team_count);
		next_unassigned_team = primary_team_index;
	}
	else
	{
		next_unassigned_team = 0;
	}

	game_engine_globals->valid_team_designators = 0;
	game_engine_globals->valid_teams = 0;
	csmemset(&game_engine_globals->team_designator_to_team_index[0], NONE, sizeof(game_engine_globals->team_designator_to_team_index));

	for (; team_count < k_multiplayer_team_count; next_unassigned_team++, team_count++)
	{
		if (next_unassigned_team == k_multiplayer_team_count)
		{
			next_unassigned_team = 0;
		}

		if (TEST_FLAG(game_engine_globals->initial_teams, next_unassigned_team))
		{
			long next_available_designator;
			for (next_available_designator = 0; next_available_designator < k_multiplayer_team_designator_count; next_available_designator++)
			{
				if (TEST_FLAG(game_engine_globals->allowable_team_designators, next_available_designator) && !TEST_FLAG(game_engine_globals->valid_team_designators, next_available_designator))
				{
					break;
				}
			}

			if (next_available_designator != k_multiplayer_team_designator_count)
			{
				SET_FLAG(game_engine_globals->valid_team_designators, next_available_designator, true);
				SET_FLAG(game_engine_globals->valid_teams, next_unassigned_team, true);
				game_engine_globals->team_designator_to_team_index[next_available_designator] = (short)next_unassigned_team;
				valid_team_count++;
			}
			else
			{
				error(_error_silent, "No team designator for designator index %d", next_available_designator);
			}
		}
	}

	match_assert(THIS_FILE, 493, (game_engine_globals->valid_teams & ~game_engine_globals->initial_teams) == 0);
	match_assert(THIS_FILE, 494, (game_engine_globals->valid_team_designators & ~game_engine_globals->allowable_team_designators) == 0);

	if (valid_team_count < 2)
	{
		error(_error_category_multiplayer, _error_silent, "### ERROR game engine found %d valid teams (teams are not setup properly?): initial-teams/allowable-designators 0x%02X/0x%02X primary #%d valid teams/designators 0x%02X/0x%02X",
			game_engine_globals->initial_teams,
			game_engine_globals->allowable_team_designators,
			primary_team_index,
			game_engine_globals->valid_teams,
			game_engine_globals->valid_team_designators);
	}

	game_engine_handle_new_team_mapping();
	simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_team_mapping_bit));
}

void game_engine_build_allowable_team_designators(void);

bool game_engine_validate_team_designator_for_new_map(long team_designator);

void game_engine_build_teams(void)
{
	if (game_is_authoritative() && current_game_engine() && game_engine_has_teams())
	{
		if (game_engine_globals->initial_teams == 0)
		{
			game_engine_build_initial_teams();
		}

		game_engine_build_valid_team_mapping();
		game_engine_recompute_active_teams();
	}
}

static void game_engine_build_initial_teams(void)
{
	word initial_teams = 0;
	long initial_team_count = 0;

	match_assert(THIS_FILE, 522, current_game_engine());
	match_assert(THIS_FILE, 523, game_engine_has_teams());
	match_assert(THIS_FILE, 524, game_is_authoritative());

	game_options const *options = game_options_get();
	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (options->players[player_index].valid)
		{
			short team_index = options->players[player_index].configuration.team_index;
			if (team_index != NONE)
			{
				match_assert(THIS_FILE, 539, team_index>=0 && team_index<k_multiplayer_team_count);
				if (!TEST_FLAG(initial_teams, team_index))
				{
					SET_FLAG(initial_teams, team_index, true);
					initial_team_count++;
				}
			}
		}
	}

	game_engine_globals->initial_team_or_player_count = (short)initial_team_count;

	{
		long maximum_team_count = current_game_variant()->maximum_allowable_teams;
		if (maximum_team_count == 0)
		{
			maximum_team_count = k_multiplayer_team_count;
		}

		{
			long allowable_team_designator_count = 0;
			long allowable_team_designator_index;

			for (allowable_team_designator_index = 0; allowable_team_designator_index < k_multiplayer_team_count; allowable_team_designator_index++)
			{
				if (TEST_FLAG(game_engine_globals->allowable_team_designators, allowable_team_designator_index))
				{
					allowable_team_designator_count++;
				}
			}

			maximum_team_count = MIN(maximum_team_count, allowable_team_designator_count);
		}

		if (initial_team_count >= 0 && initial_team_count < maximum_team_count)
		{
			for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
			{
				if (!TEST_FLAG(initial_teams, team_index))
				{
					SET_FLAG(initial_teams, team_index, true);
					if (++initial_team_count == maximum_team_count)
					{
						break;
					}
				}
			}

			match_assert(THIS_FILE, 594, initial_team_count==maximum_team_count);
		}
	}

	game_engine_globals->initial_teams = initial_teams;
	simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_team_mapping_bit));
}

void game_engine_handle_new_team_mapping(void)
{
	NETWORK_EVENT(_network_event_level_message, ("game_engine:players: team mapping changed, updating all player teams"));

	players_validate_configuration();
}

word game_engine_get_available_teams(void)
{
	word available_teams = 0;

	if (current_game_engine() && game_engine_has_teams())
	{
		available_teams = game_engine_globals->valid_teams;
	}

	return available_teams;
}

void game_engine_dispose_from_old_map(void);

void game_engine_player_added(long player_index);

void game_engine_player_activated(long player_index)
{
	if (current_game_engine())
	{
		current_game_engine()->player_activated(player_index);
	}
}

void game_engine_player_left(long player_index);

void game_engine_player_rejoined(long player_index);

void game_engine_player_deleted(long player_index);

void game_engine_player_indices_swapped(long player_absolute_index_a, long player_absolute_index_b);

void game_engine_player_changed_indices(long player_old_index, long player_new_index);

void game_engine_player_connecting_to_game(long player_index, bool connecting);

void game_engine_player_prepare_to_change_team(long player_index, short team_index);

void game_engine_player_changed_names(long player_index, wchar_t const *old_name, wchar_t const *new_name);

static void game_engine_recompute_active_teams(void)
{
	long previous_active_teams = game_engine_globals->active_teams;
	long previous_ever_active_teams = game_engine_globals->ever_active_teams;
	long current_active_teams = 0;
	long ever_active_teams = 0;

	match_assert(THIS_FILE, 1143, game_is_authoritative());
	match_assert(THIS_FILE, 1144, game_engine_has_teams());

	c_data_iterator<player_datum> player_iterator;
	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		long team_index = player_iterator.get_datum()->configuration.team_index;
		if (team_index != NONE)
		{
			SET_FLAG(ever_active_teams, team_index, true);
			if (!TEST_FLAG(player_iterator.get_datum()->flags, _player_left_game_bit))
			{
				SET_FLAG(current_active_teams, player_iterator.get_datum()->configuration.team_index, true);
			}
		}
	}

	if (current_active_teams != previous_active_teams || ever_active_teams != previous_ever_active_teams)
	{
		long new_active_teams = current_active_teams & ~game_engine_globals->active_teams;

		game_engine_globals->active_teams = (word)current_active_teams;
		game_engine_globals->ever_active_teams |= ever_active_teams;
		simulation_action_game_engine_globals_update(FLAG(_simulation_game_engine_update_team_mapping_bit));
		game_results_notify_active_teams_changed();

		for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (TEST_FLAG(new_active_teams, team_index))
			{
				game_results_statistic_set(NONE, team_index, _game_results_statistic_games_played, 1);
			}
		}
	}
}

void game_engine_player_changed_teams(long player_index, short old_team_index, short new_team_index);

void game_engine_player_changed_handicap_levels(long player_index, short old_handicap_level, short new_handicap_level);

void game_engine_user_has_new_unit_index(long user_index);

void game_engine_game_starting(void);

void game_engine_initialize_for_new_game(void);

void game_engine_initialize_for_new_round(void);

static void game_engine_reset_player_unit_timers_for_new_round(void)
{
	c_player_in_game_iterator player_iterator;
	player_iterator.begin();
	while (player_iterator.next())
	{
		player_iterator.get_datum()->multiplayer.without_unit_timer = 0;
		player_iterator.get_datum()->multiplayer.with_unit_timer = NONE;
	}
}

void game_engine_initialize_state(void);

void game_engine_game_ending(void)
{
	if (current_game_engine())
	{
		current_game_engine()->game_ending();
		simulation_action_game_engine_globals_delete();
		simulation_action_game_statborg_delete();
		for (long player_absolute_index = 0; player_absolute_index < k_maximum_players; player_absolute_index++)
		{
			simulation_action_game_engine_player_delete((short)player_absolute_index);
		}
	}
}

long game_engine_get_player_score(long player_index);

long game_engine_get_player_kills(long player_index);

long game_engine_get_player_deaths(long player_index);

long game_engine_get_player_assists(long player_index);

long game_engine_get_team_score(long team_index);

void game_engine_get_timer(long *timer_type, long *timer_seconds)
{
	match_assert(THIS_FILE, 1463, timer_type);
	match_assert(THIS_FILE, 1464, timer_seconds);

	if (current_game_variant()->round_time_limit != 0)
	{
		*timer_type = _game_engine_timer_remaining;
		*timer_seconds = MAX(game_engine_globals->round_timer_in_seconds, 0);
	}
	else
	{
		*timer_type = _game_engine_timer_elapsed;
		*timer_seconds = MAX(game_engine_globals->round_timer_in_seconds, 0);
	}

	match_assert(THIS_FILE, 1477, *timer_type>=0&&*timer_type<k_game_engine_timer_count);
	match_assert(THIS_FILE, 1478, *timer_seconds>=0);
}

real game_engine_get_player_value(long player_index, long value_type);

bool game_engine_team_designator_is_valid(long team_designator)
{
	return TEST_FLAG(game_engine_globals->valid_team_designators, team_designator);
}

short game_engine_team_designator_to_team_index(long team_designator)
{
	return game_engine_globals->team_designator_to_team_index[team_designator];
}

short game_engine_team_index_to_team_designator(long team_index)
{
	long team_designator;
	for (team_designator = 0; team_designator < k_multiplayer_team_designator_count; team_designator++)
	{
		if (game_engine_is_team_designator_valid(team_designator) && game_engine_team_designator_to_team_index(team_designator) == team_index)
		{
			break;
		}
	}

	if (team_designator == k_multiplayer_team_designator_count)
	{
		team_designator = NONE;
	}

	return (short)team_designator;
}

real linear_to_non_linear_alpha(real alpha);

long players_in_game(void)
{
	long count = 0;

	c_player_in_game_iterator player_iterator;
	player_iterator.begin();
	while (player_iterator.next())
	{
		count++;
	}

	return count;
}

bool game_engine_player_is_playing(long player_index);

bool team_has_players(long team_index);

bool game_engine_should_end_round(long *winner_index, bool *end_game_instead_of_round);

void get_living_or_connecting_team_count(long *living_or_connecting_player_index, long *input_living_team_count, long *input_playing_team_count);

void game_engine_build_lighting(void);

long game_engine_get_player_place(long player_index)
{
	long scoring_type = game_is_finished() != false;
	long compound_rank = game_engine_scoring_get_player_compound_rank(player_index, scoring_type, NONE);

	return compound_rank / 2;
}

long game_engine_get_team_place(long team_index)
{
	long scoring_type = game_is_finished() != false;
	long compound_rank = game_engine_scoring_get_team_compound_rank(team_index, scoring_type);

	return compound_rank / 2;
}

bool game_engine_are_teams_tied(void)
{
	bool teams_are_tied = true;

	for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
	{
		if (game_engine_is_team_ever_active(team_index) && game_engine_get_team_place(team_index) > 0)
		{
			teams_are_tied = false;
			break;
		}
	}

	return teams_are_tied;
}

bool game_engine_are_players_tied(void)
{
	long player_count = 0;
	bool players_are_tied = true;

	c_player_in_game_iterator player_iterator;
	player_iterator.begin();
	while (player_iterator.next())
	{
		player_count++;
		if (game_engine_get_player_place(player_iterator.get_index()) > 0)
		{
			players_are_tied = false;
			break;
		}
	}

	if (player_count == 1)
	{
		players_are_tied = false;
	}

	return players_are_tied;
}

void game_engine_get_place_string(long place, c_static_wchar_string<512> *string)
{
	string_id const place_string_ids[k_maximum_players] =
	{
		_string_id_mp_1st_place,
		_string_id_mp_2nd_place,
		_string_id_mp_3rd_place,
		_string_id_mp_4th_place,
		_string_id_mp_5th_place,
		_string_id_mp_6th_place,
		_string_id_mp_7th_place,
		_string_id_mp_8th_place,
		_string_id_mp_9th_place,
		_string_id_mp_10th_place,
		_string_id_mp_11th_place,
		_string_id_mp_12th_place,
		_string_id_mp_13th_place,
		_string_id_mp_14th_place,
		_string_id_mp_15th_place,
		_string_id_mp_16th_place
	};
	string_id place_string_id = _string_id_empty_string;

	if (place >= 0 && place < k_maximum_players)
	{
		place_string_id = place_string_ids[place];
	}

	game_engine_get_universal_string(place_string_id, string);
}

void game_engine_get_score_string(long score, c_static_wchar_string<512> *string)
{
	match_assert(THIS_FILE, 2020, string != NULL);

	switch (current_game_variant()->game_engine_index)
	{
	case _game_engine_type_oddball:
	case _game_engine_type_king:
	case _game_engine_type_territories:
		seconds_to_unicode_time_string(score, string);
		break;
	default:
		string->print(L"%d", score);
		break;
	}
}

void get_postgame_hilite_colors(real_argb_color *normal, real_argb_color *column_hilite, real_argb_color *winner)
{
	normal->red = 0.45882353f;
	normal->green = 0.72941178f;
	normal->blue = 1.0f;
	normal->alpha = 1.0f;

	column_hilite->red = 1.0f;
	column_hilite->green = 1.0f;
	column_hilite->blue = 0.0f;
	column_hilite->alpha = 1.0f;

	get_selected_color(winner);
}

static void get_selected_color(real_argb_color *selected_color)
{
	selected_color->red = 0.98000002f;
	selected_color->green = 0.95999998f;
	selected_color->blue = 0.95999998f;
	selected_color->alpha = 1.0f;
}

bool game_engine_hud_should_render(long player_index);

real game_engine_hud_get_fade(long user_index)
{
	real fade = 1.0f;

	if (current_game_engine())
	{
		fade = 1.0f - game_engine_get_scoreboard_alpha(user_index);
	}

	return fade;
}

void game_engine_render(void)
{
	long player_index = player_index_from_user_index(render.user_index);

	if (player_index != NONE && current_game_engine() && !hud_rendering_disabled())
	{
		current_game_engine()->render(player_index);
		game_results_render();
	}
}

void game_engine_render_before_ui(void);

bool game_engine_suppress_render_scene(void);

void game_engine_render_ui(void);

void game_engine_draw_name_on_player(long player_index, real alpha);

real game_engine_get_player_name_alpha(long player_index, long other_player_index);

void game_engine_garbage_collect(void);

bool game_engine_allows_weapons_disabling_vehicle_usage(void)
{
	bool result = false;

	if (current_game_variant()->game_engine_index == _game_engine_type_ctf || current_game_variant()->game_engine_index == _game_engine_type_assault)
	{
		result = !TEST_FLAG(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_driving_gunning_with_flag_bit);
	}
	else if (current_game_variant()->game_engine_index == _game_engine_type_oddball)
	{
		result = !TEST_FLAG(current_game_variant()->game_engine_variant.oddball.flags, _oddball_variant_driving_gunning_with_ball_bit);
	}

	return result;
}

bool game_engine_disables_must_be_readied_bit(void)
{
	return !game_engine_allows_weapons_disabling_vehicle_usage();
}

bool game_engine_player_has_infinite_ammo(long player_index);

void game_engine_garbage_collect_for_round_switch(void)
{
	bool reset_all_persistent_state = false;

	if (current_game_variant()->game_engine_flags.test(_game_engine_rounds_reset_map_bit))
	{
		reset_all_persistent_state = true;
	}

	if (!game_is_predicted())
	{
		{
			c_player_with_unit_iterator player_iterator;
			player_iterator.begin();
			while (player_iterator.next())
			{
				player_datum *player = player_iterator.get_datum();

				object_delete_immediately(player->unit_index);
				match_assert(THIS_FILE, 2748, player->unit_index==NONE);
			}
		}

		{
			c_object_iterator<object_datum> object_iterator;
			unsigned long object_mask = _object_mask_all;
			if (!reset_all_persistent_state)
			{
				object_mask &= ~(FLAG(_object_type_scenery) | _object_mask_device | FLAG(_object_type_sound_scenery));
			}

			object_iterator.begin(object_mask, 0);
			while (object_iterator.next())
			{
				long ultimate_parent_index = object_get_ultimate_parent(object_iterator.get_index());
				object_datum *object = object_iterator.get_datum();
				bool should_delete = true;
				e_object_type object_type = object->object.object_identifier.get_type();

				if (object->object.multiplayer_spawn_monitor_index != NONE || object_get(ultimate_parent_index)->object.multiplayer_spawn_monitor_index != NONE)
				{
					should_delete = reset_all_persistent_state;
				}
				else
				{
					switch (object_type)
					{
					case _object_type_weapon:
						should_delete = weapon_get_multiplayer_type(object_iterator.get_index()) == _weapon_multiplayer_type_none;
						break;
					case _object_type_crate:
						should_delete = reset_all_persistent_state || object->object.flags.test(_object_garbage_bit);
						break;
					}
				}

				if (should_delete)
				{
					object_delete_immediately(object_iterator.get_index());
				}
			}
		}
	}
	else if (game_is_predicted() && reset_all_persistent_state)
	{
		c_object_iterator<object_datum> object_iterator;
		unsigned long object_mask = _object_mask_all;
		object_iterator.begin(object_mask, 0);
		while (object_iterator.next())
		{
			object_datum *object = object_iterator.get_datum();

			if (object->object.parent_object_index == NONE && object->object.simulation_entity_index == NONE)
			{
				object_delete_immediately(object_iterator.get_index());
			}
		}
	}

	if (reset_all_persistent_state)
	{
		decals_reset();
		breakable_surfaces_reset();
		contrails_reset();
		effects_reset();
		device_groups_reset();
		lights_delete_all();
		game_sound_reset_at_round_finish();
		game_create_objects();
		object_placement_create_bsp_objects();
	}
}

long game_engine_get_type(void)
{
	long type = NONE;

	if (game_engine_running())
	{
		type = current_game_engine()->get_type();
	}

	return type;
}

long match_game_type(long game_engine_type, long game_type_count, short const *game_type);

long c_candy_monitor_manager::get_remapped_light_land_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name)
{
	long remapped_vehicle_index = definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2706, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_light_land_vehicle_map_default:
		break;
	case _game_variant_light_land_vehicle_warthog:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2714, runtime_data)->vehicles, _vehicle_list_warthog, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_light_land_vehicle_gauss_warthog:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2719, runtime_data)->vehicles, _vehicle_list_warthog, tag_reference)->index;
		*variant_name = _string_id_gauss;
		break;
	case _game_variant_light_land_vehicle_ghost:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2724, runtime_data)->vehicles, _vehicle_list_ghost, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_light_land_vehicle_unused4:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2729, runtime_data)->vehicles, _vehicle_list_unused6, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_light_land_vehicle_spectre:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2734, runtime_data)->vehicles, _vehicle_list_spectre, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_light_land_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_light_land_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random land vehicle", THIS_FILE, 2741, _game_variant_light_land_vehicle_warthog, _game_variant_light_land_vehicle_random), variant_name);
		}
		while (remapped_vehicle_index == NONE);
		break;
	case _game_variant_light_land_vehicle_none:
		remapped_vehicle_index = NONE;
		break;
	}

	return remapped_vehicle_index;
}

long c_candy_monitor_manager::get_remapped_heavy_land_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name)
{
	long remapped_vehicle_index = definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2761, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_heavy_land_vehicle_map_default:
		break;
	case _game_variant_heavy_land_vehicle_scorpion:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2769, runtime_data)->vehicles, _vehicle_list_scorpion, tag_reference)->index;
		*variant_name = _string_id_multiplayer;
		break;
	case _game_variant_heavy_land_vehicle_wraith:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2774, runtime_data)->vehicles, _vehicle_list_wraith, tag_reference)->index;
		*variant_name = _string_id_multiplayer;
		break;
	case _game_variant_heavy_land_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_heavy_land_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random heavy land vehicle", THIS_FILE, 2781, _game_variant_heavy_land_vehicle_scorpion, _game_variant_heavy_land_vehicle_random), variant_name);
		}
		while (remapped_vehicle_index == NONE);
		break;
	case _game_variant_heavy_land_vehicle_none:
		remapped_vehicle_index = NONE;
		break;
	}

	return remapped_vehicle_index;
}

long c_candy_monitor_manager::get_remapped_flying_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name)
{
	long remapped_vehicle_index = definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2801, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_flying_vehicle_map_default:
		break;
	case _game_variant_flying_vehicle_on:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2810, runtime_data)->vehicles, _vehicle_list_banshee, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_flying_vehicle_unused2:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2815, runtime_data)->vehicles, _vehicle_list_banshee, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_flying_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_flying_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random flying vehicle", THIS_FILE, 2822, _game_variant_flying_vehicle_on, _game_variant_flying_vehicle_random), variant_name);
		}
		while (remapped_vehicle_index == NONE);
		break;
	case _game_variant_flying_vehicle_none:
		remapped_vehicle_index = NONE;
		break;
	}

	return remapped_vehicle_index;
}

long c_candy_monitor_manager::get_remapped_turret_vehicle_from_setting_index(long definition_index, char setting_index, string_id *variant_name)
{
	long remapped_vehicle_index = definition_index;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2842, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);

	switch (setting_index)
	{
	case _game_variant_turret_vehicle_map_default:
		break;
	case _game_variant_turret_vehicle_machine_gun:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2850, runtime_data)->vehicles, _vehicle_list_machine_gun_turret, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_unused2:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2855, runtime_data)->vehicles, _vehicle_list_unused9, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_unused3:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2860, runtime_data)->vehicles, _vehicle_list_unused8, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_needler_turret:
		remapped_vehicle_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2865, runtime_data)->vehicles, _vehicle_list_needler_turret, tag_reference)->index;
		*variant_name = _string_id_empty_string;
		break;
	case _game_variant_turret_vehicle_random:
		do
		{
			remapped_vehicle_index = get_remapped_turret_vehicle_from_setting_index(definition_index, (char)_random_range(get_random_seed_address(), "random turret vehicle", THIS_FILE, 2872, _game_variant_turret_vehicle_machine_gun, _game_variant_turret_vehicle_random), variant_name);
		}
		while (remapped_vehicle_index == NONE);
		break;
	case _game_variant_turret_vehicle_none:
		remapped_vehicle_index = NONE;
		break;
	}

	return remapped_vehicle_index;
}

long c_candy_monitor_manager::remap_vehicle_definition_by_classification(long definition_index, char classification, string_id *variant_name)
{
	long remapped_definition_index = definition_index;

	switch (classification)
	{
	case _netgame_equipment_classification_primary_light_land_vehicle:
		remapped_definition_index = get_remapped_light_land_vehicle_from_setting_index(definition_index, current_game_variant()->primary_light_land_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_secondary_light_land_vehicle:
		remapped_definition_index = get_remapped_light_land_vehicle_from_setting_index(definition_index, current_game_variant()->secondary_light_land_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_primary_heavy_land_vehicle:
		remapped_definition_index = get_remapped_heavy_land_vehicle_from_setting_index(definition_index, current_game_variant()->primary_heavy_land_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_primary_flying_vehicle:
		remapped_definition_index = get_remapped_flying_vehicle_from_setting_index(definition_index, current_game_variant()->primary_flying_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_secondary_heavy_land_vehicle:
		remapped_definition_index = get_remapped_heavy_land_vehicle_from_setting_index(definition_index, current_game_variant()->secondary_heavy_land_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_primary_turret_vehicle:
		remapped_definition_index = get_remapped_turret_vehicle_from_setting_index(definition_index, current_game_variant()->primary_turret_vehicle, variant_name);
		break;
	case _netgame_equipment_classification_secondary_turret_vehicle:
		remapped_definition_index = get_remapped_turret_vehicle_from_setting_index(definition_index, current_game_variant()->secondary_turret_vehicle, variant_name);
		break;
	default:
		match_unreachable(THIS_FILE, 3149);
		break;
	}

	return remapped_definition_index;
}

void c_candy_monitor_manager::initialize_for_new_round()
{
	if (!game_is_predicted())
	{
		scenario *scenario = global_scenario_get();

		if (current_game_variant()->game_engine_flags.test(_game_engine_rounds_reset_map_bit) || game_engine_globals->round_index == 0)
		{
			for (short monitor_index = 0; monitor_index < scenario->netgame_equipment.count; monitor_index++)
			{
				s_candy_monitor *monitor = &m_candy_monitors[monitor_index];

				if (monitor->spawned_object_index != NONE)
				{
					object_delete(monitor->spawned_object_index);
					monitor->spawned_object_index = NONE;
				}
				monitor->respawn_seconds = 1;
				monitor->abandoned_seconds = 0;
			}
		}
	}
}

bool game_engine_vehicle_has_passengers(long vehicle_index);

long game_engine_get_spawn_monitor_count(void);

void game_engine_spawn_monitor_detach(long monitor_index, long object_index);

void game_engine_update_player_always_invis(long player_index);

bool game_engine_in_round(void);

long game_engine_choose_winner_index(void);

void game_engine_end_game_external(void);

void game_engine_end_round_with_winner(long winner_index, bool end_game);

bool game_engine_adjust_player_score(long player_index, long score_adjustment);

void game_engine_recompute_team_score(long team_index, long player_adjustment);

void game_engine_adjust_player_results_statistic(long player_index, bool pass_to_team, long statistic, long score_adjustment);

void game_engine_end_round_internal(bool suppress_round_end_message);

void game_engine_end_game(void);

void game_engine_update_performance_throttles(long player_count);

void game_engine_update(void);

void game_engine_update_player(long player_index);

void game_engine_update_player_no_shield(long player_index);

void game_engine_update_test_end_round(void);

void game_engine_update_team(long team_index);

void game_engine_update_time(void);

void game_engine_update_player_speeds(void);

void game_engine_update_after_game(void);

void game_engine_update_after_game_update_state(void);

void game_engine_update_score_and_standing(void);

void game_engine_client_respond_to_new_state(long new_state)
{
	switch (new_state)
	{
	case _game_engine_state_invalid:
		break;
	case _game_engine_state_in_round:
		game_engine_globals->round_start_time = game_time_get();
		game_engine_reset_player_unit_timers_for_new_round();
		if (current_game_engine() && current_game_variant()->game_engine_index == _game_engine_type_king)
		{
			current_game_engine()->initialize_for_new_round();
		}
		break;
	case _game_engine_state_post_round:
		break;
	case _game_engine_state_between_rounds:
		game_engine_garbage_collect_for_round_switch();
		break;
	}
}

bool game_engine_allow_weapon_pickup(long player_index, long weapon_index)
{
	bool allow = true;

	if (current_game_engine())
	{
		allow = current_game_engine()->allow_weapon_pickup(player_index, weapon_index);
	}

	return allow;
}

void game_engine_player_damaged_player(long attacking_player_index, long damaged_player_index, bool friendly_fire);

void game_engine_player_fired_weapon(long firing_player_index);

short game_engine_notify_shot_fired(long player_index, byte damage_reporting_info);

short game_engine_get_next_shot_id(void);

void game_engine_notify_shot_hit_player(long shooting_player_index, long shot_player_index, short shot_id);

void game_engine_player_killed(long killing_player_index, long dead_player_index, bool friendly_fire, byte damage_reporting_info);

void game_engine_inherit_respawn_timer(long dead_player_index, long current_respawn_time, long minimum_respawn_time);

bool game_engine_player_is_out(long player_index);

bool game_engine_player_is_out_to_force_even_teams(long player_index);

bool game_engine_player_is_out_of_lives(long player_index);

bool game_engine_team_is_out_of_lives(long team_index);

void game_engine_reset_player_respawn_timers(void);

void game_engine_reset_stats_for_round_switch(void);

bool game_engine_should_spawn_player(long player_index);

bool game_engine_running(void)
{
	bool result = current_game_engine() != NULL;

	return result;
}

real game_engine_get_damage_multiplier(long attacker_player_index, long defender_player_index);

bool game_engine_team_is_enemy(short our_team, short other_team)
{
	bool enemy = false;

	if (current_game_engine())
	{
		enemy = current_game_engine()->team_is_enemy(our_team, other_team);
	}

	return enemy;
}

void game_engine_multiplayer_weapon_register(long weapon_index, short multiplayer_weapon_identifier);

void game_engine_multiplayer_weapon_deregister(long weapon_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);
		long tracker_index;

		match_assert(THIS_FILE, 6121, tracker);
		if (tracker->owner_unit_index != NONE)
		{
			game_engine_multiplayer_weapon_drop_internal(weapon_index, weapon->item.inventory_unit_index);
		}
		match_vassert(THIS_FILE, 6128, !weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
		match_assert(THIS_FILE, 6129, tracker->owner_unit_index==NONE);
		match_assert(THIS_FILE, 6130, tracker->owner_player_index==NONE);

		current_game_engine()->multiplayer_weapon_deregister(weapon_index);
		weapon->weapon.flags.set(_weapon_multiplayer_tracking_bit, false);
		weapon->weapon.multiplayer_weapon_identifier = NONE;
		simulation_action_object_update(weapon_index, FLAG(_simulation_weapon_update_multiplayer_weapon_identifier_bit));

		tracker_index = tracker - &game_engine_globals->multiplayer_weapons[0];
		match_assert(THIS_FILE, 6146, tracker_index>=0 && tracker_index<game_engine_globals->multiplayer_weapon_count && tracker_index<NUMBEROF(game_engine_globals->multiplayer_weapons));
		if (tracker_index < game_engine_globals->multiplayer_weapon_count - 1)
		{
			game_engine_globals->multiplayer_weapons[tracker_index] = game_engine_globals->multiplayer_weapons[game_engine_globals->multiplayer_weapon_count - 1];
		}
		game_engine_globals->multiplayer_weapon_count--;
	}
}

void game_engine_multiplayer_weapon_picked_up(long weapon_index, long unit_index);

void game_engine_multiplayer_weapon_dropped(long weapon_index, long unit_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);

		match_vassert(THIS_FILE, 7246, !weapon->item.flags.test(_item_in_unit_inventory_bit), "!TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit)");
		match_assert(THIS_FILE, 7247, weapon->item.inventory_unit_index==NONE);
		game_engine_multiplayer_weapon_drop_internal(weapon_index, unit_index);
	}
}

void game_engine_multiplayer_weapon_handle_player_change(long weapon_index)
{
	if (current_game_engine())
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);

		match_assert(THIS_FILE, 7266, tracker->owner_unit_index==weapon->item.inventory_unit_index);
		if (tracker->owner_unit_index != NONE)
		{
			unit_datum *unit = unit_get(tracker->owner_unit_index);

			tracker->owner_player_index = unit->unit.player_index;
		}
	}
}

void game_engine_multiplayer_weapon_reset(long weapon_index, real_point3d const *position);

static s_multiplayer_weapon_tracker *game_engine_multiplayer_weapon_get_internal(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	s_multiplayer_weapon_tracker *tracker = NULL;

	match_assert(THIS_FILE, 6279, current_game_engine());
	match_vassert(THIS_FILE, 6282, weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit)");
	match_assert(THIS_FILE, 6283, weapon->weapon.multiplayer_weapon_identifier>=0 && weapon->weapon.multiplayer_weapon_identifier<k_multiplayer_maximum_weapon_identifiers);
	for (long tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
	{
		if (game_engine_globals->multiplayer_weapons[tracker_index].weapon_index == weapon_index)
		{
			match_assert(THIS_FILE, 6290, tracker==NULL);
			tracker = &game_engine_globals->multiplayer_weapons[tracker_index];
			match_assert(THIS_FILE, 6294, tracker->multiplayer_weapon_identifier==weapon->weapon.multiplayer_weapon_identifier);
		}
	}
	match_assert(THIS_FILE, 6299, tracker!=NULL);

	return tracker;
}

s_multiplayer_weapon_tracker const *game_engine_multiplayer_weapon_get(short multiplayer_weapon_identifier);

void game_engine_multiplayer_weapon_drop_internal(long weapon_index, long unit_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	s_multiplayer_weapon_tracker *tracker = game_engine_multiplayer_weapon_get_internal(weapon_index);

	match_assert(THIS_FILE, 7380, current_game_engine());
	match_vassert(THIS_FILE, 7387, weapon->weapon.flags.test(_weapon_multiplayer_inventory_flag), "TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_inventory_flag)");
	match_assert(THIS_FILE, 7388, tracker->owner_unit_index!=NONE);
	match_assert(THIS_FILE, 7389, tracker->owner_unit_index==unit_index);

	weapon->weapon.flags.set(_weapon_multiplayer_inventory_flag, false);
	tracker->owner_unit_index = NONE;
	tracker->owner_player_index = NONE;
	current_game_engine()->multiplayer_weapon_dropped(weapon_index, unit_index);
}

void game_engine_multiplayer_weapons_delete_all(void);

#ifdef DEBUG
void game_engine_multiplayer_weapons_verify(void);
#endif

void game_engine_rasterize_message(wchar_t const *message, real alpha, real_point2d const *position);

bool game_engine_scoring_allowed(void);

long game_engine_get_game_object_list(void);

void game_engine_handle_deleted_object(long object_index)
{
	object_datum *object = object_get(object_index);

	if (TEST_FLAG(_object_mask_weapon, object->object.object_identifier.get_type()))
	{
		weapon_datum *weapon = (weapon_datum *)object;

		if (weapon->weapon.flags.test(_weapon_multiplayer_tracking_bit))
		{
			game_engine_multiplayer_weapon_deregister(object_index);
		}
	}
}

void game_engine_unit_entered_vehicle(long unit_index, long vehicle_index);

void game_engine_player_nearby_item(long player_index, long item_index);

void game_engine_add_starting_equipment(long unit_index);

void game_engine_render_nav_points(long user_index)
{
	if (current_game_engine() && user_index != NONE)
	{
		current_game_engine()->render_nav_points(user_index);
	}
}

void game_engine_parse_utf_character(e_utf32 character, wchar_t *buffer, long size)
{
	switch (character)
	{
	case k_round_time_left_utf_character:
	{
		c_static_wchar_string<512> text;
		long time_left_in_seconds = game_engine_globals->round_timer_in_seconds > 0 ? game_engine_globals->round_timer_in_seconds : 0;

		seconds_to_unicode_time_string(time_left_in_seconds, &text);
		usnzprintf(buffer, size, L"%s", text.get_string());
	}
	break;
	default:
		usnzprintf(buffer, size, L"invalid game engine character");
		break;
	}
}

bool game_engine_has_teams(void)
{
	bool has_teams = false;

	if (game_engine_running())
	{
		has_teams = current_game_variant()->game_engine_flags.test(_game_engine_teams_enabled_bit);
	}

	return has_teams;
}

bool game_engine_hud_should_render_team_indicators(void)
{
	bool should_render = false;

	if (game_engine_running())
	{
	}

	return should_render;
}

bool game_engine_player_has_shield(long player_index);

long weapon_definition_index_to_list_index(long definition_index);

long list_index_to_weapon_definition_index(long list_index);

void game_engine_update_player_states(void);

void game_engine_update_player_netdebug_state(void);

void game_engine_update_player_sitting_out(void);

long game_engine_get_player_state_index(long player_index);

void game_engine_get_winning_status(long player_index, bool *winning, bool *tied);

bool game_engine_player_is_nearby(real_point3d const *point, real distance);

bool game_engine_hud_get_state_message(long player_index, wchar_t *buffer, long buffer_length, bool for_hud_rendering);

bool game_engine_get_change_colors(s_player_appearance *appearance, short team_index, real_rgb_color *colors)
{
	long team_index_override = NONE;
	bool custom_colors_used = team_index == NONE;
	bool game_engine_active = false;

	/* the trailing false is needed for the match */
	if (game_engine_running() || appearance->emblem_info.flags.test(_emblem_info_flag_always_visible) || false)
	{
		if (game_engine_has_teams() && team_index >= 0 && team_index < k_multiplayer_team_count)
		{
			team_index_override = team_index;
		}
		game_engine_active = true;
	}

	network_get_player_colors((short)team_index_override, custom_colors_used, appearance, colors);

	return game_engine_active;
}

bool game_engine_get_hud_interface_state(long user_index, game_engine_interface_state *state_data);

void game_engine_get_team_color(long team_index, real_rgb_color *color)
{
	*color = network_get_team_color((short)team_index);
}

void game_engine_set_desired_state(long state_index);

void game_engine_player_depower_active_camo(long player_index);

bool game_engine_hud_should_render_motion_sensor(long player_index);

bool game_engine_test_trait(long player_index, long trait)
{
	bool result = false;

	if (game_engine_running() && !result)
	{
		result = current_game_engine()->test_trait(player_index, trait);
	}

	return result;
}

template<long k_string_length>
void in_game_score_build_block(s_score_data::s_block<k_string_length> *block, wchar_t const *string, long string_length, rectangle2d const *bounds, real_argb_color const *background_color, real_argb_color const *text_color, bool centered);

template<long k_string_length>
void in_game_score_render_block_emblem(s_score_data::s_block<k_string_length> *block);

template<long k_string_length>
void in_game_score_render_block_back(s_score_data::s_block<k_string_length> *block);

template<long k_string_length>
void in_game_score_render_block_netstats(s_score_data::s_block<k_string_length> *block);

template<long k_string_length>
void in_game_score_render_block_text(s_score_data::s_block<k_string_length> *block);

/* the name is a guess */
void in_game_score_initialize_widths(s_score_data *score_data, real scale);

long in_game_score_get_header_name_width(s_score_data *score_data);

long in_game_score_get_team_name_width(s_score_data *score_data);

long in_game_score_get_player_name_width(s_score_data *score_data);

void game_engine_rasterize_in_game_score(long player_index, real alpha);

void in_game_score_render_outline(s_score_data const *score_data, s_score_data::s_player_row const *player_row);

void build_in_game_score_data(long player_index, s_score_data *score_data, real alpha);

void game_engine_generate_title_string(long player_index, long string_length, wchar_t *string);

void build_rectangle_from_origin_and_offset(point2d const *origin, long x, long y, long width, long height, rectangle2d *rectangle);

void build_team_row(point2d const *origin, real alpha, wchar_t const *team_name, long place, long rounds, long score, real_rgb_color const *team_color, bool inactive, s_score_data::s_team_row *team_row, s_score_data *score_data);

void build_player_row(point2d const *origin, real alpha, long player_index, wchar_t const *player_name, long place, long rounds, long score, bool left_game, bool dead, bool no_team, real_rgb_color const *player_color, bool dimmed, s_score_data::s_player_row *player_row, s_score_data *score_data);

real alpha_to_row_alpha(real alpha, long row_index, long row_count);

bool game_engine_hud_should_render_messages(long player_index);

void seconds_to_unicode_time_string(long seconds, c_static_wchar_string<512> *buffer)
{
	long minutes = seconds / 60;
	long seconds_remaining = seconds - minutes * 60;
	c_static_wchar_string<512> minutes_buffer;
	c_static_wchar_string<512> seconds_buffer;

	if (minutes == 0)
	{
		minutes_buffer.print(L" ");
	}
	else
	{
		minutes_buffer.print(L"%d", minutes);
	}
	if (seconds_remaining <= 9)
	{
		seconds_buffer.print(L"0%d", seconds_remaining);
	}
	else
	{
		seconds_buffer.print(L"%d", seconds_remaining);
	}
	buffer->print(L"%s:%s", minutes_buffer.get_string(), seconds_buffer.get_string());
}

long game_engine_variant_get_simulation_protocol(s_game_variant const *variant);

void game_engine_player_configuration_cleanup(long player_index, s_player_configuration *configuration);

void game_engine_predict_resources(void);

bool game_engine_allow_dynamic_lighting(void)
{
	bool allow_dynamic_light = true;

	if (game_engine_running())
	{
		allow_dynamic_light = !TEST_FLAG(game_engine_globals->flags, _game_engine_dynamic_lighting_disabled_bit);
	}

	return allow_dynamic_light;
}

bool game_engine_nearby_player_running_towards_object(long object_index);

bool game_engine_is_team_valid(long team_index)
{
	bool is_team_valid = false;

	if (team_index >= 0 && team_index < k_multiplayer_team_count)
	{
		is_team_valid = TEST_FLAG(game_engine_globals->valid_teams, team_index);
	}

	return is_team_valid;
}

bool game_engine_is_team_active(long team_index);

bool game_engine_is_team_ever_active(long team_index)
{
	bool is_team_ever_active = false;

	if (game_engine_has_teams() && team_index >= 0 && team_index < k_multiplayer_team_count)
	{
		is_team_ever_active = TEST_FLAG(game_engine_globals->ever_active_teams, team_index);
	}

	return is_team_ever_active;
}

bool game_engine_is_team_designator_valid(long team_designator)
{
	bool is_team_designator_valid = false;

	if (team_designator >= 0 && team_designator < k_multiplayer_team_designator_count)
	{
		is_team_designator_valid = TEST_FLAG(game_engine_globals->valid_team_designators, team_designator);
	}

	return is_team_designator_valid;
}

long game_engine_next_valid_team(long team_index)
{
	long next_team_index = NONE;
	long team_count;

	for (team_count = 0; team_count < k_multiplayer_team_count - 1; team_count++)
	{
		team_index++;
		if (team_index == k_multiplayer_team_count)
		{
			team_index = 0;
		}

		if (game_engine_is_team_valid(team_index))
		{
			next_team_index = team_index;
			break;
		}
	}

	return next_team_index;
}

long game_engine_next_active_team(long input_team_index)
{
	long next_team_index = NONE;

	for (long team_count = 0; team_count < k_multiplayer_team_count - 1; team_count++)
	{
		input_team_index++;
		if (input_team_index == k_multiplayer_team_count)
		{
			input_team_index = 0;
		}

		if (TEST_FLAG(game_engine_globals->active_teams, input_team_index))
		{
			next_team_index = input_team_index;
			break;
		}
	}

	return next_team_index;
}

long game_engine_round_time_get(void)
{
	return _tmpl_MAX<long>(0, game_time_get() - game_engine_globals->round_start_time);
}

long game_engine_compare_scores(long score_a, long score_b);

long game_engine_compare_players(long player_index_a, long player_index_b, bool full_compare);

long game_engine_compare_teams(long team_index_a, long team_index_b, bool full_compare);

void game_engine_get_in_game_string(string_id string, c_static_wchar_string<512> *text);

void game_engine_get_universal_string(string_id string, c_static_wchar_string<512> *text)
{
	s_game_globals *globals = scenario_try_and_get_game_globals();

	if (globals && globals->multiplayer_globals.index != NONE)
	{
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, globals->multiplayer_globals.index);
		s_multiplayer_universal_globals_definition *universal_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10541, multiplayer_globals)->universal, 0, s_multiplayer_universal_globals_definition);
		match_assert(THIS_FILE, 10543, universal_data);

		if (universal_data->multiplayer_text.index != NONE)
		{
			string_list_get_normal_string(universal_data->multiplayer_text.index, string, text);
		}
	}
}

void game_engine_update_player_target(long player_index);

void game_engine_render_debug(void);

void game_engine_globals_set_simulation_entity(long entity_index)
{
	match_assert(THIS_FILE, 10631, current_game_engine());

	game_engine_globals->simulation_entity_index = entity_index;
}

long game_engine_globals_get_simulation_entity(void)
{
	long entity_index = NONE;

	if (current_game_engine())
	{
		entity_index = game_engine_globals->simulation_entity_index;
	}

	return entity_index;
}

void game_engine_globals_set_statborg_simulation_entity(long entity_index)
{
	match_assert(THIS_FILE, 10653, current_game_engine());

	game_engine_globals->statborg_simulation_entity_index = entity_index;
}

long game_engine_globals_get_statborg_simulation_entity(void)
{
	long entity_index = NONE;

	if (current_game_engine())
	{
		entity_index = game_engine_globals->statborg_simulation_entity_index;
	}

	return entity_index;
}

void game_engine_globals_set_player_entity(short absolute_player_index, long entity_index)
{
	match_assert(THIS_FILE, 10676, current_game_engine());
	match_assert(THIS_FILE, 10677, absolute_player_index>=0 && absolute_player_index<k_maximum_multiplayer_players);

	game_engine_globals->player_simulation_entity_indices[absolute_player_index] = entity_index;
}

long game_engine_globals_get_player_entity(short absolute_player_index);

long game_engine_globals_get_simulation_entity_type(void);

void game_engine_globals_build_simulation_baseline(long state_data_size, void *state_data);

void game_engine_globals_build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data);

bool game_engine_globals_apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data);

void game_engine_globals_build_player_baseline(short player_absolute_index, long state_data_size, void *state_data);

void game_engine_globals_build_player_update(short player_absolute_index, unsigned long *update_mask, long state_data_size, void *state_data);

bool game_engine_globals_apply_player_update(short player_absolute_index, unsigned long update_mask, long state_data_size, void const *state_data);

c_game_statborg *game_engine_get_statborg(void);

void game_engine_globals_build_statborg_baseline(long state_data_size, void *state_data);

void game_engine_globals_build_statborg_update(unsigned long *update_mask, long state_data_size, void *state_data);

bool game_engine_globals_apply_statborg_update(unsigned long update_mask, long state_data_size, void const *state_data);

void game_engine_promote_to_simulation_authority(void);

void game_engine_detach_from_simulation(void)
{
	game_engine_globals->simulation_entity_index = NONE;
	game_engine_globals->statborg_simulation_entity_index = NONE;
	game_engine_globals->player_simulation_entity_indices.set_all(NONE);
}

long game_engine_get_time_left_in_ticks(bool inside_update);

bool game_engine_build_player_nav_point(long player_index, s_waypoint_arrow_draw_data *arrow_data);

void game_engine_set_player_waypoint_action(long player_index, char action);

void update_player_waypoint_data(long player_index);

long game_engine_object_get_emblem_player(long object_index)
{
	long player_index = NONE;

	player_index = player_index_from_unit_index(object_index);
	if (player_index == NONE && TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_biped))
	{
		unit_datum *unit = unit_get(object_index);

		if (unit->unit.last_player_index != NONE && datum_try_and_get(player_data, unit->unit.last_player_index))
		{
			player_index = unit->unit.last_player_index;
		}
	}

	if (player_index == NONE && current_game_engine())
	{
		player_index = current_game_engine()->object_get_emblem_player(object_index);
	}

	return player_index;
}

bool game_engine_weapon_is_bomb(long weapon_index);

real game_engine_bomb_get_arming_theta(long weapon_index)
{
	real result = 0.0f;

	if (current_game_variant()->game_engine_index == _game_engine_type_assault)
	{
		return ctf_bomb_get_arming_theta(weapon_index);
	}

	return result;
}

bool game_engine_game_object_has_fallen_too_far(long object_index);

void game_engine_respond_to_betrayal(long dead_player_index, long killing_player_index);

bool game_engine_player_is_dead_and_betrayed_by_griefer(long player_index, long *griefer_player_index);

void game_engine_boot_player(long booted_player_index);

real game_engine_get_user_fade_to_black_amount(long user_index);

static real game_engine_get_scoreboard_alpha(long user_index)
{
	real alpha = game_ticks_to_seconds((real)local_game_engine_globals.scoreboard_fade_ticks[user_index]) / k_scoreboard_fade_seconds;

	alpha = PIN(alpha, 0.0f, 1.0f);

	return alpha;
}

void game_engine_update_talkers(void);

long game_engine_get_current_talker(long user_index);

bool game_engine_hud_should_not_fade_messages(long user_index)
{
	bool result = false;

	if (current_game_engine())
	{
		result = TEST_FLAG(game_engine_globals->fade_to_black_cache_latch, user_index);
	}

	return result;
}

bool game_engine_restricts_object_creation_from_effects(void);

/* The weapons, grenades and one vehicle of the multiplayer get other values than the tags have (the changes of the later title updates of the Xbox).
The name of the function is a guess. */
void game_engine_fix_multiplayer_tags(void);
