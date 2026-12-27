#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/sort.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_scoring.h"
#include "game/game_options.h"
#include "game/game_results.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "interface/screens/screen_postgame_statistics.h"
#include "main/levels.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/network_event.h"
#include "networking/tools/network_webstats.h"
#include "networking/transport/transport_security.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "simulation/simulation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_results.cpp"

enum
{
	k_integer_statistic_bits = 15,
	k_maximum_integer_statistic = 32767,
	k_minimum_integer_statistic = 0
};

enum e_integer_statistic_aggregate_operation
{
	_integer_statistic_aggregate_operation_sum = 0,
	_integer_statistic_aggregate_operation_minimum,
	_integer_statistic_aggregate_operation_maximum,
	k_integer_statistic_aggregate_operation_count
};

/* ---------- types */

struct s_integer_statistic_definition
{
	char const *name;
	e_integer_statistic_aggregate_operation aggregate_operation;
	word minimum_value;
	word maximum_value;
	long encoding_bits;
};

struct s_game_results_globals
{
	bool recording;
	bool recording_paused;
	bool updating;
	long next_game_event_index;
	unsigned long game_event_timer;
	c_game_results results;
};

/* ---------- prototypes */

void game_results_initialize_statistic_definitions(long statistics_count, s_integer_statistic_definition *statistic_definitions);
long game_results_statistic_get_internal(long player_absolute_index, long team_index, e_game_results_statistic statistic);
bool game_results_statistics_decode(c_bitstream *bitstream, s_integer_statistic_update *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistic_definitions_count);
bool game_results_calculate_incremental_statistics_update(s_integer_statistic const *current_statistics, s_integer_statistic const *previous_statistics, long statistics_count, s_integer_statistic_update *statistics_update, long statistics_update_count);
void game_results_apply_incremental_statistics_update(s_integer_statistic_update const *statistics_update, long statistics_update_count, s_integer_statistic *statistics, long statistics_count);

/* ---------- globals */

s_integer_statistic_definition g_game_results_statistic_definitions[k_game_results_statistic_count] =
{
	{ "games-played", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-quit", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-disconnected", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-completed", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-won", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "games-tied", _integer_statistic_aggregate_operation_sum, 0, 1, 1 },
	{ "rounds-won", _integer_statistic_aggregate_operation_sum, 0, 32, 6 },
	{ "kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "assists", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "betrayals", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "suicides", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "most-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 255, 8 },
	{ "seconds-alive", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "ctf-flag-scores", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-grabs", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-returns", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-scores", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-plants", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-grabs", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-returns", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "oddball-time-with-ball", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "oddball-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "oddball-kills-as-carrier", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "oddball-ball-carrier-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "king-time-on-hill", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "king-total-control-time", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "king-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "king-unused", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_minimum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_minimum, 0, 32767, 15 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused", _integer_statistic_aggregate_operation_maximum, 0, 1023, 10 },
	{ "juggernaut-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-kills-as-juggernaut", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-total-control-time", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "juggernaut-unused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "juggernaut-unused", _integer_statistic_aggregate_operation_maximum, 0, 32767, 15 },
	{ "territories-taken", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "territories-lost", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

s_integer_statistic_definition g_game_results_damage_statistic_definitions[k_game_results_damage_statistic_count] =
{
	{ "damage-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-betrayals", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-suicides", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "damage-shots-fire", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "damage-shots-hit", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 },
	{ "damage-headshots", _integer_statistic_aggregate_operation_sum, 0, 32767, 15 }
};

s_integer_statistic_definition g_game_results_player_vs_player_statistic_definitions[k_game_results_player_vs_player_statistic_count] =
{
	{ "player-vs-player-kills", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "player-vs-player-deaths", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

s_integer_statistic_definition g_game_results_medal_statistic_definitions[k_game_results_medal_count] =
{
	{ "medeal-multiple-kill-2", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-3", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-4", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-5", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-6", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-multiple-kill-7-or-more", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-sniper-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-collision-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-bash-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-stealth-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-killed-vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-boarded-vehicle", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-grenade-stick", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-5-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-10-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-15-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-20-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "medeal-25-kills-in-a-row", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-grab", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-carrier-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-flag-returned", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-planted", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-carrier-kill", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "ctf-bomb-defused", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused1", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused2", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused3", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused4", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused5", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused6", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused7", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 },
	{ "unused8", _integer_statistic_aggregate_operation_sum, 0, 1023, 10 }
};

s_game_results_globals game_results_globals;

/* ---------- code */

void game_results_initialize_statistic_definitions(long statistics_count, s_integer_statistic_definition *statistic_definitions)
{
	for (long statistic_index = 0; statistic_index < statistics_count; statistic_index++)
	{
		s_integer_statistic_definition *statistic_definition = &statistic_definitions[statistic_index];

		match_assert(THIS_FILE, 246, statistic_definition->minimum_value>=k_minimum_integer_statistic);
		match_assert(THIS_FILE, 437, statistic_definition->maximum_value<=k_maximum_integer_statistic);
		match_assert(THIS_FILE, 438, (statistic_definition->maximum_value-statistic_definition->minimum_value+1)<=(1<<statistic_definition->encoding_bits));
	}
}

bool game_results_get_game_finalized(void)
{
	c_game_results *game_results = &game_results_globals.results;
	match_assert(THIS_FILE, 695, game_results->initialized);

	return game_results->finalized;
}

/* this name and the next are guesses */

long game_results_get_final_statistic(long player_absolute_index, long team_index, e_game_results_statistic statistic)
{
	c_game_results *game_results = &game_results_globals.results;
	long result = NONE;
	if (game_results->initialized && game_results->finalized)
	{
		result = game_results_statistic_get_internal(player_absolute_index, team_index, statistic);
	}

	return result;
}

bool game_results_statistics_decode(c_bitstream *bitstream, s_integer_statistic_update *statistic_updates, long statistics_count, s_integer_statistic_definition const *statistic_definitions, long statistic_definitions_count)
{
	bool success = true;
	match_assert(THIS_FILE, 2517, statistics_count==statistic_definitions_count);

	bitstream->push_structure("statistics-update", NONE, 0);
	for (long statistics_index = 0; statistics_index < statistics_count; statistics_index++)
	{
		statistic_updates[statistics_index].valid = bitstream->read_bool("statistic-valid");
		if (statistic_updates[statistics_index].valid)
		{
			long value = bitstream->read_integer(statistic_definitions[statistics_index].name, statistic_definitions[statistics_index].encoding_bits);
			value += statistic_definitions[statistics_index].minimum_value;
			if (value > statistic_definitions[statistics_index].maximum_value)
			{
				NETWORK_EVENT(_network_event_level_warning, ("game:results: statistics value %d exceeded maximum %d for statistics %s, failing message decode", value, statistic_definitions[statistics_index].maximum_value, statistic_definitions[statistics_index].name));
			}

			success = success && value <= statistic_definitions[statistics_index].maximum_value;
			statistic_updates[statistics_index].value = value;
		}
	}
	bitstream->pop_structure("statistics-update", NONE);

	return success;
}

bool game_results_calculate_incremental_statistics_update(s_integer_statistic const *current_statistics, s_integer_statistic const *previous_statistics, long statistics_count, s_integer_statistic_update *statistics_update, long statistics_update_count)
{
	bool valid = false;
	match_assert(THIS_FILE, 2916, statistics_count==statistics_update_count);

	for (long statistics_index = 0; statistics_index < statistics_count; statistics_index++)
	{
		if (current_statistics[statistics_index].value != previous_statistics[statistics_index].value)
		{
			statistics_update[statistics_index].valid = true;
			statistics_update[statistics_index].value = current_statistics[statistics_index].value;
			valid = true;
		}
		else
		{
			statistics_update[statistics_index].valid = false;
			match_assert(THIS_FILE, 2929, statistics_update[statistics_index].value==0);
		}
	}

	return valid;
}

void game_results_apply_incremental_statistics_update(s_integer_statistic_update const *statistics_update, long statistics_update_count, s_integer_statistic *statistics, long statistics_count)
{
	match_assert(THIS_FILE, 3109, statistics_update_count==statistics_count);

	for (long statistics_index = 0; statistics_index < statistics_update_count; statistics_index++)
	{
		if (statistics_update[statistics_index].valid)
		{
			statistics[statistics_index].value = statistics_update[statistics_index].value;
		}
	}
}

#ifndef TAG_BUILD
/* the name is ours; interface/user_interface_widget_text_entry.cpp uses it, too */
#endif
