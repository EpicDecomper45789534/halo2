/*
ACTION_SEARCH.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/encounters.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_search.c"

/* ---------- code */

boolean action_search_setup_target(
	long actor_index,
	boolean charging,
	struct search_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 33, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	if (!actor->input.vehicle_passenger)
	{
		state_data->pursuit_location.type = 0;
		state_data->charging = charging;
		actor->state.searching = TRUE;
		result = TRUE;
	}

	return result;
}

boolean action_search_setup_pursuit(
	long actor_index,
	short firing_position_index,
	boolean tenacious,
	struct search_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 56, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	if (!actor->input.vehicle_passenger && !actor->meta.swarm && actor->meta.encounter_index != NONE && firing_position_index != NONE)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
		struct firing_position_definition *position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, firing_position_index, struct firing_position_definition);

		state_data->tenacious = tenacious;
		state_data->pursuit_location.firing_position_index = firing_position_index;
		state_data->pursuit_location.type = 1;
		state_data->pursuit_location.position = position->position;
		state_data->pursuit_location.surface_index = position->surface_index;
		state_data->pursuit_location.cluster_index = position->cluster_index;
		actor->state.searching = TRUE;
		result = TRUE;
	}

	return result;
}

boolean action_search_setup_undirected(
	long actor_index,
	boolean sneaking,
	struct search_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 87, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	if (actor->meta.swarm)
	{
		state_data->pursuit_location.type = 2;
		actor->state.searching = TRUE;
		result = TRUE;
	}

	return result;
}

void action_search_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct search_state_data *state_data = &actor->state.action_data.search;

	if (!state_data->search_done)
	{
		struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);

		if (actor_definition->defensive.defensive_crouch_type == 4)
		{
			state_data->sneaking = TRUE;
		}
		else
		{
			state_data->sneaking = FALSE;

			if ((actor_definition->flags & FLAG(1)) &&
				state_data->pursuit_location.type == 0 &&
				actor->target.target_type == 5 &&
				prop_get(actor->target.target_prop_index)->quantized_distance <= 2)
			{
				state_data->sneaking = TRUE;
			}
		}

		if (state_data->at_destination)
		{
			if (state_data->search_remaining_time > 0)
			{
				state_data->search_remaining_time--;
			}

			if (state_data->search_remaining_time == 0)
			{
				state_data->search_done = TRUE;
			}

			if (actor->meta.unit_index != NONE)
			{
				if (state_data->pursuit_location.type == 0)
				{
					if (!actor->firing_positions.pursuit_communicated_lost_contact &&
						(state_data->search_done || state_data->search_remaining_time + 90 < state_data->search_desired_time))
					{
						ai_communication_event(13, actor->meta.unit_index, actor_target_unit_index(actor_index), NONE, NONE, NONE, NULL);
						actor->firing_positions.pursuit_communicated_lost_contact = TRUE;
					}
				}
				else if (state_data->search_remaining_time == 0)
				{
					ai_communication_event(18, actor->meta.unit_index, actor_target_unit_index(actor_index), NONE, NONE, NONE, NULL);
				}
			}
		}
		else if (!actor->control.moving && !actor->meta.swarm)
		{
			if (++state_data->search_failure_timer > 120)
			{
				state_data->search_failed = TRUE;
				state_data->search_done = TRUE;
			}
		}
	}
}

void action_search_flush_position_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct search_state_data *state_data = &actor->state.action_data.search;

	if (state_data->pursuit_location.type == 1)
	{
		state_data->pursuit_location.firing_position_index = NONE;
		state_data->search_done = TRUE;
	}
}

void action_search_flush_structure_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct search_state_data *state_data = &actor->state.action_data.search;

	state_data->pursuit_location.cluster_index = NONE;
	state_data->pursuit_location.surface_index = NONE;
}

void action_search_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct search_state_data *state_data = &actor->state.action_data.search;

	if (actor->control.moving)
	{
		actor->orders.look.primary_priority = 3;
		actor->orders.look.primary_direction.type = 0;
	}
	else
	{
		long look_time = state_data->search_desired_time / 3;

		look_time = MAX(look_time, 90);

		if (state_data->search_desired_time - state_data->search_remaining_time >= look_time)
		{
			actor->orders.look.primary_priority = 1;
		}
		else if (state_data->pursuit_location.type == 0)
		{
			actor->orders.look.primary_priority = 3;
			actor->orders.look.primary_direction.type = 2;
		}
		else if (state_data->pursuit_location.type == 1)
		{
			actor->orders.look.primary_priority = 3;
			actor->orders.look.primary_direction.type = 3;
			actor->orders.look.primary_direction.point = state_data->pursuit_location.position;
		}
		else
		{
			actor->orders.look.primary_priority = 1;
		}
	}

	actor->orders.look.idle_look_type = 3;

	if (state_data->pursuit_location.type == 0)
	{
		if (actor_definition->flags & FLAG(4))
		{
			actor->orders.combat.shoot_at_target = actor->target.target_type >= 5;
		}
		else
		{
			actor->orders.combat.shoot_at_target = actor->target.target_type >= 6;
		}
	}

	actor->orders.move.stationary_crouch = state_data->sneaking;
	actor->orders.move.moving_crouch = state_data->sneaking;
	actor->orders.move.panicked = FALSE;
	actor->orders.move.dive_into_cover = FALSE;
	actor->orders.move.emerge_from_cover = TRUE;
}

void action_search_begin(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct search_state_data *state_data = &actor->state.action_data.search;
	real time;
	long ticks;

	if (state_data->pursuit_location.type == 0)
	{
		real upper_bound = actor_definition->pursuit.target_location_time_upper_bound;
		real lower_bound = actor_definition->pursuit.target_location_time_lower_bound;

		time = real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);
	}
	else
	{
		real upper_bound = actor_definition->pursuit.pursuit_position_time_upper_bound;
		real lower_bound = actor_definition->pursuit.pursuit_position_time_lower_bound;

		time = real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);
	}

	ticks = (long)(time * TICKS_PER_SECOND);
	state_data->search_desired_time = ticks;
	state_data->search_remaining_time = ticks;
}

boolean action_search_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct search_state_data *state_data = &actor->state.action_data.search;

	if (!actor->meta.swarm && actor->meta.timeslice && !state_data->search_done)
	{
		boolean failed = FALSE;

		state_data->at_destination = TRUE;

		if (state_data->pursuit_location.type == 0 && actor->target.target_prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(actor->target.target_prop_index);
			real range = 1.7f;

			if (prop->line_of_sight)
			{
				range = 0.7f;
			}

			state_data->at_destination = distance_squared3d(&prop->body_position, &actor->input.position.body_position) < range * range;
		}
		else if (state_data->pursuit_location.type == 1 && state_data->pursuit_location.firing_position_index != NONE)
		{
			real distance_squared = distance_squared3d(&state_data->pursuit_location.position, &actor->input.position.body_position);

			if (distance_squared < 0.7f * 0.7f)
			{
				state_data->at_destination = TRUE;
			}
			else if (distance_squared > 2.5f * 2.5f)
			{
				state_data->at_destination = FALSE;
			}
			else
			{
				real_point3d estimated_position;

				unit_estimate_position(actor->meta.unit_index, 1, &state_data->pursuit_location.position, NULL, NULL, &estimated_position);
				state_data->at_destination = ai_test_line_of_sight(&actor->input.position.head_position, actor->input.position.body_location.cluster_index,
					&estimated_position, state_data->pursuit_location.cluster_index, 0, NONE, actor->input.vehicle_index != NONE) == 0;
			}
		}

		if (!state_data->at_destination && !state_data->charging)
		{
			short searching_count = 0;
			short nearby_count = 0;
			struct prop_iterator iterator;
			struct prop_datum *prop;

			prop_iterator_new(&iterator, actor_index);
			while (prop = prop_iterator_next(&iterator))
			{
				if (prop->state >= 2 && prop->state <= 3 && !prop->enemy && !prop->dead && prop->actor_index != NONE &&
					actors_searching_same_position(actor_index, prop->actor_index))
				{
					struct actor_datum *other = actor_get(prop->actor_index);

					searching_count++;

					if (!other->meta.swarm && !other->control.moving &&
						distance_squared3d(&actor->input.position.body_position, &other->input.position.body_position) < 0.8f * 0.8f)
					{
						nearby_count++;
					}
				}
			}

			if (!state_data->tenacious && searching_count >= (short)(state_data->pursuit_location.type == 1 ? 2 : 4))
			{
				struct prop_datum *target_prop = NULL;
				long last_perceived_time = NONE;

				state_data->search_done = TRUE;

				if (actor->target.target_prop_index != NONE)
				{
					target_prop = prop_get(actor->target.target_prop_index);
					last_perceived_time = target_prop->last_perceived_time;
				}

				if (actor->meta.encounter_index != NONE)
				{
					encounter_mark_examined_pursuit_position(actor->meta.encounter_index, actor_index, state_data->pursuit_location.firing_position_index, last_perceived_time);
				}
			}
			else if (nearby_count > 0)
			{
				state_data->at_destination = TRUE;
			}
		}

		if (!state_data->at_destination)
		{
			if (state_data->pursuit_location.type == 0)
			{
				if (!actor_move_to_prop(actor_index, actor->target.target_prop_index, 2.5f))
				{
					failed = TRUE;
				}
			}
			else if (state_data->pursuit_location.type == 1)
			{
				actor->firing_positions.current_position_index = NONE;
				if (!actor_move_to_firing_position(actor_index, state_data->pursuit_location.firing_position_index, NULL))
				{
					failed = TRUE;
				}
			}
			else
			{
				actor_move_halt(actor_index);
			}
		}
		else
		{
			actor_move_halt(actor_index);
		}

		if (failed)
		{
			state_data->search_done = TRUE;
			state_data->search_failed = TRUE;
		}
	}

	return state_data->search_done;
}
