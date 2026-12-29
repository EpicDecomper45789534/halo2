/*
ACTION_FLEE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/path.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_flee.c"

/* ---------- prototypes */

static void action_flee_find_flee_position(long actor_index, boolean force, struct flee_state_data *state_data);
static boolean action_flee_current_position_exposed(long actor_index, struct flee_state_data *state_data);
static boolean action_flee_at_flee_position(long actor_index);

/* ---------- code */

void action_flee_end(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		unit_stop_running_blindly(actor->meta.unit_index);
	}
}

void action_flee_flush_position_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct flee_state_data *state_data = &actor->state.action_data.flee;

	state_data->flee_firing_position_index = NONE;
	state_data->find_new_flee_position = TRUE;
}

void action_flee_modify_color(
	long actor_index,
	real_argb_color *color)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct flee_state_data *state_data = &actor->state.action_data.flee;

	if (state_data->panic_type > 0)
	{
		*color = *global_real_argb_yellow;
	}
	else
	{
		*color = *global_real_argb_green;
	}
}

static void action_flee_find_flee_position(
	long actor_index,
	boolean force,
	struct flee_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct firing_position_evaluation_context evaluation_context;
	struct firing_position best_firing_position;
	long current_owner;
	struct path_state area_path_state;
	boolean area_path_state_valid;

	match_assert(THIS_FILE, 522, !actor->meta.swarm);

	csmemset(&evaluation_context, 0, sizeof(evaluation_context));
	evaluation_context.use_last_visible_target_position = state_data->flee_from_last_visible_location;

	if (state_data->panic_type > 0)
	{
		evaluation_context.evaluation_mode = 1;

		if (state_data->forced_flee_ticks > 0)
		{
			evaluation_context.allow_rejected_positions = TRUE;
			evaluation_context.allow_outside_range = TRUE;
			evaluation_context.attractor_enable = TRUE;
			evaluation_context.attractor_weight = 10.0f;
			evaluation_context.attractor_radius = 6.0f;
		}
	}
	else
	{
		evaluation_context.evaluation_data.cover.allow_occluded_points = state_data->allow_occluded_points;
		evaluation_context.evaluation_mode = 2;

		if (actor_definition->defensive.cover_max_distance > 0.0f)
		{
			evaluation_context.maximum_search_range = actor_definition->defensive.cover_max_distance;
		}
		else
		{
			evaluation_context.maximum_search_range = 6.0f;
		}
	}

	evaluation_context.allowed_position_mask = actor_get_firing_position_group(actor_index, evaluation_context.evaluation_mode, 0);

	state_data->flee_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, &best_firing_position, &current_owner, &area_path_state, &area_path_state_valid);
	state_data->flee_firing_position_index = actor_change_firing_position(actor_index, state_data->flee_firing_position_index, &best_firing_position, current_owner, &area_path_state, area_path_state_valid);

	state_data->flee_firing_position_found_randomly = state_data->flee_firing_position_index != NONE && !area_path_state_valid;
	state_data->has_approach_point = FALSE;

	if (state_data->flee_firing_position_index != NONE && state_data->flee_prop_index != NONE)
	{
		struct prop_datum *prop = prop_get(state_data->flee_prop_index);
		struct path_input input;
		struct path_state path_state;
		long ignore_object_index;

		if (prop->state >= 2 && prop->state <= 3)
		{
			actor_perception_find_prop_pathfinding_location(actor_index, state_data->flee_prop_index);
		}

		ignore_object_index = prop->vehicle_index;
		if (ignore_object_index == NONE)
		{
			ignore_object_index = prop->unit_index;
		}

		path_input_new(&input, actor_definition->moving.pathfinding_radius, FALSE, ignore_object_index);
		path_input_set_start(&input, &prop->pathfinding_point, prop->pathfinding_surface_index);
		path_input_set_target_object(&input, actor->meta.unit_index);
		path_state_new(&input, &path_state, NULL);
		path_state_destination(&path_state, &best_firing_position.definition->position, best_firing_position.definition->surface_index, 0.0f);

		if (path_state_find(&path_state))
		{
			boolean straight_line;

			state_data->has_approach_point = path_state_approach_point(&path_state, &best_firing_position.definition->position, best_firing_position.definition->surface_index, &straight_line, &state_data->approach_point);
		}
	}

	state_data->find_new_flee_position = FALSE;
}

static boolean action_flee_current_position_exposed(
	long actor_index,
	struct flee_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 613, !actor->meta.swarm);

	if (state_data->flee_prop_index != NONE && actor->meta.encounter_index != NONE && state_data->flee_firing_position_index != NONE)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
		struct prop_datum *prop = prop_get(state_data->flee_prop_index);
		struct firing_position_definition *position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, state_data->flee_firing_position_index, struct firing_position_definition);
		real_point3d estimated_position;
		short line_of_sight;

		unit_estimate_position(actor->meta.unit_index, 2, &position->position, NULL, NULL, &estimated_position);
		line_of_sight = ai_test_line_of_sight(&estimated_position, position->cluster_index, &prop->head_position, prop->body_location.cluster_index,
			TRUE, FALSE, prop->vehicle_index, actor->input.vehicle_index != NONE);

		if (prop->state >= 2 && prop->state <= 3)
		{
			result = line_of_sight == 0;
		}

		if (line_of_sight == 0 || line_of_sight == 3)
		{
			state_data->has_approach_point = TRUE;
			state_data->approach_point = prop->body_position;
		}
	}

	return result;
}

void action_flee_replace_prop(
	long actor_index,
	long prop_index,
	long replacement_prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct flee_state_data *state_data = &actor->state.action_data.flee;

	if (state_data->flee_prop_index == prop_index)
	{
		state_data->flee_prop_index = replacement_prop_index;
	}
}

boolean action_flee_blind_panic(
	short panic_type)
{
	return panic_type >= 9 && panic_type <= 12;
}

boolean action_flee_setup(
	long actor_index,
	short panic_type,
	long prop_index,
	boolean forced_flee,
	boolean flee_from_last_visible_location,
	boolean allow_occluded_points,
	struct flee_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (!actor->input.vehicle_passenger)
	{
		match_assert(THIS_FILE, 44, state_data);

		csmemset(state_data, 0, sizeof(*state_data));

		state_data->forced_flee_ticks = forced_flee ? 180 : 0;
		state_data->allow_occluded_points = allow_occluded_points;
		state_data->flee_firing_position_index = NONE;
		state_data->panic_type = panic_type;
		state_data->flee_from_last_visible_location = flee_from_last_visible_location;
		state_data->flee_prop_index = prop_index;

		if (prop_index != NONE)
		{
			actor_situation_try_new_target(actor_index, prop_index);
		}

		if (action_flee_blind_panic(panic_type) && real_seed_random(get_global_random_seed_address()) < 0.4f)
		{
			state_data->flee_stationary_ticks = 45;
			result = TRUE;
		}
		else if (!actor->meta.swarm)
		{
			action_flee_find_flee_position(actor_index, FALSE, state_data);

			if (state_data->flee_firing_position_index == NONE)
			{
				state_data->unable_to_flee = FALSE;
			}
			else
			{
				result = TRUE;
			}
		}
	}

	return result;
}

void action_flee_begin(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct flee_state_data *state_data = &actor->state.action_data.flee;

	state_data->flee_timer = 0;

	if (state_data->panic_type > 0)
	{
		actor->state.searching = FALSE;
	}

	if (state_data->flee_stationary_ticks == 0 && actor->meta.unit_index != NONE && action_flee_blind_panic(state_data->panic_type))
	{
		unit_start_running_blindly(actor->meta.unit_index);
	}
}

void action_flee_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct flee_state_data *state_data = &actor->state.action_data.flee;

	state_data->flee_timer++;

	if (state_data->forced_flee_ticks > 0)
	{
		state_data->forced_flee_ticks--;
	}

	if (state_data->flee_stationary_ticks > 0)
	{
		if (--state_data->flee_stationary_ticks == 0 && actor->meta.unit_index != NONE && action_flee_blind_panic(state_data->panic_type))
		{
			unit_start_running_blindly(actor->meta.unit_index);
		}
	}

	if (state_data->panic_type > 0)
	{
		actor->emotions.flee_with_friends_disable_time = game_time_get() + 750;
	}
}

void action_flee_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct flee_state_data *state_data = &actor->state.action_data.flee;

	if (state_data->panic_type > 0)
	{
		actor->orders.look.primary_priority = 6;
		actor->orders.look.primary_direction.type = 0;
		actor->orders.combat.abort_burst = TRUE;
	}
	else if (actor->target.target_prop_index != NONE && prop_get(actor->target.target_prop_index)->visibility > 0)
	{
		actor->orders.look.primary_priority = 7;
		actor->orders.look.primary_direction.type = 2;
		actor->orders.combat.shoot_at_target = TRUE;
	}
	else if (state_data->flee_prop_index != NONE)
	{
		actor->orders.look.primary_priority = 3;
		actor->orders.look.primary_direction.type = 1;
		actor->orders.look.primary_direction.prop_index = state_data->flee_prop_index;
	}
	else
	{
		actor->orders.look.primary_priority = 0;
	}

	actor->orders.look.idle_look_type = 4;

	actor->orders.move.panicked = state_data->panic_type > 0;
	actor->orders.move.flaming = action_flee_blind_panic(state_data->panic_type);
	actor->orders.move.stationary_crouch = TRUE;
	actor->orders.move.moving_crouch = FALSE;
	actor->orders.move.dive_into_cover = TRUE;
	actor->orders.move.emerge_from_cover = FALSE;

	if (state_data->flee_firing_position_index == NONE)
	{
		actor_move_halt(actor_index);
	}
	else if (actor->meta.timeslice)
	{
		if (actor_move_to_firing_position(actor_index, state_data->flee_firing_position_index, NULL))
		{
			actor->firing_positions.current_position_index = state_data->flee_firing_position_index;
			actor->firing_positions.current_position_found_outside_range = state_data->flee_firing_position_found_randomly;
		}
		else
		{
			if (actor->firing_positions.current_position_index != NONE)
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, FALSE);
				actor_move_halt(actor_index);
				actor->firing_positions.current_position_index = NONE;
			}

			state_data->flee_firing_position_index = NONE;
			state_data->find_new_flee_position = TRUE;
		}
	}
}

static boolean action_flee_at_flee_position(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	match_assert(THIS_FILE, 470, !actor->meta.swarm);

	if (actor->meta.encounter_index != NONE && actor->firing_positions.current_position_index != NONE)
	{
		struct encounter_definition *encounter_definition = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
		struct firing_position_definition *position = TAG_BLOCK_GET_ELEMENT(&encounter_definition->firing_positions, actor->firing_positions.current_position_index, struct firing_position_definition);

		if (actor_path_at_destination(actor_index) &&
			actor->control.path.destination_orders.destination_type == 3 &&
			actor->control.path.destination_orders.firing_position_index == actor->firing_positions.current_position_index)
		{
			result = TRUE;
		}
		else
		{
			real tolerance = actor_destination_tolerance(actor_index);

			if (distance_squared3d(&actor->input.position.body_position, &position->position) < tolerance * tolerance)
			{
				boolean exposed = FALSE;

				if (actor->state.action_data.flee.flee_prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(actor->state.action_data.flee.flee_prop_index);

					if (prop->line_of_sight == 0 || prop->line_of_sight == 1)
					{
						exposed = TRUE;
					}
				}

				result = !exposed;
			}
		}
	}

	return result;
}

boolean action_flee_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct flee_state_data *state_data = &actor->state.action_data.flee;

	if (!actor->meta.swarm)
	{
		if (action_flee_blind_panic(state_data->panic_type))
		{
			state_data->forced_flee_ticks = 180;
		}

		if (state_data->flee_stationary_ticks > 0)
		{
			state_data->flee_firing_position_index = NONE;
		}
		else if (state_data->flee_firing_position_index == NONE)
		{
			state_data->find_new_flee_position = TRUE;
		}
		else if (actor->firing_positions.current_position_index == NONE)
		{
			state_data->flee_firing_position_index = NONE;
			state_data->find_new_flee_position = TRUE;
		}
		else if (action_flee_at_flee_position(actor_index))
		{
			match_assert(THIS_FILE, 152, actor->firing_positions.current_position_index != NONE);

			if (state_data->forced_flee_ticks != 0)
			{
				state_data->find_new_flee_position = TRUE;
			}
			else
			{
				state_data->flee_firing_position_index = actor->firing_positions.current_position_index;
				state_data->flee_firing_position_found_randomly = actor->firing_positions.current_position_found_outside_range;
				state_data->done_fleeing = TRUE;
				state_data->find_new_flee_position = FALSE;

				if (state_data->flee_prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(state_data->flee_prop_index);

					prop->visibility = 0;
					prop->perception = MAX(prop->audibility, prop->ineffability);
					prop->currently_damaging_me = FALSE;
					prop->line_of_sight = 2;

					actor_situation_update_target_status(actor_index);
					actor_situation_combat_status_update(actor_index);
				}
			}
		}

		switch (state_data->panic_type)
		{
		case 9:
		case 10:
			if (actor->input.delayed_attached_projectile_index == NONE)
			{
				state_data->done_fleeing = TRUE;
			}
			break;

		case 11:
			if (!actor->input.melee_attacker_attached)
			{
				state_data->done_fleeing = TRUE;
			}
			break;

		case 12:
			if (!actor->input.burning_to_death)
			{
				state_data->done_fleeing = TRUE;
			}
			break;
		}

		if (actor->meta.timeslice && !state_data->done_fleeing)
		{
			if (state_data->flee_firing_position_index != NONE && state_data->forced_flee_ticks == 0 &&
				action_flee_current_position_exposed(actor_index, state_data))
			{
				state_data->flee_firing_position_index = NONE;
				state_data->find_new_flee_position = TRUE;
			}

			if (actor->input.vehicle_passenger)
			{
				state_data->find_new_flee_position = FALSE;

				if (state_data->flee_firing_position_index == NONE)
				{
					state_data->unable_to_flee = TRUE;
				}
			}
			else if (state_data->find_new_flee_position)
			{
				action_flee_find_flee_position(actor_index, TRUE, state_data);

				if (state_data->flee_firing_position_index == NONE)
				{
					state_data->unable_to_flee = TRUE;
				}
			}
		}
	}

	actor->emotions.last_active_cover_seeking_time = game_time_get();

	if (action_flee_blind_panic(state_data->panic_type) && actor->meta.unit_index != NONE && !unit_is_speaking(actor->meta.unit_index))
	{
		state_data->communicated_flee = FALSE;
	}

	if (state_data->panic_type > 0 && state_data->flee_firing_position_index != NONE && !state_data->unable_to_flee && actor->meta.unit_index != NONE)
	{
		long time = game_time_get();

		if (!state_data->communicated_flee || state_data->last_communication_time + 60 >= time)
		{
			if (state_data->panic_type == 12 || state_data->panic_type == 11)
			{
				unit_scream(actor->meta.unit_index, _unit_scream_burning_to_death);
			}
			else if (state_data->panic_type == 9 || state_data->panic_type == 10)
			{
				unit_scream(actor->meta.unit_index, _unit_scream_grenade_attached_to_us);
			}
			else
			{
				long prop_unit_index = NONE;

				if (state_data->flee_prop_index != NONE)
				{
					prop_unit_index = prop_get(state_data->flee_prop_index)->unit_index;
				}

				if (!state_data->communicated_flee)
				{
					ai_communication_event(state_data->panic_type == 8 ? 32 : 31, actor->meta.unit_index, prop_unit_index, NONE, NONE, 4, NULL);
					state_data->communicated_flee = TRUE;
				}
				else
				{
					ai_communication_event(33, actor->meta.unit_index, prop_unit_index, NONE, NONE, NONE, NULL);
				}
			}

			state_data->last_communication_time = time;
		}
	}

	if (!actor->meta.swarm)
	{
		match_assert(THIS_FILE, 302, (!actor->meta.timeslice && state_data->find_new_flee_position) || (state_data->flee_stationary_ticks > 0) || (state_data->flee_firing_position_index != NONE) || state_data->unable_to_flee || state_data->done_fleeing);
	}

	return state_data->unable_to_flee || state_data->done_fleeing;
}
