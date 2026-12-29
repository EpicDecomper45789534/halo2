/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine_multiplayer_sounds.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_QUEUED_SOUNDS = 5
};

/* ---------- types */

struct queued_mp_sound
{
	long index;
	long ticks_left;
};

/* ---------- prototypes */

static void _game_engine_play_multiplayer_sound(long index);
static void push_queued_sound(long index, long delay_in_ticks);
static long get_sound_length_in_ticks(long index);

/* ---------- globals */

static boolean sound_is_queueable[NUMBER_OF_MULTIPLAYER_SOUNDS] =
{
	TRUE,   /* _multiplayer_sound_oddball_spawn */
	TRUE,   /* _multiplayer_sound_game_over */
	TRUE,   /* _multiplayer_sound_60_seconds */
	TRUE,   /* _multiplayer_sound_30_seconds */
	TRUE,   /* _multiplayer_sound_red_60_seconds */
	TRUE,   /* _multiplayer_sound_red_30_seconds */
	TRUE,   /* _multiplayer_sound_blue_60_seconds */
	TRUE,   /* _multiplayer_sound_blue_30_seconds */
	TRUE,   /* _multiplayer_sound_ctf_blue_took_flag */
	TRUE,   /* _multiplayer_sound_ctf_blue_returned_flag */
	TRUE,   /* _multiplayer_sound_ctf_blue_captured_flag */
	TRUE,   /* _multiplayer_sound_ctf_red_took_flag */
	TRUE,   /* _multiplayer_sound_ctf_red_returned_flag */
	TRUE,   /* _multiplayer_sound_ctf_red_captured_flag */
	TRUE,   /* _multiplayer_sound_double_kill */
	TRUE,   /* _multiplayer_sound_triple_kill */
	TRUE,   /* _multiplayer_sound_killtacular_kill */
	TRUE,   /* _multiplayer_sound_running_riot */
	TRUE,   /* _multiplayer_sound_killing_spree */
	TRUE,   /* _multiplayer_sound_oddball */
	TRUE,   /* _multiplayer_sound_race */
	TRUE,   /* _multiplayer_sound_slayer */
	TRUE,   /* _multiplayer_sound_ctf */
	TRUE,   /* _multiplayer_sound_warthog */
	TRUE,   /* _multiplayer_sound_ghost */
	TRUE,   /* _multiplayer_sound_scorpion */
	FALSE,  /* _multiplayer_sound_countdown_timer */
	FALSE,  /* _multiplayer_sound_teleporter_activate */
	FALSE,  /* _multiplayer_sound_flag_failure */
	FALSE,  /* _multiplayer_sound_countdown_for_respawn */
	FALSE,  /* _multiplayer_sound_hill_move */
	FALSE,  /* _multiplayer_sound_respawn */
	TRUE,   /* _multiplayer_sound_team_king */
	TRUE,   /* _multiplayer_sound_team_oddball */
	TRUE,   /* _multiplayer_sound_team_race */
	TRUE,   /* _multiplayer_sound_team_slayer */
	TRUE,   /* _multiplayer_sound_king */
	TRUE,   /* _multiplayer_sound_blue_team_ctf */
	TRUE,   /* _multiplayer_sound_red_team_ctf */
	TRUE,   /* _multiplayer_sound_hill_contested */
	TRUE,   /* _multiplayer_sound_hill_controlled */
	TRUE,   /* _multiplayer_sound_hill_occupied */
	FALSE   /* _multiplayer_sound_countdown_timer_end */
};

static long mp_sound_queue_count;
static struct queued_mp_sound mp_sound_queue[MAXIMUM_QUEUED_SOUNDS];

/* ---------- code */

static void _game_engine_play_multiplayer_sound(long index)
{
	struct scenario *scenario = global_scenario_get();
	struct game_globals *globals = scenario_get_game_globals();
	struct game_globals_multiplayer_information *multiplayer = TAG_BLOCK_GET_ELEMENT(&globals->multiplayer_information, 0, struct game_globals_multiplayer_information);
	struct tag_reference *sound;

	if (multiplayer && index < multiplayer->sounds.count)
	{
		sound = TAG_BLOCK_GET_ELEMENT(&multiplayer->sounds, index, struct tag_reference);

		if (sound && sound->index != NONE)
		{
			unspatialized_impulse_sound_new(sound->index, 1.0f);
		}
	}
}

static void push_queued_sound(long index, long delay_in_ticks)
{
	if (mp_sound_queue_count < MAXIMUM_QUEUED_SOUNDS)
	{
		mp_sound_queue[mp_sound_queue_count].index = index;
		mp_sound_queue[mp_sound_queue_count].ticks_left = delay_in_ticks;
		mp_sound_queue_count++;
	}
}

void game_engine_update_multiplayer_sound(void)
{
	if (mp_sound_queue_count)
	{
		mp_sound_queue[0].ticks_left--;

		if (mp_sound_queue[0].ticks_left == 0)
		{
			long i;

			for (i = 1; i < mp_sound_queue_count; i++)
			{
				mp_sound_queue[i - 1] = mp_sound_queue[i];
			}

			mp_sound_queue_count--;

			if (mp_sound_queue_count)
			{
				_game_engine_play_multiplayer_sound(mp_sound_queue[0].index);
			}
		}
	}
}

static long get_sound_length_in_ticks(long index)
{
	struct scenario *scenario = global_scenario_get();
	struct game_globals *globals = scenario_get_game_globals();
	struct game_globals_multiplayer_information *multiplayer = TAG_BLOCK_GET_ELEMENT(&globals->multiplayer_information, 0, struct game_globals_multiplayer_information);
	struct tag_reference *sound;

	if (!multiplayer)
	{
	}
	else if (index >= multiplayer->sounds.count)
	{
	}
	else
	{
		sound = TAG_BLOCK_GET_ELEMENT(&multiplayer->sounds, index, struct tag_reference);

		if (!sound)
		{
		}
		else if (sound->index == NONE)
		{
		}
		else
		{
			struct sound_definition *definition = sound_definition_get(sound->index);

			return definition->runtime_maximum_play_time * TICKS_PER_SECOND / 1000;
		}
	}

	return 0;
}

void game_engine_play_multiplayer_sound(long index)
{
	if (sound_is_queueable[index])
	{
		push_queued_sound(index, get_sound_length_in_ticks(index) + 5);

		if (mp_sound_queue_count == 1)
		{
			_game_engine_play_multiplayer_sound(index);
		}
	}
	else
	{
		_game_engine_play_multiplayer_sound(index);
	}
}

void game_engine_intialize_queued_sounds(void)
{
	csmemset(mp_sound_queue, 0, sizeof(mp_sound_queue));
	mp_sound_queue_count = 0;
	mp_sound_queue_count = 1;
	mp_sound_queue[0].index = NONE;
	mp_sound_queue[0].ticks_left = 2 * TICKS_PER_SECOND;
}
