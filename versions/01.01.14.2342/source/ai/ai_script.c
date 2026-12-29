/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/encounters.h"
#include "ai/props.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs_runtime.h"
#include "hs/object_lists.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\ai_script.c"

enum
{
	_ai_count_living = 0,
	_ai_count_swarm,
	_ai_count_nonswarm,
	NUMBER_OF_AI_COUNT_TYPES
};

enum
{
	MAXIMUM_VEHICLE_CANDIDATES = 64,
	MAXIMUM_VEHICLE_SEAT_CANDIDATES = 16
};

enum
{
	_actor_swarm_bit = 26
};

enum
{
	_encounter_initially_braindead_bit = 4
};

enum
{
	_actor_default_state_asleep = 1,
	_actor_default_state_alert = 2
};

enum
{
	_game_team_player = 1,
	_game_team_human = 2,
	_game_team_sentinel = 5
};

enum
{
	_desired_target_none = 0,
	_desired_target_ai,
	_desired_target_player
};

enum
{
	_follow_target_none = 0,
	_follow_target_players,
	_follow_target_unit,
	_follow_target_ai
};

enum
{
	_obey_metadata_waiting_for_advance_notification_bit = 4
};

enum
{
	_swarm_component_obey_bit = 3
};

enum
{
	_secondary_look_scripted = 13
};

enum
{
	MAXIMUM_ENTERABLE_VEHICLES = 32,
	MAXIMUM_AI_INDICES_PER_ENTERABLE_VEHICLE = 6
};

/* ---------- types */

struct ai_script_vehicle_candidate
{
	long actor_index;
	real distance_squared;
	boolean already_entering_vehicle;
};

/* ---------- prototypes */

static void ai_scripting_kill_internal(long ai_index, boolean silent);
static long ai_scripting_count_internal(long ai_index, short count_type, long *original_count_reference, real *strength_reference);
static short ai_scripting_migrate_find_target_squad(long ai_index, long source_encounter_index, short source_squad_index, struct actor_definition *actor_definition, struct actor_variant_definition *actor_variant_definition, boolean same_encounter, char const *name);
static void ai_scripting_migrate_internal(long source_ai_index, long target_ai_index, boolean generate_stimulus, boolean advancing);
static void ai_scripting_migrate_by_unit_internal(long unit_index, long ai_index, boolean generate_stimulus, boolean advancing);
static int __cdecl ai_scripting_vehicle_candidate_qsort(void const *a, void const *b);
static void ai_scripting_teleport_starting_location_private(long ai_index, boolean only_if_unsupported);
static long ai_scripting_command_list_status_internal(long actor_index, long object_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control);
static long ai_scripting_assess_status(long actor_index);
static void ai_scripting_go_to_vehicle_internal(long ai_index, long unit_index, char const *seat_substring_name, boolean override);

/* ---------- globals */

char const ai_script_squad_separator = '/';

/* ---------- public code */

void ai_script_initialize(void)
{
}

void ai_script_dispose(void)
{
}

void ai_script_initialize_for_new_map(void)
{
}

void ai_script_dispose_from_old_map(void)
{
}

boolean ai_index_from_string(struct scenario *scenario, char const *ai_string, long *ai_index_reference)
{
	long ai_index = NONE;
	long encounter_index = NONE;
	long squad_index = NONE;
	long platoon_index = NONE;
	boolean success = FALSE;
	char const *separator;

	match_assert(THIS_FILE, 87, ai_string && ai_index_reference);

	if (stricmp(ai_string, "none") == 0)
	{
		success = TRUE;
	}

	else
	{
		separator = strrchr(ai_string, ai_script_squad_separator);
		if (!separator)
		{
			encounter_index = scenario_get_encounter_by_name(scenario, ai_string);
			if (encounter_index != NONE)
			{
				ai_index = encounter_index & 0xFFFF;
			}
		}
		else if (separator - ai_string <= 31)
		{
			char encounter_name[32];

			csstrncpy(encounter_name, ai_string, separator - ai_string);
			encounter_name[separator - ai_string] = '\0';

			encounter_index = scenario_get_encounter_by_name(scenario, encounter_name);
			if (encounter_index != NONE)
			{
				struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, encounter_index, struct encounter_definition);
				char const *name = separator + 1;

				squad_index = encounter_definition_get_squad_by_name(encounter_definition, name);
				if (squad_index != NONE)
				{
					ai_index = AI_INDEX_NEW(_ai_index_squad, squad_index, encounter_index);
				}
				else
				{
					platoon_index = encounter_definition_get_platoon_by_name(encounter_definition, name);
					if (platoon_index != NONE)
					{
						ai_index = AI_INDEX_NEW(_ai_index_platoon, platoon_index, encounter_index);
					}
				}
			}
		}

		success = ai_index != NONE;
	}

	*ai_index_reference = ai_index;
	return success;
}

void ai_index_to_string(long ai_index, struct scenario *scenario, char *buffer, long buffer_size)
{
	if (ai_index == NONE)
	{
		csstrncpy(buffer, "none", buffer_size);
	}
	else
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, AI_INDEX_GET_ENCOUNTER(ai_index), struct encounter_definition);

		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_encounter:
			_snprintf(buffer, buffer_size, "%s", encounter_definition->name);
			break;
		case _ai_index_platoon:
			_snprintf(buffer, buffer_size, "%s/%s", encounter_definition->name,
				TAG_BLOCK_GET_ELEMENT(&encounter_definition->platoons, AI_INDEX_GET_SUBINDEX(ai_index), struct platoon_definition)->name);
			break;
		case _ai_index_squad:
			_snprintf(buffer, buffer_size, "%s/%s", encounter_definition->name,
				TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, AI_INDEX_GET_SUBINDEX(ai_index), struct squad_definition)->name);
			break;
		default:
			csstrncpy(buffer, "<error>", buffer_size);
			break;
		}
	}
}

void ai_index_platoon_iterator_new(long ai_index, struct ai_index_platoon_iterator *iterator)
{
	struct scenario *scenario = global_scenario_try_and_get();

	match_assert(THIS_FILE, 191, iterator);

	iterator->encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);
	if (scenario && ai_globals->ai_initialized_for_map &&
		iterator->encounter_index >= 0 && iterator->encounter_index < scenario->ai_encounters.count)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(iterator->encounter_index), struct encounter_definition);
		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_encounter:
			iterator->platoon_index = 0;
			iterator->last_platoon_index = encounter_definition->platoons.count - 1;
			return;

		case _ai_index_platoon:
		case _ai_index_squad:
			if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad)
			{
				long squad_index = AI_INDEX_GET_SUBINDEX(ai_index);

				if (squad_index >= 0 && squad_index < encounter_definition->squads.count)
				{
					iterator->platoon_index = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition)->platoon_index;
				}
				else
				{
					iterator->platoon_index = NONE;
				}
			}
			else
			{
				iterator->platoon_index = AI_INDEX_GET_SUBINDEX(ai_index);
			}

			if (iterator->platoon_index >= 0 && iterator->platoon_index < encounter_definition->platoons.count)
			{
				iterator->last_platoon_index = iterator->platoon_index;
				return;
			}
			break;
		}
	}

	iterator->encounter_index = NONE;
}

struct platoon_datum *ai_index_platoon_iterator_next(struct ai_index_platoon_iterator *iterator)
{
	struct platoon_datum *platoon = NULL;

	match_assert(THIS_FILE, 265, iterator);

	if (iterator->encounter_index != NONE && iterator->platoon_index <= iterator->last_platoon_index)
	{
		platoon = encounter_get_platoon(encounter_get(iterator->encounter_index), (short)iterator->platoon_index);
		iterator->platoon_index++;
	}

	return platoon;
}

void ai_index_squad_iterator_new(long ai_index, struct ai_index_squad_iterator *iterator)
{
	struct scenario *scenario = global_scenario_try_and_get();

	match_assert(THIS_FILE, 282, iterator);

	iterator->encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);
	if (scenario && ai_globals->ai_initialized_for_map &&
		iterator->encounter_index >= 0 && iterator->encounter_index < scenario->ai_encounters.count)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(iterator->encounter_index), struct encounter_definition);
		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_encounter:
		case _ai_index_platoon:
			iterator->squad_index = NONE;
			iterator->next_squad_index = 0;
			iterator->last_squad_index = encounter_definition->squads.count - 1;
			if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_encounter)
			{
				iterator->required_platoon_index = NONE;
			}
			else
			{
				iterator->required_platoon_index = AI_INDEX_GET_SUBINDEX(ai_index);
			}
			return;

		case _ai_index_squad:
			{
				short squad_index = AI_INDEX_GET_SUBINDEX(ai_index);

				if (squad_index >= 0 && squad_index < encounter_definition->squads.count)
				{
					iterator->squad_index = NONE;
					iterator->last_squad_index = squad_index;
					iterator->next_squad_index = squad_index;
					iterator->required_platoon_index = NONE;
					return;
				}
			}
			break;
		}
	}

	iterator->encounter_index = NONE;
}

struct squad_datum *ai_index_squad_iterator_next(struct ai_index_squad_iterator *iterator)
{
	struct squad_datum *squad = NULL;

	match_assert(THIS_FILE, 351, iterator);

	if (iterator->encounter_index != NONE)
	{
		struct encounter_datum *encounter = encounter_get(iterator->encounter_index);
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(iterator->encounter_index), struct encounter_definition);

		while (iterator->next_squad_index <= iterator->last_squad_index)
		{
			struct squad_definition *squad_definition;

			iterator->squad_index = iterator->next_squad_index;
			iterator->next_squad_index++;
			squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, iterator->squad_index, struct squad_definition);
			if (iterator->required_platoon_index == NONE || squad_definition->platoon_index == iterator->required_platoon_index)
			{
				squad = encounter_get_squad(encounter, (short)iterator->squad_index);
				break;
			}
		}
	}

	return squad;
}

void ai_index_actor_iterator_new(long ai_index, struct ai_index_actor_iterator *iterator)
{
	struct scenario *scenario = global_scenario_try_and_get();

	match_assert(THIS_FILE, 384, iterator);

	iterator->encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);
	if (scenario && ai_globals->ai_initialized_for_map &&
		iterator->encounter_index >= 0 && iterator->encounter_index < scenario->ai_encounters.count)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(iterator->encounter_index), struct encounter_definition);

		iterator->platoon_index = NONE;
		iterator->squad_index = NONE;

		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_encounter:
			break;
		case _ai_index_platoon:
			iterator->platoon_index = AI_INDEX_GET_SUBINDEX(ai_index);
			break;
		case _ai_index_squad:
			iterator->squad_index = AI_INDEX_GET_SUBINDEX(ai_index);
			break;
		default:
			iterator->encounter_index = NONE;
			break;
		}

		if (iterator->encounter_index != NONE)
		{
			encounter_actor_iterator_new(&iterator->iterator, iterator->encounter_index);
		}
	}
	else
	{
		iterator->encounter_index = NONE;
	}
}

struct actor_datum *ai_index_actor_iterator_next(struct ai_index_actor_iterator *iterator)
{
	struct actor_datum *actor;

	match_assert(THIS_FILE, 442, iterator);

	do
	{
		actor = encounter_actor_iterator_next(&iterator->iterator);
	}
	while (actor &&
		((iterator->squad_index != NONE && iterator->squad_index != actor->meta.squad_index) ||
		(iterator->platoon_index != NONE && iterator->platoon_index != actor->meta.platoon_index)));

	return actor;
}

long object_list_from_ai_reference(long ai_index)
{
	long object_list_index = NONE;

	if (ai_index != NONE)
	{
		object_list_index = object_list_new();
		if (object_list_index != NONE)
		{
			struct ai_index_actor_iterator iterator;
			struct actor_datum *actor;

			ai_index_actor_iterator_new(ai_index, &iterator);
			while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
			{
				long swarm_unit_index;

				if (actor->meta.unit_index != NONE)
				{
					object_list_add(object_list_index, actor->meta.unit_index);
				}

				swarm_unit_index = actor->meta.swarm_unit_index;
				while (swarm_unit_index != NONE)
				{
					struct unit_datum *swarm_unit = unit_get(swarm_unit_index);

					object_list_add(object_list_index, swarm_unit_index);
					swarm_unit_index = swarm_unit->unit.swarm_next_unit_index;
				}
			}
		}
	}

	return object_list_index;
}

void ai_scripting_attach_unit(long unit_index, long ai_index)
{
	struct scenario *scenario = global_scenario_get();

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, scenario, string, sizeof(string));
		error(_error_silent, "%s: ai_attach_unit 0x%04X %s", hs_runtime_get_executing_thread_name(), unit_index & 0xFFFF, string);
	}
#endif

	if (ai_globals->ai_initialized_for_map && unit_index != NONE && ai_index != NONE)
	{
		long encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);

		if (encounter_index >= 0 && encounter_index < scenario->ai_encounters.count)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(encounter_index), struct encounter_definition);
			long squad_index = 0;

			if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_squad)
			{
				squad_index = AI_INDEX_GET_SUBINDEX(ai_index);
			}
			else if (AI_INDEX_GET_TYPE(ai_index) == _ai_index_platoon)
			{
				long platoon_index = AI_INDEX_GET_SUBINDEX_BYTE(ai_index);
				long i;

				for (i = 0; i < encounter_definition->squads.count; i++)
				{
					if (TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, i, struct squad_definition)->platoon_index == platoon_index)
					{
						squad_index = i;
						break;
					}
				}
			}

			if (squad_index >= 0 && squad_index < encounter_definition->squads.count)
			{
				struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, squad_index, struct squad_definition);

				if (squad_definition->actor_palette_index != NONE)
				{
					struct actor_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_actor_palette, squad_definition->actor_palette_index, struct actor_palette_entry);

					if (palette_entry->reference.index != NONE)
					{
						struct actor_variant_definition *actor_variant_definition = (struct actor_variant_definition *)tag_get('actv', palette_entry->reference.index);

						if (actor_variant_definition->actor_reference.index != NONE)
						{
							struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor_variant_definition->actor_reference.index);

							actor_create_for_unit(TEST_FLAG(actor_definition->flags, _actor_swarm_bit), unit_index, palette_entry->reference.index,
								encounter_index, (short)squad_index, FALSE, NONE, TEST_FLAG(encounter_definition->flags, _encounter_initially_braindead_bit),
								squad_definition->initial_state, squad_definition->default_state, NONE, 0);
							encounters_update_dirty_status();
							return;
						}
					}
				}

#ifdef DEBUG
				error(_error_silent, "ai_attach: no actor variant specified for %s/%s, cannot create actor to attach to biped", encounter_definition->name, squad_definition->name);
#endif
			}
#ifdef DEBUG
			else
			{
				error(_error_silent, "ai_attach: could not find a squad in encounter %s to attach actor", encounter_definition->name);
			}
#endif
		}
	}
}

void ai_scripting_attach_units(long object_list_index, long ai_index)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		ai_scripting_attach_unit(object_index, ai_index);
	}
}

void ai_scripting_detach_unit(long unit_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_detach_unit 0x%04X", hs_runtime_get_executing_thread_name(), unit_index & 0xFFFF);
	}
#endif

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->unit.actor_index != NONE)
		{
			actor_delete(unit->unit.actor_index, FALSE);
		}
	}
}

void ai_scripting_detach_units(long object_list_index)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		ai_scripting_detach_unit(object_index);
	}
}

void ai_scripting_place(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_place %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		encounter_create(AI_INDEX_GET_ENCOUNTER(ai_index), AI_INDEX_GET_PLATOON(ai_index), AI_INDEX_GET_SQUAD(ai_index));
	}
}

static void ai_scripting_kill_internal(long ai_index, boolean silent)
{
	if (ai_index != NONE)
	{
		struct ai_index_actor_iterator iterator;

		ai_index_actor_iterator_new(ai_index, &iterator);
		while (ai_index_actor_iterator_next(&iterator))
		{
			actor_kill(iterator.iterator.index, silent, FALSE);
		}
	}
}

void ai_scripting_kill(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_kill %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_scripting_kill_internal(ai_index, FALSE);
}

void ai_scripting_kill_silent(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_kill_silent %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_scripting_kill_internal(ai_index, TRUE);
}

void ai_scripting_erase(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_erase %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		ai_erase(AI_INDEX_GET_ENCOUNTER(ai_index), AI_INDEX_GET_PLATOON(ai_index), AI_INDEX_GET_SQUAD(ai_index), FALSE);
	}
}

void ai_scripting_erase_all(void)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_erase_all", hs_runtime_get_executing_thread_name());
	}
#endif

	ai_erase(NONE, NONE, NONE, FALSE);
}

void ai_scripting_deselect(void)
{
#ifdef DEBUG
	if (ai_globals->ai_initialized_for_map)
	{
		ai_debug_select_actor(NONE, NONE);
	}
#endif
}

void ai_scripting_select(long ai_index)
{
#ifdef DEBUG
	if (ai_globals->ai_initialized_for_map)
	{
		ai_debug_select_encounter(ai_index == NONE ? NONE : AI_INDEX_GET_ENCOUNTER(ai_index));
	}
#endif
}

void ai_scripting_spawn_actor(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_spawn_actor %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_globals->ai_initialized_for_map && ai_index != NONE)
	{
		long encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);
		short squad_index = AI_INDEX_GET_SQUAD(ai_index);

		if (squad_index == NONE && AI_INDEX_GET_TYPE(ai_index) == _ai_index_platoon)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(encounter_index), struct encounter_definition);
			short i;

			for (i = 0; i < encounter_definition->squads.count; i++)
			{
				if (TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, i, struct squad_definition)->platoon_index == AI_INDEX_GET_SUBINDEX(ai_index))
				{
					squad_index = i;
					break;
				}
			}
		}

		if (squad_index != NONE)
		{
			encounter_spawn_actor(encounter_index, squad_index);
		}
	}
}

void ai_scripting_set_respawn(long ai_index, boolean respawn)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_set_respawn %s %s", hs_runtime_get_executing_thread_name(), string, respawn ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		encounter_set_respawn(AI_INDEX_GET_ENCOUNTER(ai_index), respawn);
	}
}

void ai_scripting_set_deaf(long ai_index, boolean deaf)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_set_deaf %s %s", hs_runtime_get_executing_thread_name(), string, deaf ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		encounter_set_deaf(AI_INDEX_GET_ENCOUNTER(ai_index), deaf);
	}
}

void ai_scripting_set_blind(long ai_index, boolean blind)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_set_blind %s %s", hs_runtime_get_executing_thread_name(), string, blind ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		encounter_set_blind(AI_INDEX_GET_ENCOUNTER(ai_index), blind);
	}
}

void ai_scripting_magically_see_unit(long ai_index, long unit_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_magically_see_unit %s 0x%04X", hs_runtime_get_executing_thread_name(), string, unit_index & 0xFFFF);
	}
#endif

	if (ai_index != NONE && unit_index != NONE)
	{
		struct ai_index_actor_iterator iterator;
		struct actor_datum *actor;

		ai_index_actor_iterator_new(ai_index, &iterator);
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			long prop_index;

			if (actor->meta.encounter_index != NONE)
			{
				encounter_force_activate(actor->meta.encounter_index);
			}

			prop_index = prop_get_base_by_unit_index(iterator.iterator.index, unit_index, TRUE, FALSE);
			if (prop_index != NONE)
			{
				actor_handle_unit_effect(iterator.iterator.index, prop_index, 3);
			}
		}
	}
}

void ai_scripting_magically_see_units(long ai_index, long object_list_index)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		ai_scripting_magically_see_unit(ai_index, object_index);
	}
}

void ai_scripting_timer_start(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_timer_start %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_squad_iterator iterator;
		struct squad_datum *squad;

		ai_index_squad_iterator_new(ai_index, &iterator);
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad->delay_timer_started = TRUE;
		}
	}
}

void ai_scripting_timer_expire(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_timer_expire %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_squad_iterator iterator;

		ai_index_squad_iterator_new(ai_index, &iterator);
		while (ai_index_squad_iterator_next(&iterator))
		{
			encounter_squad_timer_expire(iterator.encounter_index, (short)iterator.squad_index);
		}
	}
}

static long ai_scripting_count_internal(long ai_index, short count_type, long *original_count_reference, real *strength_reference)
{
	long count = 0;
	long original_count = 0;
	real strength = 0.0f;

	match_assert(THIS_FILE, 1029, (count_type >= 0) && (count_type < NUMBER_OF_AI_COUNT_TYPES));

	if (ai_index != NONE)
	{
		struct scenario *scenario = global_scenario_get();

		switch (AI_INDEX_GET_TYPE(ai_index))
		{
		case _ai_index_encounter:
			{
				long encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);

				if (encounter_index >= 0 && encounter_index < scenario->ai_encounters.count)
				{
					struct encounter_datum *encounter = encounter_get(encounter_index);

					switch (count_type)
					{
					case _ai_count_living:
						count = encounter->current_count;
						break;
					case _ai_count_swarm:
						count = encounter->current_swarm_count;
						break;
					case _ai_count_nonswarm:
						count = FLOOR(encounter->current_count - encounter->current_swarm_count, 0);
						break;
					default:
						match_unreachable(THIS_FILE, 1060);
						break;
					}
					original_count = encounter->original_count;
					strength = encounter->current_strength_fraction;
				}
			}
			break;

		case _ai_index_platoon:
			{
				long encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);

				if (encounter_index >= 0 && encounter_index < scenario->ai_encounters.count)
				{
					struct encounter_datum *encounter = encounter_get(encounter_index);
					short platoon_index = AI_INDEX_GET_SUBINDEX(ai_index);

					if (platoon_index >= 0 && platoon_index < encounter->platoon_count)
					{
						struct platoon_datum *platoon = encounter_get_platoon(encounter, platoon_index);

						switch (count_type)
						{
						case _ai_count_living:
							count = platoon->current_count;
							break;
						case _ai_count_swarm:
							count = platoon->current_swarm_count;
							break;
						case _ai_count_nonswarm:
							count = FLOOR(platoon->current_count - platoon->current_swarm_count, 0);
							break;
						default:
							match_unreachable(THIS_FILE, 1096);
							break;
						}
						original_count = platoon->original_count;
						strength = platoon->current_strength_fraction;
					}
				}
			}
			break;

		case _ai_index_squad:
			{
				long encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);

				if (encounter_index >= 0 && encounter_index < scenario->ai_encounters.count)
				{
					struct encounter_datum *encounter = encounter_get(encounter_index);
					short squad_index = AI_INDEX_GET_SUBINDEX(ai_index);

					if (squad_index >= 0 && squad_index < encounter->squad_count)
					{
						struct squad_datum *squad = encounter_get_squad(encounter, squad_index);

						switch (count_type)
						{
						case _ai_count_living:
							count = squad->current_count;
							break;
						case _ai_count_swarm:
							count = squad->current_swarm_count;
							break;
						case _ai_count_nonswarm:
							count = FLOOR(squad->current_count - squad->current_swarm_count, 0);
							break;
						default:
							match_unreachable(THIS_FILE, 1133);
							break;
						}
						original_count = squad->original_count;
						strength = squad->current_strength_fraction;
					}
				}
			}
			break;

		default:
			match_unreachable(THIS_FILE, 1143);
			break;
		}
	}

	if (original_count_reference)
	{
		*original_count_reference = original_count;
	}
	if (strength_reference)
	{
		*strength_reference = strength;
	}

	return count;
}

long ai_scripting_swarm_count(long ai_index)
{
	return ai_scripting_count_internal(ai_index, _ai_count_swarm, NULL, NULL);
}

long ai_scripting_nonswarm_count(long ai_index)
{
	return ai_scripting_count_internal(ai_index, _ai_count_nonswarm, NULL, NULL);
}

long ai_scripting_living_count(long ai_index)
{
	return ai_scripting_count_internal(ai_index, _ai_count_living, NULL, NULL);
}

real ai_scripting_living_fraction(long ai_index)
{
	long original_count;
	long count;
	real fraction = 0.0f;

	count = ai_scripting_count_internal(ai_index, _ai_count_living, &original_count, NULL);
	if (original_count > 0)
	{
		fraction = (real)count / original_count;
	}

	return fraction;
}

real ai_scripting_strength(long ai_index)
{
	real strength = 0.0f;

	ai_scripting_count_internal(ai_index, _ai_count_living, NULL, &strength);

	return strength;
}

boolean ai_scripting_is_attacking(long ai_index)
{
	boolean result = FALSE;

	if (ai_index != NONE)
	{
		struct ai_index_platoon_iterator iterator;
		struct platoon_datum *platoon;

		ai_index_platoon_iterator_new(ai_index, &iterator);
		while ((platoon = ai_index_platoon_iterator_next(&iterator)) != NULL)
		{
			if (!platoon->defending)
			{
				result = TRUE;
				break;
			}
		}
	}

	return result;
}

void ai_scripting_attack(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_attack %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_platoon_iterator iterator;
		struct platoon_datum *platoon;

		ai_index_platoon_iterator_new(ai_index, &iterator);
		while ((platoon = ai_index_platoon_iterator_next(&iterator)) != NULL)
		{
			platoon->defending = FALSE;
		}
	}
}

void ai_scripting_defend(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_defend %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_platoon_iterator iterator;
		struct platoon_datum *platoon;

		ai_index_platoon_iterator_new(ai_index, &iterator);
		while ((platoon = ai_index_platoon_iterator_next(&iterator)) != NULL)
		{
			platoon->defending = TRUE;
		}
	}
}

void ai_scripting_maneuver(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_maneuver %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_platoon_iterator iterator;
		struct platoon_datum *platoon;

		ai_index_platoon_iterator_new(ai_index, &iterator);
		while ((platoon = ai_index_platoon_iterator_next(&iterator)) != NULL)
		{
			platoon->maneuvering = TRUE;
		}
	}
}

void ai_scripting_maneuver_enable(long ai_index, boolean enable)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_maneuver_enable %s %s", hs_runtime_get_executing_thread_name(), string, enable ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_platoon_iterator iterator;
		struct platoon_datum *platoon;

		ai_index_platoon_iterator_new(ai_index, &iterator);
		while ((platoon = ai_index_platoon_iterator_next(&iterator)) != NULL)
		{
			platoon->maneuver_disable = !enable;
		}
	}
}

static short ai_scripting_migrate_find_target_squad(long ai_index, long source_encounter_index, short source_squad_index, struct actor_definition *actor_definition, struct actor_variant_definition *actor_variant_definition, boolean same_encounter, char const *name)
{
	struct scenario *scenario = global_scenario_get();
	struct encounter_definition *target_encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(ai_index), struct encounter_definition);
	short any_squad_index = NONE;
	short same_type_squad_index = NONE;
	short same_actor_squad_index = NONE;
	short same_variant_squad_index = NONE;
	short same_squad_index = NONE;
	short found_squad_index = NONE;
	struct ai_index_squad_iterator iterator;

	ai_index_squad_iterator_new(ai_index, &iterator);
	while (ai_index_squad_iterator_next(&iterator))
	{
		struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&target_encounter_definition->squads, iterator.squad_index, struct squad_definition);
		struct actor_variant_definition *squad_variant_definition = NULL;
		struct actor_definition *squad_actor_definition = NULL;

		if (squad_definition->actor_palette_index >= 0 && squad_definition->actor_palette_index < scenario->ai_actor_palette.count)
		{
			struct actor_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_actor_palette, squad_definition->actor_palette_index, struct actor_palette_entry);

			if (palette_entry->reference.index != NONE && tag_get_group_tag(palette_entry->reference.index) == 'actv')
			{
				squad_variant_definition = (struct actor_variant_definition *)tag_get('actv', palette_entry->reference.index);
				if (squad_variant_definition->actor_reference.index != NONE)
				{
					squad_actor_definition = (struct actor_definition *)tag_get('actr', squad_variant_definition->actor_reference.index);
				}
			}
		}

		if (same_squad_index == NONE && same_encounter && source_squad_index == iterator.squad_index)
		{
			same_squad_index = (short)iterator.squad_index;
		}
		if (same_variant_squad_index == NONE && actor_variant_definition && squad_variant_definition && actor_variant_definition == squad_variant_definition)
		{
			same_variant_squad_index = (short)iterator.squad_index;
		}
		if (same_actor_squad_index == NONE && actor_definition && squad_actor_definition && actor_definition == squad_actor_definition)
		{
			same_actor_squad_index = (short)iterator.squad_index;
		}
		if (same_type_squad_index == NONE && actor_definition && squad_actor_definition && actor_definition->type == squad_actor_definition->type)
		{
			same_type_squad_index = (short)iterator.squad_index;
		}
		if (any_squad_index == NONE)
		{
			any_squad_index = (short)iterator.squad_index;
		}
	}

	if (same_squad_index != NONE)
	{
		found_squad_index = same_squad_index;
#ifdef DEBUG
		if (ai_debug.print_migration)
		{
			error(_error_silent, "  %s unchanged", name);
		}
#endif
	}
	else if (same_variant_squad_index != NONE)
	{
		found_squad_index = same_variant_squad_index;
#ifdef DEBUG
		if (ai_debug.print_migration)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&target_encounter_definition->squads, found_squad_index, struct squad_definition);
			char const *variant_name = "<error>";

			if (source_encounter_index != NONE)
			{
				struct encounter_definition *source_encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(source_encounter_index), struct encounter_definition);

				if (source_squad_index != NONE)
				{
					struct squad_definition *source_squad_definition = TAG_BLOCK_GET_ELEMENT(&source_encounter_definition->squads, source_squad_index, struct squad_definition);

					if (source_squad_definition->actor_palette_index >= 0 && source_squad_definition->actor_palette_index < scenario->ai_actor_palette.count)
					{
						struct actor_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_actor_palette, source_squad_definition->actor_palette_index, struct actor_palette_entry);

						if (palette_entry->reference.index != NONE)
						{
							variant_name = tag_get_name(palette_entry->reference.index);
						}
					}
				}
			}

			error(_error_silent, "  %s -> %s (same-variant %s)", name, squad_definition->name, variant_name);
		}
#endif
	}
	else if (same_actor_squad_index != NONE)
	{
		found_squad_index = same_actor_squad_index;
#ifdef DEBUG
		if (ai_debug.print_migration)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&target_encounter_definition->squads, found_squad_index, struct squad_definition);
			char const *actor_name = "<error>";

			if (actor_variant_definition)
			{
				actor_name = actor_variant_definition->actor_reference.index == NONE ? "<none>" : tag_get_name(actor_variant_definition->actor_reference.index);
			}

			error(_error_silent, "  %s -> %s (same-actor %s)", name, squad_definition->name, actor_name);
		}
#endif
	}
	else if (same_type_squad_index != NONE)
	{
		found_squad_index = same_type_squad_index;
#ifdef DEBUG
		if (ai_debug.print_migration)
		{
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&target_encounter_definition->squads, found_squad_index, struct squad_definition);

			error(_error_silent, "  %s -> %s (same-type %s)", name, squad_definition->name, actor_type_get_name(actor_definition->type));
		}
#endif
	}
	else if (any_squad_index != NONE)
	{
		found_squad_index = any_squad_index;
#ifdef DEBUG
		if (ai_debug.print_migration)
		{
			error(_error_silent, "  %s -> %s (no matching types found)", name,
				TAG_BLOCK_GET_ELEMENT(&target_encounter_definition->squads, found_squad_index, struct squad_definition)->name);
		}
#endif
	}
	else if (target_encounter_definition->squads.count > 0)
	{
		found_squad_index = 0;
#ifdef DEBUG
		if (ai_debug.print_migration)
		{
			error(_error_silent, "  %s -> %s (no matching squads found, going to squad 0)", name,
				TAG_BLOCK_GET_ELEMENT(&target_encounter_definition->squads, found_squad_index, struct squad_definition)->name);
		}
#endif
	}

	if (found_squad_index != NONE)
	{
		match_assert(THIS_FILE, 1532, (found_squad_index >= 0) && (found_squad_index < target_encounter_definition->squads.count));
	}

	return found_squad_index;
}

static void ai_scripting_migrate_internal(long source_ai_index, long target_ai_index, boolean generate_stimulus, boolean advancing)
{
	if (source_ai_index != NONE && target_ai_index != NONE)
	{
		long source_encounter_index = AI_INDEX_GET_ENCOUNTER(source_ai_index);
		long target_encounter_index = AI_INDEX_GET_ENCOUNTER(target_ai_index);

		if (source_encounter_index != NONE && target_encounter_index != NONE)
		{
			struct scenario *scenario = global_scenario_get();
			struct encounter_datum *source_encounter = encounter_get(source_encounter_index);
			struct encounter_datum *target_encounter = encounter_get(target_encounter_index);
			long source_absolute_index = AI_INDEX_GET_ENCOUNTER(source_encounter_index);
			struct encounter_definition *source_encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, source_absolute_index, struct encounter_definition);
			struct encounter_definition *target_encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(target_encounter_index), struct encounter_definition);
			boolean same_encounter = source_encounter_index == target_encounter_index;
			short target_squad_indices[MAXIMUM_SQUADS_PER_ENCOUNTER];

			csmemset(target_squad_indices, NONE, sizeof(target_squad_indices));

			{
				struct ai_index_squad_iterator source_iterator;
				struct squad_datum *squad;

				ai_index_squad_iterator_new(source_ai_index, &source_iterator);
				while ((squad = ai_index_squad_iterator_next(&source_iterator)) != NULL)
				{
					long squad_index = source_iterator.squad_index;

					match_assert(THIS_FILE, 1571, (source_iterator.squad_index >= 0) && (source_iterator.squad_index < MAXIMUM_SQUADS_PER_ENCOUNTER));

					if (squad->current_count > 0 || source_encounter->is_prevehicle_encounter)
					{
						struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&source_encounter_definition->squads, squad_index, struct squad_definition);
						struct actor_variant_definition *actor_variant_definition = NULL;
						struct actor_definition *actor_definition = NULL;

						if (squad_definition->actor_palette_index >= 0 && squad_definition->actor_palette_index < scenario->ai_actor_palette.count)
						{
							struct actor_palette_entry *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->ai_actor_palette, squad_definition->actor_palette_index, struct actor_palette_entry);

							if (palette_entry->reference.index != NONE && tag_get_group_tag(palette_entry->reference.index) == 'actv')
							{
								actor_variant_definition = (struct actor_variant_definition *)tag_get('actv', palette_entry->reference.index);
								if (actor_variant_definition->actor_reference.index != NONE)
								{
									actor_definition = (struct actor_definition *)tag_get('actr', actor_variant_definition->actor_reference.index);
								}
							}
						}

#ifdef DEBUG
						sprintf(temporary, "squad %s", squad_definition->name);
						target_squad_indices[squad_index] = ai_scripting_migrate_find_target_squad(target_ai_index, source_encounter_index, (short)squad_index,
							actor_definition, actor_variant_definition, same_encounter, temporary);
#else
						target_squad_indices[squad_index] = ai_scripting_migrate_find_target_squad(target_ai_index, source_encounter_index, (short)squad_index,
							actor_definition, actor_variant_definition, same_encounter, NULL);
#endif
					}
				}
			}

			{
				struct encounter_actor_iterator iterator;
				struct actor_datum *actor;

				encounter_actor_iterator_new(&iterator, source_encounter_index);
				while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
				{
					short current_squad_index = actor->meta.squad_index;

					match_assert(THIS_FILE, 1617, (current_squad_index >= 0) && (current_squad_index < MAXIMUM_SQUADS_PER_ENCOUNTER));

					if (target_squad_indices[current_squad_index] != NONE &&
						(!same_encounter || target_squad_indices[current_squad_index] != current_squad_index))
					{
						match_assert(THIS_FILE, 1629, (target_squad_indices[current_squad_index] >= 0) && (target_squad_indices[current_squad_index] < target_encounter_definition->squads.count));
						actor_change_encounter(iterator.index, target_encounter_index, target_squad_indices[current_squad_index]);
						if (generate_stimulus)
						{
							actor_stimulus_maneuvering(iterator.index, advancing, FALSE);
						}
					}
				}
			}

			if (source_encounter->is_prevehicle_encounter)
			{
				struct actor_iterator all_actors;
				struct actor_datum *actor;

				actor_iterator_new(&all_actors, FALSE);
				while ((actor = actor_iterator_next(&all_actors)) != NULL)
				{
					if (AI_INDEX_GET_ENCOUNTER(actor->meta.prevehicle_encounter_index) == source_absolute_index)
					{
						short current_squad_index = actor->meta.prevehicle_squad_index;

						match_assert(THIS_FILE, 1655, (current_squad_index >= 0) && (current_squad_index < MAXIMUM_SQUADS_PER_ENCOUNTER));

						if (target_squad_indices[current_squad_index] != NONE &&
							(!same_encounter || target_squad_indices[current_squad_index] != current_squad_index))
						{
							match_assert(THIS_FILE, 1667, (target_squad_indices[current_squad_index] >= 0) && (target_squad_indices[current_squad_index] < target_encounter_definition->squads.count));
							actor->meta.prevehicle_encounter_index = target_encounter_index;
							actor->meta.prevehicle_squad_index = target_squad_indices[current_squad_index];
						}
					}
				}

				if (!same_encounter)
				{
					if (AI_INDEX_GET_TYPE(source_encounter_index) == _ai_index_encounter)
					{
						source_encounter->is_prevehicle_encounter = FALSE;
					}
					target_encounter->is_prevehicle_encounter = TRUE;
				}
			}

			{
				struct encounter_actor_iterator iterator;
				struct actor_datum *actor;

				encounter_actor_iterator_new(&iterator, NONE);
				while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
				{
					if (AI_INDEX_GET_ENCOUNTER(actor->meta.disconnected_encounter_index) == source_absolute_index)
					{
						short current_squad_index = actor->meta.disconnected_squad_index;

						match_assert(THIS_FILE, 1700, (current_squad_index >= 0) && (current_squad_index < MAXIMUM_SQUADS_PER_ENCOUNTER));

						if (target_squad_indices[current_squad_index] != NONE &&
							(!same_encounter || target_squad_indices[current_squad_index] != current_squad_index))
						{
							match_assert(THIS_FILE, 1712, (target_squad_indices[current_squad_index] >= 0) && (target_squad_indices[current_squad_index] < target_encounter_definition->squads.count));
							actor->meta.disconnected_encounter_index = target_encounter_index;
							actor->meta.disconnected_squad_index = target_squad_indices[current_squad_index];

							if (!same_encounter && target_encounter_definition->runtime_structure_bsp_reference_index == global_structure_bsp_index_get())
							{
								encounterless_detach_actor(iterator.index);
								encounter_attach_actor(iterator.index, actor->meta.disconnected_encounter_index, actor->meta.disconnected_squad_index, TRUE);
							}
						}
					}
				}
			}

			if (source_encounter->team_index != target_encounter->team_index)
			{
				ai_update_team_status();
			}
			encounters_update_dirty_status();
		}
	}
}

void ai_scripting_migrate(long source_ai_index, long target_ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_migration || ai_debug.print_scripting)
	{
		char source_string[512];
		char target_string[512];

		ai_index_to_string(source_ai_index, global_scenario_get(), source_string, sizeof(source_string));
		ai_index_to_string(target_ai_index, global_scenario_get(), target_string, sizeof(target_string));
		error(_error_silent, "%s: ai_migrate %s %s", hs_runtime_get_executing_thread_name(), source_string, target_string);
	}
#endif

	ai_scripting_migrate_internal(source_ai_index, target_ai_index, FALSE, FALSE);
}

static void ai_scripting_migrate_by_unit_internal(long unit_index, long ai_index, boolean generate_stimulus, boolean advancing)
{
	struct unit_datum *unit = unit_get(unit_index);
	long actor_index;

	if (unit->unit.actor_index != NONE)
	{
		actor_index = unit->unit.actor_index;
	}
	else
	{
		actor_index = unit->unit.swarm_actor_index;
	}

	if (actor_index != NONE && ai_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);
		struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
		struct actor_variant_definition *actor_variant_definition = (struct actor_variant_definition *)tag_get('actv', actor->meta.variant_definition_index);
		long encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);
		boolean same_encounter = AI_INDEX_GET_ENCOUNTER(actor->meta.encounter_index ^ encounter_index) == 0;
		short squad_index = ai_scripting_migrate_find_target_squad(ai_index, actor->meta.encounter_index, actor->meta.squad_index,
			actor_definition, actor_variant_definition, same_encounter, "unit");

		if (squad_index != NONE && (!same_encounter || squad_index != actor->meta.squad_index))
		{
			actor_change_encounter(actor_index, encounter_index, squad_index);
			if (generate_stimulus)
			{
				actor_stimulus_maneuvering(actor_index, advancing, FALSE);
			}
		}
	}
}

void ai_scripting_migrate_by_unit(long object_list_index, long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_migration || ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_migrate_by_unit <some guys> %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (object_list_index != NONE && ai_index != NONE)
	{
		long reference_index;
		long object_index;

		for (object_index = object_list_get_first(object_list_index, &reference_index);
			object_index != NONE;
			object_index = object_list_get_next(object_list_index, &reference_index))
		{
			struct unit_datum *unit = unit_try_and_get(object_index);

			if (unit)
			{
				long child_object_index;

				ai_scripting_migrate_by_unit_internal(object_index, ai_index, FALSE, FALSE);

				child_object_index = unit->object.first_child_object_index;
				while (child_object_index != NONE)
				{
					struct object_datum *child = object_get(child_object_index);

					if (TEST_FLAG(_object_mask_unit, child->object.type))
					{
						ai_scripting_migrate_by_unit_internal(child_object_index, ai_index, FALSE, FALSE);
					}
					child_object_index = child->object.next_object_index;
				}
			}
		}

		ai_update_team_status();
		encounters_update_dirty_status();
	}
}

void ai_scripting_migrate_and_speak(long source_ai_index, long target_ai_index, char const *speech_type)
{
	boolean advancing;

#ifdef DEBUG
	if (ai_debug.print_migration || ai_debug.print_scripting)
	{
		char source_string[512];
		char target_string[512];

		ai_index_to_string(source_ai_index, global_scenario_get(), source_string, sizeof(source_string));
		ai_index_to_string(target_ai_index, global_scenario_get(), target_string, sizeof(target_string));
		error(_error_silent, "%s: ai_migrate_and_speak %s %s %s", hs_runtime_get_executing_thread_name(), source_string, target_string);
	}
#endif

	if (stricmp(speech_type, "advance") == 0)
	{
		advancing = TRUE;
	}
	else
	{
		if (stricmp(speech_type, "retreat") != 0)
		{
			error(_error_silent, "ai_migrate_and_speak: unknown speech type '%s' (must be 'advance' or 'retreat')", speech_type);
		}
		advancing = FALSE;
	}

	ai_scripting_migrate_internal(source_ai_index, target_ai_index, TRUE, advancing);
}

void ai_scripting_allegiance(short team1_index, short team2_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_allegiance %d %d", hs_runtime_get_executing_thread_name(), team1_index, team2_index);
	}
#endif

	if (team1_index != NONE && team2_index != NONE)
	{
		short other_team_index = NONE;
		short incident_threshold = NONE;
		short incident_decay_time = NONE;
		boolean requires_communication = FALSE;
		boolean suspicious = FALSE;

		if (team1_index == _game_team_player)
		{
			other_team_index = team2_index;
		}
		else if (team2_index == _game_team_player)
		{
			other_team_index = team1_index;
		}

		switch (other_team_index)
		{
		case _game_team_human:
		case _game_team_sentinel:
			{
				short incident_decay_times[4] = { 300, 450, 1200, 2700 };

				suspicious = TRUE;
				incident_threshold = 5;
				incident_decay_time = incident_decay_times[game_difficulty_level_get()];
				requires_communication = other_team_index == _game_team_human;
			}
			break;
		}

		game_allegiance_create(team1_index, suspicious && team1_index == other_team_index, team2_index, suspicious && team2_index == other_team_index,
			incident_threshold, incident_decay_time, requires_communication);
	}
}

void ai_scripting_allegiance_remove(short team1_index, short team2_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_allegiance_remove %d %d", hs_runtime_get_executing_thread_name(), team1_index, team2_index);
	}
#endif

	if (team1_index != NONE && team2_index != NONE)
	{
		game_allegiance_remove(team1_index, team2_index);
	}
}

boolean ai_scripting_allegiance_broken(short team1_index, short team2_index)
{
	boolean broken = FALSE;

	if (team1_index != NONE && team2_index != NONE)
	{
		broken = game_team_is_ally(team1_index, team2_index) && game_team_is_enemy(team1_index, team2_index);
	}

	return broken;
}

static int __cdecl ai_scripting_vehicle_candidate_qsort(void const *a, void const *b)
{
	struct ai_script_vehicle_candidate const *candidate_a = (struct ai_script_vehicle_candidate const *)a;
	struct ai_script_vehicle_candidate const *candidate_b = (struct ai_script_vehicle_candidate const *)b;

	if (candidate_a->already_entering_vehicle != candidate_b->already_entering_vehicle)
	{
		return candidate_a->already_entering_vehicle ? 1 : -1;
	}
	else if (candidate_a->distance_squared < candidate_b->distance_squared)
	{
		return -1;
	}
	else if (candidate_a->distance_squared > candidate_b->distance_squared)
	{
		return 1;
	}

	return 0;
}

short ai_scripting_going_to_vehicle(long unit_index)
{
	short count = 0;
	struct actor_iterator iterator;
	struct actor_datum *actor;

	actor_iterator_new(&iterator, TRUE);
	while ((actor = actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->state.action == _actor_action_vehicle && actor->state.action_data.vehicle.vehicle_index == unit_index)
		{
			count++;
		}
	}

	return count;
}

void ai_scripting_exit_vehicle(long ai_index)
{
	struct ai_index_actor_iterator iterator;
	struct actor_datum *actor;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_exit_vehicle %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->input.vehicle_index != NONE && actor->meta.unit_index != NONE)
		{
			unit_try_and_exit_seat(actor->meta.unit_index);
		}
	}
}

void ai_scripting_braindead(long ai_index, boolean braindead)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_braindead %s %s", hs_runtime_get_executing_thread_name(), string, braindead ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_actor_iterator iterator;

		ai_index_actor_iterator_new(ai_index, &iterator);
		while (ai_index_actor_iterator_next(&iterator))
		{
			actor_braindead(iterator.iterator.index, braindead);
		}
	}
}

void ai_scripting_braindead_by_unit(long object_list_index, boolean braindead)
{
	long reference_index;
	long object_index = object_list_get_first(object_list_index, &reference_index);

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_braindead_by_unit <some guys> %s", hs_runtime_get_executing_thread_name(), braindead ? "on" : "off");
	}
#endif

	while (object_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			long actor_index = unit->unit.actor_index != NONE ? unit->unit.actor_index : unit->unit.swarm_actor_index;
			long child_object_index;

			if (actor_index != NONE)
			{
				actor_braindead(actor_index, braindead);
			}

			child_object_index = unit->object.first_child_object_index;
			while (child_object_index != NONE)
			{
				struct unit_datum *child = (struct unit_datum *)object_get(child_object_index);

				if (TEST_FLAG(_object_mask_unit, child->object.type))
				{
					long child_actor_index = child->unit.actor_index != NONE ? child->unit.actor_index : child->unit.swarm_actor_index;

					if (child_actor_index != NONE)
					{
						actor_braindead(child_actor_index, braindead);
					}
				}
				child_object_index = child->object.next_object_index;
			}
		}

		object_index = object_list_get_next(object_list_index, &reference_index);
	}
}

void ai_scripting_ignore(long object_list_index, boolean ignore)
{
	long reference_index;
	long object_index = object_list_get_first(object_list_index, &reference_index);

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_disregard <some guys> %s", hs_runtime_get_executing_thread_name(), ignore ? "on" : "off");
	}
#endif

	while (object_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			SET_FLAG(unit->unit.flags, _unit_ignored_by_actors_bit, ignore);
		}

		object_index = object_list_get_next(object_list_index, &reference_index);
	}
}

void ai_scripting_prefer_target(long object_list_index, boolean prefer)
{
	long reference_index;
	long object_index = object_list_get_first(object_list_index, &reference_index);

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_prefer_target <some guys> %s", hs_runtime_get_executing_thread_name(), prefer ? "on" : "off");
	}
#endif

	while (object_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			SET_FLAG(unit->unit.flags, _unit_preferred_target_bit, prefer);
		}

		object_index = object_list_get_next(object_list_index, &reference_index);
	}
}

static void ai_scripting_teleport_starting_location_private(long ai_index, boolean only_if_unsupported)
{
	struct ai_index_actor_iterator iterator;
	struct actor_datum *actor;

	ai_index_actor_iterator_new(ai_index, &iterator);
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index == NONE)
		{
			continue;
		}

		if (only_if_unsupported &&
			(actor->input.vehicle_index != NONE || biped_approximate_surface_index(actor->meta.unit_index, NULL) != NONE))
		{
			continue;
		}

		if (actor->meta.encounter_index != NONE)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(actor->meta.encounter_index), struct encounter_definition);
			struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, actor->meta.squad_index, struct squad_definition);
			short location_index = encounter_get_actor_starting_location(actor->meta.encounter_index, actor->meta.squad_index, TRUE);

			if (location_index != NONE)
			{
				struct actor_starting_location_definition *location = TAG_BLOCK_GET_ELEMENT(&squad_definition->starting_locations, location_index, struct actor_starting_location_definition);
				real_vector3d forward;

				vector3d_from_angle(&forward, location->facing);
				object_set_position(actor->meta.unit_index, &location->position, &forward, NULL);
				object_reset(actor->meta.unit_index);
				actor_move_halt(iterator.iterator.index);
			}
		}
	}
}

void ai_scripting_teleport_starting_location_if_unsupported(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_teleport_starting_location_if_unsupported %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_scripting_teleport_starting_location_private(ai_index, TRUE);
}

void ai_scripting_teleport_starting_location(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_teleport_starting_location %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_scripting_teleport_starting_location_private(ai_index, FALSE);
}

void ai_scripting_try_to_fight_nothing(long ai_index)
{
	struct ai_index_actor_iterator iterator;
	struct actor_datum *actor;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_try_to_fight_nothing %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		actor->external_orders.desired_target_type = _desired_target_none;
	}
}

void ai_scripting_try_to_fight(long ai_index, long target_ai_index)
{
	struct ai_index_actor_iterator iterator;
	struct actor_datum *actor;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];
		char target_string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		ai_index_to_string(target_ai_index, global_scenario_get(), target_string, sizeof(target_string));
		error(_error_silent, "%s: ai_try_to_fight %s %s", hs_runtime_get_executing_thread_name(), string, target_string);
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		actor->external_orders.desired_target_type = _desired_target_ai;
		actor->external_orders.desired_target_ai_index = target_ai_index;
	}
}

void ai_scripting_try_to_fight_player(long ai_index)
{
	struct ai_index_actor_iterator iterator;
	struct actor_datum *actor;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_try_to_fight_player %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		actor->external_orders.desired_target_type = _desired_target_player;
	}
}

void ai_scripting_allow_charge(long ai_index, boolean allow)
{
	struct ai_index_actor_iterator iterator;
	struct actor_datum *actor;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_allow_charge %s %s", hs_runtime_get_executing_thread_name(), string, allow ? "true" : "false");
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		actor->external_orders.disable_charging = !allow;
	}
}

void ai_scripting_command_list(long ai_index, short command_list_index)
{
	struct ai_index_actor_iterator iterator;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_command_list %s %d", hs_runtime_get_executing_thread_name(), string, command_list_index);
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while (ai_index_actor_iterator_next(&iterator))
	{
		union action_state_data action_data;

		if (action_obey_command_list_setup(iterator.iterator.index, command_list_index, &action_data))
		{
			actor_action_change(iterator.iterator.index, _actor_action_obey, &action_data);
		}
	}
}

void ai_scripting_command_list_by_unit(long unit_index, short command_list_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_command_list_by_unit <unit> %d", hs_runtime_get_executing_thread_name(), command_list_index);
	}
#endif

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(unit_index);

		if (unit && unit->unit.actor_index != NONE)
		{
			struct actor_datum *actor = actor_get(unit->unit.actor_index);
			union action_state_data action_data;

			if (action_obey_command_list_setup(unit->unit.actor_index, command_list_index, &action_data))
			{
				actor_action_change(unit->unit.actor_index, _actor_action_obey, &action_data);
			}
		}
	}
}

void ai_scripting_command_list_advance(long ai_index)
{
	struct ai_index_actor_iterator iterator;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_command_list_advance %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while (ai_index_actor_iterator_next(&iterator))
	{
		action_obey_advance_command_list(iterator.iterator.index);
	}
}

void ai_scripting_command_list_advance_by_unit(long unit_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_command_list_advance_by_unit <some unit>", hs_runtime_get_executing_thread_name());
	}
#endif

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(unit_index);

		if (unit)
		{
			if (unit->unit.actor_index != NONE)
			{
				action_obey_advance_command_list(unit->unit.actor_index);
			}
			else if (unit->unit.swarm_actor_index != NONE)
			{
				action_obey_advance_command_list(unit->unit.swarm_actor_index);
			}
		}
	}
}

static long ai_scripting_command_list_status_internal(long actor_index, long object_index, short command_list_index, struct obey_individual_simple_control *simple_control, struct obey_individual_complex_control *complex_control)
{
	struct ai_command_list *command_list = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_command_lists, command_list_index, struct ai_command_list);
	struct ai_command_definition *command = NULL;

	if (simple_control->current_command_index < command_list->commands.count)
	{
		command = TAG_BLOCK_GET_ELEMENT(&command_list->commands, simple_control->current_command_index, struct ai_command_definition);
	}

	if (!command)
	{
		return 1;
	}

	if (simple_control->metadata_flags & FLAG(_obey_metadata_waiting_for_advance_notification_bit))
	{
		return 2;
	}

	return 3;
}

short ai_scripting_command_list_status(long object_list_index)
{
	short result = 0;
	long time = game_time_get();
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		struct unit_datum *unit = unit_try_and_get(object_index);

		if (unit)
		{
			short status = 0;
			struct actor_datum *actor = NULL;

			if (unit->unit.actor_index != NONE)
			{
				actor = actor_get(unit->unit.actor_index);

				match_assert(THIS_FILE, 2688, !actor->meta.swarm);

				if (actor->state.action == _actor_action_obey)
				{
					status = ai_scripting_command_list_status_internal(unit->unit.actor_index, object_index, actor->state.action_data.obey.command_list_index,
						&actor->state.action_data.obey.simple_control, &actor->state.action_data.obey.complex_control);
				}
			}
			else if (unit->unit.swarm_actor_index != NONE)
			{
				actor = actor_get(unit->unit.swarm_actor_index);

				match_assert(THIS_FILE, 2701, actor->meta.swarm);

				if (actor->state.action == _actor_action_obey && actor->meta.swarm_cache_index != NONE)
				{
					struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
					short i;

					for (i = 0; i < swarm->unit_count; i++)
					{
						if (swarm->unit_indices[i] == object_index)
						{
							break;
						}
					}

					if (i < swarm->unit_count)
					{
						struct swarm_component_datum *component = swarm_component_get(swarm->component_indices[i]);

						if (TEST_FLAG(component->flags, _swarm_component_obey_bit))
						{
							status = ai_scripting_command_list_status_internal(unit->unit.swarm_actor_index, object_index, actor->state.action_data.obey.command_list_index,
								&component->obey, NULL);
						}
					}
				}
			}

			if (actor && status == 0 && actor->state.last_command_list_time != NONE && actor->state.last_command_list_time + 150 >= time)
			{
				status = 1;
			}

			result = MAX(result, status);
		}
	}

	return result;
}

void ai_scripting_free(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_free %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_actor_iterator iterator;
		struct actor_datum *actor;

		ai_index_actor_iterator_new(ai_index, &iterator);
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			match_assert(THIS_FILE, 2769, actor->meta.encounter_index != NONE);
			actor_flush_position_indices(iterator.iterator.index);
			encounter_detach_actor(iterator.iterator.index, FALSE);
			encounterless_attach_actor(iterator.iterator.index);
		}

		encounters_update_dirty_status();
	}
}

void ai_scripting_free_units(long object_list_index)
{
	long reference_index;
	long object_index = object_list_get_first(object_list_index, &reference_index);
	short count = 0;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_free_units <some units>", hs_runtime_get_executing_thread_name());
	}
#endif

	while (object_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(object_index);

		if (unit && unit->unit.actor_index != NONE && actor_get(unit->unit.actor_index)->meta.encounter_index != NONE)
		{
			actor_flush_position_indices(unit->unit.actor_index);
			encounter_detach_actor(unit->unit.actor_index, FALSE);
			encounterless_attach_actor(unit->unit.actor_index);
			count++;
		}

		object_index = object_list_get_next(object_list_index, &reference_index);
	}

	if (count > 0)
	{
		encounters_update_dirty_status();
	}
}

void ai_scripting_attach_free(long unit_index, long actor_variant_definition_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_attach_free 0x%04X %s", hs_runtime_get_executing_thread_name(), unit_index & 0xFFFF,
			actor_variant_definition_index == NONE ? "<error>" : tag_name_strip_path(tag_get_name(actor_variant_definition_index)));
	}
#endif

	if (ai_globals->ai_initialized_for_map && unit_index != NONE && actor_variant_definition_index != NONE)
	{
		struct actor_variant_definition *actor_variant_definition = (struct actor_variant_definition *)tag_get('actv', actor_variant_definition_index);

		if (actor_variant_definition->actor_reference.index != NONE)
		{
			struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor_variant_definition->actor_reference.index);

			if (TEST_FLAG(actor_definition->flags, _actor_swarm_bit))
			{
				error(_error_silent, "%s: ai_attach_free %s cannot be used for swarm actors", hs_runtime_get_executing_thread_name(),
					tag_name_strip_path(tag_get_name(actor_variant_definition_index)));
			}
			else
			{
				actor_create_for_unit(FALSE, unit_index, actor_variant_definition_index, NONE, NONE, FALSE, NONE, FALSE, _actor_default_state_alert, 0, NONE, 0);
			}
		}
	}
}

void ai_scripting_force_active(long ai_index, boolean active)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_force_active %s %s", hs_runtime_get_executing_thread_name(), string, active ? "true" : "false");
	}
#endif

	if (ai_globals->ai_initialized_for_map && ai_index != NONE)
	{
		long encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);
		struct scenario *scenario = global_scenario_get();

		if (encounter_index >= 0 && encounter_index < scenario->ai_encounters.count)
		{
			encounter_get(encounter_index)->force_active = active;
		}
	}
}

void ai_scripting_force_active_by_unit(long unit_index, boolean active)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_force_active_by_unit <some unit> %s", hs_runtime_get_executing_thread_name(), active ? "true" : "false");
	}
#endif

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->unit.actor_index != NONE)
		{
			struct actor_datum *actor = actor_get(unit->unit.actor_index);

			if (actor->meta.encounterless)
			{
				actor->meta.force_active = active;
			}
#ifdef DEBUG
			else
			{
				struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(actor->meta.encounter_index), struct encounter_definition);

				error(_error_silent, "ai_force_active_by_unit: unit is a member of encounter %s/%s, you must use ai_force_active instead",
					encounter_definition->name,
					TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, actor->meta.squad_index, struct squad_definition)->name);
			}
#endif
		}
	}
}

void ai_scripting_set_return_state(long ai_index, short state)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_set_return_state %s %d", hs_runtime_get_executing_thread_name(), string, state);
	}
#endif

	if (state >= 0 && state < NUMBER_OF_ACTOR_DEFAULT_STATES)
	{
		struct ai_index_actor_iterator iterator;
		struct actor_datum *actor;

		ai_index_actor_iterator_new(ai_index, &iterator);
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			short action_class = actor_action_class(iterator.iterator.index);

			actor->state.default_state = state;
			if (actor->state.combat_status == 0 && (action_class == 0 || action_class == 1 || action_class == 2))
			{
				actor_action_set_default_state(iterator.iterator.index, NONE);
			}
		}
	}
}

void ai_scripting_set_current_state(long ai_index, short state)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_set_current_state %s %d", hs_runtime_get_executing_thread_name(), string, state);
	}
#endif

	if (state >= 0 && state < NUMBER_OF_ACTOR_DEFAULT_STATES)
	{
		struct ai_index_actor_iterator iterator;

		ai_index_actor_iterator_new(ai_index, &iterator);
		while (ai_index_actor_iterator_next(&iterator))
		{
			actor_action_set_default_state(iterator.iterator.index, state);
		}
	}
}

static long ai_scripting_assess_status(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (!actor->meta.active)
	{
		return 0;
	}
	else if (actor->state.mode < 3)
	{
		return 1;
	}
	else if (actor->state.combat_status == 0)
	{
		return 2;
	}
	else if (actor->target.target_type < 6)
	{
		return 3;
	}
	else if (actor->target.target_type < 10)
	{
		return 4;
	}
	else if (!actor->orders.combat.shoot_at_target && !actor->orders.combat.throw_grenade)
	{
		return 5;
	}

	return 6;
}

short ai_scripting_status(long ai_index)
{
	short status = 0;
	struct ai_index_actor_iterator iterator;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_status %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while (ai_index_actor_iterator_next(&iterator))
	{
		short actor_status = ai_scripting_assess_status(iterator.iterator.index);

		status = MAX(status, actor_status);
	}

	return status;
}

void ai_scripting_reconnect(void)
{
}

void ai_scripting_playfight(long ai_index, boolean playfight)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_playfight %s %s", hs_runtime_get_executing_thread_name(), string, playfight ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		encounter_get(AI_INDEX_GET_ENCOUNTER(ai_index))->playfighting = playfight;
	}
}

void ai_scripting_vehicle_encounter(long unit_index, long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_vehicle_encounter <some unit> %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);
		short encounter_index = NONE;
		short squad_index = NONE;

		if (ai_index != NONE)
		{
			struct scenario *scenario = global_scenario_get();
			short absolute_index = (short)ai_index;

			if (absolute_index >= 0 && absolute_index < scenario->ai_encounters.count)
			{
				struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, AI_INDEX_GET_ENCOUNTER(absolute_index), struct encounter_definition);
				short found_squad_index = 0;
				short platoon_index;

				switch (AI_INDEX_GET_TYPE(ai_index))
				{
				case _ai_index_encounter:
					break;

				case _ai_index_platoon:
					platoon_index = AI_INDEX_GET_SUBINDEX_BYTE(ai_index);
					for (found_squad_index = 0; found_squad_index < encounter_definition->squads.count; found_squad_index++)
					{
						struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, found_squad_index, struct squad_definition);

						if (squad_definition->platoon_index == platoon_index)
						{
							break;
						}
					}
					if (found_squad_index >= encounter_definition->squads.count)
					{
						found_squad_index = 0;
					}
					break;

				case _ai_index_squad:
					found_squad_index = AI_INDEX_GET_SUBINDEX(ai_index);
					break;

				default:
					match_unreachable(THIS_FILE, 3154);
					break;
				}

				if (found_squad_index >= 0 && found_squad_index < encounter_definition->squads.count)
				{
					encounter_index = (short)ai_index;
					squad_index = found_squad_index;
				}
			}
		}

		if (encounter_index != NONE && squad_index != NONE && unit->unit.fake_encounter_index != NONE)
		{
			struct encounter_actor_iterator iterator;
			struct actor_datum *actor;

			encounter_actor_iterator_new(&iterator, unit->unit.fake_encounter_index);
			while ((actor = encounter_actor_iterator_next(&iterator)) != NULL)
			{
				if (actor->input.vehicle_index == unit_index)
				{
					actor_change_encounter(iterator.index, encounter_index, squad_index);
				}
			}
		}

		unit->unit.fake_encounter_index = encounter_index;
		unit->unit.fake_squad_index = squad_index;
	}
}

struct ai_vehicle_enterable *ai_scripting_find_vehicle_enterable(long vehicle_index)
{
	struct ai_vehicle_enterable *result = NULL;

	if (vehicle_index != NONE)
	{
		short i;

		for (i = 0; i < ai_globals->enterable_vehicle_count; i++)
		{
			if (ai_globals->enterable_vehicles[i].vehicle_index == vehicle_index)
			{
				break;
			}
		}

		if (i >= MAXIMUM_ENTERABLE_VEHICLES)
		{
			error(_error_silent, "ai_vehicle_enterable: too many enterable vehicles (max is %d)", MAXIMUM_ENTERABLE_VEHICLES);
		}
		else
		{
			result = &ai_globals->enterable_vehicles[i];
			if (i >= ai_globals->enterable_vehicle_count)
			{
				csmemset(result, 0, sizeof(*result));
				result->vehicle_index = vehicle_index;
				result->radius = 8.0f;
				ai_globals->enterable_vehicle_count++;
			}
		}
	}

	return result;
}

void ai_scripting_vehicle_enterable_distance(long unit_index, real distance)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_vehicle_enterable_distance <some vehicle>", hs_runtime_get_executing_thread_name());
	}
#endif

	if (unit_index != NONE)
	{
		struct ai_vehicle_enterable *enterable = ai_scripting_find_vehicle_enterable(unit_index);

		if (enterable)
		{
			enterable->radius = distance;
		}
	}
}

void ai_scripting_vehicle_enterable_team(long unit_index, short team_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_vehicle_enterable_team <some vehicle> %d", hs_runtime_get_executing_thread_name(), team_index);
	}
#endif

	if (unit_index != NONE)
	{
		struct ai_vehicle_enterable *enterable = ai_scripting_find_vehicle_enterable(unit_index);

		if (enterable)
		{
			SET_FLAG(enterable->team_bitmask, team_index, TRUE);
		}
	}
}

void ai_scripting_vehicle_enterable_actor_type(long unit_index, short actor_type)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_vehicle_enterable_actor_type <some vehicle> %d", hs_runtime_get_executing_thread_name(), actor_type);
	}
#endif

	if (unit_index != NONE)
	{
		struct ai_vehicle_enterable *enterable = ai_scripting_find_vehicle_enterable(unit_index);

		if (enterable)
		{
			SET_FLAG(enterable->actor_type_bitmask, actor_type, TRUE);
		}
	}
}

void ai_scripting_vehicle_enterable_actors(long unit_index, long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_vehicle_enterable_actors <some vehicle> %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (unit_index != NONE && ai_index != NONE)
	{
		struct ai_vehicle_enterable *enterable = ai_scripting_find_vehicle_enterable(unit_index);

		if (enterable)
		{
			if (enterable->ai_indices_count < MAXIMUM_AI_INDICES_PER_ENTERABLE_VEHICLE)
			{
				enterable->ai_indices[enterable->ai_indices_count++] = ai_index;
			}
			else
			{
				error(_error_silent, "ai_vehicle_enterable_actors: too many groups of actors (max is %d)", MAXIMUM_AI_INDICES_PER_ENTERABLE_VEHICLE);
			}
		}
	}
}

void ai_scripting_vehicle_enterable_disable(long unit_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_vehicle_enterable_disable <some vehicle>", hs_runtime_get_executing_thread_name());
	}
#endif

	if (unit_index != NONE)
	{
		short i;

		for (i = 0; i < ai_globals->enterable_vehicle_count; i++)
		{
			if (ai_globals->enterable_vehicles[i].vehicle_index == unit_index)
			{
				ai_globals->enterable_vehicle_count--;
				if (i < ai_globals->enterable_vehicle_count)
				{
					ai_globals->enterable_vehicles[i] = ai_globals->enterable_vehicles[ai_globals->enterable_vehicle_count];
				}
				break;
			}
		}
	}
}

void ai_scripting_look_at_object(long unit_index, long object_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_look_at_object <some unit> <some object>", hs_runtime_get_executing_thread_name());
	}
#endif

	if (unit_index != NONE && object_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->unit.actor_index != NONE)
		{
			struct direction_specification direction;

			direction.type = _direction_specification_object;
			direction.object_index = object_index;
			actor_look_secondary(unit->unit.actor_index, _secondary_look_scripted, 1, &direction);
		}
	}
}

void ai_scripting_stop_looking(long unit_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		error(_error_silent, "%s: ai_stop_looking <some unit>", hs_runtime_get_executing_thread_name());
	}
#endif

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->unit.actor_index != NONE)
		{
			actor_look_secondary_stop(unit->unit.actor_index);
		}
	}
}

void ai_scripting_automatic_migration_target(long ai_index, boolean enable)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_automatic_migration_target %s %s", hs_runtime_get_executing_thread_name(), string, enable ? "on" : "off");
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_squad_iterator iterator;
		struct squad_datum *squad;

		ai_index_squad_iterator_new(ai_index, &iterator);
		while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
		{
			squad->automatic_migration_target = enable;
		}
	}
}

void ai_scripting_follow_target_disable(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_follow_target_disable %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		encounter_get(AI_INDEX_GET_ENCOUNTER(ai_index))->follow_target_type = _follow_target_none;
	}
}

void ai_scripting_follow_target_players(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_follow_target_players %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		encounter_get(AI_INDEX_GET_ENCOUNTER(ai_index))->follow_target_type = _follow_target_players;
	}
}

void ai_scripting_follow_target_unit(long ai_index, long unit_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_follow_target_unit %s <some unit>", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct encounter_datum *encounter = encounter_get(AI_INDEX_GET_ENCOUNTER(ai_index));

		if (unit_index == NONE)
		{
			encounter->follow_target_type = _follow_target_none;
		}
		else
		{
			encounter->follow_target_type = _follow_target_unit;
			encounter->follow_target_unit_index = unit_index;
		}
	}
}

void ai_scripting_follow_target_ai(long ai_index, long target_ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];
		char target_string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		ai_index_to_string(ai_index, global_scenario_get(), target_string, sizeof(target_string));
		error(_error_silent, "%s: ai_follow_target_ai %s %s", hs_runtime_get_executing_thread_name(), string, target_string);
	}
#endif

	if (ai_index != NONE)
	{
		struct encounter_datum *encounter = encounter_get(AI_INDEX_GET_ENCOUNTER(ai_index));

		if (target_ai_index == NONE)
		{
			encounter->follow_target_type = _follow_target_none;
		}
		else
		{
			encounter->follow_target_type = _follow_target_ai;
			encounter->follow_target_ai_index = target_ai_index;
		}
	}
}

void ai_scripting_follow_distance(long ai_index, real distance)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_follow_distance %s %.1f", hs_runtime_get_executing_thread_name(), string, distance);
	}
#endif

	if (ai_index != NONE)
	{
		encounter_get(AI_INDEX_GET_ENCOUNTER(ai_index))->follow_target_distance = distance;
	}
}

boolean ai_scripting_conversation(short conversation_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		struct scenario *scenario = global_scenario_get();
		char const *name = "<error>";

		if (conversation_index >= 0 && conversation_index < scenario->ai_conversations.count)
		{
			name = TAG_BLOCK_GET_ELEMENT(&scenario->ai_conversations, conversation_index, struct ai_conversation)->name;
		}

		error(_error_silent, "%s: ai_conversation %s", hs_runtime_get_executing_thread_name(), name);
	}
#endif

	return ai_conversation(conversation_index, TRUE);
}

void ai_scripting_conversation_stop(short conversation_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		struct scenario *scenario = global_scenario_get();
		char const *name = "<error>";

		if (conversation_index >= 0 && conversation_index < scenario->ai_conversations.count)
		{
			name = TAG_BLOCK_GET_ELEMENT(&scenario->ai_conversations, conversation_index, struct ai_conversation)->name;
		}

		error(_error_silent, "%s: ai_conversation_stop %s", hs_runtime_get_executing_thread_name(), name);
	}
#endif

	ai_conversation_stop(conversation_index);
}

void ai_scripting_conversation_advance(short conversation_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		struct scenario *scenario = global_scenario_get();
		char const *name = "<error>";

		if (conversation_index >= 0 && conversation_index < scenario->ai_conversations.count)
		{
			name = TAG_BLOCK_GET_ELEMENT(&scenario->ai_conversations, conversation_index, struct ai_conversation)->name;
		}

		error(_error_silent, "%s: ai_conversation_advance %s", hs_runtime_get_executing_thread_name(), name);
	}
#endif

	ai_conversation_advance(conversation_index);
}

short ai_scripting_conversation_line(short conversation_index)
{
	return ai_conversation_line(conversation_index);
}

short ai_scripting_conversation_status(short conversation_index)
{
	return ai_conversation_status(conversation_index);
}

void ai_scripting_link_activation(long ai_index, long link_ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[512];
		char link_string[512];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		ai_index_to_string(link_ai_index, global_scenario_get(), link_string, sizeof(link_string));
		error(_error_silent, "%s: ai_link_activation %s %s", hs_runtime_get_executing_thread_name(), string, link_string);
	}
#endif

	if (ai_index != NONE && link_ai_index != NONE)
	{
		if (!encounter_link_activation(AI_INDEX_GET_ENCOUNTER(ai_index), (short)link_ai_index))
		{
			error(_error_silent, "ai_link_activation: cannot link to another encounter, MAXIMUM_ACTIVATION_LINK_INDICES_PER_ENCOUNTER is %d",
				MAXIMUM_ACTIVATION_LINK_INDICES_PER_ENCOUNTER);
		}
	}
}

void ai_scripting_berserk(long ai_index, boolean berserk)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_berserk %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct ai_index_actor_iterator iterator;

		ai_index_actor_iterator_new(ai_index, &iterator);
		while (ai_index_actor_iterator_next(&iterator))
		{
			actor_berserk(iterator.iterator.index, berserk);
		}
	}
}

void ai_scripting_set_team(long ai_index, short team_index)
{
	long encounter_index = AI_INDEX_GET_ENCOUNTER(ai_index);
	struct encounter_actor_iterator iterator;

	encounter_get(encounter_index)->team_index = team_index;

	encounter_actor_iterator_new(&iterator, encounter_index);
	while (encounter_actor_iterator_next(&iterator))
	{
		actor_set_team(iterator.index, team_index);
	}

	ai_update_team_status();
}

void ai_scripting_allow_dormant(long ai_index, boolean allow_dormant)
{
	struct ai_index_squad_iterator iterator;
	struct squad_datum *squad;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_allow_dormant %s %s", hs_runtime_get_executing_thread_name(), string, allow_dormant ? "true" : "false");
	}
#endif

	ai_index_squad_iterator_new(ai_index, &iterator);
	while ((squad = ai_index_squad_iterator_next(&iterator)) != NULL)
	{
		squad->disable_dormant = !allow_dormant;
	}
}

void ai_scripting_magically_see_encounter(long ai_index, long target_ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];
		char target_string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		ai_index_to_string(target_ai_index, global_scenario_get(), target_string, sizeof(target_string));
		error(_error_silent, "%s: ai_magically_see_encounter %s %s", hs_runtime_get_executing_thread_name(), string, target_string);
	}
#endif

	if (ai_index != NONE && target_ai_index != NONE)
	{
		struct ai_index_actor_iterator iterator;
		struct actor_datum *actor;

		ai_index_actor_iterator_new(target_ai_index, &iterator);
		while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor->meta.unit_index != NONE)
			{
				ai_scripting_magically_see_unit(ai_index, actor->meta.unit_index);
			}
			else if (actor->meta.swarm_unit_index != NONE)
			{
				ai_scripting_magically_see_unit(ai_index, actor->meta.swarm_unit_index);
			}
		}
	}
}

void ai_scripting_magically_see_players(long ai_index)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_magically_see_players %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	if (ai_index != NONE)
	{
		struct data_iterator iterator;
		struct player_datum *player;

		data_iterator_new(&iterator, player_data);
		while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
		{
			ai_scripting_magically_see_unit(ai_index, player->unit_index);
		}
	}
}

void ai_scripting_retreat(long ai_index)
{
	ai_scripting_maneuver(ai_index);
}

static void ai_scripting_go_to_vehicle_internal(long ai_index, long unit_index, char const *seat_substring_name, boolean override)
{
	struct unit_datum *unit = unit_try_and_get(unit_index);

	if (ai_index != NONE && unit)
	{
		short candidate_count = 0;
		real_point3d origin;
		short seat_indices[MAXIMUM_VEHICLE_SEAT_CANDIDATES];
		short seat_count;

		object_get_origin(unit_index, &origin);
		seat_count = vehicle_scripting_find_available_seats(unit_index, seat_substring_name, NONE, seat_indices, MAXIMUM_VEHICLE_SEAT_CANDIDATES);
		if (seat_count > 0)
		{
			struct ai_script_vehicle_candidate candidates[MAXIMUM_VEHICLE_CANDIDATES];
			struct ai_index_actor_iterator iterator;
			struct actor_datum *actor;
			short i;

			ai_index_actor_iterator_new(ai_index, &iterator);
			while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
			{
				if (candidate_count < NUMBEROF(candidates))
				{
					candidates[candidate_count].actor_index = iterator.iterator.index;
					candidates[candidate_count].distance_squared = distance_squared3d(&actor->input.position.body_position, &origin);
					candidates[candidate_count].already_entering_vehicle = actor->state.action == _actor_action_vehicle;
					candidate_count++;
				}
			}

			qsort(candidates, candidate_count, sizeof(candidates[0]), ai_scripting_vehicle_candidate_qsort);

			for (i = 0; i < candidate_count; i++)
			{
				if (candidates[i].already_entering_vehicle && !override)
				{
					break;
				}
				actor_action_try_to_enter_vehicle(candidates[i].actor_index, unit_index, NULL, NONE, seat_count, seat_indices);
			}
		}
	}
}

void ai_scripting_go_to_vehicle(long ai_index, long unit_index, char const *seat_substring_name)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_go_to_vehicle %s 0x%04X %s", hs_runtime_get_executing_thread_name(), string, unit_index & 0xFFFF, seat_substring_name);
	}
#endif

	ai_scripting_go_to_vehicle_internal(ai_index, unit_index, seat_substring_name, FALSE);
}

void ai_scripting_go_to_vehicle_override(long ai_index, long unit_index, char const *seat_substring_name)
{
#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_go_to_vehicle_override %s 0x%04X %s", hs_runtime_get_executing_thread_name(), string, unit_index & 0xFFFF, seat_substring_name);
	}
#endif

	ai_scripting_go_to_vehicle_internal(ai_index, unit_index, seat_substring_name, TRUE);
}

void ai_scripting_renew(long ai_index)
{
	struct ai_index_actor_iterator iterator;
	struct actor_datum *actor;

#ifdef DEBUG
	if (ai_debug.print_scripting)
	{
		char string[256];

		ai_index_to_string(ai_index, global_scenario_get(), string, sizeof(string));
		error(_error_silent, "%s: ai_renew %s", hs_runtime_get_executing_thread_name(), string);
	}
#endif

	ai_index_actor_iterator_new(ai_index, &iterator);
	while ((actor = ai_index_actor_iterator_next(&iterator)) != NULL)
	{
		if (actor->meta.unit_index != NONE)
		{
			struct actor_variant_definition *actor_variant_definition = (struct actor_variant_definition *)tag_get('actv', actor->meta.variant_definition_index);
			struct unit_datum *unit = unit_get(actor->meta.unit_index);

			unit->object.body_vitality = unit->object.maximum_body_vitality > 0.0f ? 1.0f : 0.0f;
			unit->object.shield_vitality = unit->object.maximum_shield_vitality > 0.0f ? 1.0f : 0.0f;

			if (actor_variant_definition->grenade_combat.grenade_type != NONE)
			{
				short desired_count = random_range(actor_variant_definition->items.grenades_lower_bound, actor_variant_definition->items.grenades_upper_bound + 1);
				short count = unit_get_grenade_count(actor->meta.unit_index, unit_get_current_grenade_type(actor->meta.unit_index));

				if (count < desired_count)
				{
					unit_add_grenade_type_to_inventory(actor->meta.unit_index, actor_variant_definition->grenade_combat.grenade_type, desired_count - count);
				}
			}
		}
	}
}
