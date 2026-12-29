/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_globals.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "text/unicode.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\game_engine_slayer.c"

#define KILL_PENALTY_RECOVERY_PER_TICK (0.1f * SECONDS_PER_TICK * SECONDS_PER_TICK)
#define DEATH_BONUS_RECOVERY_PER_TICK (0.01f * SECONDS_PER_TICK * SECONDS_PER_TICK)

enum
{
	slayer_message_new_target = game_engine_message_count
};

/* ---------- types */

struct slayer_globals
{
	long team_score[MAXIMUM_PLAYERS_PER_GAME];
	long individual_score[MAXIMUM_PLAYERS_PER_GAME];
};

/* ---------- prototypes */

static void slayer_engine_dispose(void);
static boolean slayer_engine_initialize_for_new_map(void);
static void slayer_engine_dispose_from_old_map(void);
static void slayer_engine_player_added(long player_index);
static void slayer_engine_game_ending(void);
static void slayer_engine_game_starting(void);
static void slayer_engine_statistics_append(struct game_statistics *destination, struct game_statistics *source);
static void slayer_engine_handle_client_message(long client_index, void *message, short size);
static void slayer_engine_handle_server_message(void *message, short size);
static void slayer_engine_pregame_post_rasterize(void);
static void slayer_engine_post_rasterize(void);
static void slayer_player_update(long player_index);
static void slayer_engine_update(void);
static long slayer_get_score(long player_index, enum get_score_type type);
static unsigned short *slayer_get_score_string(long player_index, unsigned short *buffer);
static unsigned short *slayer_get_score_header_string(unsigned short *buffer);
static unsigned short *slayer_get_team_score_string(long team_index, unsigned short *buffer);
static boolean slayer_engine_allow_pick_up(long player_index, long object_index);
static void slayer_engine_player_damaged_player(long causing_player_index, long damaged_player_index, boolean melee);
static void slayer_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire);
static boolean slayer_engine_display_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size);
static void slayer_engine_prespawn_player_update(long player_index);
static boolean slayer_test_flag(long flag);
static boolean target_is_valid(long player_index, long old_target_index, long new_target_index);
static void slayer_engine_adjust_score(long player_index, long adjustment);
static void find_next_target(long player_index);

/* ---------- globals */

struct game_engine slayer_engine =
{
	"slayer",
	_game_engine_slayer,
	slayer_engine_dispose,
	slayer_engine_initialize_for_new_map,
	slayer_engine_dispose_from_old_map,
	slayer_engine_player_added,
	slayer_engine_game_ending,
	slayer_engine_game_starting,
	slayer_engine_statistics_append,
	slayer_engine_handle_client_message,
	slayer_engine_handle_server_message,
	slayer_engine_pregame_post_rasterize,
	slayer_engine_post_rasterize,
	slayer_player_update,
	NULL,
	NULL,
	NULL,
	slayer_engine_update,
	slayer_get_score,
	slayer_get_score_string,
	slayer_get_score_header_string,
	slayer_get_team_score_string,
	slayer_engine_allow_pick_up,
	slayer_engine_player_damaged_player,
	slayer_engine_player_killed_player,
	slayer_engine_display_score,
	NULL,
	slayer_engine_prespawn_player_update,
	NULL,
	NULL,
	NULL,
	slayer_test_flag,
	NULL,
	NULL
};

static struct slayer_globals slayer_globals;

/* ---------- code */

static boolean target_is_valid(long player_index, long old_target_index, long new_target_index)
{
	boolean valid = FALSE;
	struct player_datum *player = player_get(player_index);
	struct player_datum *new_target = player_get(new_target_index);

	if (new_target_index != player_index &&
		new_target_index != old_target_index &&
		new_target->team_index != player->team_index &&
		new_target->unit_index != NONE)
	{
		valid = TRUE;
	}

	return valid;
}

static void slayer_engine_dispose(void)
{
}

static boolean slayer_engine_initialize_for_new_map(void)
{
	csmemset(slayer_globals.team_score, 0, sizeof(slayer_globals.team_score));
	csmemset(slayer_globals.individual_score, 0, sizeof(slayer_globals.individual_score));

	return TRUE;
}

static void slayer_engine_dispose_from_old_map(void)
{
}

static void slayer_engine_player_added(long player_index)
{
	struct player_datum *player = player_get(player_index);

	player->multiplayer.special = NONE;
}

static void slayer_engine_game_ending(void)
{
}

static void slayer_engine_game_starting(void)
{
	game_engine_play_multiplayer_sound(game_engine_has_teams() ? _multiplayer_sound_team_slayer : _multiplayer_sound_slayer);
}

static void slayer_engine_statistics_append(struct game_statistics *destination, struct game_statistics *source)
{
}

static void slayer_engine_handle_client_message(long client_index, void *message, short size)
{
}

static void slayer_engine_handle_server_message(void *message, short size)
{
}

static void slayer_engine_pregame_post_rasterize(void)
{
}

static void slayer_engine_post_rasterize(void)
{
}

static void slayer_engine_update(void)
{
}

static boolean slayer_engine_allow_pick_up(long player_index, long object_index)
{
	return TRUE;
}

static void slayer_engine_player_damaged_player(long causing_player_index, long damaged_player_index, boolean melee)
{
}

void update_speed_for_score(long dead_player_index, long killing_player_index)
{
	struct player_datum *killing_player = player_get(killing_player_index);
	struct player_datum *dead_player = player_get(dead_player_index);

	if (!game_engine_get_variant()->game_engine_variant.slayer.no_kill_penalty)
	{
		killing_player->multiplayer.speed_multiplier -= 0.02f;
		if (killing_player->multiplayer.speed_multiplier >= 1.0f)
		{
			killing_player->multiplayer.speed_multiplier -= 0.15f;
			killing_player->multiplayer.speed_multiplier = MAX(killing_player->multiplayer.speed_multiplier, 1.0f);
		}
		killing_player->multiplayer.speed_multiplier = MAX(killing_player->multiplayer.speed_multiplier, 0.9f);
	}

	if (!game_engine_get_variant()->game_engine_variant.slayer.no_death_bonus)
	{
		dead_player->multiplayer.speed_multiplier += 0.1f;
		if (dead_player->multiplayer.speed_multiplier <= 1.0f)
		{
			dead_player->multiplayer.speed_multiplier += 0.1f;
			dead_player->multiplayer.speed_multiplier = MIN(dead_player->multiplayer.speed_multiplier, 1.0f);
		}
		dead_player->multiplayer.speed_multiplier = MIN(dead_player->multiplayer.speed_multiplier, 1.5f);
	}
}

static void slayer_engine_adjust_score(long player_index, long adjustment)
{
	struct player_datum *player = player_get(player_index);

	slayer_globals.team_score[player->team_index] += adjustment;
	slayer_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)] += adjustment;
}

static void slayer_engine_prespawn_player_update(long player_index)
{
}

static long slayer_get_score(long player_index, enum get_score_type type)
{
	struct player_datum *player = player_get(player_index);
	long score;

	if (type == _get_score_team)
	{
		score = slayer_globals.team_score[player->team_index];
	}
	else
	{
		score = slayer_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)];
	}

	return score;
}

static boolean slayer_test_flag(long flag)
{
	boolean result = FALSE;

	switch (flag)
	{
	case _game_engine_show_kills_with_score_bit:
		result = TRUE;
		break;
	}

	return result;
}

static unsigned short *slayer_get_score_string(long player_index, unsigned short *buffer)
{
	usprintf(buffer, L"%d", slayer_globals.individual_score[DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index)]);

	return buffer;
}

static unsigned short *slayer_get_score_header_string(unsigned short *buffer)
{
	ustrcpy(buffer, game_engine_get_multiplayer_text(154));

	return buffer;
}

static unsigned short *slayer_get_team_score_string(long team_index, unsigned short *buffer)
{
	usprintf(buffer, L"%d", slayer_globals.team_score[team_index]);

	return buffer;
}

static void find_next_target(long player_index)
{
	struct player_datum *player = player_get(player_index);
	long old_target_index = player->multiplayer.special;
	long next_target = NONE;
	long count = 0;
	struct data_iterator iterator;

	data_iterator_new(&iterator, player_data);

	while (data_iterator_next(&iterator))
	{
		if (target_is_valid(player_index, old_target_index, iterator.index))
		{
			count++;
		}
	}

	if (count > 0)
	{
		count = seed_random_range(get_global_random_seed_address(), 0, (short)count);
		data_iterator_new(&iterator, player_data);

		while (data_iterator_next(&iterator))
		{
			if (target_is_valid(player_index, old_target_index, iterator.index))
			{
				if (count == 0)
				{
					next_target = iterator.index;
					break;
				}
				count--;
			}
		}

		match_assert(THIS_FILE, 195, next_target != NONE);
	}

	player->multiplayer.special = next_target;
	if (player->multiplayer.special != NONE)
	{
		game_show_score_extended(player_index, slayer_message_new_target, player->multiplayer.special);
	}
}

static void slayer_engine_player_killed_player(long killing_player_index, long killing_object_index, long dead_player_index, boolean friendly_fire)
{
	struct player_datum *dead_player = player_get(dead_player_index);

	if (dead_player->quit_out_of_game)
	{
		return;
	}

	if (killing_player_index != NONE)
	{
		struct player_datum *killing_player = player_get(killing_player_index);

		if (!friendly_fire)
		{
			update_speed_for_score(dead_player_index, killing_player_index);
			if (game_engine_get_variant()->game_engine_variant.slayer.kill_in_order)
			{
				if (killing_player->multiplayer.special == dead_player_index)
				{
					find_next_target(killing_player_index);
					slayer_engine_adjust_score(killing_player_index, 1);
				}
			}
			else
			{
				slayer_engine_adjust_score(killing_player_index, 1);
			}
		}
		else
		{
			slayer_engine_adjust_score(killing_player_index, -1);
		}
	}
}

static boolean slayer_engine_display_score(long player_index, long message, long message_data, unsigned short *buffer, long buffer_size)
{
	boolean handled = TRUE;
	struct player_datum *player = player_get(player_index);
	struct player_datum *target = NULL;
	unsigned short score_string[128];

	switch (message)
	{
	case slayer_message_new_target:
		if (game_engine_get_variant()->universal_variant.teams)
		{
			usnprintf(score_string, NUMBEROF(score_string), game_engine_get_multiplayer_text(179),
				slayer_get_score(player_index, _get_score_individual),
				slayer_get_score(player_index, _get_score_team));
		}
		else
		{
			usnprintf(score_string, NUMBEROF(score_string), L"%d", slayer_get_score(player_index, _get_score_individual));
		}
		target = player_get(message_data);
		break;
	}

	switch (message)
	{
	case slayer_message_new_target:
		usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(180), target->name);
		break;
	case game_engine_message_show_score:
		if (game_engine_get_variant()->universal_variant.teams)
		{
			unsigned short *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));
			long team_score = slayer_get_score(player_index, _get_score_team);
			long score = slayer_get_score(player_index, _get_score_individual);

			usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(181), place_name, score, team_score,
				game_engine_get_variant()->universal_variant.score_to_win);
		}
		else
		{
			unsigned short *place_name = get_place_name(game_engine_get_place(player_index, _get_score_team));

			usnprintf(buffer, buffer_size, game_engine_get_multiplayer_text(182), place_name, slayer_get_score(player_index, _get_score_team),
				game_engine_get_variant()->universal_variant.score_to_win);
		}
		break;
	default:
		handled = FALSE;
		break;
	}

	return handled;
}

static void slayer_player_update(long player_index)
{
	struct player_datum *player = player_get(player_index);

	if (game_engine_get_variant()->game_engine_variant.slayer.no_kill_penalty && player->multiplayer.speed_multiplier > 1.0f)
	{
		player->multiplayer.speed_multiplier -= KILL_PENALTY_RECOVERY_PER_TICK;
		player->multiplayer.speed_multiplier = MAX(player->multiplayer.speed_multiplier, 1.0f);
	}

	if (game_engine_get_variant()->game_engine_variant.slayer.no_death_bonus && player->multiplayer.speed_multiplier < 1.0f)
	{
		player->multiplayer.speed_multiplier += DEATH_BONUS_RECOVERY_PER_TICK;
		player->multiplayer.speed_multiplier = MIN(player->multiplayer.speed_multiplier, 1.0f);
	}

	if (game_engine_get_variant()->game_engine_variant.slayer.kill_in_order)
	{
		short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

		match_assert(THIS_FILE, 513, (index >= 0) && (index < MULTIPLAYER_MAXIMUM_PLAYERS));

		game_engine_clear_goal_position(index);

		if (player->multiplayer.special != NONE)
		{
			struct player_datum *target_player = player_get(player->multiplayer.special);

			if (target_player->unit_index != NONE)
			{
				struct unit_datum *target_unit = unit_get(target_player->unit_index);

				game_engine_set_goal_position(index, &target_unit->object.bounding_sphere_center, 0.0f, "target_blue", player_index, NONE, NONE);
			}
		}

		if (player->unit_index != NONE && player->multiplayer.special == NONE)
		{
			find_next_target(player_index);
		}

		if (player->multiplayer.special != NONE && game_engine_man_out(player->multiplayer.special))
		{
			find_next_target(player_index);
		}
	}

	if (slayer_get_score(player_index, _get_score_team) >= game_engine_get_variant()->universal_variant.score_to_win)
	{
		game_engine_end_game();
	}
}
