/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_statistics.h"
#include "game/game_time.h"
#include "game/players.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "units/units.h"

#include <float.h>

/* ---------- globals */

static boolean game_statistics_active;

/* ---------- code */

void game_statistics_start(void)
{
	game_statistics_active = TRUE;
}

void game_statistics_stop(short winning_team_index)
{
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);

	while (player = (struct player_datum *)data_iterator_next(&iterator))
	{
		player->statistics.seconds_online = game_time_get() / TICKS_PER_SECOND;
		player->statistics.games_played = 1;

		if (player->team_index == winning_team_index)
		{
			player->statistics.games_won += 1;
		}
	}

	game_statistics_active = FALSE;
}

void game_statistics_record_damage(long object_index, real damage, long owner_player_index, long owner_object_index, short owner_team_index)
{
}

void game_statistics_record_kill(long object_index, long owner_player_index, long owner_object_index, short owner_team_index)
{
	if (game_statistics_active)
	{
		short kill_type;
		long team_index;
		long dead_player_index = player_index_from_unit_index(object_index);

		if (dead_player_index != NONE)
		{
			kill_type = 0;
			team_index = player_get(dead_player_index)->team_index;
		}
		else
		{
			kill_type = NONE;
			team_index = NONE;
		}

		if (dead_player_index != NONE)
		{
			struct player_datum *dead_player = player_get(dead_player_index);

			if (owner_player_index == dead_player_index)
			{
				dead_player->statistics.suicides += 1;
			}

			dead_player->statistics.deaths += 1;
			dead_player->statistics.kills_in_a_row = 0;
			dead_player->statistics.last_kill_time = NONE;
			dead_player->statistics.multiple_kills = 0;
		}

		if (kill_type != NONE)
		{
			boolean count_other_attackers = owner_player_index == NONE || !game_team_is_enemy((short)team_index, owner_team_index);
			long multiple_kill_cutoff = game_time_get() - 4 * TICKS_PER_SECOND;
			long kill_credit_cutoff = game_time_get() - 6 * TICKS_PER_SECOND;
			struct unit_datum *dead_unit = unit_get(object_index);
			short attacker_index;
			struct unit_attacker *attacker;
			short most_damaging_attacker_index = NONE;
			real most_damage_inflicted = -FLT_MAX;
			short shooter_attacker_index = NONE;

			for (attacker_index = 0, attacker = dead_unit->unit.attackers; attacker_index < 4; attacker_index++, attacker++)
			{
				if (attacker->damage_owner_player_index == owner_player_index)
				{
					shooter_attacker_index = attacker_index;
				}

				if ((shooter_attacker_index == attacker_index || (count_other_attackers && game_team_is_enemy((short)team_index, (short)attacker->damage_owner_player_index))) &&
					attacker->game_time_stamp > (unsigned long)kill_credit_cutoff &&
					attacker->damage_inflicted > most_damage_inflicted)
				{
					most_damaging_attacker_index = attacker_index;
					most_damage_inflicted = attacker->damage_inflicted;
				}
			}

			{
				boolean friendly_fire = FALSE;
				long killing_player_index;
				real minimum_assist_damage;

				if (most_damaging_attacker_index == NONE)
				{
					most_damaging_attacker_index = shooter_attacker_index;
				}

				if (most_damaging_attacker_index != NONE)
				{
					killing_player_index = dead_unit->unit.attackers[most_damaging_attacker_index].damage_owner_player_index;
					minimum_assist_damage = dead_unit->unit.attackers[most_damaging_attacker_index].damage_inflicted * 0.4f;
				}
				else
				{
					killing_player_index = owner_player_index;
					minimum_assist_damage = 0.0f;
				}

				if (killing_player_index != NONE)
				{
					struct player_datum *killing_player = player_get(killing_player_index);

					if (game_team_is_enemy((short)team_index, (short)killing_player->team_index))
					{
						killing_player->statistics.kills[kill_type] += 1;

						if (kill_type == 0)
						{
							killing_player->statistics.kills_in_a_row++;

							if (killing_player->statistics.last_kill_time >= multiple_kill_cutoff)
							{
								killing_player->statistics.multiple_kills++;
							}
							else
							{
								killing_player->statistics.multiple_kills = 1;
							}

							killing_player->statistics.last_kill_time = (short)game_time_get();
						}
					}
					else
					{
						killing_player->statistics.friendly_fire_kills += 1;
						friendly_fire = TRUE;
					}
				}

				if (minimum_assist_damage > 0.0f)
				{
					for (attacker_index = 0, attacker = dead_unit->unit.attackers; attacker_index < 4; attacker_index++, attacker++)
					{
						if ((attacker_index == shooter_attacker_index || attacker->damage_inflicted > minimum_assist_damage) &&
							attacker->damage_owner_player_index != NONE &&
							attacker->damage_owner_player_index != killing_player_index)
						{
							struct player_datum *assisting_player = player_get(attacker->damage_owner_player_index);

							if (game_team_is_enemy((short)team_index, (short)assisting_player->team_index))
							{
								assisting_player->statistics.assists[kill_type] += 1;
							}
						}
					}
				}

				game_engine_player_killed(killing_player_index, owner_object_index, dead_player_index, friendly_fire);
			}
		}
	}
}
