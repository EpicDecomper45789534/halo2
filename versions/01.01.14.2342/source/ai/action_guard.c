/*
ACTION_GUARD.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actors.h"
#include "ai/ai_communication.h"
#include "ai/path.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_guard.c"

/* ---------- prototypes */

static boolean action_guard_speak_post_combat(long actor_index);

/* ---------- code */

boolean action_guard_setup_current_position(
	long actor_index,
	struct guard_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 114, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	state_data->guard_location_type = 1;
	state_data->has_guard_direction = TRUE;
	state_data->guard_direction = actor->input.facing_vector;
	state_data->guard_look_prop_index = NONE;

	return TRUE;
}

boolean action_guard_setup_find_position(
	long actor_index,
	long wait_ticks,
	struct guard_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 134, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	if (!actor->input.vehicle_passenger && !actor->meta.swarm)
	{
		state_data->wait_ticks = (short)wait_ticks;

		if (state_data->wait_ticks == 0)
		{
			state_data->find_new_guard_position = TRUE;
			state_data->guard_location_type = 0;
		}
		else
		{
			state_data->guard_location_type = 1;
			state_data->has_guard_direction = TRUE;
			state_data->guard_direction = actor->input.facing_vector;
		}
	}
	else
	{
		state_data->guard_location_type = 1;
	}

	state_data->guard_look_prop_index = NONE;

	return TRUE;
}

boolean action_guard_setup_postcombat(
	long actor_index,
	struct guard_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = TRUE;

	match_assert(THIS_FILE, 172, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	state_data->wait_ticks = 120;
	state_data->guard_location_type = 1;
	state_data->post_combat = TRUE;
	state_data->guard_look_prop_index = NONE;

	if (actor->input.vehicle_driver_type == 4)
	{
		result = FALSE;
	}
	else if (!actor->input.vehicle_passenger && !actor->meta.swarm && actor->external_orders.postcombat_prop_index != NONE)
	{
		struct prop_datum *prop = prop_get(actor->external_orders.postcombat_prop_index);

		state_data->guard_look_prop_index = actor->external_orders.postcombat_prop_index;
		state_data->look_ticks = 120;
		state_data->guard_look_until_reached_point = TRUE;

		switch (actor->external_orders.postcombat_type)
		{
		case 6:
			state_data->guard_point.radius = 2.0f;
			break;

		case 7:
		case 8:
			state_data->guard_point.radius = 1.0f;
			break;

		case 9:
			state_data->guard_point.radius = 1.5f;
			break;

		default:
			goto done;
		}

		actor_perception_find_prop_pathfinding_location(actor_index, actor->external_orders.postcombat_prop_index);
		state_data->guard_location_type = 2;
		state_data->guard_point.position = prop->pathfinding_point;
		state_data->guard_point.surface_index = prop->pathfinding_surface_index;
	}

done:
	return result;
}

void action_guard_begin(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct guard_state_data *state_data = &actor->state.action_data.guard;

	actor_perception_forget_recent_damage(actor_index);
	actor->state.searching = FALSE;

	if (state_data->cower_from_retreat)
	{
		actor_perception_retreat_successful(actor_index);
	}
}

void action_guard_end(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->state.action_data.guard.post_combat)
	{
		actor->external_orders.postcombat_type = 0;
		actor->external_orders.postcombat_prop_index = NONE;
	}
}

static boolean action_guard_speak_post_combat(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct guard_state_data *state_data = &actor->state.action_data.guard;
	boolean result = FALSE;

	match_assert(THIS_FILE, 344, state_data->post_combat);

	if (!state_data->post_combat_vocalized)
	{
		short communication_type;

		switch (actor->external_orders.postcombat_type)
		{
		case 1:
			communication_type = 48;
			break;

		case 2:
			communication_type = 49;
			break;

		case 3:
			communication_type = 50;
			break;

		case 4:
			communication_type = 51;
			break;

		case 5:
			communication_type = 52;
			break;

		case 7:
			communication_type = 53;
			break;

		case 8:
			communication_type = 54;
			break;

		case 9:
			communication_type = 55;
			break;

		case 10:
			communication_type = 56;
			break;

		default:
			communication_type = NONE;
			break;
		}

		if (communication_type != NONE)
		{
			long prop_unit_index = NONE;
			short hostility = NONE;

			if (state_data->guard_look_prop_index != NONE)
			{
				struct prop_datum *prop = prop_get(state_data->guard_look_prop_index);

				prop_unit_index = prop->unit_index;

				if (prop->enemy)
				{
					hostility = game_team_is_ally(actor->meta.team_index, prop->team_index) ? 4 : 3;
				}
				else
				{
					hostility = 2;
				}
			}

			ai_communication_event(communication_type, actor->meta.unit_index, prop_unit_index, hostility, NONE, NONE, NULL);
			result = TRUE;
		}

		state_data->post_combat_vocalized = TRUE;
	}

	return result;
}

void action_guard_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct guard_state_data *state_data = &actor->state.action_data.guard;

	if (!actor->meta.dormant && actor->control.path.at_destination && state_data->wait_ticks > 0)
	{
		if (--state_data->wait_ticks == 0 && !actor->input.vehicle_passenger && !actor->meta.swarm)
		{
			if (state_data->post_combat)
			{
				action_guard_speak_post_combat(actor_index);
				actor->external_orders.postcombat_type = 0;
				actor->external_orders.postcombat_prop_index = NONE;
				state_data->post_combat = FALSE;
				state_data->post_combat_shooting = FALSE;
				state_data->guard_look_prop_index = NONE;
			}

			state_data->find_new_guard_position = TRUE;
		}
	}

	if (state_data->look_ticks > 0 && (!state_data->guard_look_until_reached_point || actor->control.path.at_destination))
	{
		if (--state_data->look_ticks == 0)
		{
			state_data->guard_look_prop_index = NONE;
		}
	}

	if (state_data->path_begun && actor->control.path.at_destination)
	{
		boolean cower_expired = FALSE;

		if (state_data->cower_from_retreat)
		{
			state_data->cower_from_retreat = actor->emotions.unopposable_retreat_timer > 0;
			cower_expired = !state_data->cower_from_retreat;
		}
		else if (state_data->cower_ticks > 0)
		{
			state_data->cower_ticks--;
			cower_expired = state_data->cower_ticks == 0;
		}

		if (cower_expired)
		{
			actor_set_dormant(actor_index, FALSE);
			state_data->cower = FALSE;
			state_data->cower_panicked = FALSE;
			state_data->cower_from_retreat = FALSE;
			state_data->cower_ticks = 0;

			if (actor->state.combat_status >= 2 && actor->meta.unit_index != NONE)
			{
				ai_communication_event(35, actor->meta.unit_index, actor_target_unit_index(actor_index), NONE, NONE, NONE, NULL);
			}

			if (state_data->guard_location_type == 3)
			{
				actor_discard_firing_position(actor_index, state_data->guard_firing_position_index, FALSE);
			}

			actor->firing_positions.current_position_index = NONE;
			state_data->guard_firing_position_index = NONE;

			if (actor->input.vehicle_passenger)
			{
				state_data->guard_location_type = 1;
			}
			else
			{
				state_data->guard_location_type = 0;
				state_data->find_new_guard_position = TRUE;
			}
		}
	}
}

void action_guard_flush_position_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->state.action_data.guard.cower && actor->state.action_data.guard.guard_location_type == 3)
	{
		actor->state.action_data.guard.cower = FALSE;
		actor->state.action_data.guard.cower_ticks = 0;
		actor->state.action_data.guard.cower_from_retreat = FALSE;
	}

	if (actor->state.action_data.guard.guard_location_type == 3 ||
		(actor->state.action_data.guard.guard_location_type == 1 && !actor->input.vehicle_passenger))
	{
		actor->state.action_data.guard.guard_location_type = 0;
		actor->state.action_data.guard.guard_firing_position_index = NONE;
		actor->state.action_data.guard.find_new_guard_position = TRUE;
	}
}

void action_guard_flush_structure_indices(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct guard_state_data *state_data = &actor->state.action_data.guard;

	if (state_data->guard_location_type == 2)
	{
		state_data->guard_point.surface_index = NONE;
	}
}

void action_guard_modify_color(
	long actor_index,
	real_argb_color *color)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct guard_state_data *state_data = &actor->state.action_data.guard;

	if (!state_data->cower)
	{
		*color = *global_real_argb_salmon;
	}
	else if (state_data->cower_from_retreat)
	{
		*color = *global_real_argb_violet;
	}
	else if (state_data->cower_panicked)
	{
		*color = *global_real_argb_pink;
	}
	else
	{
		*color = *global_real_argb_purple;
	}
}

void action_guard_replace_prop(
	long actor_index,
	long prop_index,
	long replacement_prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct guard_state_data *state_data = &actor->state.action_data.guard;

	if (state_data->guard_look_prop_index == prop_index)
	{
		state_data->guard_look_prop_index = replacement_prop_index;
	}

	if (state_data->shout_dead_friend_prop_index == prop_index)
	{
		state_data->shout_dead_friend_prop_index = replacement_prop_index;

		if (replacement_prop_index == NONE)
		{
			state_data->shout_about_dead_friend = FALSE;
		}
	}
}

boolean action_guard_setup_from_combat_transition(
	long actor_index,
	struct guard_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 32, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	state_data->wait_ticks = (short)actor->stimuli.combat_transition_guard_timer;

	if (!actor->input.vehicle_passenger && !actor->meta.swarm)
	{
		match_assert(THIS_FILE, 45, actor->stimuli.combat_transition);

		if (actor->stimuli.combat_transition_guard_at_point &&
			actor_nearby_firing_positions(actor_index, &actor->stimuli.combat_transition_guard_point, actor->stimuli.combat_transition_guard_point_surface_index, TRUE))
		{
			state_data->guard_location_type = 2;
			state_data->guard_point.position = actor->stimuli.combat_transition_guard_point;
			state_data->guard_point.surface_index = actor->stimuli.combat_transition_guard_point_surface_index;
			state_data->guard_point.radius = actor->stimuli.combat_transition_guard_point_distance;
		}
		else if (state_data->wait_ticks > 0)
		{
			state_data->guard_location_type = 1;
			state_data->has_guard_direction = actor->stimuli.combat_transition_has_vector;
			state_data->aim_in_guard_direction = FALSE;

			if (state_data->has_guard_direction)
			{
				state_data->guard_direction = actor->stimuli.combat_transition_vector;

				if (normalize3d(&state_data->guard_direction) == 0.0f)
				{
					state_data->has_guard_direction = FALSE;
				}
			}
		}
		else
		{
			state_data->guard_location_type = 0;
			state_data->find_new_guard_position = TRUE;
		}
	}
	else
	{
		state_data->guard_location_type = 1;
	}

	if (actor->stimuli.combat_transition == 2)
	{
		match_assert(THIS_FILE, 90, actor->stimuli.combat_transition_prop_index != NONE);

		state_data->shout_about_dead_friend = TRUE;
		state_data->shout_dead_friend_prop_index = actor->stimuli.combat_transition_prop_index;
	}

	state_data->guard_look_prop_index = actor->stimuli.combat_transition_prop_index;
	if (state_data->guard_look_prop_index != NONE)
	{
		state_data->look_ticks = (short)actor->stimuli.combat_transition_prop_look_timer;
		state_data->guard_look_until_reached_point = actor->stimuli.combat_transition_prop_look_while_moving;
	}

	return TRUE;
}

boolean action_guard_setup_from_fleeing(
	long actor_index,
	struct flee_state_data *flee_state_data,
	struct guard_state_data *state_data)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);

	match_assert(THIS_FILE, 237, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	if (!actor->input.vehicle_passenger && !actor->meta.swarm)
	{
		state_data->wait_ticks = 0;
		state_data->cower = TRUE;
		state_data->cower_ticks = 0;
		state_data->cower_panicked = flee_state_data->panic_type > 0;
		state_data->cower_from_retreat = actor->emotions.unopposable_retreat_timer > 0 && !state_data->cower_panicked;

		if (!state_data->cower_from_retreat)
		{
			real time;

			if (state_data->cower_panicked)
			{
				real upper_bound = actor_definition->panic.cower_time_upper_bound;
				real lower_bound = actor_definition->panic.cower_time_lower_bound;

				time = real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);
			}
			else
			{
				real upper_bound = actor_definition->defensive.hide_time_upper_bound;
				real lower_bound = actor_definition->defensive.hide_time_lower_bound;

				time = real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);
			}

			state_data->cower_ticks = (short)(time * TICKS_PER_SECOND);
		}

		if (flee_state_data->flee_firing_position_index == NONE)
		{
			state_data->find_new_guard_position = TRUE;
			state_data->guard_location_type = 0;
		}
		else
		{
			state_data->find_new_guard_position = FALSE;
			state_data->guard_location_type = 3;
			state_data->guard_firing_position_index = flee_state_data->flee_firing_position_index;

			if (flee_state_data->has_approach_point)
			{
				state_data->has_guard_direction = TRUE;
				state_data->aim_in_guard_direction = TRUE;
				vector_from_points3d(&actor->input.position.body_position, &flee_state_data->approach_point, &state_data->guard_direction);

				if (normalize3d(&state_data->guard_direction) == 0.0f)
				{
					state_data->has_guard_direction = FALSE;
				}
			}
		}
	}
	else
	{
		state_data->guard_location_type = 1;
	}

	state_data->guard_look_prop_index = NONE;

	return TRUE;
}

boolean action_guard_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct guard_state_data *state_data = &actor->state.action_data.guard;

	if (actor->meta.swarm)
	{
		state_data->guard_location_type = 1;
		return FALSE;
	}

	if (actor->input.vehicle_passenger)
	{
		state_data->guard_location_type = 1;
		state_data->find_new_guard_position = TRUE;
		return FALSE;
	}

	if (state_data->guard_location_type == 3 && actor->firing_positions.current_position_index == NONE)
	{
		state_data->guard_location_type = 0;
		state_data->find_new_guard_position = TRUE;
	}

	if (actor->meta.timeslice && state_data->find_new_guard_position)
	{
		struct firing_position_evaluation_context evaluation_context;
		struct firing_position best_firing_position;
		long current_owner;
		struct path_state area_path_state;
		boolean area_path_state_valid;
		short firing_position_index;
		real upper_bound;
		real lower_bound;

		if (state_data->guard_location_type == 3 && actor->firing_positions.current_position_index != NONE)
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, FALSE);
		}

		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = 4;
		evaluation_context.allowed_position_mask = actor_get_firing_position_group(actor_index, 4, 0);
		evaluation_context.allow_outside_range = TRUE;

		firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, &best_firing_position, &current_owner, &area_path_state, &area_path_state_valid);
		firing_position_index = actor_change_firing_position(actor_index, firing_position_index, &best_firing_position, current_owner, &area_path_state, area_path_state_valid);
		state_data->find_new_guard_position = FALSE;
		state_data->has_guard_direction = FALSE;

		if (firing_position_index == NONE)
		{
			state_data->guard_location_type = 1;
		}
		else
		{
			state_data->guard_location_type = 3;
			state_data->guard_firing_position_index = firing_position_index;
		}

		upper_bound = actor_definition->firing_position.guard_position_time_upper_bound;
		lower_bound = actor_definition->firing_position.guard_position_time_lower_bound;
		state_data->wait_ticks = (short)(real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound) * TICKS_PER_SECOND);
	}

	return FALSE;
}

void action_guard_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = (struct actor_definition *)tag_get('actr', actor->meta.definition_index);
	struct guard_state_data *state_data = &actor->state.action_data.guard;

	if ((actor_definition->flags & FLAG(6)) && actor->state.combat_status == 0)
	{
		actor->orders.move.stationary_crouch = TRUE;
		actor->orders.move.moving_crouch = TRUE;
	}
	else
	{
		actor->orders.move.moving_crouch = FALSE;

		if (state_data->cower)
		{
			if (state_data->cower_from_retreat)
			{
				actor->orders.move.stationary_crouch = TEST_FLAG(actor_definition->flags, 23);
			}
			else
			{
				actor->orders.move.stationary_crouch = TRUE;
			}
		}
		else
		{
			actor->orders.move.stationary_crouch = (actor_definition->flags & FLAG(7)) && actor->state.combat_status > 0;
		}
	}

	actor->orders.move.panicked = FALSE;
	actor->orders.move.dive_into_cover = FALSE;
	actor->orders.move.emerge_from_cover = FALSE;

	if (actor->meta.timeslice && !actor->meta.swarm)
	{
		boolean at_position = FALSE;

		switch (state_data->guard_location_type)
		{
		case 0:
		case 1:
			actor_move_halt(actor_index);
			at_position = TRUE;
			break;

		case 2:
		{
			real distance_squared = distance_squared3d(&actor->input.position.body_position, &state_data->guard_point.position);

			if (distance_squared < state_data->guard_point.radius * state_data->guard_point.radius)
			{
				actor_move_halt(actor_index);
			}
			else
			{
				actor_move_to_point(actor_index, &state_data->guard_point.position, state_data->guard_point.surface_index, NONE);
			}

			at_position = distance_squared < 9.0f;
			break;
		}

		case 3:
			if (state_data->guard_firing_position_index != NONE)
			{
				actor->firing_positions.current_position_index = state_data->guard_firing_position_index;
				actor->firing_positions.current_position_found_outside_range = FALSE;

				if (!actor_move_to_firing_position(actor_index, state_data->guard_firing_position_index, NULL))
				{
					actor_discard_firing_position(actor_index, state_data->guard_firing_position_index, FALSE);
					actor->firing_positions.current_position_index = NONE;
				}
			}

			at_position = !actor->control.path.path.valid || distance_squared3d(&actor->control.path.path.endpoint.point, &actor->input.position.body_position) < 9.0f;
			break;

		default:
			match_halt(THIS_FILE, 685);
		}

		state_data->path_begun = TRUE;

		if (at_position)
		{
			if (state_data->shout_about_dead_friend)
			{
				struct prop_datum *prop = prop_get(state_data->shout_dead_friend_prop_index);

				state_data->shout_about_dead_friend = FALSE;
				state_data->shout_dead_friend_prop_index = NONE;
				actor_stimulus_suspicion(actor_index, 2, 600);
				ai_communication_event(7, actor->meta.unit_index, prop->unit_index, NONE, NONE, 2, NULL);
			}

			if (state_data->post_combat)
			{
				action_guard_speak_post_combat(actor_index);

				if (actor->external_orders.postcombat_type == 9 && state_data->guard_location_type == 2)
				{
					state_data->post_combat_shooting = TRUE;
				}
			}
		}
	}

	if (state_data->post_combat_shooting)
	{
		actor->orders.look.primary_priority = 7;
		actor->orders.look.primary_direction.type = 2;
		actor->orders.combat.shoot_at_target = TRUE;
		actor->orders.combat.use_manual_target_point = TRUE;
		point_from_line3d(&state_data->guard_point.position, global_up3d, 0.05f, &actor->orders.combat.target_point);
	}
	else if (state_data->guard_look_prop_index != NONE)
	{
		actor->orders.look.primary_priority = 5;
		actor->orders.look.primary_direction.type = 1;
		actor->orders.look.primary_direction.prop_index = state_data->guard_look_prop_index;
	}
	else if (state_data->has_guard_direction)
	{
		actor->orders.look.primary_priority = state_data->aim_in_guard_direction ? 5 : 3;
		actor->orders.look.primary_direction.type = 4;
		actor->orders.look.primary_direction.vector = state_data->guard_direction;
	}
	else if (actor->state.combat_status > 0 && actor->target.target_prop_index != NONE)
	{
		actor->orders.look.primary_priority = 3;
		actor->orders.look.primary_direction.type = 1;
		actor->orders.look.primary_direction.prop_index = actor->target.target_prop_index;
	}
	else
	{
		actor->orders.look.primary_priority = 0;
	}

	actor->orders.look.idle_look_type = actor->state.combat_status >= 4 ? 4 : 2;
}
