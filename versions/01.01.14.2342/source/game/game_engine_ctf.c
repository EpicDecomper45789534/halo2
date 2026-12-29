/* ---------- headers */

#include <math.h>

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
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

#define THIS_FILE "c:\\halo\\SOURCE\\game\\game_engine_ctf.c"

#define OTHER_TEAM(team_index) (((team_index) + 1) % NUMBER_OF_CTF_TEAMS)

enum
{
	NUMBER_OF_CTF_TEAMS = 2
};

enum
{
	_netgame_flag_ctf_flag = 0
};

enum
{
	_weapon_multiplayer_flag_bit = 6
};

enum
{
	ctf_message_score = game_engine_message_count,
	ctf_message_you_scored,
	ctf_message_enemy_scored,
	ctf_message_good_guys_scored,
	ctf_message_you_have_the_flag,
	ctf_message_you_returned_the_flag,
	ctf_message_enemy_has_the_flag,
	ctf_message_enemy_has_the_flag_tick,
	ctf_message_enemy_returned_the_flag,
	ctf_message_good_guys_have_the_flag,
	ctf_message_good_guys_returned_the_flag,
	ctf_message_your_flag_was_returned,
	ctf_message_enemy_flag_was_returned,
	ctf_message_time_expired,
	ctf_message_you_are_on_attack,
	ctf_message_you_are_on_defense
};

/* ---------- types */

struct ctf_globals
{
	struct scenario_netgame_flag *flags[NUMBER_OF_CTF_TEAMS];
	long weapon_index[NUMBER_OF_CTF_TEAMS];
	long score[NUMBER_OF_CTF_TEAMS];
	long score_to_win;
	boolean flag_warning[NUMBER_OF_CTF_TEAMS];
	long flag_warning_time_in_ticks[NUMBER_OF_CTF_TEAMS];
	long flag_swap_timer;
	long non_deterministic_next_flag_failure_time;
};

/* ---------- prototypes */

static long create_the_flag_at_position(real_point3d const *position);
static void ctf_engine_dispose(void);
static void create_the_flag(long team_index);
static void ctf_single_flag_what_is_up_message(long flag_team_index);
static void ctf_engine_dispose_from_old_map(void);
static void ctf_engine_player_added(long player_index);
static void ctf_engine_game_ending(void);
static void ctf_engine_game_starting(void);
static void ctf_engine_statistics_append(struct game_statistics *destination, struct game_statistics *source);
static void ctf_engine_handle_client_message(long client_index, void *message, short size);
static void ctf_engine_handle_server_message(void *message, short size);
static void ctf_engine_pregame_post_rasterize(void);
static void ctf_engine_post_rasterize(void);
static void player_score(long player_index, long team_index);
static void ctf_flag_failure_sound(long player_index);
static long get_player_with_this_flag(long weapon_index);
static boolean ctf_engine_allow_pick_up(long unit_index, long item_index);
static void ctf_engine_player_damaged_player(long causing_player_index, long damaged_player_index, boolean melee);
static void ctf_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire);
static boolean ctf_engine_display_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size);
static void ctf_engine_prespawn_player_update(long player_index);
static void ctf_state_message_update_warning(long team_index);
static void ctf_sound_update_warning(long team_index);
static void ctf_set_flag_warning(long team_index, boolean warning);
static void ctf_weapon_drop(long weapon_index);
static long ctf_get_score(long player_index, enum get_score_type type);
static boolean ctf_test_flag(long flag);
static unsigned short *ctf_get_score_string(long player_index, unsigned short *buffer);
static unsigned short *ctf_get_score_header_string(unsigned short *buffer);
static unsigned short *ctf_get_team_score_string(long team_index, unsigned short *buffer);
static boolean ctf_engine_initialize_for_new_map(void);
static void weapon_reset_flag(long weapon_index);
static void player_reset_flag(long player_index, long weapon_index);
static boolean in_scoring_range(real_point3d const *location, real distance, long team_index);
static void ctf_engine_player_update(long player_index);
static void ctf_engine_weapon_update(long weapon_index, struct weapon_datum *weapon);
static void ctf_engine_update(void);
static boolean ctf_weapon_pickup(long weapon_index, long player_index);
static real ctf_engine_starting_location_rating(long player_index, struct scenario_player *starting_location);

/* ---------- globals */

struct game_engine ctf_engine =
{
	"ctf",
	_game_engine_ctf,
	ctf_engine_dispose,
	ctf_engine_initialize_for_new_map,
	ctf_engine_dispose_from_old_map,
	ctf_engine_player_added,
	ctf_engine_game_ending,
	ctf_engine_game_starting,
	ctf_engine_statistics_append,
	ctf_engine_handle_client_message,
	ctf_engine_handle_server_message,
	ctf_engine_pregame_post_rasterize,
	ctf_engine_post_rasterize,
	ctf_engine_player_update,
	ctf_engine_weapon_update,
	ctf_weapon_pickup,
	ctf_weapon_drop,
	ctf_engine_update,
	ctf_get_score,
	ctf_get_score_string,
	ctf_get_score_header_string,
	ctf_get_team_score_string,
	ctf_engine_allow_pick_up,
	ctf_engine_player_damaged_player,
	ctf_engine_player_killed_player,
	ctf_engine_display_score,
	ctf_engine_starting_location_rating,
	ctf_engine_prespawn_player_update,
	NULL,
	NULL,
	NULL,
	ctf_test_flag,
	NULL,
	NULL
};

static struct ctf_globals ctf_globals;

long timeout_for_endgame_sound;

/* ---------- code */

static long create_the_flag_at_position(real_point3d const *position)
{
	struct object_placement_data placement_data;
	long definition_index = get_flag_definition_index();
	long object_index;

	object_placement_data_new(&placement_data, definition_index, NONE);
	placement_data.position = *position;
	object_index = object_new(&placement_data);
	object_set_automatic_deactivation(object_index, FALSE);
	OutputDebugString("created a flag");

	return object_index;
}

static void ctf_engine_dispose(void)
{
}

static void create_the_flag(long team_index)
{
	if (ctf_globals.flags[team_index])
	{
		long weapon_index = create_the_flag_at_position(&ctf_globals.flags[team_index]->position);

		match_assert(THIS_FILE, 189, NONE != weapon_index);

		if (weapon_index == NONE)
		{
			error(_error_silent, "failed to create the flag");
		}
		else
		{
			struct weapon_datum *weapon = weapon_get(weapon_index);

			weapon->object.owner_team_index = (short)team_index;
			ctf_globals.weapon_index[team_index] = weapon_index;
		}
	}
}

static void ctf_single_flag_what_is_up_message(long flag_team_index)
{
	game_show_score_team(flag_team_index % NUMBER_OF_CTF_TEAMS, ctf_message_you_are_on_defense);
	game_show_score_team(OTHER_TEAM(flag_team_index), ctf_message_you_are_on_attack);
}

static void ctf_engine_dispose_from_old_map(void)
{
}

static void ctf_engine_player_added(long player_index)
{
	struct player_datum *player = player_get(player_index);
}

static void ctf_engine_game_ending(void)
{
}

static void ctf_engine_game_starting(void)
{
	game_engine_play_multiplayer_sound(_multiplayer_sound_ctf);
}

static void ctf_engine_statistics_append(struct game_statistics *destination, struct game_statistics *source)
{
}

static void ctf_engine_handle_client_message(long client_index, void *message, short size)
{
}

static void ctf_engine_handle_server_message(void *message, short size)
{
}

static void ctf_engine_pregame_post_rasterize(void)
{
}

static void ctf_engine_post_rasterize(void)
{
}

static void player_score(long player_index, long team_index)
{
	struct player_datum *player = player_get(player_index);

	match_assert(THIS_FILE, 436, game_engine_can_score());
	match_assert(THIS_FILE, 437, NONE != player_index);
	match_assert(THIS_FILE, 438, NONE != team_index);

	ctf_globals.score[team_index]++;
	player->statistics.multiplayer_statistics.ctf.flag_scores++;
	game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_ctf_blue_captured_flag : _multiplayer_sound_ctf_red_captured_flag);
	game_show_score_you_ally_enemy(player_index, ctf_message_you_scored, ctf_message_good_guys_scored, ctf_message_enemy_scored, player_index);
}

static void ctf_flag_failure_sound(long player_index)
{
	if (game_time_get() > ctf_globals.non_deterministic_next_flag_failure_time && player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (player->local_player_index != NONE)
		{
			game_engine_play_multiplayer_sound(_multiplayer_sound_flag_failure);
			ctf_globals.non_deterministic_next_flag_failure_time = game_time_get() + 4 * TICKS_PER_SECOND;
		}
	}
}

static long get_player_with_this_flag(long weapon_index)
{
	struct data_iterator iterator;
	struct player_datum *player;
	long player_index = NONE;

	data_iterator_new(&iterator, player_data);

	while ((player = data_iterator_next(&iterator)) != NULL)
	{
		long unit_index = player->unit_index;

		if (unit_index != NONE && unit_has_weapon(unit_index, weapon_index))
		{
			player_index = iterator.index;
			break;
		}
	}

	return player_index;
}

static boolean ctf_engine_allow_pick_up(long unit_index, long item_index)
{
	boolean result = TRUE;
	long player_index = player_index_from_unit_index(unit_index);

	if (player_index != NONE && item_index != NONE)
	{
		struct player_datum *player = player_get(player_index);
		struct weapon_datum *weapon = weapon_try_and_get(item_index);

		if (weapon && weapon_is_flag(item_index) && !TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit) &&
			weapon->object.owner_team_index == player->team_index)
		{
			result = FALSE;
		}
	}

	return result;
}

static void ctf_engine_player_damaged_player(long causing_player_index, long damaged_player_index, boolean melee)
{
}

static void ctf_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire)
{
}

static boolean ctf_engine_display_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size)
{
	struct player_datum *player = player_get(player_index);
	long team_index = player->team_index;
	long other_team_index = OTHER_TEAM(player->team_index);
	boolean handled = TRUE;

	switch (message)
	{
	case ctf_message_score:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(140), ctf_globals.score[0], ctf_globals.score[1]);
		break;
	case ctf_message_you_scored:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(141), ctf_globals.score[team_index], ctf_globals.score[other_team_index]);
		break;
	case ctf_message_enemy_scored:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(142), ctf_globals.score[team_index], ctf_globals.score[other_team_index]);
		break;
	case ctf_message_good_guys_scored:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(143), ctf_globals.score[team_index], ctf_globals.score[other_team_index]);
		break;
	case ctf_message_you_have_the_flag:
		usnprintf(buffer, buffer_size, L"");
		break;
	case ctf_message_you_returned_the_flag:
		ustrncpy(buffer, game_engine_get_multiplayer_text(144), buffer_size);
		break;
	case ctf_message_enemy_has_the_flag:
	case ctf_message_enemy_has_the_flag_tick:
		ustrncpy(buffer, game_engine_get_multiplayer_text(145), buffer_size);
		break;
	case ctf_message_enemy_returned_the_flag:
		ustrncpy(buffer, game_engine_get_multiplayer_text(146), buffer_size);
		break;
	case ctf_message_good_guys_have_the_flag:
		ustrncpy(buffer, game_engine_get_multiplayer_text(147), buffer_size);
		break;
	case ctf_message_good_guys_returned_the_flag:
		ustrncpy(buffer, game_engine_get_multiplayer_text(148), buffer_size);
		break;
	case ctf_message_your_flag_was_returned:
		ustrncpy(buffer, game_engine_get_multiplayer_text(149), buffer_size);
		break;
	case ctf_message_enemy_flag_was_returned:
		ustrncpy(buffer, game_engine_get_multiplayer_text(150), buffer_size);
		break;
	case ctf_message_time_expired:
		ustrncpy(buffer, game_engine_get_multiplayer_text(151), buffer_size);
		break;
	case ctf_message_you_are_on_attack:
		ustrncpy(buffer, game_engine_get_multiplayer_text(152), buffer_size);
		break;
	case ctf_message_you_are_on_defense:
		ustrncpy(buffer, game_engine_get_multiplayer_text(153), buffer_size);
		break;
	default:
		handled = FALSE;
		break;
	}

	return handled;
}

static void ctf_engine_prespawn_player_update(long player_index)
{
}

static void ctf_state_message_update_warning(long team_index)
{
}

static void ctf_sound_update_warning(long team_index)
{
	if (ctf_globals.flag_warning[team_index])
	{
		if (ctf_globals.flag_warning_time_in_ticks[team_index] > 20 * TICKS_PER_SECOND)
		{
			game_engine_play_multiplayer_sound(team_index ? _multiplayer_sound_ctf_red_took_flag : _multiplayer_sound_ctf_blue_took_flag);
			ctf_globals.flag_warning_time_in_ticks[team_index] = 0;
		}
		ctf_globals.flag_warning_time_in_ticks[team_index]++;
	}
}

static void ctf_set_flag_warning(long team_index, boolean warning)
{
	ctf_globals.flag_warning[team_index] = warning;
	ctf_globals.flag_warning_time_in_ticks[team_index] = 0;
	ctf_state_message_update_warning(team_index);
}

static void ctf_weapon_drop(long weapon_index)
{
	match_assert(THIS_FILE, 1050, weapon_is_flag(weapon_index));
}

static long ctf_get_score(long player_index, enum get_score_type type)
{
	struct player_datum *player = player_get(player_index);
	long score;

	if (type == _get_score_individual)
	{
		score = player->statistics.multiplayer_statistics.ctf.flag_scores;
	}
	else
	{
		score = ctf_globals.score[player->team_index];
	}

	return score;
}

static boolean ctf_test_flag(long flag)
{
	boolean result = FALSE;

	switch (flag)
	{
	case _game_engine_spawn_point_obeys_teams_bit:
		result = TRUE;
		break;
	}

	return result;
}

static unsigned short *ctf_get_score_string(long player_index, unsigned short *buffer)
{
	struct player_datum *player = player_get(player_index);

	usprintf(buffer, L"%d", player->statistics.multiplayer_statistics.ctf.flag_scores);

	return buffer;
}

static unsigned short *ctf_get_score_header_string(unsigned short *buffer)
{
	ustrcpy(buffer, game_engine_get_multiplayer_text(154));

	return buffer;
}

static unsigned short *ctf_get_team_score_string(long team_index, unsigned short *buffer)
{
	usprintf(buffer, L"%d", ctf_globals.score[team_index]);

	return buffer;
}

static boolean ctf_engine_initialize_for_new_map(void)
{
	struct scenario *scenario;
	long team_index;

	if (!game_engine_get_variant()->universal_variant.teams)
	{
		error(_error_silent, "ctf started up without teams");
	}

	csmemset(&ctf_globals, 0, sizeof(ctf_globals));
	ctf_globals.weapon_index[0] = NONE;
	ctf_globals.weapon_index[1] = NONE;
	timeout_for_endgame_sound = 2 * TICKS_PER_SECOND;

	scenario = global_scenario_get();

	for (team_index = 0; team_index < NUMBER_OF_CTF_TEAMS; team_index++)
	{
		long flag_index = find_netgame_flag(NULL, 0.0f, 0.0f, _netgame_flag_ctf_flag, (short)team_index);
		long flag_team_index;

		ctf_globals.score[team_index] = 0;
		flag_team_index = team_index;
		if (game_engine_get_variant()->game_engine_variant.ctf.assault)
		{
			flag_team_index = OTHER_TEAM(flag_team_index);
		}

		ctf_globals.flags[flag_team_index] = NULL;
		if (flag_index != NONE)
		{
			ctf_globals.flags[flag_team_index] = TAG_BLOCK_GET_ELEMENT(&scenario->netgame_flags, flag_index, struct scenario_netgame_flag);
		}

		if (!ctf_globals.flags[flag_team_index])
		{
			error(_error_silent, "failed to find one of the ctf flags");
		}
	}

	if (game_engine_get_variant()->game_engine_variant.ctf.single_flag_time > 0)
	{
		long flag_to_create = seed_random_range(get_global_random_seed_address(), 0, NUMBER_OF_CTF_TEAMS);

		match_assert(THIS_FILE, 263, (flag_to_create >= 0) && (flag_to_create <= 1));

		create_the_flag(flag_to_create);
		ctf_single_flag_what_is_up_message(flag_to_create);
		ctf_globals.flag_swap_timer = game_engine_get_variant()->game_engine_variant.ctf.single_flag_time;
	}
	else
	{
		for (team_index = 0; team_index < NUMBER_OF_CTF_TEAMS; team_index++)
		{
			create_the_flag(team_index);
		}
	}

	ctf_globals.score_to_win = game_engine_get_variant()->universal_variant.score_to_win;

	{
		short location_count = player_get_starting_location_count();
		short location_index;

		for (location_index = 0; location_index < location_count; location_index++)
		{
			struct scenario_player *location = player_get_starting_location(location_index);

			if (location->team_index != 0 && location->team_index != 1)
			{
				error(_error_silent, "NETGAME_FLAG_WARNING starting location %d bad team index %d", location_index, location->team_index);
			}
			else if (match_game_type(_game_engine_ctf, NUMBEROF(location->game_type), location->game_type))
			{
				boolean assault = game_engine_get_variant()->game_engine_variant.ctf.assault > 0;
				long team = location->team_index;
				real own_flag_distance = distance_squared3d(&ctf_globals.flags[team % NUMBER_OF_CTF_TEAMS]->position, &location->position);
				real enemy_flag_distance = distance_squared3d(&ctf_globals.flags[(team + 1) % NUMBER_OF_CTF_TEAMS]->position, &location->position);

				if (assault ? own_flag_distance < enemy_flag_distance : own_flag_distance > enemy_flag_distance)
				{
					error(_error_silent, "NETGAME_FLAG_WARNING starting location %d team %d, too close to enemy flag", location_index, team);
					location->team_index = 3;
				}
			}
		}
	}

	return TRUE;
}

static void weapon_reset_flag(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);

	ctf_set_flag_warning(weapon->object.owner_team_index, FALSE);

	if (ctf_globals.flags[weapon->object.owner_team_index])
	{
		game_engine_flag_reset(weapon_index, &ctf_globals.flags[weapon->object.owner_team_index]->position);
		SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit, FALSE);
	}
}

static void player_reset_flag(long player_index, long weapon_index)
{
	struct player_datum *player = player_get(player_index);
	long unit_index = player->unit_index;

	match_assert(THIS_FILE, 423, NONE != unit_index);

	unit_drop_current_weapon(unit_index, TRUE);
	weapon_reset_flag(weapon_index);
}

static boolean in_scoring_range(real_point3d const *location, real distance, long team_index)
{
	boolean result = FALSE;

	if (location && ctf_globals.flags[team_index])
	{
		if (distance_squared3d(location, &ctf_globals.flags[team_index]->position) < distance * distance)
		{
			result = TRUE;
		}
	}

	return result;
}

static void ctf_engine_player_update(long player_index)
{
	struct player_datum *player = player_get(player_index);
	long unit_index;
	struct unit_datum *unit;
	long weapon_index;
	struct weapon_datum *weapon;

	if (game_engine_player_has_flag(player_index))
	{
		game_engine_player_depower_active_camo(player_index);
	}

	unit_index = player->unit_index;
	if (unit_index == NONE)
	{
		return;
	}

	unit = unit_get(unit_index);
	if (unit->unit.current_weapon_index == NONE)
	{
		return;
	}

	weapon_index = unit->unit.weapon_object_indices[unit->unit.current_weapon_index];
	if (weapon_index == NONE)
	{
		return;
	}

	weapon = weapon_get(weapon_index);
	if (game_engine_can_score() && weapon_is_flag(weapon_index))
	{
		match_assert(THIS_FILE, 532, weapon->object.owner_team_index != player->team_index);

		if (in_scoring_range(&unit->object.position, 1.0f, player->team_index))
		{
			boolean can_score = TRUE;

			if (game_engine_get_variant()->game_engine_variant.ctf.flag_at_home_to_score &&
				!game_engine_get_variant()->game_engine_variant.ctf.single_flag_time)
			{
				struct weapon_datum *flag = weapon_get(ctf_globals.weapon_index[player->team_index]);

				can_score = !TEST_FLAG(flag->weapon.flags, _weapon_multiplayer_flag_bit);
			}

			if (can_score)
			{
				player_score(player_index, player->team_index);
				player_reset_flag(player_index, weapon_index);
				game_engine_get_variant();
			}
			else
			{
				ctf_flag_failure_sound(player_index);
			}
		}
	}
}

static void ctf_engine_weapon_update(long weapon_index, struct weapon_datum *weapon)
{
	match_assert(THIS_FILE, 609, weapon_is_flag(weapon_index));

	if (game_engine_get_variant()->game_engine_variant.ctf.single_flag_time > 0)
	{
		if (ctf_globals.flag_swap_timer > 0)
		{
			ctf_globals.flag_swap_timer--;
		}

		if (ctf_globals.flag_swap_timer == 0 && !TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit))
		{
			game_show_score(NONE, ctf_message_time_expired);
			ctf_set_flag_warning(0, FALSE);
			ctf_set_flag_warning(1, FALSE);
			ctf_globals.weapon_index[weapon->object.owner_team_index] = NONE;
			game_engine_clear_goal_position(0);
			game_engine_clear_goal_position(1);
			weapon->object.owner_team_index = OTHER_TEAM(weapon->object.owner_team_index);
			game_engine_play_multiplayer_sound(weapon->object.owner_team_index ? _multiplayer_sound_red_team_ctf : _multiplayer_sound_blue_team_ctf);
			weapon_reset_flag(weapon_index);
			game_engine_clear_goal_position(2);
			game_engine_clear_goal_position(3);
			ctf_globals.flag_swap_timer = game_engine_get_variant()->game_engine_variant.ctf.single_flag_time;
			ctf_single_flag_what_is_up_message(weapon->object.owner_team_index);
		}
	}

	if ((unsigned long)(game_time_get() - weapon->item.last_owned_time) > 17 * TICKS_PER_SECOND && weapon_is_flag(weapon_index))
	{
		boolean connected = TEST_FLAG(weapon->object.flags, _object_connected_to_map_bit);
		boolean attached = weapon->object.parent_object_index != NONE;

		if (connected && !attached)
		{
			long flag_team_index = weapon->object.owner_team_index;
			long enemy_team_index = OTHER_TEAM(weapon->object.owner_team_index);

			if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit))
			{
				game_engine_play_multiplayer_sound(flag_team_index ? _multiplayer_sound_ctf_blue_returned_flag : _multiplayer_sound_ctf_red_returned_flag);
				ctf_set_flag_warning(weapon->object.owner_team_index, FALSE);
				game_show_score_team(flag_team_index, ctf_message_your_flag_was_returned);
				game_show_score_team(enemy_team_index, ctf_message_enemy_flag_was_returned);
			}
			weapon_reset_flag(weapon_index);
		}
	}

	{
		long player_with_flag_index = get_player_with_this_flag(weapon_index);
		long team_index = weapon->object.owner_team_index;
		long enemy_team_index = OTHER_TEAM(team_index);
		real_point3d position;

		item_get_position_even_if_in_inventory(weapon_index, &position);
		game_engine_set_goal_position((short)team_index, &position, 0.0f, "flag_blue", NONE, (short)enemy_team_index, player_with_flag_index);

		if (player_with_flag_index != NONE)
		{
			position = ctf_globals.flags[enemy_team_index]->position;
			position.y += 0.5f;
			game_engine_set_goal_position((short)(team_index + 2), &position, 0.0f, "default", player_with_flag_index, NONE, NONE);
		}
		else
		{
			game_engine_clear_goal_position((short)(team_index + 2));
		}
	}
}

static void ctf_engine_update(void)
{
	long team_index;
	boolean game_over = FALSE;

	for (team_index = 0; team_index < NUMBER_OF_CTF_TEAMS; team_index++)
	{
		if (ctf_globals.score[team_index] >= ctf_globals.score_to_win)
		{
			game_over = TRUE;
		}
	}

	if (game_over)
	{
		game_engine_end_game();
	}

	ctf_state_message_update_warning(0);
	ctf_state_message_update_warning(1);
	ctf_sound_update_warning(0);
	ctf_sound_update_warning(1);
}

static boolean ctf_weapon_pickup(long weapon_index, long player_index)
{
	boolean allow_pick_up = TRUE;
	struct weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 974, weapon_is_flag(weapon_index));

	if (player_index != NONE)
	{
		struct player_datum *player = player_get(player_index);

		if (weapon->object.owner_team_index == player->team_index)
		{
			if (!game_engine_get_variant()->game_engine_variant.ctf.flag_must_reset)
			{
				if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit) && game_engine_can_score())
				{
					ctf_set_flag_warning(weapon->object.owner_team_index, FALSE);
					player->statistics.multiplayer_statistics.ctf.flag_returns++;
					game_show_score_you_ally_enemy(player_index, ctf_message_you_returned_the_flag, ctf_message_good_guys_returned_the_flag, ctf_message_enemy_returned_the_flag, player_index);
					game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_ctf_blue_returned_flag : _multiplayer_sound_ctf_red_returned_flag);
				}
				weapon_reset_flag(weapon_index);
			}
			else if (TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit))
			{
				ctf_flag_failure_sound(player_index);
			}
			allow_pick_up = FALSE;
		}
		else
		{
			if (!TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit) && game_engine_can_score())
			{
				player->statistics.multiplayer_statistics.ctf.flag_grabs++;
				if (!game_engine_get_variant()->game_engine_variant.ctf.assault)
				{
					game_engine_play_multiplayer_sound(player->team_index ? _multiplayer_sound_ctf_blue_took_flag : _multiplayer_sound_ctf_red_took_flag);
					ctf_set_flag_warning(weapon->object.owner_team_index, TRUE);
					game_show_score_you_ally_enemy(player_index, NONE, ctf_message_good_guys_have_the_flag, ctf_message_enemy_has_the_flag, player_index);
				}
			}
			SET_FLAG(weapon->weapon.flags, _weapon_multiplayer_flag_bit, TRUE);
		}
	}

	return allow_pick_up;
}

static real ctf_engine_starting_location_rating(long player_index, struct scenario_player *starting_location)
{
	real rating = 1.0f;

	if (game_engine_get_variant()->game_engine_variant.ctf.assault)
	{
		struct player_datum *player = player_get(player_index);
		long team_index = player->team_index;
		long enemy_team_index = OTHER_TEAM(team_index);
		real distance = distance_squared3d(&starting_location->position, &ctf_globals.flags[enemy_team_index]->position);

		distance = PIN(distance, 0.5f, 10.0f);
		rating = 1.0f / distance;

		if (game_time_get() > TICKS_PER_SECOND)
		{
			if (distance > 1.0f)
			{
				rating = (real)pow(rating, 0.33f);
			}
			rating = PIN(rating, 0.5f, 2.0f);
		}
	}

	return rating;
}
