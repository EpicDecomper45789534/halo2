/*
AI_SCENARIO_DEFINITIONS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "ai/ai_scenario_definitions.h"

/* ---------- globals */

char const *global_ai_default_state_names[] =
{
	"none",
	"sleep",
	"alert",
	"move_repeat",
	"move_loop",
	"move_loop_back_and_forth",
	"move_loop_random",
	"move_random",
	"guard",
	"guard_at_position",
	"search",
	"flee"
};

/* ---------- code */

long scenario_get_encounter_by_name(
	struct scenario *scenario,
	char const *name)
{
	long result = NONE;
	long i;

	for (i = 0; i < scenario->ai_encounters.count; i++)
	{
		struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&scenario->ai_encounters, i, struct encounter_definition);

		if (!_strnicmp(encounter->name, name, sizeof(encounter->name)))
		{
			result = i;
			break;
		}
	}

	return result;
}

long encounter_definition_get_squad_by_name(
	struct encounter_definition *encounter,
	char const *name)
{
	long result = NONE;
	long i;

	for (i = 0; i < encounter->squads.count; i++)
	{
		struct squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&encounter->squads, i, struct squad_definition);

		if (!_strnicmp(squad->name, name, sizeof(squad->name)))
		{
			result = i;
			break;
		}
	}

	return result;
}

long encounter_definition_get_platoon_by_name(
	struct encounter_definition *encounter,
	char const *name)
{
	long result = NONE;
	long i;

	for (i = 0; i < encounter->platoons.count; i++)
	{
		struct platoon_definition *platoon = TAG_BLOCK_GET_ELEMENT(&encounter->platoons, i, struct platoon_definition);

		if (!_strnicmp(platoon->name, name, sizeof(platoon->name)))
		{
			result = i;
			break;
		}
	}

	return result;
}

short choose_random_array_element(
	void *array,
	short element_size,
	short element_count,
	short weight_field_offset,
	dword *used_bit_vector)
{
	real total_weight = 0.0f;
	byte *weight;
	short result = NONE;
	short i;

	for (i = 0, weight = (byte *)array + weight_field_offset; i < element_count; i++, weight += element_size)
	{
		if (!BIT_VECTOR_TEST_FLAG(used_bit_vector, i))
		{
			total_weight += *(real *)weight;
		}
	}

	if (total_weight > 0.0f)
	{
		real random_weight = real_seed_random_range(get_global_random_seed_address(), 0.0f, total_weight);
		real accumulated_weight = 0.0f;

		for (i = 0, weight = (byte *)array + weight_field_offset; i < element_count; i++, weight += element_size)
		{
			if (!BIT_VECTOR_TEST_FLAG(used_bit_vector, i))
			{
				accumulated_weight += *(real *)weight;

				if (random_weight <= accumulated_weight)
				{
					result = i;
					break;
				}
			}
		}
	}

	return result;
}
