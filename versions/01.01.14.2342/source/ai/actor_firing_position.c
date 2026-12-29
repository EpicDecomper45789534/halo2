/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/sort.h"
#include "math/real_math.h"
#include "math/random_math.h"
#include "scenario/scenario.h"
#include "physics/collision_bsp_definitions.h"
#include "game/game_time.h"
#include "objects/objects.h"
#include "items/weapon_definitions.h"
#include "units/units.h"
#include "ai/actors.h"
#include "ai/actor_definitions.h"
#include "ai/actor_combat.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_firing_position.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/encounters.h"
#include "ai/path.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actor_firing_position.c"

/* ---------- macros */

/* ---------- types */

typedef void (*firing_position_pre_evaluator_proc)(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	short firing_position_count,
	struct firing_position *firing_positions);

typedef boolean (*firing_position_post_evaluator_proc)(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position);

struct firing_position_pre_evaluator
{
	short evaluation_mode_mask;
	firing_position_pre_evaluator_proc evaluate;
};

struct firing_position_post_evaluator
{
	short evaluation_mode_mask;
	firing_position_post_evaluator_proc evaluate;
};

/* ---------- prototypes */

static void pre_evaluator_global(long actor_index, struct firing_position_evaluation_context *evaluation_context, short firing_position_count, struct firing_position *firing_positions);
static void pre_evaluator_attack(long actor_index, struct firing_position_evaluation_context *evaluation_context, short firing_position_count, struct firing_position *firing_positions);
static void pre_evaluator_combatmove(long actor_index, struct firing_position_evaluation_context *evaluation_context, short firing_position_count, struct firing_position *firing_positions);
static void pre_evaluator_guard(long actor_index, struct firing_position_evaluation_context *evaluation_context, short firing_position_count, struct firing_position *firing_positions);
static void pre_evaluator_panic(long actor_index, struct firing_position_evaluation_context *evaluation_context, short firing_position_count, struct firing_position *firing_positions);
static void pre_evaluator_pursuit(long actor_index, struct firing_position_evaluation_context *evaluation_context, short firing_position_count, struct firing_position *firing_positions);
static boolean post_evaluator_global(long actor_index, struct firing_position_evaluation_context *evaluation_context, struct firing_position *firing_position);
static boolean post_evaluator_attack(long actor_index, struct firing_position_evaluation_context *evaluation_context, struct firing_position *firing_position);
static boolean post_evaluator_uncover(long actor_index, struct firing_position_evaluation_context *evaluation_context, struct firing_position *firing_position);
static boolean post_evaluator_hide(long actor_index, struct firing_position_evaluation_context *evaluation_context, struct firing_position *firing_position);
static boolean post_evaluator_pursuit(long actor_index, struct firing_position_evaluation_context *evaluation_context, struct firing_position *firing_position);

/* ---------- globals */

static struct firing_position_pre_evaluator global_pre_evaluator_table[] =
{
	{ NONE, pre_evaluator_global },
	{ FLAG(_firing_position_evaluation_fight) | FLAG(_firing_position_evaluation_uncover), pre_evaluator_attack },
	{ FLAG(_firing_position_evaluation_fight) | FLAG(_firing_position_evaluation_cover) | FLAG(_firing_position_evaluation_uncover) | FLAG(_firing_position_evaluation_avoid), pre_evaluator_combatmove },
	{ FLAG(_firing_position_evaluation_guard), pre_evaluator_guard },
	{ FLAG(_firing_position_evaluation_panic), pre_evaluator_panic },
	{ FLAG(_firing_position_evaluation_pursuit), pre_evaluator_pursuit },
	{ 0, NULL }
};

static struct firing_position_post_evaluator global_post_evaluator_table[] =
{
	{ NONE, post_evaluator_global },
	{ FLAG(_firing_position_evaluation_fight) | FLAG(_firing_position_evaluation_guard) | FLAG(_firing_position_evaluation_avoid), post_evaluator_attack },
	{ FLAG(_firing_position_evaluation_uncover), post_evaluator_uncover },
	{ FLAG(_firing_position_evaluation_panic) | FLAG(_firing_position_evaluation_cover), post_evaluator_hide },
	{ FLAG(_firing_position_evaluation_pursuit), post_evaluator_pursuit },
	{ 0, NULL }
};

static struct firing_position *global_temporary_sort_firing_position_array;
static short global_temporary_sort_firing_position_count;

/* ---------- private code */

static void firing_position_store_evaluation_debug(
	struct firing_position *firing_position,
	struct firing_position_evaluation_context *evaluation_context,
	real evaluation,
	short evaluation_type)
{
	match_assert(THIS_FILE, 129, (evaluation >= 0.0f) && (evaluation < 1e+03f));

	firing_position->evaluation += evaluation;
}

static boolean firing_position_reject_debug(
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	firing_position->rejected = TRUE;

	return !evaluation_context->allow_rejected_positions;
}

static void pre_evaluator_guard(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	short firing_position_count,
	struct firing_position *firing_positions)
{
	short index;
	struct firing_position *firing_position = firing_positions;

	for (index = 0; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			real evaluation = 0.0f;
			real half_range = evaluation_context->maximum_allowable_range * 0.5f;

			if (firing_position->path_distance_from_actor < half_range)
			{
				evaluation = 8.0f;
			}
			else if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
			{
				evaluation = (evaluation_context->maximum_allowable_range - firing_position->path_distance_from_actor) / half_range * 8.0f;
			}
			firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 0);
		}
	}

	return;
}

static void pre_evaluator_combatmove(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	short firing_position_count,
	struct firing_position *firing_positions)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_combat_get_firing_variant_definition(actor_index);
	real weight = 8.0f;
	short index;
	struct firing_position *firing_position;

	if (evaluation_context->has_target)
	{
		if (evaluation_context->target_current_distance > variant_definition->ranged_combat.maximum_firing_range)
		{
			weight = 0.0f;
		}
		else
		{
			weight = (1.0f - evaluation_context->target_current_distance / variant_definition->ranged_combat.maximum_firing_range) * 8.0f;
		}
	}

	if (weight > 0.0f)
	{
		firing_position = firing_positions;
		for (index = 0; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid && firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
			{
				real evaluation = MAX(0.0f, 1.0f - firing_position->path_distance_from_actor / evaluation_context->maximum_allowable_range) * weight;

				firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 1);
			}
		}
	}

	if (evaluation_context->friend_attack_vector_count > 0)
	{
		firing_position = firing_positions;
		for (index = 0; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				short vector_index;
				short friend_blockage = 0;
				short player_blockage = 0;

				for (vector_index = 0; vector_index < evaluation_context->attack_vector_count; vector_index++)
				{
					struct firing_position_attack_vector *attack_vector = &evaluation_context->attack_vectors[vector_index];

					if (attack_vector->type == _firing_position_attack_vector_friend || attack_vector->type == _firing_position_attack_vector_player)
					{
						short blockage = actor_perception_aiming_vector_test_blockage(&attack_vector->point, &attack_vector->vector, &firing_position->definition->position, NULL);

						if (attack_vector->type == _firing_position_attack_vector_friend)
						{
							friend_blockage = MAX(friend_blockage, blockage);
						}
						else if (attack_vector->type == _firing_position_attack_vector_player)
						{
							player_blockage = MAX(player_blockage, blockage);
						}
					}
				}

				if (player_blockage >= 2)
				{
					firing_position->evaluation += 0.0f;
				}
				else if (player_blockage >= 1)
				{
					firing_position->evaluation += 1.5f;
				}
				else if (friend_blockage >= 2)
				{
					firing_position->evaluation += 6.0f;
				}
				else if (friend_blockage >= 1)
				{
					firing_position->evaluation += 8.5f;
				}
				else
				{
					firing_position->evaluation += 10.0f;
				}
			}
		}
	}

	return;
}

static boolean post_evaluator_global(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);

	if (evaluation_context->flying)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 15.0f;
		}
		else
		{
			real avoidance_distance = 0.0f;

			if (actor_path_3d_available(actor_index, &firing_position->definition->position, &avoidance_distance) &&
				path_3d_available(global_structure_bsp_get(), &actor->input.position.body_position, avoidance_distance, &firing_position->definition->position, NULL, NULL))
			{
				firing_position_store_evaluation_debug(firing_position, evaluation_context, 15.0f, 25);
			}
			else if (firing_position_reject_debug(evaluation_context, firing_position))
			{
				firing_position->valid = FALSE;
			}
		}
	}

	return !firing_position ? TRUE : firing_position->valid;
}

static boolean post_evaluator_pursuit(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	struct actor_datum *actor = actor_get(actor_index);
	long time = game_time_get();
	long last_examined_time = NONE;
	short actor_count = 0;

	if (firing_position)
	{
		boolean not_examined = TRUE;

		if (firing_position->line_of_sight == _ai_line_of_sight_clear && firing_position->path_distance_from_actor < 6.0f)
		{
			encounter_mark_examined_pursuit_position(actor->meta.encounter_index, actor_index, firing_position->original_index, evaluation_context->evaluation_data.pursue.last_perceived_time);
			last_examined_time = time;
			actor_count = 7;
		}
		else if (encounter_pursuit_position_already_examined(actor->meta.encounter_index, actor_index, firing_position->original_index, evaluation_context->evaluation_data.pursue.last_perceived_time, &actor_count, &last_examined_time))
		{
			not_examined = FALSE;
		}

		if (evaluation_context->evaluation_data.pursue.tenacious)
		{
			if (not_examined)
			{
				firing_position_store_evaluation_debug(firing_position, evaluation_context, 15.0f, 7);
			}
		}
		else if (!not_examined)
		{
			if (firing_position_reject_debug(evaluation_context, firing_position))
			{
				firing_position->valid = FALSE;
			}
		}

		if (firing_position->valid)
		{
			real time_evaluation = 0.0f;
			real count_evaluation;

			if (last_examined_time == NONE || last_examined_time + 300 < time)
			{
				time_evaluation = 10.0f;
			}
			else if (last_examined_time < time)
			{
				time_evaluation = (time - last_examined_time) * SECONDS_PER_TICK;
			}
			firing_position_store_evaluation_debug(firing_position, evaluation_context, time_evaluation, 5);

			count_evaluation = 0.0f;
			if (actor_count < 4)
			{
				count_evaluation = (4 - actor_count) * 5.0f;
			}
			firing_position_store_evaluation_debug(firing_position, evaluation_context, count_evaluation, 6);
		}

		return firing_position->valid;
	}

	return TRUE;
}

static boolean post_evaluator_hide(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 12.0f;
		}
		else
		{
			real evaluation = 0.0f;

			switch (firing_position->line_of_sight)
			{
			case 2:
				evaluation = 12.0f;
				break;
			case 4:
				evaluation = 10.0f;
				break;
			case 1:
				if (evaluation_context->evaluation_data.cover.allow_occluded_points)
				{
					evaluation = 6.0f;
				}
				else
				{
					evaluation = 4.0f;
				}
				break;
			case 3:
				evaluation = 4.0f;
				break;
			case 0:
				if (firing_position_reject_debug(evaluation_context, firing_position))
				{
					firing_position->valid = FALSE;
				}
				break;
			default:
				match_halt(THIS_FILE, 1117);
			}
			firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 18);
		}
	}

	return !firing_position ? TRUE : firing_position->valid;
}

static boolean post_evaluator_uncover(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			evaluation_context->post_evaluation_bound += 20.0f;
		}
		else
		{
			real evaluation = 0.0f;

			switch (firing_position->line_of_sight)
			{
			default:
			{
				real maximum_distance = evaluation_context->target_current_distance - 7.5f;

				if (maximum_distance < 0.0f || firing_position->linear_distance_squared_to_target > maximum_distance * maximum_distance)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position))
					{
						firing_position->valid = FALSE;
					}
				}
				break;
			}
			case 1:
				evaluation = 10.0f;
				break;
			case 0:
				evaluation = 20.0f;
				break;
			}
			firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 20);
		}
	}

	return !firing_position ? TRUE : firing_position->valid;
}

static boolean post_evaluator_attack(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	if (evaluation_context->has_target)
	{
		if (!firing_position)
		{
			if (evaluation_context->target_line_of_sight_optional)
			{
				evaluation_context->post_evaluation_bound += 6.0f;
			}
			else
			{
				evaluation_context->post_evaluation_bound += 15.0f;
			}
		}
		else
		{
			real evaluation = 0.0f;

			switch (firing_position->line_of_sight)
			{
			default:
				if (!evaluation_context->target_line_of_sight_optional)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position))
					{
						firing_position->valid = FALSE;
					}
				}
				break;
			case 1:
				if (evaluation_context->target_line_of_sight_optional)
				{
					evaluation = 2.5f;
				}
				else
				{
					evaluation = 5.0f;
				}
				break;
			case 0:
				if (evaluation_context->target_line_of_sight_optional)
				{
					evaluation = 6.0f;
				}
				else
				{
					evaluation = 15.0f;
				}
				break;
			}
			firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 14);
		}
	}

	return !firing_position ? TRUE : firing_position->valid;
}

static void firing_position_pre_evaluate(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	short firing_position_count,
	struct firing_position *firing_positions)
{
	struct firing_position_pre_evaluator *evaluator;

	for (evaluator = global_pre_evaluator_table; evaluator->evaluate; evaluator++)
	{
		if (TEST_FLAG(evaluator->evaluation_mode_mask, evaluation_context->evaluation_mode))
		{
			evaluator->evaluate(actor_index, evaluation_context, firing_position_count, firing_positions);
		}
	}

	return;
}

static boolean firing_position_post_evaluate(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	boolean valid = TRUE;
	struct firing_position_post_evaluator *evaluator;

	for (evaluator = global_post_evaluator_table; valid && evaluator->evaluate; evaluator++)
	{
		if (TEST_FLAG(evaluator->evaluation_mode_mask, evaluation_context->evaluation_mode))
		{
			valid = evaluator->evaluate(actor_index, evaluation_context, firing_position);
		}
	}

	match_assert(THIS_FILE, 1262, firing_position->valid == valid);

	return valid;
}

static boolean firing_positions_get_post_evaluation_bound(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context)
{
	boolean valid = TRUE;
	struct firing_position_post_evaluator *evaluator;

	evaluation_context->post_evaluation_bound = 0.0f;
	for (evaluator = global_post_evaluator_table; valid && evaluator->evaluate; evaluator++)
	{
		if (TEST_FLAG(evaluator->evaluation_mode_mask, evaluation_context->evaluation_mode))
		{
			valid = evaluator->evaluate(actor_index, evaluation_context, NULL);
		}
	}

	return valid;
}

static boolean firing_position_compare(
	long index1,
	long index2)
{
	struct firing_position *firing_position1 = &global_temporary_sort_firing_position_array[index1];
	struct firing_position *firing_position2 = &global_temporary_sort_firing_position_array[index2];
	match_assert(THIS_FILE, 1295, global_temporary_sort_firing_position_array);
	match_assert(THIS_FILE, 1296, (index1 >= 0) && (index1 < global_temporary_sort_firing_position_count));
	match_assert(THIS_FILE, 1297, (index2 >= 0) && (index2 < global_temporary_sort_firing_position_count));

	if (firing_position1->valid != firing_position2->valid)
	{
		return (firing_position1->valid ? -1 : 1) > 0;
	}
	if (firing_position1->rejected != firing_position2->rejected)
	{
		return (firing_position1->rejected ? 1 : -1) > 0;
	}
	if (firing_position1->evaluation > firing_position2->evaluation)
	{
		return FALSE;
	}
	else if (firing_position1->evaluation < firing_position2->evaluation)
	{
		return TRUE;
	}

	return FALSE;
}

/* ---------- public code */

dword actor_get_firing_position_group(
	long actor_index,
	short evaluation_mode,
	short group_selection)
{
	struct actor_datum *actor = actor_get(actor_index);
	dword result = 0;

	if (actor->meta.encounter_index != NONE)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
		struct squad_definition *squad_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->squads, actor->meta.squad_index, struct squad_definition);
		boolean searching = actor->state.searching;
		short index;

		switch (group_selection)
		{
		case 2:
			searching = FALSE;
			break;
		case 1:
			searching = TRUE;
			break;
		}

		if (evaluation_mode == _firing_position_evaluation_panic)
		{
			index = 5;
		}
		else if (evaluation_mode == _firing_position_evaluation_guard)
		{
			index = actor->emotions.currently_defending ? 5 : 2;
		}
		else if (evaluation_mode == _firing_position_evaluation_pursuit)
		{
			index = 6;
		}
		else
		{
			if (actor->emotions.currently_defending)
			{
				index = searching ? 4 : 3;
			}
			else
			{
				index = searching ? 1 : 0;
			}
		}

		match_assert(THIS_FILE, 1412, (index >= 0) && (index < NUMBER_OF_FIRING_POSITION_GROUPS));
		result = squad_definition->firing_position_groups[index];
	}

	return result;
}

void actor_clear_discarded_firing_positions(
	long actor_index,
	boolean clear_temporary_only)
{
	struct actor_datum *actor = actor_get(actor_index);
	short index;

	actor->firing_positions.next_discarded_firing_positions_entry = 0;
	for (index = 0; index < NUMBEROF(actor->firing_positions.discarded_firing_positions); index++)
	{
		actor->firing_positions.discarded_firing_positions[index].index = NONE;
	}

	if (actor->firing_positions.last_discarded_firing_position_valid &&
		(!clear_temporary_only || actor->firing_positions.last_discarded_firing_position_temporary))
	{
		actor->firing_positions.last_discarded_firing_position_valid = FALSE;
	}

	return;
}

void actor_discard_firing_position(
	long actor_index,
	short firing_position_index,
	boolean temporary)
{
	if (firing_position_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);
		struct encounter_definition *encounter_definition;
		struct firing_position_definition *firing_position;

		actor->firing_positions.discarded_firing_positions[actor->firing_positions.next_discarded_firing_positions_entry].temporary = temporary;
		actor->firing_positions.discarded_firing_positions[actor->firing_positions.next_discarded_firing_positions_entry].index = firing_position_index;
		actor->firing_positions.next_discarded_firing_positions_entry = (actor->firing_positions.next_discarded_firing_positions_entry + 1) % 4;

		encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
		firing_position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, firing_position_index, struct firing_position_definition);

		actor->firing_positions.last_discarded_firing_position_temporary = temporary;
		actor->firing_positions.last_discarded_firing_position_valid = TRUE;
		actor->firing_positions.last_discarded_firing_position = firing_position->position;
	}

	return;
}

boolean actor_firing_position_discarded(
	long actor_index,
	short firing_position_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean discarded = FALSE;

	if (firing_position_index != NONE)
	{
		short index;

		for (index = 0; index < (short)NUMBEROF(actor->firing_positions.discarded_firing_positions); index++)
		{
			if (firing_position_index == actor->firing_positions.discarded_firing_positions[index].index)
			{
				discarded = TRUE;
				break;
			}
		}
	}

	return discarded;
}

/* ---------- private code */

static void pre_evaluator_global(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	short firing_position_count,
	struct firing_position *firing_positions)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct firing_position *firing_position = firing_positions;
	short index;

	for (index = 0; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			if (actor_firing_position_discarded(actor_index, firing_position->original_index))
			{
				if (firing_position_reject_debug(evaluation_context, firing_position))
				{
					firing_position->valid = FALSE;
					continue;
				}
			}

			if (evaluation_context->find_path_direction_from_actor)
			{
				real_vector3d danger_vector;

				match_assert(THIS_FILE, 186, (actor->danger_zone.danger_type > _actor_danger_zone_none) && actor->danger_zone.noticed_danger);

				vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);

				{
					real radius = actor->danger_zone.bounding_sphere_radius + 2.5f;

					if (distance_squared3d(&firing_position->definition->position, &actor->danger_zone.bounding_sphere_center) < radius * radius)
					{
						real distance_squared = point_to_line_distance_squared3d(&firing_position->definition->position, &actor->danger_zone.position, &danger_vector);
						real evaluation = 0.0f;

						if (distance_squared < actor->danger_zone.danger_radius * actor->danger_zone.danger_radius)
						{
							if (firing_position_reject_debug(evaluation_context, firing_position))
							{
								firing_position->valid = FALSE;
								continue;
							}
						}
						else if (distance_squared < (actor->danger_zone.danger_radius + 2.5f) * (actor->danger_zone.danger_radius + 2.5f))
						{
							evaluation = (square_root(distance_squared) - actor->danger_zone.danger_radius) * 8.0f;
						}
						else
						{
							evaluation = 20.0f;
						}
						firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 23);
					}
				}

				{
					real radius = actor->danger_zone.bounding_sphere_radius + 3.0f;

					if (distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.bounding_sphere_center) < radius * radius &&
						actor->danger_zone.current_distance_from_actor > actor->danger_zone.danger_radius &&
						point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &danger_vector) > actor->danger_zone.danger_radius * actor->danger_zone.danger_radius)
					{
						real_vector3d direction;

						scale_vector3d(&firing_position->path_direction_from_actor, 3.0f, &direction);
						if (magnitude_squared3d(&direction) > _real_epsilon)
						{
							real danger_radius = actor->danger_zone.danger_radius;

							if (vector_to_line_distance_squared3d(&actor->input.position.body_position, &direction, &actor->danger_zone.position, &danger_vector) < danger_radius * danger_radius)
							{
								if (firing_position_reject_debug(evaluation_context, firing_position))
								{
									firing_position->valid = FALSE;
									continue;
								}
							}
						}
					}
				}
			}

			if (TEST_FLAG(evaluation_context->preferred_groups, firing_position->definition->group_index))
			{
				firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation_context->preferred_weight, 24);
			}

			if (evaluation_context->avoid_point_count > 0)
			{
				real minimum_ratio = 1.0f;
				real evaluation;
				short point_index;

				for (point_index = 0; point_index < evaluation_context->avoid_point_count; point_index++)
				{
					struct firing_position_avoid_point *avoid_point = &evaluation_context->avoid_point[point_index];
					real ratio = distance_squared3d(&firing_position->definition->position, &avoid_point->point) / (avoid_point->radius * avoid_point->radius);

					if (ratio < minimum_ratio)
					{
						minimum_ratio = ratio;
					}
				}

				evaluation = 10.0f;
				if (minimum_ratio < 1.0f)
				{
					evaluation = square_root(minimum_ratio) * 10.0f;
				}
				firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 2);
			}
		}
	}

	if (evaluation_context->directional_driving && actor->input.vehicle_index != NONE)
	{
		struct object_datum *vehicle = (struct object_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
		real_point3d origin;

		object_get_origin(actor->input.vehicle_index, &origin);

		firing_position = firing_positions;
		for (index = 0; index < firing_position_count; index++, firing_position++)
		{
			if (firing_position->valid)
			{
				real_vector3d vector;
				real distance_squared;

				vector_from_points3d(&origin, &firing_position->definition->position, &vector);
				distance_squared = magnitude_squared3d(&vector);

				if (fabs(distance_squared) >= _real_epsilon && distance_squared < 900.0f)
				{
					real dot = dot_product3d(&vector, &vehicle->object.forward) / square_root(distance_squared);
					real evaluation;

					if (!evaluation_context->directional_driving_cannot_stop &&
						magnitude_squared3d(&vehicle->object.translational_velocity) > (1.0f / 12.0f) * (1.0f / 12.0f) &&
						distance_squared < 64.0f && dot < 0.70710677f)
					{
						if (firing_position_reject_debug(evaluation_context, firing_position))
						{
							firing_position->valid = FALSE;
							continue;
						}
					}

					evaluation = 15.0f;
					if (dot < 0.0f)
					{
						evaluation = 15.0f + dot * 15.0f;
					}
					else if (dot > 0.8660254f)
					{
						evaluation = 15.0f + (dot - 0.8660254f) * (15.0f / (1.0f - 0.8660254f));
					}
					firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 26);
				}
			}
		}
	}

	return;
}

static void pre_evaluator_pursuit(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	short firing_position_count,
	struct firing_position *firing_positions)
{
	struct firing_position *firing_position = firing_positions;
	short index;

	for (index = 0; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			real evaluation = 0.0f;
			real half_range = evaluation_context->maximum_allowable_range * 0.5f;

			if (firing_position->path_distance_from_actor < half_range)
			{
				evaluation = 5.0f;
			}
			else if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
			{
				evaluation = (evaluation_context->maximum_allowable_range - firing_position->path_distance_from_actor) / half_range * 5.0f;
			}
			firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 0);

			if (evaluation_context->has_target)
			{
				if (firing_position->path_distance_to_target < 20.0f)
				{
					firing_position_store_evaluation_debug(firing_position, evaluation_context, (20.0f - firing_position->path_distance_to_target) * 0.5f, 4);
				}

				if (evaluation_context->find_path_direction_from_target && evaluation_context->target_has_hint_vector)
				{
					real dot = dot_product3d(&firing_position->path_direction_from_target, &evaluation_context->target_hint_vector);
					real hint_evaluation;

					if (dot > 0.70710677f)
					{
						hint_evaluation = 10.0f;
					}
					else
					{
						hint_evaluation = MAX(0.0f, dot * 1.41421356f) * 10.0f;
					}
					firing_position_store_evaluation_debug(firing_position, evaluation_context, hint_evaluation, 3);
				}
			}
		}
	}

	return;
}

static void pre_evaluator_panic(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	short firing_position_count,
	struct firing_position *firing_positions)
{
	struct firing_position *firing_position = firing_positions;
	short index;

	for (index = 0; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			real evaluation = 0.0f;

			if (firing_position->path_distance_from_actor < 4.0f)
			{
				if (firing_position_reject_debug(evaluation_context, firing_position))
				{
					firing_position->valid = FALSE;
					continue;
				}
			}

			if (firing_position->path_distance_from_actor < 8.0f)
			{
				evaluation = (firing_position->path_distance_from_actor - 4.0f) * 2.0f;
			}
			else if (firing_position->path_distance_from_actor < evaluation_context->maximum_allowable_range)
			{
				evaluation = (evaluation_context->maximum_allowable_range - firing_position->path_distance_from_actor) * 8.0f / (evaluation_context->maximum_allowable_range - 8.0f);
			}
			firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 0);

			if (evaluation_context->has_target)
			{
				real distance_evaluation;

				if (firing_position->linear_distance_squared_to_target < 16.0f)
				{
					if (firing_position_reject_debug(evaluation_context, firing_position))
					{
						firing_position->valid = FALSE;
						continue;
					}
				}

				if (firing_position->linear_distance_squared_to_target < 16.0f)
				{
					distance_evaluation = 0.0f;
				}
				else if (firing_position->linear_distance_squared_to_target < 49.0f)
				{
					distance_evaluation = (square_root(firing_position->linear_distance_squared_to_target) - 4.0f) * (10.0f / 3.0f);
				}
				else
				{
					distance_evaluation = 10.0f;
				}
				firing_position_store_evaluation_debug(firing_position, evaluation_context, distance_evaluation, 9);

				if (firing_position->path_closest_approach_to_target < REAL_MAX &&
					evaluation_context->target_current_distance > 0.0f &&
					evaluation_context->target_current_distance < REAL_MAX)
				{
					real fraction = 1.0f - firing_position->path_closest_approach_to_target / (evaluation_context->target_current_distance * 0.8f);

					if (fraction > 0.5f)
					{
						if (firing_position_reject_debug(evaluation_context, firing_position))
						{
							firing_position->valid = FALSE;
							continue;
						}
					}

					firing_position_store_evaluation_debug(firing_position, evaluation_context, (1.0f - PIN(fraction, 0.0f, 1.0f)) * 8.0f, 10);
				}
			}
		}
	}

	return;
}

static void firing_position_compute_line_of_sight(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	struct actor_datum *actor = actor_get(actor_index);
	real_point3d position;

	match_assert(THIS_FILE, 828, evaluation_context->has_target);

	if (evaluation_context->evaluation_mode == _firing_position_evaluation_pursuit)
	{
		if (firing_position->path_distance_from_actor < 6.0f)
		{
			unit_estimate_position(actor->meta.unit_index, 1, &firing_position->definition->position, NULL, NULL, &position);
			firing_position->line_of_sight = ai_test_line_of_sight(&actor->input.position.head_position, actor->input.position.body_location.cluster_index, &position, firing_position->definition->cluster_index, 0, FALSE, NONE, actor->input.vehicle_index != NONE);
		}
		else
		{
			firing_position->line_of_sight = 4;
		}
	}
	else
	{
		real_vector3d facing_vector;
		short estimate_mode;
		real_vector3d const *facing = NULL;
		real_vector3d const *gun_offset = NULL;

		if (evaluation_context->evaluation_mode == _firing_position_evaluation_panic || evaluation_context->evaluation_mode == _firing_position_evaluation_cover)
		{
			estimate_mode = 2;
		}
		else if (evaluation_context->has_gun_offset_stand)
		{
			vector_from_points3d(&firing_position->definition->position, &evaluation_context->target_head_position, &facing_vector);
			gun_offset = &evaluation_context->gun_offset_stand;
			estimate_mode = 3;

			if (normalize2d((real_vector2d *)&facing_vector) > 0.0f)
			{
				facing_vector.k = 0.0f;
				facing = &facing_vector;
			}
			else
			{
				facing = &actor->input.facing_vector;
			}
		}
		else
		{
			estimate_mode = 1;
		}

		unit_estimate_position(actor->meta.unit_index, estimate_mode, &firing_position->definition->position, (real_vector3d *)facing, (real_vector3d *)gun_offset, &position);
		firing_position->line_of_sight = ai_test_line_of_sight(&position, firing_position->definition->cluster_index, &evaluation_context->target_line_of_sight_position, evaluation_context->target_cluster_index,
			evaluation_context->evaluation_mode > 0 && evaluation_context->evaluation_mode <= 3, TRUE, evaluation_context->target_vehicle_index, actor->input.vehicle_index != NONE);
	}

	return;
}

static boolean firing_position_forced_evaluation(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *firing_position)
{
	firing_position->evaluation = 0.0f;
	firing_position->pre_evaluation = 0.0f;
	firing_position->rejected = FALSE;
	firing_position->valid = TRUE;

	firing_position_pre_evaluate(actor_index, evaluation_context, 1, firing_position);

#ifdef DEBUG
	if (firing_position->valid)
	{
		evaluation_context->valid_position_count++;
	}
	if (!firing_position->rejected)
	{
		evaluation_context->nonrejected_position_count++;
	}
#endif

	if (firing_position->valid)
	{
		if (evaluation_context->has_target)
		{
			firing_position_compute_line_of_sight(actor_index, evaluation_context, firing_position);
		}
		firing_position->pre_evaluation = firing_position->evaluation;
		firing_position->valid = firing_position_post_evaluate(actor_index, evaluation_context, firing_position);
#ifdef DEBUG
		evaluation_context->post_evaluated_position_count++;
#endif
	}

	return firing_position->valid;
}

/* ---------- public code */

boolean actor_nearby_firing_positions(
	long actor_index,
	real_point3d *point,
	long test_surface_index,
	short group_selection)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);

	if (!actor->state.flying && test_surface_index != NONE)
	{
		struct collision_bsp *collision_bsp = global_collision_bsp_get();

		match_assert(THIS_FILE, 1434, (test_surface_index >= 0) && (test_surface_index < collision_bsp->surfaces.count));
	}

	if ((actor->state.flying || test_surface_index != NONE) && actor->meta.encounter_index != NONE)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
		dword allowed_groups = actor_get_firing_position_group(actor_index, 0, group_selection);
		struct path_input path_input;
		struct path_state path_state;
		short index;

		if (!actor->state.flying)
		{
			path_input_new(&path_input, actor_definition->moving.pathfinding_radius, TRUE, NONE);
			path_input_set_start(&path_input, point, test_surface_index);
			path_input_set_search_bounds(&path_input, 4.0f);
			path_state_new(&path_input, &path_state, NULL);
			path_state_find(&path_state);
		}

		for (index = 0; index < encounter_definition->firing_positions.count; index++)
		{
			struct firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, index, struct firing_position_definition);

			if (TEST_FLAG(allowed_groups, firing_position->group_index) && distance_squared3d(point, &firing_position->position) < 16.0f)
			{
				if (actor->state.flying)
				{
					if (path_3d_available(global_structure_bsp_get(), point, 0.0f, &firing_position->position, NULL, NULL))
					{
						return TRUE;
					}
				}
				else
				{
					real distance;

					path_state_estimated_distance(&path_state, &firing_position->position, firing_position->surface_index, &distance, NULL, NULL);
					if (distance < 4.0f)
					{
						return TRUE;
					}
				}
			}
		}
	}

	return FALSE;
}

short actor_select_firing_position(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *best_firing_position,
	long *current_owner,
	struct path_state *area_path_state,
	boolean *area_path_state_valid)
{
	struct actor_datum *actor = actor_get(actor_index);
	short result = NONE;
	real best_evaluation = 0.0f;
	boolean debug = FALSE;

#ifdef DEBUG
	if (actor->meta.encounter_index == ai_debug.selected_encounter_index &&
		(ai_debug.selected_actor_index == NONE || ai_debug.selected_actor_index == actor_index))
	{
		if (ai_debug.render_evaluations && evaluation_context->evaluation_mode != _firing_position_evaluation_pursuit)
		{
			debug = TRUE;
		}
		if (ai_debug.render_pursuit && evaluation_context->evaluation_mode == _firing_position_evaluation_pursuit)
		{
			debug = TRUE;
		}
	}
#endif

	if (actor->meta.encounter_index != NONE)
	{
		struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
		struct actor_variant_definition *variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
		short firing_position_count = 0;
		boolean expected_to_discard = FALSE;
		long owner_actor_indices[MAXIMUM_DEBUG_FIRING_POSITIONS];
		struct firing_position firing_positions[MAXIMUM_DEBUG_FIRING_POSITIONS];
		real_vector3d const *gun_offset;
		boolean friends_attacking;
		boolean warned;
		short index;

		match_assert(THIS_FILE, 1552, !actor->input.vehicle_passenger);

#ifdef DEBUG
		ai_profile.meters[_ai_meter_firing_position_selection].current_count++;
#endif

		encounter_build_firing_position_owner_actor_indices(actor->meta.encounter_index, owner_actor_indices);
		if (actor->firing_positions.current_position_index != NONE)
		{
			owner_actor_indices[actor->firing_positions.current_position_index] = NONE;
		}

		evaluation_context->maximum_allowable_range = actor->input.vehicle_driver_type == _actor_vehicle_driver_none ? 15.0f : 80.0f;
		if (evaluation_context->maximum_search_range == 0.0f)
		{
			evaluation_context->maximum_search_range = evaluation_context->maximum_allowable_range;
		}
		evaluation_context->find_path_distance_to_target = evaluation_context->evaluation_mode == _firing_position_evaluation_pursuit;
		evaluation_context->has_target = FALSE;

		if (evaluation_context->specific_target_enable)
		{
			evaluation_context->target_point = evaluation_context->specific_target_point;
			evaluation_context->target_pathfinding_point = evaluation_context->specific_target_point;
			evaluation_context->target_pathfinding_surface_index = evaluation_context->specific_target_surface_index;
			evaluation_context->target_cluster_index = evaluation_context->specific_target_cluster_index;
			evaluation_context->has_target = TRUE;
			evaluation_context->target_prop_index = NONE;
			evaluation_context->target_vehicle_index = NONE;
			evaluation_context->target_danger_radius = 0.0f;
			evaluation_context->target_current_distance = distance3d(&evaluation_context->target_point, &actor->input.position.body_position);
			unit_estimate_position(actor->meta.unit_index, 1, &evaluation_context->target_point, NULL, NULL, &evaluation_context->target_head_position);
			evaluation_context->target_line_of_sight_position = evaluation_context->target_head_position;
		}
		else
		{
			long prop_index;

			if (actor->state.action == _actor_action_flee && actor->state.action_data.flee.flee_prop_index != NONE)
			{
				prop_index = actor->state.action_data.flee.flee_prop_index;
			}
			else
			{
				prop_index = actor->target.target_prop_index;
			}

			if (prop_index != NONE)
			{
				struct prop_datum *prop = prop_get(prop_index);

				if (evaluation_context->find_path_distance_to_target && prop_acknowledged(prop))
				{
					actor_perception_find_prop_pathfinding_location(actor_index, prop_index);
				}

				evaluation_context->has_target = TRUE;
				evaluation_context->target_point = prop->body_position;
				evaluation_context->target_pathfinding_point = prop->pathfinding_point;
				evaluation_context->target_pathfinding_surface_index = prop->pathfinding_surface_index;
				evaluation_context->target_cluster_index = prop->body_location.cluster_index;
				evaluation_context->target_current_distance = prop->distance;
				evaluation_context->target_prop_index = prop_index;
				evaluation_context->target_head_position = prop->head_position;
				evaluation_context->target_vehicle_index = prop->vehicle_index;
				evaluation_context->target_danger_radius = prop->suicide_radius;

				if (evaluation_context->use_last_visible_target_position && prop->last_visible_time != NONE)
				{
					evaluation_context->target_line_of_sight_position = prop->last_visible_head_position;
				}
				else
				{
					evaluation_context->target_line_of_sight_position = prop->head_position;
				}

				if (prop_orphaned(prop))
				{
					evaluation_context->target_has_hint_vector = TRUE;
					evaluation_context->target_hint_vector = prop->orphan_hint_vector;
				}
			}
		}

		evaluation_context->target_line_of_sight_optional = evaluation_context->evaluation_mode == _firing_position_evaluation_guard ||
			evaluation_context->evaluation_mode == _firing_position_evaluation_avoid;

		gun_offset = &variant_definition->ranged_combat.gun_offset_stand;
		if (magnitude_squared3d(gun_offset) > _real_epsilon)
		{
			evaluation_context->has_gun_offset_stand = TRUE;
			evaluation_context->gun_offset_stand = *gun_offset;
		}
		else
		{
			gun_offset = &actor_definition->perception.gun_offset_stand;
			if (magnitude_squared3d(gun_offset) > _real_epsilon)
			{
				evaluation_context->has_gun_offset_stand = TRUE;
				evaluation_context->gun_offset_stand = *gun_offset;
			}
			else
			{
				evaluation_context->has_gun_offset_stand = FALSE;
			}
		}

		gun_offset = &variant_definition->ranged_combat.gun_offset_crouch;
		if (magnitude_squared3d(gun_offset) > _real_epsilon)
		{
			evaluation_context->has_gun_offset_crouch = TRUE;
			evaluation_context->gun_offset_crouch = *gun_offset;
		}
		else
		{
			gun_offset = &actor_definition->perception.gun_offset_crouch;
			if (magnitude_squared3d(gun_offset) > _real_epsilon)
			{
				evaluation_context->has_gun_offset_crouch = TRUE;
				evaluation_context->gun_offset_crouch = *gun_offset;
			}
			else
			{
				evaluation_context->has_gun_offset_crouch = FALSE;
			}
		}

		if (actor->danger_zone.danger_type > _actor_danger_zone_none && actor->danger_zone.noticed_danger &&
			actor->danger_zone.bounding_sphere_radius + 3.0f > actor->danger_zone.current_distance_from_actor)
		{
			evaluation_context->find_path_direction_from_actor = TRUE;
		}

		evaluation_context->flying = actor->state.flying;
		if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
		{
			evaluation_context->directional_driving = TRUE;
			evaluation_context->directional_driving_cannot_stop = TRUE;
		}

		evaluation_context->avoid_point_count = 0;
		if (actor->firing_positions.last_discarded_firing_position_valid)
		{
			evaluation_context->avoid_point[evaluation_context->avoid_point_count].point = actor->firing_positions.last_discarded_firing_position;
			evaluation_context->avoid_point[evaluation_context->avoid_point_count].radius = actor_definition->firing_position.old_avoidance_radius;
			evaluation_context->avoid_point_count++;
		}

		if (actor_definition->firing_position.friend_avoidance_radius > 0.0f &&
			(evaluation_context->evaluation_mode == _firing_position_evaluation_fight ||
			evaluation_context->evaluation_mode == _firing_position_evaluation_uncover ||
			evaluation_context->evaluation_mode == _firing_position_evaluation_avoid))
		{
			struct prop_iterator iterator;
			struct prop_datum *prop;

			prop_iterator_new(&iterator, actor_index);
			while (evaluation_context->avoid_point_count < MAXIMUM_FIRING_POSITION_AVOID_POINTS &&
				(prop = prop_iterator_next(&iterator)) != NULL)
			{
				if (prop_acknowledged(prop) && !prop->enemy && !prop->dead && !prop->player)
				{
					evaluation_context->avoid_point[evaluation_context->avoid_point_count].point = prop->body_position;
					evaluation_context->avoid_point[evaluation_context->avoid_point_count].radius = actor_definition->firing_position.friend_avoidance_radius;
					evaluation_context->avoid_point_count++;
				}
			}
		}

		evaluation_context->attack_vector_count = 0;
		evaluation_context->friend_attack_vector_count = 0;
		evaluation_context->dangerous_enemy_attack_vector_count = 0;

		friends_attacking = FALSE;
		if (TEST_FLAG(actor_definition->flags, 31) && actor->state.combat_status >= _actor_combat_status_definite && actor->situation.area_friends > 0)
		{
			friends_attacking = TRUE;
		}
		if (TEST_FLAG(actor_definition->flags2, 0) && actor->state.combat_status >= _actor_combat_status_definite)
		{
			friends_attacking = TRUE;
		}

		switch (evaluation_context->evaluation_mode)
		{
		case _firing_position_evaluation_fight:
		case _firing_position_evaluation_cover:
		case _firing_position_evaluation_uncover:
		case _firing_position_evaluation_avoid:
			if (friends_attacking)
			{
				struct prop_iterator iterator;
				struct prop_datum *prop;

				prop_iterator_new(&iterator, actor_index);
				while (evaluation_context->attack_vector_count < MAXIMUM_FIRING_POSITION_ATTACK_VECTORS &&
					(prop = prop_iterator_next(&iterator)) != NULL)
				{
					if (prop_acknowledged(prop) && !prop->dead)
					{
						real_vector3d attack_vector;

						if (!prop->enemy && (prop->player || prop->vehicle_index == NONE) &&
							actor_perception_friend_prop_is_attacking(actor_index, iterator.index, &attack_vector))
						{
							evaluation_context->attack_vectors[evaluation_context->attack_vector_count].type = prop->player ? _firing_position_attack_vector_player : _firing_position_attack_vector_friend;
							evaluation_context->attack_vectors[evaluation_context->attack_vector_count].point = prop->body_position;
							evaluation_context->attack_vectors[evaluation_context->attack_vector_count].vector = attack_vector;
							evaluation_context->attack_vector_count++;
							evaluation_context->friend_attack_vector_count++;
						}

						if (prop->enemy)
						{
							boolean always = TEST_FLAG(actor_definition->flags2, 0);

							if ((prop->unopposable_enemy && (prop->player || prop->shooting)) || always)
							{
								long unit_index = prop->vehicle_index != NONE ? prop->vehicle_index : prop->unit_index;

								evaluation_context->attack_vectors[evaluation_context->attack_vector_count].type = _firing_position_attack_vector_enemy;
								evaluation_context->attack_vectors[evaluation_context->attack_vector_count].point = prop->body_position;
								unit_get_aiming_vector(unit_index, &evaluation_context->attack_vectors[evaluation_context->attack_vector_count].vector);
								evaluation_context->attack_vector_count++;
								evaluation_context->dangerous_enemy_attack_vector_count++;
							}
						}
					}
				}
			}
			break;
		}

#ifdef DEBUG
		evaluation_context->encounter_position_count =
			evaluation_context->considered_position_count =
			evaluation_context->valid_position_count =
			evaluation_context->nonrejected_position_count =
			evaluation_context->post_evaluated_position_count =
			evaluation_context->skipped_position_count = 0;

		if (debug)
		{
			ai_debug.firing_position_context_valid = TRUE;
			ai_debug.firing_position_context = *evaluation_context;
		}
#endif

		match_assert(THIS_FILE, 1830, area_path_state_valid);
		*area_path_state_valid = FALSE;

		warned = FALSE;
		for (index = 0; index < encounter_definition->firing_positions.count; index++)
		{
			struct firing_position_definition *firing_position_definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, index, struct firing_position_definition);

#ifdef DEBUG
			if (debug)
			{
				ai_debug.firing_positions[index].evaluated = FALSE;
			}
#endif

			if (TEST_FLAG(evaluation_context->allowed_position_mask, firing_position_definition->group_index))
			{
#ifdef DEBUG
				if (actor->meta.encounter_index == ai_debug.selected_encounter_index)
				{
					ai_debug.firing_positions[index].pursuit_position = evaluation_context->evaluation_mode == _firing_position_evaluation_pursuit;
				}
#endif

				if ((evaluation_context->flying || firing_position_definition->surface_index != NONE) &&
					(evaluation_context->evaluation_mode != _firing_position_evaluation_pursuit ||
					actor_nearby_firing_positions(actor_index, &firing_position_definition->position, firing_position_definition->surface_index, 1)))
				{
					long owner_actor_index = owner_actor_indices[index];

					if (owner_actor_index != NONE)
					{
						struct actor_datum *owner;
						real owner_distance;
						real distance;

						if (evaluation_context->evaluation_mode == _firing_position_evaluation_guard &&
							evaluation_context->avoid_point_count < MAXIMUM_FIRING_POSITION_AVOID_POINTS)
						{
							evaluation_context->avoid_point[evaluation_context->avoid_point_count].point = firing_position_definition->position;
							evaluation_context->avoid_point[evaluation_context->avoid_point_count].radius = 4.0f;
							evaluation_context->avoid_point_count++;
						}

						owner = actor_get(owner_actor_index);
						owner_distance = distance3d(&firing_position_definition->position, &owner->input.position.body_position);
						distance = distance3d(&firing_position_definition->position, &actor->input.position.body_position);
						if (owner_distance < 1.0f || owner_distance < distance + distance)
						{
							continue;
						}
					}

					if (firing_position_count < MAXIMUM_DEBUG_FIRING_POSITIONS)
					{
						struct firing_position *firing_position = &firing_positions[firing_position_count];

						firing_position->original_index = index;
						firing_position->definition = firing_position_definition;
						firing_position->line_of_sight = 0;
						firing_position->path_distance_from_actor = REAL_MAX;
						firing_position->path_direction_from_actor = *global_zero_vector3d;
						firing_position->path_distance_to_target = REAL_MAX;
						firing_position->path_closest_approach_to_target = REAL_MAX;
						firing_position->path_direction_from_target = *global_zero_vector3d;
						firing_position->linear_distance_squared_to_target = 0.0f;
						firing_position->pre_evaluation = 0.0f;
						firing_position->evaluation = 0.0f;
						firing_position->valid = TRUE;
						firing_position->rejected = FALSE;
						firing_position_count++;
					}
					else if (!warned)
					{
						error(2, "encounter %s has too many firing positions (%d > %d)", encounter_definition->name, encounter_definition->firing_positions.count, MAXIMUM_DEBUG_FIRING_POSITIONS);
						warned = TRUE;
					}
				}
			}
		}

#ifdef DEBUG
		evaluation_context->encounter_position_count = (short)encounter_definition->firing_positions.count;
		evaluation_context->considered_position_count = firing_position_count;
#endif

		if (firing_position_count == 0)
		{
			actor_clear_discarded_firing_positions(actor_index, FALSE);
		}
		else
		{
			if (evaluation_context->has_target && evaluation_context->find_path_distance_to_target)
			{
				if (evaluation_context->flying)
				{
					struct structure_bsp *structure_bsp = global_structure_bsp_get();

					for (index = 0; index < firing_position_count; index++)
					{
						struct firing_position *firing_position = &firing_positions[index];
						real_vector3d vector;

						vector_from_points3d(&evaluation_context->target_point, &firing_position->definition->position, &vector);
						if (magnitude_squared3d(&vector) < 400.0f &&
							path_3d_available(structure_bsp, &evaluation_context->target_point, 0.0f, &firing_position->definition->position, NULL, NULL))
						{
							firing_position->path_distance_to_target = normalize3d(&vector);
							if (evaluation_context->find_path_direction_from_target)
							{
								firing_position->path_direction_from_target = vector;
							}
						}
					}
				}
				else if (evaluation_context->target_pathfinding_surface_index != NONE)
				{
					struct path_input path_input;
					struct path_state path_state;

					path_input_new(&path_input, actor_definition->moving.pathfinding_radius, actor->emotions.ignorant_of_broken_surfaces, NONE);
					path_input_set_start(&path_input, &evaluation_context->target_pathfinding_point, evaluation_context->target_pathfinding_surface_index);
					path_input_set_search_bounds(&path_input, 20.0f);
					path_state_new(&path_input, &path_state, NULL);
					path_state_find(&path_state);

					for (index = 0; index < firing_position_count; index++)
					{
						struct firing_position *firing_position = &firing_positions[index];

						path_state_estimated_distance(&path_state, &firing_position->definition->position, firing_position->definition->surface_index,
							&firing_position->path_distance_to_target, NULL,
							evaluation_context->find_path_direction_from_target ? &firing_position->path_direction_from_target : NULL);
					}
				}
			}

			if (!evaluation_context->flying)
			{
				struct path_input path_input;

				actor_path_input_new(actor_index, &path_input);
				path_input_set_search_bounds(&path_input, evaluation_context->maximum_search_range);

				if (evaluation_context->attractor_enable && evaluation_context->has_target)
				{
					long object_index = NONE;

					if (evaluation_context->target_prop_index != NONE)
					{
						object_index = prop_get(evaluation_context->target_prop_index)->unit_index;
					}
					path_input_set_attractor(&path_input, &evaluation_context->target_point, evaluation_context->attractor_radius, object_index, evaluation_context->attractor_weight);
				}
				else if (actor->danger_zone.danger_type > _actor_danger_zone_none && !TEST_FLAG(actor_definition->flags2, 4))
				{
					path_input_set_attractor(&path_input, &actor->danger_zone.position, actor->danger_zone.danger_radius, actor->danger_zone.object_index, 10.0f);
				}

				path_state_new(&path_input, area_path_state, ai_debug_get_path_storage(actor_index));
				if (path_state_find(area_path_state))
				{
					*area_path_state_valid = TRUE;
				}
			}

			for (index = 0; index < firing_position_count; index++)
			{
				struct firing_position *firing_position = &firing_positions[index];
				real_vector3d vector;

				if (evaluation_context->has_target)
				{
					firing_position->linear_distance_squared_to_target = distance_squared3d(&firing_position->definition->position, &evaluation_context->target_point);
				}

				vector_from_points3d(&actor->input.position.body_position, &firing_position->definition->position, &vector);
				if (magnitude_squared3d(&vector) < evaluation_context->maximum_search_range * evaluation_context->maximum_search_range)
				{
					if (evaluation_context->flying)
					{
						firing_position->path_closest_approach_to_target = square_root(point_to_line_distance_squared3d(&evaluation_context->target_point, &actor->input.position.body_position, &vector));
						firing_position->path_distance_from_actor = normalize3d(&vector);
						if (evaluation_context->find_path_direction_from_actor)
						{
							firing_position->path_direction_from_actor = vector;
						}
					}
					else
					{
						path_state_estimated_distance(area_path_state, &firing_position->definition->position, firing_position->definition->surface_index,
							&firing_position->path_distance_from_actor, &firing_position->path_closest_approach_to_target,
							evaluation_context->find_path_direction_from_actor ? &firing_position->path_direction_from_actor : NULL);
					}
				}

				if (firing_position->path_distance_from_actor < evaluation_context->maximum_search_range)
				{
					expected_to_discard = TRUE;
				}
				else
				{
					firing_position->valid = FALSE;
				}
			}

			if (evaluation_context->allow_outside_range && !expected_to_discard)
			{
				struct firing_position *firing_position;

				match_assert(THIS_FILE, 2108, firing_position_count > 0);
				result = seed_random_range(get_global_random_seed_address(), 0, firing_position_count);
				*area_path_state_valid = FALSE;
				actor_clear_discarded_firing_positions(actor_index, FALSE);

				firing_position = &firing_positions[result];
				if (!firing_position_forced_evaluation(actor_index, evaluation_context, firing_position))
				{
					result = NONE;
				}
#ifdef DEBUG
				if (debug)
				{
					ai_debug.firing_positions[firing_position->original_index].evaluated = TRUE;
					ai_debug.firing_positions[firing_position->original_index].last_evaluation = *firing_position;
				}
#endif
			}
			else
			{
				long sort_indices[MAXIMUM_DEBUG_FIRING_POSITIONS];

				expected_to_discard = FALSE;
				firing_position_pre_evaluate(actor_index, evaluation_context, firing_position_count, firing_positions);

				for (index = 0; index < firing_position_count; index++)
				{
					sort_indices[index] = index;
				}

				global_temporary_sort_firing_position_count = firing_position_count;
				global_temporary_sort_firing_position_array = firing_positions;
				qsort_4byte(sort_indices, firing_position_count, firing_position_compare);

				evaluation_context->post_evaluation_bounded = firing_positions_get_post_evaluation_bound(actor_index, evaluation_context);

				for (index = 0; index < firing_position_count; index++)
				{
					short sorted_index = (short)sort_indices[index];
					struct firing_position *firing_position = &firing_positions[sorted_index];

#ifdef DEBUG
					if (firing_position->valid)
					{
						evaluation_context->valid_position_count++;
					}
					if (!firing_position->rejected)
					{
						evaluation_context->nonrejected_position_count++;
					}
#endif

					if (!firing_position->valid ||
						(evaluation_context->post_evaluation_bounded && firing_position->evaluation + evaluation_context->post_evaluation_bound <= best_evaluation))
					{
						if (!AI_BEHAVIOR(evaluate_all_positions))
						{
							break;
						}
						expected_to_discard = TRUE;
					}

					if (firing_position->valid)
					{
						if (evaluation_context->has_target)
						{
							firing_position_compute_line_of_sight(actor_index, evaluation_context, firing_position);
						}
#ifdef DEBUG
						evaluation_context->post_evaluated_position_count++;
#endif
						firing_position->pre_evaluation = firing_position->evaluation;
						if (firing_position_post_evaluate(actor_index, evaluation_context, firing_position) &&
							firing_position->evaluation > best_evaluation)
						{
							match_assert(THIS_FILE, 2243, !expected_to_discard);
							result = sorted_index;
							best_evaluation = firing_position->evaluation;
						}
					}
				}

#ifdef DEBUG
				for (; index < firing_position_count; index++)
				{
					if (firing_positions[sort_indices[index]].valid)
					{
						evaluation_context->valid_position_count++;
						evaluation_context->skipped_position_count++;
					}
				}

				if (debug)
				{
					for (index = 0; index < firing_position_count; index++)
					{
						struct firing_position *firing_position = &firing_positions[index];

						ai_debug.firing_positions[firing_position->original_index].evaluated = TRUE;
						ai_debug.firing_positions[firing_position->original_index].last_evaluation = *firing_position;
					}
				}

				if (ai_debug.print_evaluation_statistics)
				{
					char const *evaluation_mode_names[] =
					{
						"fight",
						"panic",
						"cover",
						"uncover",
						"guard",
						"pursue"
					};

					error(2, "fp-eval %s: encounter %3d consider %3d valid %3d nonrejected %3d post-eval %3d skipped %3d",
						evaluation_mode_names[evaluation_context->evaluation_mode],
						evaluation_context->encounter_position_count,
						evaluation_context->considered_position_count,
						evaluation_context->valid_position_count,
						evaluation_context->nonrejected_position_count,
						evaluation_context->post_evaluated_position_count,
						evaluation_context->skipped_position_count);
				}
#endif
			}

			if (result != NONE)
			{
				if (best_firing_position)
				{
					*best_firing_position = firing_positions[result];
				}
				if (current_owner)
				{
					*current_owner = owner_actor_indices[firing_positions[result].original_index];
				}
			}
		}
	}

	return result;
}

short actor_active_select_firing_position(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	struct firing_position *best_firing_position,
	long *current_owner,
	struct path_state *area_path_state,
	boolean *area_path_state_valid)
{
	struct actor_datum *actor = actor_get(actor_index);
	short result = NONE;

	if (actor->meta.encounter_index != NONE)
	{
		dword currently_allowed_groups = actor_get_firing_position_group(actor_index, evaluation_context->evaluation_mode, 0);
		dword total_groups = actor_get_firing_position_group(actor_index, evaluation_context->evaluation_mode, 2) |
			actor_get_firing_position_group(actor_index, evaluation_context->evaluation_mode, 1);

		if (total_groups > currently_allowed_groups)
		{
			evaluation_context->preferred_groups = currently_allowed_groups;
			evaluation_context->preferred_weight = 8.0f;
			match_assert(THIS_FILE, 2311, (total_groups & currently_allowed_groups) == currently_allowed_groups);
			evaluation_context->allowed_position_mask = total_groups;
		}
		else
		{
			evaluation_context->allowed_position_mask = currently_allowed_groups;
		}

		evaluation_context->allow_outside_range = !(actor->firing_positions.current_position_index != NONE &&
			actor->firing_positions.current_position_found_outside_range);
		evaluation_context->allow_rejected_positions = TRUE;

		result = actor_select_firing_position(actor_index, evaluation_context, best_firing_position, current_owner, area_path_state, area_path_state_valid);
		if (result != NONE)
		{
			if (!TEST_FLAG(currently_allowed_groups, best_firing_position->definition->group_index))
			{
				struct actor_datum *current_actor = actor_get(actor_index);

				current_actor->state.searching = !current_actor->state.searching;
			}
		}
		else if (actor->firing_positions.current_position_index != NONE &&
			actor->firing_positions.current_position_found_outside_range)
		{
			struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);

			result = actor->firing_positions.current_position_index;
			best_firing_position->definition = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, result, struct firing_position_definition);
			best_firing_position->original_index = result;
			best_firing_position->line_of_sight = 0;
			best_firing_position->path_distance_from_actor = REAL_MAX;
			best_firing_position->path_distance_to_target = REAL_MAX;
			best_firing_position->path_closest_approach_to_target = REAL_MAX;
			best_firing_position->path_direction_from_target = *global_zero_vector3d;
			best_firing_position->path_direction_from_actor = *global_zero_vector3d;
			if (evaluation_context->has_target)
			{
				best_firing_position->linear_distance_squared_to_target = distance_squared3d(&evaluation_context->target_point, &best_firing_position->definition->position);
			}
			else
			{
				best_firing_position->linear_distance_squared_to_target = 0.0f;
			}

			if (!firing_position_forced_evaluation(actor_index, evaluation_context, best_firing_position))
			{
				result = NONE;
				actor->firing_positions.current_position_index = NONE;
			}
			*current_owner = NONE;
			*area_path_state_valid = FALSE;
		}
	}

	return result;
}

short actor_change_firing_position(
	long actor_index,
	short firing_position_index,
	struct firing_position *firing_position,
	long previous_owner,
	struct path_state *path_state,
	boolean path_state_valid)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (firing_position_index == NONE)
	{
		actor_move_halt(actor_index);
	}
	else
	{
		match_assert(THIS_FILE, 2427, actor->meta.encounter_index != NONE);

		if (actor->firing_positions.current_position_index != NONE &&
			actor->firing_positions.current_position_index != firing_position_index)
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, TRUE);
		}

		if (previous_owner != NONE)
		{
			struct actor_datum *owner = actor_get(previous_owner);

			match_assert(THIS_FILE, 2440, actor_index != previous_owner);
			actor_move_halt(previous_owner);
			owner->firing_positions.current_position_index = NONE;
		}

		if (actor->firing_positions.current_position_index != firing_position_index)
		{
			actor->firing_positions.current_position_index = firing_position_index;
			actor->firing_positions.current_position_found_outside_range = !path_state_valid;
			actor->firing_positions.moved_away_from_firing_position = FALSE;
			if (!actor_move_to_firing_position(actor_index, firing_position_index, path_state_valid ? path_state : NULL))
			{
				actor->firing_positions.current_position_index = NONE;
			}
		}

		if (actor->meta.encounter_index != NONE)
		{
			encounter_verify_firing_position_owner_actor_indices(actor->meta.encounter_index);
		}
	}

	return actor->firing_positions.current_position_index;
}

/* ---------- private code */

static void pre_evaluator_attack(
	long actor_index,
	struct firing_position_evaluation_context *evaluation_context,
	short firing_position_count,
	struct firing_position *firing_positions)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *variant_definition = actor_combat_get_firing_variant_definition(actor_index);
	struct firing_position *firing_position = firing_positions;
	short index;

	for (index = 0; index < firing_position_count; index++, firing_position++)
	{
		if (firing_position->valid)
		{
			if (evaluation_context->has_target)
			{
				real distance = square_root(firing_position->linear_distance_squared_to_target);

				if (variant_definition->ranged_combat.maximum_firing_range > 0.0f)
				{
					real maximum_range = variant_definition->ranged_combat.maximum_firing_range * 0.8f;
					real range_evaluation;

					if (distance < maximum_range)
					{
						range_evaluation = 10.0f;
					}
					else
					{
						range_evaluation = maximum_range / distance * 10.0f;
					}
					firing_position_store_evaluation_debug(firing_position, evaluation_context, range_evaluation, 12);
				}

				if (variant_definition->ranged_combat.combat_range_upper_bound > 0.0f &&
					distance < variant_definition->ranged_combat.combat_range_upper_bound)
				{
					real lower_bound;
					real upper_bound;
					real difference;
					real evaluation;
					struct weapon_definition *weapon_definition;

					if (actor->emotions.berserk)
					{
						lower_bound = variant_definition->ranged_combat.berserk_firing_range_lower_bound;
						upper_bound = variant_definition->ranged_combat.berserk_firing_range_upper_bound;
					}
					else
					{
						lower_bound = variant_definition->ranged_combat.combat_range_lower_bound;
						upper_bound = variant_definition->ranged_combat.combat_range_upper_bound;
					}
					lower_bound = MAX(lower_bound, evaluation_context->target_danger_radius);

					weapon_definition = actor_get_weapon_definition(actor_index);
					if (weapon_definition && weapon_definition->weapon.ai_minimum_target_range > 0.0f)
					{
						lower_bound = MAX(lower_bound, weapon_definition->weapon.ai_minimum_target_range);
					}

					difference = upper_bound - distance;
					if (lower_bound > 0.0f)
					{
						difference = MIN(difference, distance - lower_bound);
					}

					evaluation = 0.0f;
					if (difference > 2.0f)
					{
						evaluation = 20.0f;
					}
					else if (difference > 0.0f)
					{
						evaluation = difference * 0.5f * 20.0f;
					}
					firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 13);
				}
			}

			if (evaluation_context->dangerous_enemy_attack_vector_count > 0)
			{
				real minimum_distance_squared = REAL_MAX;
				real evaluation;
				short vector_index;

				for (vector_index = 0; vector_index < evaluation_context->attack_vector_count; vector_index++)
				{
					struct firing_position_attack_vector *attack_vector = &evaluation_context->attack_vectors[vector_index];

					if (attack_vector->type == _firing_position_attack_vector_enemy)
					{
						real_vector3d delta;
						real projection;

						match_assert_valid_real_normal3d(THIS_FILE, 657, &evaluation_context->attack_vectors[vector_index].vector);

						vector_from_points3d(&attack_vector->point, &firing_position->definition->position, &delta);
						projection = dot_product3d(&delta, &attack_vector->vector);
						if (projection > 0.0f)
						{
							real_vector3d perpendicular;
							real distance_squared;

							point_from_line3d((real_point3d *)&delta, &attack_vector->vector, -projection, (real_point3d *)&perpendicular);
							distance_squared = magnitude_squared3d(&perpendicular);
							if (distance_squared < minimum_distance_squared)
							{
								minimum_distance_squared = distance_squared;
							}
						}
					}
				}

				evaluation = 6.0f;
				if (minimum_distance_squared < 12.25f)
				{
					evaluation = square_root(minimum_distance_squared) * 0.25f;
				}
				firing_position_store_evaluation_debug(firing_position, evaluation_context, evaluation, 16);
			}
		}
	}

	return;
}
