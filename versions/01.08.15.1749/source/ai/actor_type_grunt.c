/*
ACTOR_TYPE_GRUNT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actions.h"
#include "ai/actor_types.h"
#include "ai/actors.h"

/* ---------- prototypes */

void grunt_decide_action(long actor_index);

/* ---------- globals */

struct actor_type_definition actor_type_grunt =
{
	"grunt",
	4,
	0,
	0,
	0,
	FALSE,
	FALSE,
	NULL,
	grunt_decide_action
};

/* ---------- code */

void grunt_decide_action(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean friends_elite = actor->situation.area_friends_by_type[_actor_type_elite] > 0;
	boolean close_elite = actor->situation.close_friends_by_type[_actor_type_elite] > 0;

	actor_action_handle_initial_action(actor_index);
	actor_action_handle_pending_command_list(actor_index);
	actor_action_handle_surprise(actor_index, 1);

	if (!actor_action_deny_transition(actor_index))
	{
		actor_action_handle_panic_from_surprise(actor_index);
		actor_action_handle_panic_from_damage(actor_index);
		actor_action_handle_panic_from_attached_projectiles(actor_index);
		actor_action_handle_panic_from_attached_melee_attackers(actor_index);
		actor_action_handle_panic_from_burning_to_death(actor_index);
		actor_action_handle_panic_transition(actor_index, 1, friends_elite, 7);
		actor_action_handle_combat_transition(actor_index);
		actor_action_handle_vehicle_entry(actor_index);
		actor_action_handle_vehicle_exit(actor_index);
		actor_action_handle_grenade_throwing(actor_index);
		actor_action_handle_danger_avoidance(actor_index);
	}

	switch (actor->state.action)
	{
	case _actor_action_fight:
	case _actor_action_charge:
		if (!actor_action_handle_combat_status(actor_index, TRUE, FALSE) &&
			!actor_action_handle_combat_failure(actor_index))
		{
			actor_action_handle_evasion(actor_index);
		}
		break;

	case _actor_action_guard:
		actor_action_handle_combat_status(actor_index, actor_action_can_stop_guarding(actor_index, 3, 6), FALSE);
		break;

	case _actor_action_flee:
		if (close_elite && actor->state.action_data.flee.panic_type > 0 &&
			!action_flee_blind_panic(actor->state.action_data.flee.panic_type))
		{
			actor->state.action_data.flee.done_fleeing = TRUE;
		}

		if (actor->state.action_data.flee.unable_to_flee)
		{
			actor_action_handle_combat_status(actor_index, TRUE, TRUE);
		}
		else if (!actor_action_handle_done_fleeing(actor_index) &&
			actor->state.action_data.flee.panic_type == 0 &&
			actor->state.combat_status >= 5)
		{
			actor_action_consider_grenade(actor_index);
		}
		break;

	case _actor_action_uncover:
	case _actor_action_search:
	case _actor_action_wait:
		if (!actor_action_handle_combat_status(actor_index, TRUE, FALSE))
		{
			actor_action_handle_exit_pursuit(actor_index);
		}
		break;

	case _actor_action_vehicle:
		if (actor->state.action_data.vehicle.vehicle_entry_done || actor->state.action_data.vehicle.vehicle_entry_failed)
		{
			actor_action_handle_combat_status(actor_index, TRUE, TRUE);
		}
		break;

	case _actor_action_obey:
		actor_action_handle_combat_status(actor_index, actor->state.action_data.obey.initiative, actor->state.action_data.obey.finished);
		break;

	case _actor_action_converse:
		actor_action_handle_combat_status(actor_index,
			actor_action_can_stop_conversing(actor_index),
			actor->state.action_data.converse.failed || actor->external_orders.conversation_index == NONE);
		break;

	case _actor_action_avoid:
		if (actor->danger_zone.danger_type == 0)
		{
			actor_action_handle_combat_status(actor_index, TRUE, TRUE);
		}
		break;
	}

	return;
}
