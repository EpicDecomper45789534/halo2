/*
ACTION_FIGHT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/vehicles.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_definitions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/path.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_fight.c"

/* ---------- code */

boolean action_fight_setup(
	long actor_index,
	struct fight_state_data *state_data)
{
	match_assert(THIS_FILE, 29, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	return TRUE;
}

void action_fight_begin(
	long actor_index)
{
}

void action_fight_end(
	long actor_index)
{
}

void action_fight_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->state.action_data.fight.firing_position_timer > 0 && actor->control.path.at_destination)
	{
		if (--actor->state.action_data.fight.firing_position_timer == 0)
		{
			short firing_position_index = actor->firing_positions.current_position_index;

			if (firing_position_index != NONE && !actor->firing_positions.current_position_found_outside_range)
			{
				actor_discard_firing_position(actor_index, firing_position_index, FALSE);
			}
		}
	}
}

void action_fight_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->orders.look.primary_priority = 5;
	actor->orders.look.primary_direction.type = 2;
	actor->orders.look.idle_look_type = 4;

	actor->orders.move.stationary_crouch = actor->emotions.defensive_crouch;
	actor->orders.move.moving_crouch = FALSE;
	actor->orders.move.panicked = FALSE;
	actor->orders.move.dive_into_cover = FALSE;
	actor->orders.move.emerge_from_cover = FALSE;

	if (actor->input.vehicle_driver_type != 4 && actor->state.combat_status >= 5)
	{
		actor->orders.combat.shoot_at_target = TRUE;
		actor->orders.look.primary_priority = 7;
	}
}

boolean action_fight_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 54, !actor->meta.swarm);

	if (actor->meta.timeslice)
	{
		struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
		struct actor_variant_definition *variant_definition = actor_combat_get_firing_variant_definition(actor_index);

		if (!actor->input.vehicle_passenger)
		{
			if (actor->emotions.defensive_crouch &&
				(actor_definition->flags & FLAG(5)) &&
				(actor_find_pathfinding_location(actor_index),
				actor_nearby_firing_positions(actor_index, &actor->input.pathfinding_point, actor->input.pathfinding_surface_index, 0)))
			{
				boolean at_firing_position = FALSE;
				boolean stop = FALSE;

				if (actor->meta.encounter_index != NONE && actor->firing_positions.current_position_index != NONE)
				{
					struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
					struct firing_position_definition *position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, actor->firing_positions.current_position_index, struct firing_position_definition);
					real tolerance = actor_destination_tolerance(actor_index);

					if (distance_squared3d(&actor->input.position.body_position, &position->position) < tolerance * tolerance)
					{
						at_firing_position = TRUE;
					}
				}

				if (actor->control.moving && !actor->situation.cumulative_threats[5])
				{
					if (actor->target.target_prop_index != NONE && prop_get(actor->target.target_prop_index)->distance < variant_definition->ranged_combat.combat_range_upper_bound)
					{
						stop = TRUE;
					}
				}
				else if (!at_firing_position)
				{
					stop = TRUE;
				}

				if (stop)
				{
					actor->firing_positions.current_position_index = NONE;
					actor_move_halt(actor_index);
				}
			}
			else
			{
				struct firing_position_evaluation_context evaluation_context;
				struct firing_position best_firing_position;
				long current_owner;
				struct path_state area_path_state;
				boolean area_path_state_valid;
				short previous_position_index = actor->firing_positions.current_position_index;
				short firing_position_index;

				csmemset(&evaluation_context, 0, sizeof(evaluation_context));
				evaluation_context.evaluation_mode = 0;

				firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, &best_firing_position, &current_owner, &area_path_state, &area_path_state_valid);
				firing_position_index = actor_change_firing_position(actor_index, firing_position_index, &best_firing_position, current_owner, &area_path_state, area_path_state_valid);
				if (firing_position_index == NONE)
				{
					actor->state.action_data.fight.firing_position_timer = 0;
				}
				else if (firing_position_index != previous_position_index)
				{
					real upper_bound = actor_definition->firing_position.combat_position_time_upper_bound;
					real lower_bound = actor_definition->firing_position.combat_position_time_lower_bound;
					real time = real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);

					if (actor->input.vehicle_driver_type > 0)
					{
						struct object_datum *vehicle = (struct object_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
						struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

						if (vehicle_definition->vehicle.ai_movement_max_time > 0.0f && time > vehicle_definition->vehicle.ai_movement_max_time)
						{
							time = vehicle_definition->vehicle.ai_movement_max_time;
						}
					}

					actor->state.action_data.fight.firing_position_timer = (short)(time * 30.0f);
				}
			}
		}

		if (actor->target.target_type >= 7)
		{
			struct prop_datum *prop = prop_get(actor->target.target_prop_index);
			boolean unreachable = TRUE;

			if (actor_has_ranged_weapon(actor_index))
			{
				if (prop->distance < actor->control.weapon_maximum_range)
				{
					unreachable = FALSE;
				}
				else if (actor->meta.encounter_index != NONE && actor->firing_positions.current_position_index != NONE)
				{
					struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
					struct firing_position_definition *position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, actor->firing_positions.current_position_index, struct firing_position_definition);
					real tolerance = actor_destination_tolerance(actor_index);

					if (distance_squared3d(&actor->input.position.body_position, &position->position) > tolerance * tolerance)
					{
						real range = actor->control.weapon_maximum_range;

						if (distance_squared3d(&position->position, &prop->body_position) < range * range)
						{
							unreachable = FALSE;
						}
					}
				}
			}

			actor_perception_unreachable(actor_index, actor->target.target_prop_index, unreachable);
		}
	}

	return FALSE;
}
