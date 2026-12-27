#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_flocks.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_orders.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/squads.h"
#include "ai/swarms.h"
#include "cache/cache_files.h"
#include "creatures/creatures.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/hs_unit_seats.h"
#include "hs/object_lists.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/object_scripting.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"
#include "units/vehicles.h"

#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_script.cpp"

#define AI_INDEX_SQUAD_FROM_STARTING_LOCATION(index) ((short)(((index) & 0x3FFF0000) >> 16))
#define AI_INDEX_STARTING_LOCATION_INDEX(index) ((short)((index) & 0xFFFF))

enum
{
	k_ai_index_none_squad_index = 999
};

enum e_ai_count_type
{
	_ai_count_living = 0,
	_ai_count_swarm,
	_ai_count_nonswarm,
	NUMBER_OF_AI_COUNT_TYPES
};

/* ---------- types */

struct ai_vehicle_candidate
{
	long actor_index;
	real distance_squared;
	bool executing;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
void squads_build_hierarchy(void);
#endif

void cs_transfer_helper(long ai_index, short mode);
long cs_find_player_unit(long actor_index);

static void ai_scripting_kill_internal(long ai_index, bool silent);
static long ai_scripting_count_internal(long ai_index, short count_type, long *original_count_reference, real *strength_reference);
static void ai_scripting_migrate_internal(long source_ai_index, long target_squad_index, bool generate_stimulus, bool advancing_stimulus);
static void ai_scripting_migrate_by_unit_internal(long unit_index, long ai_index, bool generate_stimulus, bool advancing_stimulus);
static short unit_get_driver_seat(long unit_index);
static bool seat_occupied(long vehicle_index, short seat_index, unit_datum *vehicle_unit);
static void ai_vehicle_enter_internal(long ai_index, long vehicle_index, long hs_unit_seat_designator, bool immediate);
static int __cdecl ai_scripting_vehicle_candidate_qsort(void const *p1, void const *p2);

/* ---------- globals */

ai_script_context global_script_context;

/* ---------- code */

void ai_index_to_string(long ai_index, scenario *scenario, char *buffer, long bufsize)
{
	if (ai_index == NONE)
	{
		csstrnzcpy(buffer, "none", bufsize);
	}
	else
	{
		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_squad:
			{
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index)), struct squad_definition);
				csnzprintf(buffer, bufsize, "%s", squad_definition->name);
			}
			break;
		case _ai_index_squad_group:
			{
				struct squad_group_definition *squad_group_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squad_groups, DATUM_INDEX_TO_ABSOLUTE_INDEX(DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index)), struct squad_group_definition);
				csnzprintf(buffer, bufsize, "%s", squad_group_definition->name);
			}
			break;
		case _ai_index_actor:
		case _ai_index_starting_location:
			csnzprintf(buffer, bufsize, "Actor (%i)", ai_index_get_actor(ai_index));
			break;
		default:
			csstrnzcpy(buffer, "<error>", bufsize);
			break;
		}
	}
}

long ai_index_get_actor(long ai_index)
{
	long actor_index = NONE;

	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_actor)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		actor_index = datum_absolute_index_to_index(actor_data, absolute_index);
		actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	}
	else if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_starting_location)
	{
		short squad_index = AI_INDEX_SQUAD_FROM_STARTING_LOCATION(ai_index);
		if (squad_index >= 0 && squad_index < global_scenario_get()->ai_squads.count)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_squads, DATUM_INDEX_TO_ABSOLUTE_INDEX(squad_index), struct squad_definition);
			short start_location_index = AI_INDEX_STARTING_LOCATION_INDEX(ai_index);
			if (start_location_index >= 0 && start_location_index < squad_definition->starting_locations.count)
			{
				actor_starting_location_definition *start_location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, start_location_index, actor_starting_location_definition);
				squad_actor_iterator iterator;
				squad_actor_iterator_new(&iterator, squad_index);
				actor_datum *actor;
				while ((actor = squad_actor_iterator_next(&iterator)) != NULL)
				{
					if (actor->meta.starting_location_name == *(long *)&start_location->name)
					{
						actor_index = iterator.index;
						break;
					}
				}
			}
			else
			{
				error(_error_silent, "AI WARNING: Bad starting location index (%i) in ai_index", start_location_index);
			}
		}
		else if (squad_index != k_ai_index_none_squad_index)
		{
			error(_error_silent, "AI WARNING: Bad squad_index (%i) in ai_index", squad_index);
		}
	}
	else
	{
		error(_error_silent, "AI WARNING: Attempted to call ai_index_get_actor on a non-actor ai_index");
	}

	return actor_index;
}

void ai_index_squad_iterator_new(long ai_index, ai_index_squad_iterator *iterator)
{
	match_assert(THIS_FILE, 410, iterator);

	if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad_group)
	{
		iterator->squad_group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		squad_group_squad_iterator_new(&iterator->iterator, iterator->squad_group_index);
	}
	else if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad)
	{
		iterator->squad_group_index = NONE;
		iterator->next_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
	}
	else
	{
		iterator->squad_group_index = NONE;
		iterator->next_squad_index = NONE;
	}
}

squad_datum *ai_index_squad_iterator_next(ai_index_squad_iterator *iterator)
{
	squad_datum *result = NULL;

	if (iterator->squad_group_index == NONE)
	{
		if (iterator->next_squad_index != NONE)
		{
			iterator->squad_index = iterator->next_squad_index;
			iterator->next_squad_index = NONE;
			result = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator->squad_index), squad_datum);
		}
	}
	else
	{
		result = squad_group_squad_iterator_next(&iterator->iterator);
		iterator->squad_index = iterator->iterator.squad_index;
	}

	return result;
}

void ai_index_actor_iterator_new(long ai_index, ai_index_actor_iterator *iterator)
{
	iterator->one_time_return = false;
	short type = (short)AI_INDEX_GET_TYPE(ai_index);

	if (type == _ai_index_squad_group)
	{
		iterator->squad_group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		squad_group_squad_iterator_new(&iterator->squad_group_iterator, iterator->squad_group_index);
		squad_group_squad_iterator_next(&iterator->squad_group_iterator);
		iterator->squad_index = iterator->squad_group_iterator.squad_index;
		squad_actor_iterator_new(&iterator->actor_iterator, iterator->squad_index);
		iterator->actor_index = NONE;
	}
	else if (type == _ai_index_squad)
	{
		iterator->squad_group_index = NONE;
		iterator->squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
		iterator->actor_index = NONE;
		squad_actor_iterator_new(&iterator->actor_iterator, iterator->squad_index);
	}
	else if (type == _ai_index_actor || type == _ai_index_starting_location)
	{
		iterator->squad_index = NONE;
		iterator->squad_group_index = NONE;
		iterator->actor_index = ai_index_get_actor(ai_index);
		iterator->one_time_return = true;
	}
	else
	{
		iterator->squad_index = NONE;
		iterator->squad_group_index = NONE;
		iterator->actor_index = NONE;
	}
}

actor_datum *ai_index_actor_iterator_next(ai_index_actor_iterator *iterator)
{
	actor_datum *result = NULL;

	if (iterator->squad_index == NONE)
	{
		if (iterator->one_time_return)
		{
			if (iterator->actor_index != NONE)
			{
				result = DATUM_GET(actor_data, iterator->actor_index, actor_datum);
			}
			iterator->one_time_return = false;
			return result;
		}
		return NULL;
	}

	result = squad_actor_iterator_next(&iterator->actor_iterator);
	iterator->actor_index = iterator->actor_iterator.index;
	if (result == NULL)
	{
		iterator->actor_index = NONE;
		if (iterator->squad_group_index != NONE)
		{
			squad_datum *squad = squad_group_squad_iterator_next(&iterator->squad_group_iterator);
			iterator->squad_index = iterator->squad_group_iterator.squad_index;
			if (squad != NULL)
			{
				squad_actor_iterator_new(&iterator->actor_iterator, iterator->squad_group_iterator.squad_index);
				return ai_index_actor_iterator_next(iterator);
			}
			else
			{
				return NULL;
			}
		}
		else
		{
			return result;
		}
	}

	return result;
}

void ai_scripting_place_in_vehicle(long ai_index, long parent_ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_place %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

	if (ai_index != NONE)
	{
		if (parent_ai_index != NONE && AI_INDEX_GET_TYPE(parent_ai_index) == _ai_index_squad)
		{
#ifdef TAG_BUILD
			squads_build_hierarchy();
#endif
			long parent_squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(parent_ai_index);
			ai_index_squad_iterator iterator;
			ai_index_squad_iterator_new(ai_index, &iterator);
			squad_datum *squad;
			while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
			{
				squad_create(iterator.squad_index, NONE, NONE, false, true);
				squad_load_in_squad(iterator.squad_index, parent_squad_index);
			}
			ai_globals->last_squad_placed = ai_index;
		}
		else
		{
			error(_error_silent, "AI WARNING: Invalid parent vehicle-ai-index in ai_place_in_vehicle (must be a SQUAD)");
		}
	}
}

void ai_scripting_kill(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_kill %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

	ai_scripting_kill_internal(ai_index, false);
}

static void ai_scripting_kill_internal(long ai_index, bool silent)
{
	if (ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(ai_index, &iterator);
		actor_datum *actor;
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			bool delayed = iterator.actor_index == global_updating_actor_index;
			actor_kill(iterator.actor_index, silent, delayed);
		}
	}
}

void ai_scripting_kill_silent(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_kill_silent %s",
			hs_runtime_get_executing_thread_name(),
			aibuf);
	}
#endif

	ai_scripting_kill_internal(ai_index, true);
}

void ai_scripting_erase_all(void)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_erase_all",
			hs_runtime_get_executing_thread_name());
	}
#endif

	ai_erase(NONE, false);
}

void ai_scripting_select_squad(long ai_index)
{
#ifdef DEBUG
	if (ai_globals->ai_initialized_for_map)
	{
		if (AI_INDEX_GET_TYPE(ai_index) != _ai_index_squad)
		{
			error(_error_silent, "%s: ai_scripting_select_squad cannot select anything but a squad!",
				hs_runtime_get_executing_thread_name());
		}
		else
		{
			ai_debug_select_squad(ai_index);
		}
	}
#endif
}

void ai_scripting_set_deaf(long ai_index, bool deaf)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[256];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_set_deaf %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			deaf ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad_set_deaf(iterator.squad_index, deaf);
		}
	}
}

static long ai_scripting_count_internal(long ai_index, short count_type, long *original_count_reference, real *strength_reference)
{
	long count = 0;
	long original_count = 0;
	real strength = 0.0f;

	match_assert(THIS_FILE, 1397, (count_type >= 0) && (count_type < NUMBER_OF_AI_COUNT_TYPES));

	short index_type = (short)AI_INDEX_GET_TYPE(ai_index);
	if (index_type == _ai_index_actor || index_type == _ai_index_starting_location)
	{
		long actor_index = ai_index_get_actor(ai_index);
		if (actor_index != NONE)
		{
			actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
			object_datum *unit = (object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
			count = 1;
			original_count = 1;
			strength = unit->object.body_vitality;
		}
	}
	else
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			switch (count_type)
			{
			case _ai_count_living:
				count += squad->current_count;
				break;
			case _ai_count_swarm:
				count += squad->current_swarm_count;
				break;
			case _ai_count_nonswarm:
				count += (squad->current_count - squad->current_swarm_count) < 0 ? 0 : (squad->current_count - squad->current_swarm_count);
				break;
			default:
				match_unreachable(THIS_FILE, 1438);
				break;
			}
			original_count += squad->original_count;
			strength += squad->original_count * squad->current_strength_fraction;
		}
	}

	if (original_count_reference != NULL)
	{
		*original_count_reference = original_count;
	}
	if (strength_reference != NULL)
	{
		if (original_count > 0)
		{
			*strength_reference = strength / (real)original_count;
		}
		else
		{
			*strength_reference = 0.0f;
		}
	}

	return count;
}

long ai_scripting_nonswarm_count(long ai_index)
{
	return ai_scripting_count_internal(ai_index, _ai_count_nonswarm, NULL, NULL);
}

void ai_scripting_allegiance(short team1_index, short team2_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_allegiance %d %d",
			hs_runtime_get_executing_thread_name(),
			team1_index,
			team2_index);
	}
#endif

	if (team1_index != NONE && team2_index != NONE)
	{
		short player_ally_team_index = NONE;
		short incident_threshold = NONE;
		short incident_decay_timer = NONE;
		bool ally_suspicious = false;

		if (team1_index == _campaign_team_player)
		{
			player_ally_team_index = team2_index;
		}
		else if (team2_index == _campaign_team_player)
		{
			player_ally_team_index = team1_index;
		}

		if (player_ally_team_index != NONE)
		{
			real traitor_timer[4] = { 10.0f, 15.0f, 40.0f, 90.0f };
			long difficulty_level = game_difficulty_level_get();
			ally_suspicious = true;
			incident_threshold = 5;
			match_assert(THIS_FILE, 1786, difficulty_level>=0 && difficulty_level<NUMBEROF(traitor_timer));
			incident_decay_timer = (short)game_seconds_to_ticks_round(traitor_timer[difficulty_level]);
		}

		game_allegiance_create(
			team1_index,
			ally_suspicious && team1_index == player_ally_team_index,
			team2_index,
			ally_suspicious && team2_index == player_ally_team_index,
			incident_threshold,
			incident_decay_timer);
	}
}

void ai_scripting_force_active(long ai_index, bool active)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char aibuf[512];
		ai_index_to_string(ai_index, global_scenario_get(), aibuf, sizeof(aibuf));
		error(_error_silent, "%s: ai_force_active %s %s",
			hs_runtime_get_executing_thread_name(),
			aibuf,
			active ? "true" : "false");
	}
#endif

	if (ai_globals->ai_initialized_for_map && ai_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			SET_FLAG(squad->flags, _squad_runtime_force_active_bit, active);
		}
	}
}

void ai_scripting_set_team(long ai_index, short team_index)
{
	if (AI_INDEX_GET_TYPE(ai_index) > _ai_index_squad_group)
	{
		error(_error_silent, "ai_set_team takes a reference to a squad or squad group only");
	}
	else if (ai_index != NONE && team_index != NONE)
	{
		ai_index_squad_iterator iterator;
		ai_index_squad_iterator_new(ai_index, &iterator);
		squad_datum *squad;
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad->team_index = (char)team_index;
			squad_actor_iterator actor_iterator;
			squad_actor_iterator_new(&actor_iterator, iterator.squad_index);
			actor_datum *actor;
			while ((actor = squad_actor_iterator_next(&actor_iterator)) != NULL)
			{
				actor_set_team(actor_iterator.index, team_index);
			}
		}
		ai_update_team_status();
	}
}

bool ai_scripting_trigger_test(char const *trigger_name, long ai_index)
{
	bool result = false;
	long trigger_index = trigger_get_by_name(trigger_name);

	if (trigger_index != NONE)
	{
		if (ai_index != NONE)
		{
			e_ai_index_type ai_type = (e_ai_index_type)AI_INDEX_GET_TYPE(ai_index);
			if (ai_type == _ai_index_squad)
			{
				long squad_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
				result = trigger_test((short)trigger_index, squad_index, NONE);
			}
			else if (ai_type == _ai_index_squad_group)
			{
				long squad_group_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(ai_index);
				result = trigger_test((short)trigger_index, NONE, squad_group_index);
			}
			else
			{
				match_assert(THIS_FILE, 2879, ai_type==_ai_index_actor || ai_type==_ai_index_starting_location);
				error(_error_silent, "AI ERROR: Unable to test trigger %s on unsupported ai type %s",
					trigger_name,
					ai_type == _ai_index_actor ? "actor" : "starting location");
			}
		}
	}
	else
	{
		error(_error_silent, "AI ERROR: Unable to find trigger %s", trigger_name);
	}

	return result;
}

real ai_scripting_play_sound_internal(long actor_index, long cs_index, long sound_definition_index, string_id sound_effect_id, real blocking_fraction, real scale)
{
	actor_datum *actor = DATUM_GET(actor_data, actor_index, actor_datum);
	real total_playing_seconds;
	real result = 0.0f;

	scripted_sound_new_with_effect_id(sound_definition_index, actor->meta.unit_index, scale, sound_effect_id, &total_playing_seconds);
	total_playing_seconds *= blocking_fraction;
	long playing_ticks = game_seconds_to_ticks_round(total_playing_seconds);
	result = total_playing_seconds;

	if (cs_index != NONE)
	{
		command_script_datum *cs = DATUM_GET(command_script_data, cs_index, command_script_datum);
		cs->command.atom_type = _ai_atom_pause;
		cs->command.parameter1 = (real)playing_ticks;
	}
	else
	{
		actor_suppress_shooting(actor_index, (short)playing_ticks);
	}

	return result;
}

bool ai_scripting_flock_delete(string_id flock_name)
{
	bool result = false;
	long flock_index = flock_get_by_name(flock_name);
	if (flock_index != NONE)
	{
		flock_delete(flock_index);
		result = true;
	}

	return result;
}

void cs_play_sound3(long sound_definition_index, real blocking_fraction, real scale)
{
	match_assert(THIS_FILE, 4481, cs_globals.actor_index != NONE);
	if (cs_globals.cs_index != NONE)
	{
		ai_scripting_play_sound_internal(cs_globals.actor_index, cs_globals.cs_index, sound_definition_index, _string_id_empty_string, blocking_fraction, scale);
	}
}
