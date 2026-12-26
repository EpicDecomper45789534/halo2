/*
ACTION_UNCOVER.C
*/

/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/encounters.h"
#include "ai/path.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_uncover.c"

/* ---------- code */

boolean action_uncover_setup_target(
	long actor_index,
	boolean able_to_search,
	struct uncover_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 34, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	if (!actor->input.vehicle_passenger && !actor->meta.swarm)
	{
		state_data->pursuit_location.type = 0;
		state_data->able_to_search = able_to_search;
		result = TRUE;
	}

	return result;
}

boolean action_uncover_setup_pursuit(
	long actor_index,
	short firing_position_index,
	struct uncover_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 56, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	if (!actor->input.vehicle_passenger && !actor->meta.swarm && actor->meta.encounter_index != NONE && firing_position_index != NONE)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
		struct firing_position_definition *position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, firing_position_index, struct firing_position_definition);

		state_data->pursuit_location.firing_position_index = firing_position_index;
		state_data->pursuit_location.type = 1;
		state_data->pursuit_location.position = position->position;
		state_data->pursuit_location.surface_index = position->surface_index;
		state_data->pursuit_location.cluster_index = position->cluster_index;
		state_data->pursuit_location_inspected = FALSE;
		state_data->able_to_search = TRUE;
		actor->state.searching = TRUE;
		result = TRUE;
	}

	return result;
}

boolean action_uncover_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct uncover_state_data *state_data = &actor->state.action_data.uncover;

	match_assert(THIS_FILE, 132, !actor->meta.swarm);

	if (actor->meta.timeslice && !actor->input.vehicle_passenger && !state_data->uncover_done)
	{
		struct firing_position_evaluation_context evaluation_context;
		struct firing_position best_firing_position;
		long current_owner;
		struct path_state area_path_state;
		boolean area_path_state_valid;
		short firing_position_index;

		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = 3;

		if (state_data->pursuit_location.type == 1)
		{
			evaluation_context.specific_target_enable = TRUE;
			evaluation_context.specific_target_point = state_data->pursuit_location.position;
			evaluation_context.specific_target_surface_index = state_data->pursuit_location.surface_index;
			evaluation_context.specific_target_cluster_index = state_data->pursuit_location.cluster_index;
		}
		else
		{
			evaluation_context.use_last_visible_target_position = state_data->no_target_sight_available;
		}

		firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, &best_firing_position, &current_owner, &area_path_state, &area_path_state_valid);
		if (firing_position_index != NONE)
		{
			if (state_data->pursuit_location.type == 0)
			{
				if (best_firing_position.line_of_sight != 0 && best_firing_position.line_of_sight != 1)
				{
#ifdef DEBUG
					if (!state_data->no_target_sight_available && ai_debug.print_uncovering)
					{
						char description[256];

						ai_debug_describe_actor(actor_index, NONE, TRUE, description, sizeof(description));
						error(2, "%s: unable to see target's current location", description);
					}
#endif

					state_data->no_target_sight_available = TRUE;
				}
			}
			else
			{
				if (best_firing_position.line_of_sight == 0 &&
					actor_destination_tolerance(actor_index) > best_firing_position.path_distance_from_actor)
				{
#ifdef DEBUG
					if (!state_data->pursuit_location_inspected && ai_debug.print_uncovering)
					{
						char description[256];

						ai_debug_describe_actor(actor_index, NONE, TRUE, description, sizeof(description));
						error(2, "%s: inspected pursuit location", description);
					}
#endif

					state_data->pursuit_location_inspected = TRUE;
				}
			}
		}

		if (actor_change_firing_position(actor_index, firing_position_index, &best_firing_position, current_owner, &area_path_state, area_path_state_valid) == NONE)
		{
			state_data->uncover_exit_failure = TRUE;
		}
	}

	return FALSE;
}

void action_uncover_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct uncover_state_data *state_data = &actor->state.action_data.uncover;

	if (actor->target.target_prop_index != NONE)
	{
		struct prop_datum *prop = prop_get(actor->target.target_prop_index);
		boolean bombarding = FALSE;

		if (state_data->pursuit_location.type == 0)
		{
			if (actor->input.vehicle_gunner_bombardment)
			{
				actor->orders.combat.shoot_at_target = TRUE;
				actor->orders.combat.bombard_target = TRUE;
				bombarding = TRUE;
			}
			else if (actor_definition->flags & FLAG(4))
			{
				actor->orders.combat.shoot_at_target = actor->target.target_type >= 5;
			}
			else
			{
				actor->orders.combat.shoot_at_target = actor->target.target_type >= 6;
			}
		}

		if ((actor->orders.combat.shoot_at_target && (prop->line_of_sight == 0 || prop->line_of_sight == 1)) || bombarding)
		{
			actor->orders.look.primary_priority = 7;
		}
		else if (actor->target.target_type < 5)
		{
			actor->orders.look.primary_priority = 3;
		}
		else if (prop->line_of_sight == 2 || prop->line_of_sight == 4)
		{
			actor->orders.look.primary_priority = 2;
		}
		else
		{
			actor->orders.look.primary_priority = 5;
		}

		if (state_data->pursuit_location.type == 0)
		{
			actor->orders.look.primary_direction.type = 2;
		}
		else if (state_data->pursuit_location.type == 1)
		{
			actor->orders.look.primary_direction.type = 3;
			actor->orders.look.primary_direction.point = state_data->pursuit_location.position;
		}
	}

	actor->orders.look.idle_look_type = 3;

	actor->orders.move.stationary_crouch = state_data->sneaking;
	actor->orders.move.moving_crouch = state_data->sneaking;
	actor->orders.move.panicked = FALSE;
	actor->orders.move.dive_into_cover = FALSE;
	actor->orders.move.emerge_from_cover = TRUE;
}

void action_uncover_flush_position_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct uncover_state_data *state_data = &actor->state.action_data.uncover;

	if (state_data->pursuit_location.type == 1)
	{
		state_data->pursuit_location.firing_position_index = NONE;
		state_data->uncover_done = TRUE;
	}
}

void action_uncover_flush_structure_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct uncover_state_data *state_data = &actor->state.action_data.uncover;

	state_data->pursuit_location.cluster_index = NONE;
	state_data->pursuit_location.surface_index = NONE;
}

void action_uncover_modify_color(
	long actor_index,
	real_argb_color *color)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct uncover_state_data *state_data = &actor->state.action_data.uncover;

	if (state_data->sneaking)
	{
		*color = *global_real_argb_blue;
	}
	else
	{
		*color = *global_real_argb_lightblue;
	}
}

void action_uncover_begin(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct uncover_state_data *state_data = &actor->state.action_data.uncover;
	real lower_bound = actor_definition->pursuit.uncover_delay_time_lower_bound;
	real upper_bound = actor_definition->pursuit.uncover_delay_time_upper_bound;
	real time;
	long ticks;

	if (!state_data->able_to_search)
	{
		lower_bound = MAX(lower_bound, actor_definition->pursuit.target_location_time_lower_bound);
		upper_bound = MAX(upper_bound, actor_definition->pursuit.target_location_time_upper_bound);
	}

	time = real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);
	ticks = (long)(time * TICKS_PER_SECOND);
	state_data->uncover_desired_time = ticks;
	state_data->uncover_remaining_time = ticks;

#ifdef DEBUG
	if (ai_debug.print_uncovering)
	{
		char description[256];

		ai_debug_describe_actor(actor_index, NONE, TRUE, description, sizeof(description));
		error(2, "%s: begin %s uncover for [%.1f-%.1f] = %.1f (%sable to search)", description,
			state_data->pursuit_location.type == 0 ? "target" : "pursuit",
			lower_bound, upper_bound, time,
			state_data->able_to_search ? "" : "un");
	}
#endif

	if (state_data->pursuit_location.type == 0 && actor->target.target_prop_index != NONE && actor->state.combat_status < 3)
	{
		struct prop_datum *prop = prop_get(actor->target.target_prop_index);

		ai_communication_event(21, actor->meta.unit_index, prop->unit_index, NONE, NONE, NONE, NULL);
	}
}

void action_uncover_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct uncover_state_data *state_data = &actor->state.action_data.uncover;

	if (!state_data->uncover_done)
	{
		struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
		boolean done = TRUE;
		boolean target_perceived = FALSE;

		state_data->sneaking = FALSE;

		if (state_data->pursuit_location.type == 0)
		{
			if (actor_definition->defensive.defensive_crouch_type == 4)
			{
				state_data->sneaking = actor->target.target_type != 6;
			}
			else if ((actor_definition->flags & FLAG(1)) &&
				actor->target.target_type == 5 &&
				prop_get(actor->target.target_prop_index)->quantized_distance <= 2)
			{
				state_data->sneaking = TRUE;
			}
		}
		else if (state_data->pursuit_location.type == 1)
		{
			if (actor_definition->defensive.defensive_crouch_type == 4 ||
				((actor_definition->flags & FLAG(2)) &&
				distance_squared3d(&actor->input.position.body_position, &state_data->pursuit_location.position) < 100.0f))
			{
				state_data->sneaking = TRUE;
			}
		}

		if (actor->control.moving)
		{
			state_data->current_position_hold_timer = 0;
		}
		else
		{
			state_data->current_position_hold_timer++;

			if (state_data->pursuit_location.type == 0 && state_data->current_position_hold_timer >= 30)
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, FALSE);
			}
		}

		if (state_data->pursuit_location.type == 0)
		{
			if (actor->target.target_prop_index != NONE)
			{
				target_perceived = prop_get(actor->target.target_prop_index)->visibility > 0;

				if (target_perceived && actor->target.target_type < 5)
				{
					done = FALSE;
				}
				else
				{
					done = TRUE;
				}
			}
		}
		else
		{
			done = !state_data->pursuit_location_inspected;
		}

		if (actor->firing_positions.current_position_index == NONE)
		{
			state_data->uncover_exit_failure = TRUE;

			if (state_data->uncover_remaining_time > 0)
			{
				state_data->uncover_remaining_time--;
			}

			state_data->uncover_exit_persistent_timer++;
		}
		else if (done && (actor->input.vehicle_gunner_bombardment || target_perceived || actor->control.moving))
		{
			state_data->uncover_remaining_time = state_data->uncover_desired_time;
		}
		else
		{
			if (state_data->uncover_remaining_time > 0)
			{
				state_data->uncover_remaining_time--;
			}

			state_data->uncover_exit_persistent_timer++;
		}

		if (state_data->uncover_remaining_time != 0 && state_data->uncover_exit_persistent_timer < 360)
		{
			done = FALSE;
		}
		else
		{
			done = TRUE;
		}

		if (state_data->pursuit_location.type == 1 && state_data->pursuit_location_inspected)
		{
			done = TRUE;
		}

#ifdef DEBUG
		if (done && ai_debug.print_uncovering)
		{
			char description[256];
			char reason[256];

			ai_debug_describe_actor(actor_index, NONE, TRUE, description, sizeof(description));

			if (state_data->uncover_remaining_time == 0)
			{
				sprintf(reason, "timer %d finished", state_data->uncover_desired_time);
			}
			else if (state_data->uncover_exit_persistent_timer >= 360)
			{
				sprintf(reason, "persistent timer %d", state_data->uncover_exit_persistent_timer);
			}
			else if (state_data->pursuit_location.type == 1 && state_data->pursuit_location_inspected)
			{
				csstrcpy(reason, "location inspected");
			}
			else
			{
				csstrcpy(reason, "<unknown reason>");
			}

			error(2, "%s: %s uncover done: %s", description, state_data->pursuit_location.type == 0 ? "target" : "pursuit", reason);
		}
#endif

		state_data->uncover_done = done;
	}
}
