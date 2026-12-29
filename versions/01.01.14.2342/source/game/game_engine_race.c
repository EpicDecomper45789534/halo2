/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_engine.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_globals.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/items.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\game_engine_race.c"

enum
{
	MAXIMUM_RACE_FLAGS = 32,
	MAXIMUM_DELETED_RACE_VEHICLES = 32,
	MAXIMUM_SPAWNED_RACE_VEHICLES = 8
};

enum
{
	_netgame_flag_race_track = 3,
	_netgame_flag_race_vehicle
};

enum
{
	_race_type_normal = 0,
	_race_type_any_order,
	_race_type_flag_rally
};

enum
{
	_race_team_scoring_min = 0,
	_race_team_scoring_max,
	_race_team_scoring_accumulate
};

enum
{
	_multiplayer_vehicle_warthog = 0,
	_multiplayer_vehicle_ghost,
	_multiplayer_vehicle_scorpion
};

enum
{
	_game_engine_vehicles_default = 0,
	_game_engine_vehicles_none,
	_game_engine_vehicles_warthog,
	_game_engine_vehicles_ghost,
	_game_engine_vehicles_tank
};

enum
{
	race_message_you_completed_a_lap = game_engine_message_count,
	race_message_ally_completed_a_lap,
	race_message_enemy_completed_a_lap,
	race_message_you_touched_a_flag_rally,
	race_message_ally_touched_a_flag_rally,
	race_message_enemy_touched_a_flag_rally,
	race_message_new_best_lap_time
};

/* ---------- types */

struct race_globals
{
	unsigned long lap_completed_value;
	long first_flag[MULTIPLAYER_MAXIMUM_PLAYERS];
	unsigned long lap_bit_vector[MULTIPLAYER_MAXIMUM_PLAYERS];
	long rally_flag;
	long team_laps[MULTIPLAYER_MAXIMUM_PLAYERS];
	long vehicle_sound_timeout;
	boolean vehicles_have_been_added;
};

/* ---------- prototypes */

static void race_engine_dispose(void);
static void delete_all_vehicles(void);
static long race_get_vehicle_to_spawn(long vehicle_number);
void race_flags_make_unique(void);
static void race_engine_dispose_from_old_map(void);
static void race_engine_player_added(long player_index);
static void race_engine_game_ending(void);
static void race_engine_game_starting(void);
static void race_engine_statistics_append(struct game_statistics *destination, struct game_statistics *source);
static void race_engine_handle_client_message(long client_index, void *message, short size);
static void race_engine_handle_server_message(void *message, short size);
static void race_engine_pregame_post_rasterize(void);
static void race_engine_post_rasterize(void);
static void race_complete_lap(long player_index);
static boolean can_touch_team(long player_index, long team_index);
static void race_engine_weapon_update(long weapon_index, struct weapon_datum *weapon);
static boolean race_team_can_win_game(long team_index);
static void build_player_speeds(void);
static void race_engine_player_damaged_player(long causing_player_index, long damaged_player_index, boolean melee);
static void race_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire);
static boolean race_engine_display_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size);
static void race_engine_prespawn_player_update(long player_index);
static boolean race_goal_matches_player(long player_index, long goal_index);
static long count_bits_32(long value);
static long race_engine_get_score(long player_index, enum get_score_type type);
static unsigned short *race_get_score_string(long player_index, unsigned short *buffer);
static unsigned short *race_get_score_header_string(unsigned short *buffer);
static unsigned short *race_get_team_score_string(long team_index, unsigned short *buffer);
static long race_engine_did_player_win(long player_index);
static long find_closest_vehicle(real_point3d const *point, long const *ignore_these, long ignore_these_count);
static void create_race_vehicles(void);
static long new_rally_flag(long old_flag);
static void race_touch_flag(long player_index, long netgame_flag_index);
static void race_engine_player_update(long player_index);
static void race_engine_update(void);
static boolean race_engine_initialize_for_new_map(void);

/* ---------- globals */

struct game_engine race_engine =
{
	"race",
	_game_engine_race,
	race_engine_dispose,
	race_engine_initialize_for_new_map,
	race_engine_dispose_from_old_map,
	race_engine_player_added,
	race_engine_game_ending,
	race_engine_game_starting,
	race_engine_statistics_append,
	race_engine_handle_client_message,
	race_engine_handle_server_message,
	race_engine_pregame_post_rasterize,
	race_engine_post_rasterize,
	race_engine_player_update,
	race_engine_weapon_update,
	NULL,
	NULL,
	race_engine_update,
	race_engine_get_score,
	race_get_score_string,
	race_get_score_header_string,
	race_get_team_score_string,
	NULL,
	race_engine_player_damaged_player,
	race_engine_player_killed_player,
	race_engine_display_score,
	NULL,
	race_engine_prespawn_player_update,
	NULL,
	NULL,
	race_goal_matches_player,
	NULL,
	NULL,
	race_engine_did_player_win
};

static struct race_globals race_globals;

extern long timeout_for_endgame_sound;

/* ---------- code */

static void race_engine_dispose(void)
{
}

static void delete_all_vehicles(void)
{
	struct object_iterator iterator;
	long object_indices[MAXIMUM_DELETED_RACE_VEHICLES];
	long vehicle_count = 0;
	long vehicle_index;

	object_iterator_new(&iterator, _object_mask_vehicle, 0);
	while (object_iterator_next(&iterator))
	{
		if (vehicle_count < MAXIMUM_DELETED_RACE_VEHICLES)
		{
			object_indices[vehicle_count] = iterator.index;
			vehicle_count++;
		}
	}

	for (vehicle_index = 0; vehicle_index < vehicle_count; vehicle_index++)
	{
		object_delete(object_indices[vehicle_index]);
	}
}

static long race_get_vehicle_to_spawn(long vehicle_number)
{
	struct scenario *scenario = global_scenario_get();
	struct game_globals *game_globals = scenario_get_game_globals();
	struct game_globals_multiplayer_information *multiplayer_information =
		TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information);
	struct tag_reference *warthog = TAG_BLOCK_GET_ELEMENT(&multiplayer_information->vehicles, _multiplayer_vehicle_warthog, struct tag_reference);
	struct tag_reference *ghost = TAG_BLOCK_GET_ELEMENT(&multiplayer_information->vehicles, _multiplayer_vehicle_ghost, struct tag_reference);
	struct tag_reference *tank = TAG_BLOCK_GET_ELEMENT(&multiplayer_information->vehicles, _multiplayer_vehicle_scorpion, struct tag_reference);
	long definition_index = NONE;

	switch (game_engine_get_variant()->universal_variant.vehicle_set)
	{
	case _game_engine_vehicles_default:
		if (vehicle_number == 0)
		{
			definition_index = warthog->index;
		}
		else if (vehicle_number == 1)
		{
			definition_index = tank->index;
		}
		else if (vehicle_number < 6)
		{
			definition_index = ghost->index;
		}
		break;
	case _game_engine_vehicles_warthog:
		definition_index = vehicle_number < 4 ? warthog->index : NONE;
		break;
	case _game_engine_vehicles_ghost:
		definition_index = vehicle_number < 8 ? ghost->index : NONE;
		break;
	case _game_engine_vehicles_tank:
		definition_index = vehicle_number < 4 ? tank->index : NONE;
		break;
	}

	return definition_index;
}

void race_flags_make_unique(void)
{
	struct scenario *scenario = global_scenario_get();
	unsigned long used_flags = 0;
	short flag_index;

	for (flag_index = 0; flag_index < scenario->netgame_flags.count; flag_index++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, struct scenario_netgame_flag);

		if (flag->type == _netgame_flag_race_track && flag->team_index >= 0 && flag->team_index < MAXIMUM_RACE_FLAGS)
		{
			if (TEST_FLAG(used_flags, flag->team_index))
			{
				long index;

				for (index = 0; index < MAXIMUM_RACE_FLAGS; index++)
				{
					if (!TEST_FLAG(used_flags, index))
					{
						SET_FLAG(used_flags, flag->team_index, TRUE);
						break;
					}
				}
				flag->team_index = (short)index;
			}
			else
			{
				SET_FLAG(used_flags, flag->team_index, TRUE);
			}
		}
	}
}

static void race_engine_dispose_from_old_map(void)
{
}

static void race_engine_player_added(long player_index)
{
	struct player_datum *player = player_get(player_index);

	player->multiplayer.special = 0;
}

static void race_engine_game_ending(void)
{
}

static void race_engine_game_starting(void)
{
}

static void race_engine_statistics_append(struct game_statistics *destination, struct game_statistics *source)
{
}

static void race_engine_handle_client_message(long client_index, void *message, short size)
{
}

static void race_engine_handle_server_message(void *message, short size)
{
}

static void race_engine_pregame_post_rasterize(void)
{
}

static void race_engine_post_rasterize(void)
{
}

static void race_complete_lap(long player_index)
{
	struct player_datum *player = player_get(player_index);
	long current_lap_time = game_time_get() - player->multiplayer.special;
	struct data_iterator iterator;
	struct player_datum *other_player;
	long team_laps;

	race_globals.lap_bit_vector[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] = 0;
	game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer_end);
	player->statistics.multiplayer_statistics.race.last_time = (short)current_lap_time;

	if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
	{
		game_show_score_you_ally_enemy(player_index, race_message_you_touched_a_flag_rally, race_message_ally_touched_a_flag_rally,
			race_message_enemy_completed_a_lap, player_index);
	}
	else
	{
		game_show_score_you_ally_enemy(player_index, race_message_you_completed_a_lap, race_message_ally_completed_a_lap,
			race_message_enemy_completed_a_lap, player_index);
	}

	if (player->statistics.multiplayer_statistics.race.lap_count == 0)
	{
		player->statistics.multiplayer_statistics.race.best_time = (short)current_lap_time;
	}
	else if (current_lap_time < player->statistics.multiplayer_statistics.race.best_time)
	{
		player->statistics.multiplayer_statistics.race.best_time = (short)current_lap_time;
		if (game_engine_get_variant()->game_engine_variant.race.race_type != _race_type_flag_rally)
		{
			game_show_score_extended(player_index, race_message_new_best_lap_time, player_index);
		}
	}

	player->statistics.multiplayer_statistics.race.lap_count++;
	player->multiplayer.special = game_time_get();
	team_laps = player->statistics.multiplayer_statistics.race.lap_count;

	data_iterator_new(&iterator, player_data);

	if (game_engine_get_variant()->game_engine_variant.race.team_scoring == _race_team_scoring_accumulate)
	{
		team_laps = 0;
	}

	while ((other_player = data_iterator_next(&iterator)) != NULL)
	{
		if (player->team_index == other_player->team_index)
		{
			long laps = other_player->statistics.multiplayer_statistics.race.lap_count;

			switch (game_engine_get_variant()->game_engine_variant.race.team_scoring)
			{
			case _race_team_scoring_min:
				team_laps = MIN(team_laps, laps);
				break;
			case _race_team_scoring_max:
				team_laps = MAX(team_laps, laps);
				break;
			case _race_team_scoring_accumulate:
				team_laps += laps;
				break;
			default:
				match_unreachable(THIS_FILE, 584);
				break;
			}
		}
	}

	if (team_laps > race_globals.team_laps[player->team_index])
	{
		race_globals.team_laps[player->team_index] = team_laps;
	}

	if (race_globals.team_laps[player->team_index] >= game_engine_get_variant()->universal_variant.score_to_win)
	{
		game_engine_end_game();
	}
}

static boolean can_touch_team(long player_index, long team_index)
{
	struct player_datum *player = player_get(player_index);
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);
	boolean result = TRUE;
	unsigned long flags_remaining = race_globals.lap_completed_value & ~race_globals.lap_bit_vector[absolute_player_index];

	if (team_index >= MAXIMUM_RACE_FLAGS)
	{
		result = FALSE;
	}
	else if (player->statistics.multiplayer_statistics.race.lap_count >= game_engine_get_variant()->universal_variant.score_to_win)
	{
		result = FALSE;
	}
	else if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
	{
		result = race_globals.rally_flag == team_index;
	}
	else if (race_globals.lap_bit_vector[absolute_player_index] == race_globals.lap_completed_value)
	{
		result = team_index == race_globals.first_flag[absolute_player_index];
	}
	else if (!TEST_FLAG(flags_remaining, team_index))
	{
		result = FALSE;
	}
	else if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_normal)
	{
		long itr;

		for (itr = 0; itr < MAXIMUM_RACE_FLAGS; itr++)
		{
			if (itr == team_index)
			{
				result = TRUE;
				break;
			}
			if (TEST_FLAG(flags_remaining, itr))
			{
				result = FALSE;
				break;
			}
		}

		match_assert(THIS_FILE, 650, itr < MAXIMUM_RACE_FLAGS);
	}
	else
	{
		result = TRUE;
	}

	return result;
}

static void race_engine_weapon_update(long weapon_index, struct weapon_datum *weapon)
{
}

static boolean race_team_can_win_game(long team_index)
{
	boolean can_win = TRUE;

	if (game_engine_get_variant()->game_engine_variant.race.team_scoring == _race_team_scoring_min)
	{
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);
		while ((player = data_iterator_next(&iterator)) != NULL)
		{
			if (player->team_index == team_index &&
				player->statistics.multiplayer_statistics.race.lap_count < game_engine_get_variant()->universal_variant.score_to_win &&
				(game_engine_player_is_out_of_lives(iterator.index) || player->quit_out_of_game))
			{
				can_win = FALSE;
			}
		}
	}

	return can_win;
}

static void build_player_speeds(void)
{
	struct data_iterator iterator;
	struct player_datum *player;
	long maximum_laps = 0;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		maximum_laps = MAX(maximum_laps, player->statistics.multiplayer_statistics.race.lap_count);
	}

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		real speed_multiplier = 1.0f;
		long laps_behind = maximum_laps - player->statistics.multiplayer_statistics.race.lap_count;

		if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
		{
			laps_behind /= 3;
		}

		if (laps_behind >= 2)
		{
			speed_multiplier = 1.2f;
		}
		else if (laps_behind >= 1)
		{
			speed_multiplier = 1.1f;
		}

		player->multiplayer.speed_multiplier = speed_multiplier;
	}
}

static void race_engine_player_damaged_player(long causing_player_index, long damaged_player_index, boolean melee)
{
}

static void race_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire)
{
}

static boolean race_engine_display_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size)
{
	struct player_datum *player = NULL;
	boolean handled = TRUE;

	switch (message)
	{
	case game_engine_message_show_score:
	case race_message_you_completed_a_lap:
	case race_message_ally_completed_a_lap:
	case race_message_enemy_completed_a_lap:
	case race_message_ally_touched_a_flag_rally:
	case race_message_enemy_touched_a_flag_rally:
	case race_message_new_best_lap_time:
		player = player_get(message_data);
		break;
	}

	switch (message)
	{
	case race_message_you_touched_a_flag_rally:
		ustrncpy(buffer, game_engine_get_multiplayer_text(167), buffer_size);
		break;
	case race_message_ally_touched_a_flag_rally:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(168), player->name);
		break;
	case race_message_enemy_touched_a_flag_rally:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(169), player->name);
		break;
	case race_message_you_completed_a_lap:
	{
		long last_lap_time = player_get(message_data)->statistics.multiplayer_statistics.race.last_time;

		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(170),
			player->statistics.multiplayer_statistics.race.lap_count + 1, (real)last_lap_time / TICKS_PER_SECOND);
		break;
	}
	case race_message_ally_completed_a_lap:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(171), player->name,
			player->statistics.multiplayer_statistics.race.lap_count + 1);
		break;
	case race_message_enemy_completed_a_lap:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(172), player->name,
			player->statistics.multiplayer_statistics.race.lap_count);
		break;
	case race_message_new_best_lap_time:
	{
		long best_lap_time = player_get(message_data)->statistics.multiplayer_statistics.race.best_time;

		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(173), (real)best_lap_time / TICKS_PER_SECOND);
		break;
	}
	case game_engine_message_show_score:
		if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
		{
			short lap_count = player->statistics.multiplayer_statistics.race.lap_count;

			if (lap_count == 1)
			{
				unsigned short *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));

				usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(174), place_name);
			}
			else
			{
				usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(175), get_place_name(game_engine_get_place(player_index, _get_score_team)), lap_count);
			}
		}
		else
		{
			if (player->statistics.multiplayer_statistics.race.lap_count + 1 > game_engine_get_variant()->universal_variant.score_to_win)
			{
				unsigned short *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));

				usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(176), place_name);
			}
			else
			{
				usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(177), get_place_name(game_engine_get_place(player_index, _get_score_team)),
					player->statistics.multiplayer_statistics.race.lap_count + 1, game_engine_get_variant()->universal_variant.score_to_win);
			}
		}
		break;
	default:
		handled = FALSE;
		break;
	}

	return handled;
}

static void race_engine_prespawn_player_update(long player_index)
{
}

static boolean race_goal_matches_player(long player_index, long goal_index)
{
	struct player_datum *player = player_get(player_index);
	boolean result = FALSE;

	if (!TEST_FLAG(race_globals.lap_completed_value, goal_index))
	{
		match_assert(THIS_FILE, 1086, !"race goal matches player called on an invalid goal");
	}
	else
	{
		result = can_touch_team(player_index, goal_index);
	}

	return result;
}

static long count_bits_32(long value)
{
	long bit_count = 0;
	long index;

	for (index = 0; index < 32; index++)
	{
		if (TEST_FLAG(value, index))
		{
			bit_count++;
		}
	}

	return bit_count;
}

static long race_engine_get_score(long player_index, enum get_score_type type)
{
	struct player_datum *player = player_get(player_index);
	long score;

	if (type == _get_score_team)
	{
		score = race_globals.team_laps[player->team_index];
	}
	else
	{
		long team_index = player->team_index;
		long laps_completed = player->statistics.multiplayer_statistics.race.lap_count;
		long flag_count = count_bits_32(race_globals.lap_bit_vector[team_index]);

		score = laps_completed * (MAXIMUM_RACE_FLAGS + 1) + flag_count;
	}

	return score;
}

static unsigned short *race_get_score_string(long player_index, unsigned short *buffer)
{
	struct player_datum *player = player_get(player_index);

	usprintf(buffer, L"%d", player->statistics.multiplayer_statistics.race.lap_count);

	return buffer;
}

static unsigned short *race_get_score_header_string(unsigned short *buffer)
{
	ustrcpy(buffer, game_engine_get_multiplayer_text(game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally ? 178 : 25));

	return buffer;
}

static unsigned short *race_get_team_score_string(long team_index, unsigned short *buffer)
{
	usprintf(buffer, L"%d", race_globals.team_laps[team_index]);

	return buffer;
}

static long race_engine_did_player_win(long player_index)
{
	long result;

	if (game_engine_has_teams())
	{
		struct player_datum *player = player_get(player_index);
		boolean can_team_win[2];

		can_team_win[0] = race_team_can_win_game(0);
		can_team_win[1] = race_team_can_win_game(1);

		if (can_team_win[0] != can_team_win[1])
		{
			result = can_team_win[player->team_index] != 0;
		}
		else if (!can_team_win[0])
		{
			match_assert(THIS_FILE, 1196, !can_team_win[1]);
			result = NONE;
		}
		else
		{
			result = game_engine_did_player_win_default(player_index);
		}
	}
	else
	{
		result = game_engine_did_player_win_default(player_index);
	}

	return result;
}

static long find_closest_vehicle(real_point3d const *point, long const *ignore_these, long ignore_these_count)
{
	real closest_distance = 1000000.0f;
	long closest_vehicle = NONE;
	struct scenario *scenario = global_scenario_get();
	struct game_globals *game_globals = scenario_get_game_globals();
	struct game_globals_multiplayer_information *multiplayer_information =
		TAG_BLOCK_GET_ELEMENT(&game_globals->multiplayer_information, 0, struct game_globals_multiplayer_information);
	long flag_index;

	for (flag_index = 0; flag_index < scenario->netgame_flags.count; flag_index++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, struct scenario_netgame_flag);

		if (flag->type == _netgame_flag_race_vehicle)
		{
			boolean ignore = FALSE;
			long ignore_index;
			real distance;

			for (ignore_index = 0; ignore_index < ignore_these_count; ignore_index++)
			{
				if (flag_index == ignore_these[ignore_index])
				{
					ignore = TRUE;
					break;
				}
			}

			if (ignore)
			{
				continue;
			}

			if (!point)
			{
				return flag_index;
			}

			distance = distance_squared3d(point, &flag->position);
			if (distance < closest_distance)
			{
				closest_distance = distance;
				closest_vehicle = flag_index;
			}
		}
	}

	return closest_vehicle;
}

static void create_race_vehicles(void)
{
	struct scenario *scenario = global_scenario_get();
	long vehicles[MAXIMUM_SPAWNED_RACE_VEHICLES] = { NONE };
	struct data_iterator iterator;
	struct player_datum *player;
	long flag_count = 0;
	long vehicle_number;

	data_iterator_new(&iterator, player_data);
	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		struct unit_datum *unit = player->unit_index != NONE ? unit_get(player->unit_index) : NULL;
		long flag_index;

		if (flag_count == MAXIMUM_SPAWNED_RACE_VEHICLES)
		{
			break;
		}

		if (unit)
		{
			flag_index = find_closest_vehicle(&unit->object.position, vehicles, flag_count);
		}
		else
		{
			flag_index = find_closest_vehicle(NULL, vehicles, flag_count);
		}

		if (flag_index == NONE)
		{
			break;
		}

		vehicles[flag_count++] = flag_index;
	}

	for (vehicle_number = 0; vehicle_number < flag_count; vehicle_number++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, vehicles[vehicle_number], struct scenario_netgame_flag);
		long definition_index = race_get_vehicle_to_spawn(vehicle_number);

		if (definition_index != NONE)
		{
			struct object_placement_data placement_data;

			object_placement_data_new(&placement_data, definition_index, NONE);
			placement_data.position = flag->position;
			vector3d_from_angle(&placement_data.forward, flag->facing);
			object_new(&placement_data);
			race_globals.vehicles_have_been_added = TRUE;
		}
	}
}

static long new_rally_flag(long old_flag)
{
	long new_flag = NONE;
	struct scenario *scenario = global_scenario_get();
	long count = count_bits_32(race_globals.lap_completed_value);
	long flag_index;

	if (old_flag != NONE)
	{
		count--;
	}

	match_assert(THIS_FILE, 680, count > 0);

	count = seed_random_range(get_global_random_seed_address(), 0, (short)count);

	for (flag_index = 0; flag_index < scenario->netgame_flags.count; flag_index++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, struct scenario_netgame_flag);

		if (flag->type == _netgame_flag_race_track && flag->team_index != old_flag)
		{
			if (count == 0)
			{
				new_flag = flag->team_index;
				break;
			}
			count--;
		}
	}

	match_assert(THIS_FILE, 701, new_flag != NONE);

	return new_flag;
}

static void race_touch_flag(long player_index, long netgame_flag_index)
{
	struct scenario *scenario = global_scenario_get();
	struct scenario_netgame_flag *netgame_flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, netgame_flag_index, struct scenario_netgame_flag);
	long team_index = netgame_flag->team_index;

	if (can_touch_team(player_index, team_index))
	{
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

		game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer);

		if (race_globals.first_flag[absolute_player_index] == NONE)
		{
			match_assert(THIS_FILE, 724, _race_type_normal != game_engine_get_variant()->game_engine_variant.race.race_type);
			race_globals.first_flag[absolute_player_index] = netgame_flag->team_index;
		}

		if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
		{
			race_complete_lap(player_index);
			race_globals.rally_flag = new_rally_flag(race_globals.rally_flag);
		}
		else
		{
			unsigned long *lap_bit_vector = &race_globals.lap_bit_vector[absolute_player_index];

			if (*lap_bit_vector == race_globals.lap_completed_value)
			{
				race_complete_lap(player_index);
			}
			else
			{
				match_assert(THIS_FILE, 746, !TEST_FLAG(*lap_bit_vector, team_index));
				SET_FLAG(*lap_bit_vector, team_index, TRUE);
				match_assert(THIS_FILE, 750, !(*lap_bit_vector & ~race_globals.lap_completed_value));
			}
		}
	}
}

static void race_engine_player_update(long player_index)
{
	struct player_datum *player = player_get(player_index);

	game_engine_state_message(player_index, game_engine_message_show_score, player_index);

	if (player->unit_index != NONE && game_engine_can_score())
	{
		struct unit_datum *unit = unit_get(player->unit_index);
		long flag_index;

		if (unit->object.parent_object_index != NONE)
		{
			struct unit_datum *vehicle = unit_get(unit->object.parent_object_index);

			flag_index = find_netgame_flag(&vehicle->object.bounding_sphere_center, 2.5f, 0.0f, _netgame_flag_race_track, NONE);
		}
		else
		{
			flag_index = find_netgame_flag(&unit->object.bounding_sphere_center, 1.5f, 0.6f, _netgame_flag_race_track, NONE);
		}

		if (flag_index != NONE)
		{
			race_touch_flag(player_index, flag_index);
		}
	}
}

static void race_engine_update(void)
{
	if (game_time_get() == 2)
	{
		delete_all_vehicles();
		create_race_vehicles();
		game_engine_play_multiplayer_sound(game_engine_has_teams() ? _multiplayer_sound_team_race : _multiplayer_sound_race);

		if (race_globals.vehicles_have_been_added)
		{
			switch (game_engine_get_variant()->universal_variant.vehicle_set)
			{
			case _game_engine_vehicles_default:
				game_engine_play_multiplayer_sound(_multiplayer_sound_warthog);
				game_engine_play_multiplayer_sound(_multiplayer_sound_ghost);
				game_engine_play_multiplayer_sound(_multiplayer_sound_scorpion);
				break;
			case _game_engine_vehicles_warthog:
				game_engine_play_multiplayer_sound(_multiplayer_sound_warthog);
				break;
			case _game_engine_vehicles_ghost:
				game_engine_play_multiplayer_sound(_multiplayer_sound_ghost);
				break;
			case _game_engine_vehicles_tank:
				game_engine_play_multiplayer_sound(_multiplayer_sound_scorpion);
				break;
			}
		}
	}

	if (game_engine_has_teams())
	{
		if (!race_team_can_win_game(0))
		{
			game_engine_end_game();
		}
		if (!race_team_can_win_game(1))
		{
			game_engine_end_game();
		}
	}

	build_player_speeds();
}

static boolean race_engine_initialize_for_new_map(void)
{
	long first_flag = MAXIMUM_RACE_FLAGS;
	struct scenario *scenario = global_scenario_get();
	long flag_index;

	race_flags_make_unique();
	race_globals.vehicles_have_been_added = FALSE;
	csmemset(&race_globals, 0, sizeof(race_globals));
	timeout_for_endgame_sound = TICKS_PER_SECOND;

	for (flag_index = 0; flag_index < scenario->netgame_flags.count; flag_index++)
	{
		struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, struct scenario_netgame_flag);

		if (flag->type == _netgame_flag_race_track)
		{
			if (flag->team_index >= MAXIMUM_RACE_FLAGS)
			{
				error(_error_silent, "one of the netgameflags that defines the track was out of the legal range 0..%d", MAXIMUM_RACE_FLAGS);
			}
			else
			{
				first_flag = MIN(first_flag, flag->team_index);
				SET_FLAG(race_globals.lap_completed_value, flag->team_index, TRUE);
				game_engine_set_goal_position(flag->team_index, &flag->position, 0.0f, "flag_blue", NONE, NONE, NONE);
			}
		}
	}

	if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_flag_rally)
	{
		race_globals.rally_flag = new_rally_flag(NONE);
	}
	else if (game_engine_get_variant()->game_engine_variant.race.race_type == _race_type_normal)
	{
		long player_index;

		for (player_index = 0; player_index < MULTIPLAYER_MAXIMUM_PLAYERS; player_index++)
		{
			race_globals.first_flag[player_index] = first_flag;
		}
	}
	else
	{
		long player_index;

		for (player_index = 0; player_index < MULTIPLAYER_MAXIMUM_PLAYERS; player_index++)
		{
			race_globals.first_flag[player_index] = NONE;
		}
	}

	return TRUE;
}
