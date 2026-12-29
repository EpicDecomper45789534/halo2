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

#define THIS_FILE "c:\\halo\\SOURCE\\game\\game_engine_oddball.c"

enum
{
	_netgame_flag_oddball_ball_spawn = 2
};

enum
{
	_weapon_definition_only_one_bit = 3
};

enum
{
	_weapon_multiplayer_flag_bit = 6
};

enum
{
	_oddball_normal = 0,
	_oddball_magic,
	_oddball_terminator
};

enum
{
	_oddball_speed_slow = 0,
	_oddball_speed_normal,
	_oddball_speed_faster
};

enum
{
	_game_trait_invisible = 1
};

enum
{
	oddball_message_you_have_the_ball = game_engine_message_count,
	oddball_message_ally_has_the_ball,
	oddball_message_enemy_has_the_ball,
	oddball_message_you_are_it,
	oddball_message_ally_is_it,
	oddball_message_enemy_is_it,
	oddball_message_ball_was_reset,
	oddball_message_enemy_has_the_ball_tick,
	oddball_message_ally_has_the_ball_tick,
	oddball_message_you_have_the_ball_tick
};

/* ---------- types */

struct oddball_globals
{
	long score_to_win;
	long team_score[MULTIPLAYER_MAXIMUM_PLAYERS];
	long individual_score[MULTIPLAYER_MAXIMUM_PLAYERS];
	long ball_spawn_timer[MULTIPLAYER_MAXIMUM_PLAYERS];
	long current_ball_owner[MULTIPLAYER_MAXIMUM_PLAYERS];
};

/* ---------- prototypes */

static void oddball_engine_dispose(void);
static void oddball_engine_dispose_from_old_map(void);
static void oddball_engine_player_added(long player_index);
static void oddball_engine_game_ending(void);
static void oddball_engine_game_starting(void);
static void oddball_engine_statistics_append(struct game_statistics *destination, struct game_statistics *source);
static void oddball_engine_handle_client_message(long client_index, void *message, short size);
static void oddball_engine_handle_server_message(void *message, short size);
static void oddball_engine_pregame_post_rasterize(void);
static void oddball_engine_post_rasterize(void);
static void oddball_add_score(long player_index);
static void oddball_add_time_with_ball(long player_index);
static long player_ball_count(long player_index);
static void oddball_engine_player_damaged_player(long causing_player_index, long damaged_player_index, boolean melee);
boolean player_has_ball(long player_index);
boolean ball_available(void);
static boolean oddball_engine_display_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size);
static void oddball_engine_prespawn_player_update(long player_index);
static void oddball_weapon_drop(long weapon_index);
static long oddball_get_score(long player_index, enum get_score_type type);
static boolean oddball_ball_transfer_by_killing(void);
static boolean accumulate_score_by_time(void);
static boolean terminator_scoring_rules(void);
static boolean oddball_test_flag(long flag);
static boolean oddball_test_trait(long player_index, long trait);
static unsigned short *oddball_get_score_string(long player_index, unsigned short *buffer);
static unsigned short *oddball_get_score_header_string(unsigned short *buffer);
static unsigned short *oddball_get_team_score_string(long team_index, unsigned short *buffer);
static real_point3d find_position_for_ball(long ball_index);
static void create_the_ball(long ball_index);
static boolean oddball_engine_initialize_for_new_map(void);
static void reset_ball(long weapon_index);
static void update_ball_ownership(long player_index);
static void oddball_engine_player_update(long player_index);
static void oddball_engine_weapon_update(long weapon_index, struct weapon_datum *weapon);
static void oddball_engine_update(void);
static void oddball_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire);
static boolean oddball_weapon_pickup(long weapon_index, long player_index);

/* ---------- globals */

struct game_engine oddball_engine =
{
	"oddball",
	_game_engine_oddball,
	oddball_engine_dispose,
	oddball_engine_initialize_for_new_map,
	oddball_engine_dispose_from_old_map,
	oddball_engine_player_added,
	oddball_engine_game_ending,
	oddball_engine_game_starting,
	oddball_engine_statistics_append,
	oddball_engine_handle_client_message,
	oddball_engine_handle_server_message,
	oddball_engine_pregame_post_rasterize,
	oddball_engine_post_rasterize,
	oddball_engine_player_update,
	oddball_engine_weapon_update,
	oddball_weapon_pickup,
	oddball_weapon_drop,
	oddball_engine_update,
	oddball_get_score,
	oddball_get_score_string,
	oddball_get_score_header_string,
	oddball_get_team_score_string,
	NULL,
	oddball_engine_player_damaged_player,
	oddball_engine_player_killed_player,
	oddball_engine_display_score,
	NULL,
	oddball_engine_prespawn_player_update,
	NULL,
	NULL,
	NULL,
	oddball_test_flag,
	oddball_test_trait,
	NULL
};

static struct oddball_globals oddball_globals;

/* ---------- code */

static void oddball_engine_dispose(void)
{
}

static void oddball_engine_dispose_from_old_map(void)
{
}

static void oddball_engine_player_added(long player_index)
{
	struct player_datum *player = player_get(player_index);
}

static void oddball_engine_game_ending(void)
{
}

static void oddball_engine_game_starting(void)
{
}

static void oddball_engine_statistics_append(struct game_statistics *destination, struct game_statistics *source)
{
}

static void oddball_engine_handle_client_message(long client_index, void *message, short size)
{
}

static void oddball_engine_handle_server_message(void *message, short size)
{
}

static void oddball_engine_pregame_post_rasterize(void)
{
}

static void oddball_engine_post_rasterize(void)
{
}

static void oddball_add_score(long player_index)
{
	struct player_datum *player = player_get(player_index);

	oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)]++;
	oddball_globals.team_score[player->team_index]++;

	if (oddball_globals.score_to_win - oddball_globals.team_score[player->team_index] == 30 * TICKS_PER_SECOND)
	{
		if (game_engine_has_teams())
		{
			game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_blue_30_seconds : _multiplayer_sound_red_30_seconds);
		}
		else
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_30_seconds);
		}
	}

	if (oddball_globals.score_to_win - oddball_globals.team_score[player->team_index] == 60 * TICKS_PER_SECOND)
	{
		if (game_engine_has_teams())
		{
			game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_blue_60_seconds : _multiplayer_sound_red_60_seconds);
		}
		else
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_60_seconds);
		}
	}

	if (oddball_globals.team_score[player->team_index] >= oddball_globals.score_to_win)
	{
		game_engine_end_game();
	}
}

static void oddball_add_time_with_ball(long player_index)
{
	struct player_datum *player = player_get(player_index);

	if (game_engine_get_variant()->game_engine_variant.oddball.oddball_ball_type == _oddball_normal)
	{
		game_engine_state_message(player_index, oddball_message_you_have_the_ball_tick, player_index);
	}

	player->statistics.multiplayer_statistics.oddball.score++;
	oddball_add_score(player_index);
}

static long player_ball_count(long player_index)
{
	long result = 0;
	long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
	long index;

	for (index = 0; index < ball_count; index++)
	{
		if (oddball_globals.current_ball_owner[index] == player_index)
		{
			result++;
		}
	}

	return result;
}

static void oddball_engine_player_damaged_player(long causing_player_index, long damaged_player_index, boolean melee)
{
}

boolean player_has_ball(long player_index)
{
	long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
	boolean result = FALSE;
	long index;

	for (index = 0; index < ball_count; index++)
	{
		if (oddball_globals.current_ball_owner[index] == player_index)
		{
			result = TRUE;
			break;
		}
	}

	return result;
}

boolean ball_available(void)
{
	long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
	boolean result = FALSE;
	long index;

	for (index = 0; index < ball_count; index++)
	{
		if (oddball_globals.ball_spawn_timer[index] != 0)
		{
			continue;
		}
		if (oddball_globals.current_ball_owner[index] == NONE)
		{
			result = TRUE;
			break;
		}
	}

	return result;
}

static boolean oddball_engine_display_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size)
{
	struct player_datum *player = player_get(player_index);
	boolean handled = TRUE;

	switch (message)
	{
	case oddball_message_you_are_it:
		ustrncpy(buffer, game_engine_get_multiplayer_text(159), buffer_size);
		break;
	case oddball_message_ally_is_it:
		ustrncpy(buffer, game_engine_get_multiplayer_text(160), buffer_size);
		break;
	case oddball_message_enemy_is_it:
	{
		struct player_datum *message_player = player_get(message_data);

		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(161), message_player->name);
		break;
	}
	case oddball_message_you_have_the_ball:
		ustrncpy(buffer, game_engine_get_multiplayer_text(162), buffer_size);
		break;
	case oddball_message_ally_has_the_ball:
		ustrncpy(buffer, game_engine_get_multiplayer_text(163), buffer_size);
		break;
	case oddball_message_enemy_has_the_ball:
	{
		struct player_datum *message_player = player_get(message_data);

		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(164), message_player->name);
		break;
	}
	case oddball_message_enemy_has_the_ball_tick:
	case oddball_message_ally_has_the_ball_tick:
	case oddball_message_you_have_the_ball_tick:
	{
		struct player_datum *message_player = player_get(message_data);
		long seconds = oddball_globals.team_score[message_player->team_index] / TICKS_PER_SECOND;

		if (message == oddball_message_you_have_the_ball_tick)
		{
			unsigned short *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));

			usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(155), place_name, seconds);
		}
		else if (message == oddball_message_ally_has_the_ball_tick)
		{
			usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(165), message_player->name, seconds);
		}
		else if (message == oddball_message_enemy_has_the_ball_tick)
		{
			usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(166), message_player->name, seconds);
		}
		break;
	}
	default:
		handled = FALSE;
		break;
	}

	return handled;
}

static void oddball_engine_prespawn_player_update(long player_index)
{
}

static void oddball_weapon_drop(long weapon_index)
{
	match_assert(THIS_FILE, 968, weapon_is_flag(weapon_index));
}

static long oddball_get_score(long player_index, enum get_score_type type)
{
	struct player_datum *player = player_get(player_index);
	long score;

	if (type == _get_score_team)
	{
		score = oddball_globals.team_score[player->team_index];
	}
	else
	{
		score = oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];
	}

	return score;
}

static boolean oddball_ball_transfer_by_killing(void)
{
	boolean result;

	switch (game_engine_get_variant()->game_engine_variant.oddball.oddball_ball_type)
	{
	case _oddball_magic:
	case _oddball_terminator:
		result = TRUE;
		break;
	default:
		result = FALSE;
		break;
	}

	return result;
}

static boolean accumulate_score_by_time(void)
{
	boolean result;

	switch (game_engine_get_variant()->game_engine_variant.oddball.oddball_ball_type)
	{
	case _oddball_terminator:
		result = FALSE;
		break;
	default:
		result = TRUE;
		break;
	}

	return result;
}

static boolean terminator_scoring_rules(void)
{
	boolean result;

	switch (game_engine_get_variant()->game_engine_variant.oddball.oddball_ball_type)
	{
	case _oddball_terminator:
		result = TRUE;
		break;
	default:
		result = FALSE;
		break;
	}

	return result;
}

static boolean oddball_test_flag(long flag)
{
	boolean result = FALSE;

	switch (flag)
	{
	case _game_engine_show_kills_with_score_bit:
		result = terminator_scoring_rules();
		break;
	}

	return result;
}

static boolean oddball_test_trait(long player_index, long trait)
{
	boolean result = FALSE;

	if (trait != 0)
	{
		if (player_has_ball(player_index))
		{
			result = trait == game_engine_get_variant()->game_engine_variant.oddball.trait_with_ball;
		}
		else
		{
			result = trait == game_engine_get_variant()->game_engine_variant.oddball.trait_without_ball;
		}
	}

	return result;
}

static unsigned short *oddball_get_score_string(long player_index, unsigned short *buffer)
{
	long score = oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];

	if (terminator_scoring_rules())
	{
		usprintf(buffer, L"%d", score);
	}
	else
	{
		ticks_to_unicode_time_string(score, 256, buffer);
	}

	return buffer;
}

static unsigned short *oddball_get_score_header_string(unsigned short *buffer)
{
	long string_index = 154;

	if (!terminator_scoring_rules())
	{
		string_index = 158;
	}

	ustrcpy(buffer, game_engine_get_multiplayer_text(string_index));

	return buffer;
}

static unsigned short *oddball_get_team_score_string(long team_index, unsigned short *buffer)
{
	long score = oddball_globals.team_score[team_index];

	if (terminator_scoring_rules())
	{
		usprintf(buffer, L"%d", score);
	}
	else
	{
		ticks_to_unicode_time_string(score, 256, buffer);
	}

	return buffer;
}

static real_point3d find_position_for_ball(long ball_index)
{
	struct scenario *scenario = global_scenario_get();
	real_point3d result;
	long flag_index = NONE;

	if (!game_engine_get_variant()->game_engine_variant.oddball.random_start)
	{
		flag_index = find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_oddball_ball_spawn, (short)ball_index);
	}

	if (flag_index == NONE)
	{
		long flag_count = 0;
		short index;

		for (index = 0; index < scenario->netgame_flags.count; index++)
		{
			struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, index, struct scenario_netgame_flag);

			if (flag->type == _netgame_flag_oddball_ball_spawn)
			{
				flag_count++;
			}
		}

		if (!flag_count)
		{
			error(_error_silent, "### failed to find any suitable netgame flag to create the ball");
			match_assert(THIS_FILE, 173, 0 && "this map was not correctly setup for oddball");
		}
		else
		{
			flag_count = seed_random_range(get_global_random_seed_address(), 0, (short)flag_count);

			for (index = 0; index < scenario->netgame_flags.count; index++)
			{
				struct scenario_netgame_flag *flag = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, index, struct scenario_netgame_flag);

				if (flag->type == _netgame_flag_oddball_ball_spawn)
				{
					if (flag_count == 0)
					{
						flag_index = index;
						break;
					}
					flag_count--;
				}
			}
		}
	}

	if (flag_index != NONE)
	{
		result = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, struct scenario_netgame_flag)->position;
	}

	return result;
}

static void create_the_ball(long ball_index)
{
	if (!oddball_ball_transfer_by_killing())
	{
		struct object_placement_data placement_data;
		long definition_index = get_ball_definition_index();

		if (definition_index == NONE)
		{
			error(_error_silent, "### failed to find the flag object");
		}
		else
		{
			long object_index;
			struct weapon_datum *weapon;

			object_placement_data_new(&placement_data, definition_index, NONE);
			placement_data.position = find_position_for_ball(ball_index);
			object_index = object_new(&placement_data);
			weapon = weapon_get(object_index);
			weapon->object.owner_team_index = (short)ball_index;
			object_set_automatic_deactivation(object_index, FALSE);
		}
	}
}

static boolean oddball_engine_initialize_for_new_map(void)
{
	struct scenario *scenario = global_scenario_get();
	long index;

	csmemset(&oddball_globals, 0, sizeof(oddball_globals));

	oddball_globals.score_to_win = game_engine_get_variant()->universal_variant.score_to_win;
	if (accumulate_score_by_time())
	{
		oddball_globals.score_to_win *= 60 * TICKS_PER_SECOND;
	}

	if (find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_oddball_ball_spawn, 0) == NONE)
	{
		error(_error_silent, "### failed to find ball spawn team id 0");
	}
	if (find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_oddball_ball_spawn, 1) == NONE)
	{
		error(_error_silent, "### failed to find ball spawn team id 1");
	}

	for (index = 0; index < MULTIPLAYER_MAXIMUM_PLAYERS; index++)
	{
		oddball_globals.current_ball_owner[index] = NONE;
	}

	if (!oddball_ball_transfer_by_killing())
	{
		long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
		long spawn_time = 0;

		for (index = 0; index < ball_count; index++)
		{
			spawn_time += 15 * TICKS_PER_SECOND;
			oddball_globals.ball_spawn_timer[index] = spawn_time;
		}
	}
	else
	{
		long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;

		for (index = 0; index < ball_count; index++)
		{
			oddball_globals.ball_spawn_timer[index] = 0;
			create_the_ball(index);
		}
	}

	return TRUE;
}

static void reset_ball(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	real_point3d position = find_position_for_ball(weapon->object.owner_team_index);

	if (game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count <= 2)
	{
		game_engine_play_multiplayer_sound(_multiplayer_sound_hill_move);
	}

	game_engine_flag_reset(weapon_index, &position);
	SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit, FALSE);
}

static void update_ball_ownership(long player_index)
{
	struct player_datum *player = player_get(player_index);

	if (!oddball_ball_transfer_by_killing())
	{
		long index;
		long unit_index;

		for (index = 0; index < MULTIPLAYER_MAXIMUM_PLAYERS; index++)
		{
			if (oddball_globals.current_ball_owner[index] == player_index)
			{
				oddball_globals.current_ball_owner[index] = NONE;
			}
		}

		unit_index = player->unit_index;
		if (unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(unit_index);

			if (unit->unit.current_weapon_index != NONE)
			{
				long weapon_index = unit->unit.weapon_object_indices[unit->unit.current_weapon_index];

				if (weapon_index != NONE && weapon_is_flag(weapon_index))
				{
					struct weapon_datum *weapon = weapon_get(weapon_index);

					oddball_globals.current_ball_owner[weapon->object.owner_team_index] = player_index;
				}
			}
		}
	}
}

static void oddball_engine_player_update(long player_index)
{
	struct player_datum *player = player_get(player_index);
	long ball_count;

	game_engine_state_message(player_index, NONE, NONE);
	update_ball_ownership(player_index);
	ball_count = player_ball_count(player_index);
	player->multiplayer.speed_multiplier = 1.0f;

	if (ball_count > 0 && game_engine_get_variant()->game_engine_variant.oddball.trait_with_ball != _game_trait_invisible)
	{
		game_engine_player_depower_active_camo(player_index);
	}

	if (ball_count > 0)
	{
		switch (game_engine_get_variant()->game_engine_variant.oddball.speed_with_ball)
		{
		default:
			player->multiplayer.speed_multiplier = 0.75f;
			break;
		case _oddball_speed_normal:
			player->multiplayer.speed_multiplier = 1.0f;
			break;
		case _oddball_speed_faster:
			player->multiplayer.speed_multiplier = 1.25f;
			break;
		}
	}

	if (game_engine_can_score() && accumulate_score_by_time() && ball_count > 0)
	{
		long ball_index;

		for (ball_index = 0; ball_index < ball_count; ball_index++)
		{
			oddball_add_time_with_ball(player_index);
		}
	}

	if (oddball_ball_transfer_by_killing() && ball_count > 0)
	{
		game_engine_state_message(player_index, oddball_message_you_are_it, player_index);
	}

	if (player->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(player->unit_index);

		if (unit->unit.current_weapon_index != NONE)
		{
			long weapon_index = unit->unit.weapon_object_indices[unit->unit.current_weapon_index];

			if (weapon_index != NONE && weapon_is_flag(weapon_index))
			{
				long score = oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] / TICKS_PER_SECOND;
				struct weapon_datum *weapon = weapon_get(weapon_index);
				long ticks = oddball_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];

				if (ticks > 0 && ticks % (5 * TICKS_PER_SECOND) == 0 && ticks < oddball_globals.score_to_win)
				{
					game_engine_play_multiplayer_sound(_multiplayer_sound_countdown_timer_end);
				}

				weapon->weapon.magazines[0].rounds_loaded = (short)score;
			}
		}
	}
}

static void oddball_engine_weapon_update(long weapon_index, struct weapon_datum *weapon)
{
	real_point3d position;

	match_assert(THIS_FILE, 595, weapon_is_flag(weapon_index));

	item_get_position_even_if_in_inventory(weapon_index, &position);
	game_engine_set_goal_position(weapon->object.owner_team_index, &position, 0.0f, "ball_blue", NONE, NONE,
		oddball_globals.current_ball_owner[weapon->object.owner_team_index]);

	if ((unsigned long)(game_time_get() - weapon->item.last_owned_time) > 40 * TICKS_PER_SECOND && weapon_is_flag(weapon_index))
	{
		boolean connected = TEST_FLAG(weapon->object.flags, _object_connected_to_map_bit);
		boolean attached = weapon->object.parent_object_index != NONE;

		if (connected && !attached)
		{
			if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit))
			{
				game_show_score(NONE, oddball_message_ball_was_reset);
			}
			reset_ball(weapon_index);
		}
	}
}

static void oddball_engine_update(void)
{
	long ball_count;
	long index;

	if (game_time_get() == 2 * TICKS_PER_SECOND)
	{
		game_engine_play_multiplayer_sound(game_engine_has_teams() ? _multiplayer_sound_team_oddball : _multiplayer_sound_oddball);
	}

	ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
	for (index = 0; index < ball_count; index++)
	{
		if (oddball_globals.ball_spawn_timer[index] > 0 && --oddball_globals.ball_spawn_timer[index] == 0)
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_oddball_spawn);
			create_the_ball(index);
		}
	}

	if (oddball_ball_transfer_by_killing())
	{
		for (index = 0; index < ball_count; index++)
		{
			long owner_index = oddball_globals.current_ball_owner[index];

			if (owner_index == NONE)
			{
				game_engine_clear_goal_position((short)index);
			}
			else
			{
				struct player_datum *player = player_get(owner_index);

				if (player->unit_index != NONE)
				{
					struct unit_datum *unit = unit_get(player->unit_index);

					game_engine_set_goal_position((short)index, &unit->object.bounding_sphere_center, 0.0f, "target_blue", NONE, NONE, owner_index);
				}
			}
		}
	}
}

static void oddball_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire)
{
	if (oddball_ball_transfer_by_killing())
	{
		long ball_count = game_engine_get_variant()->game_engine_variant.oddball.ball_spawn_count;
		long capture_index = NONE;
		long index;

		match_assert(THIS_FILE, 755, dead_player_index != NONE);

		if (killing_player_index != NONE && !friendly_fire)
		{
			struct player_datum *killing_player = player_get(killing_player_index);

			if (player_has_ball(dead_player_index))
			{
				killing_player->statistics.multiplayer_statistics.oddball.time_with_ball++;
				if (terminator_scoring_rules() && game_engine_can_score())
				{
					oddball_add_score(killing_player_index);
				}
			}
			else if (player_has_ball(killing_player_index))
			{
				killing_player->statistics.multiplayer_statistics.oddball.ball_kills++;
				if (terminator_scoring_rules() && game_engine_can_score())
				{
					oddball_add_score(killing_player_index);
				}
			}
			else if (ball_available())
			{
				oddball_add_score(killing_player_index);
			}

			if (killing_player->unit_index != NONE)
			{
				for (index = 0; index < ball_count; index++)
				{
					if (oddball_globals.ball_spawn_timer[index] == 0 && capture_index == NONE &&
						oddball_globals.current_ball_owner[index] == NONE)
					{
						capture_index = index;
					}
					if (oddball_globals.current_ball_owner[index] == dead_player_index)
					{
						capture_index = index;
						break;
					}
				}

				match_assert(THIS_FILE, 806, !ball_available() || (capture_index != NONE));

				if (capture_index != NONE)
				{
					game_show_score_you_ally_enemy(killing_player_index, oddball_ball_transfer_by_killing() ? NONE : oddball_message_you_are_it,
						oddball_message_ally_is_it, oddball_message_enemy_is_it, killing_player_index);
					oddball_globals.current_ball_owner[capture_index] = killing_player_index;
				}
			}
		}

		for (index = 0; index < ball_count; index++)
		{
			if (oddball_globals.current_ball_owner[index] == dead_player_index)
			{
				oddball_globals.current_ball_owner[index] = NONE;
			}
		}
	}
}

static boolean oddball_weapon_pickup(long weapon_index, long player_index)
{
	boolean allow_pick_up = TRUE;
	struct weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 942, weapon_is_flag(weapon_index));

	if (oddball_ball_transfer_by_killing())
	{
		game_show_score_you_ally_enemy(player_index, oddball_message_you_have_the_ball, oddball_message_ally_has_the_ball,
			oddball_message_enemy_has_the_ball, player_index);
	}
	else
	{
		struct player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			allow_pick_up = !unit_has_weapon_with_flag(player->unit_index, _weapon_definition_only_one_bit);
			if (allow_pick_up)
			{
				SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit, TRUE);
			}
		}
	}

	return allow_pick_up;
}
