/*
ACTION_AVOID.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_firing_position.h"
#include "ai/actors.h"
#include "ai/path.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\action_avoid.c"

/* ---------- code */

boolean action_avoid_setup(
	long actor_index,
	struct avoid_state_data *state_data)
{
	match_assert(THIS_FILE, 30, state_data);

	csmemset(state_data, 0, sizeof(*state_data));

	return TRUE;
}

void action_avoid_begin(
	long actor_index)
{
}

void action_avoid_end(
	long actor_index)
{
}

boolean action_avoid_perform(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	match_assert(THIS_FILE, 55, !actor->meta.swarm);

	if (actor->meta.timeslice)
	{
		struct firing_position_evaluation_context evaluation_context;
		struct firing_position best_firing_position;
		long current_owner;
		struct path_state area_path_state;
		boolean area_path_state_valid;
		short firing_position_index;

		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = 6;

		firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, &best_firing_position, &current_owner, &area_path_state, &area_path_state_valid);
		actor_change_firing_position(actor_index, firing_position_index, &best_firing_position, current_owner, &area_path_state, area_path_state_valid);
	}

	return actor->danger_zone.danger_type == 0;
}

void action_avoid_update(
	long actor_index)
{
}

void action_avoid_control(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->target.target_type >= 5)
	{
		actor->orders.combat.shoot_at_target = TRUE;
		actor->orders.look.primary_priority = 7;
		actor->orders.look.primary_direction.type = 2;
	}
	else if (actor->danger_zone.danger_type > 0)
	{
		actor->orders.look.primary_priority = 5;
		actor->orders.look.primary_direction.type = 5;
	}
	else
	{
		actor->orders.look.primary_priority = 5;
		actor->orders.look.primary_direction.type = 2;
	}

	actor->orders.look.idle_look_type = 4;
	actor->orders.move.stationary_crouch = actor->emotions.defensive_crouch;
	actor->orders.move.moving_crouch = FALSE;
	actor->orders.move.panicked = FALSE;
	actor->orders.move.dive_into_cover = FALSE;
	actor->orders.move.emerge_from_cover = FALSE;
}
