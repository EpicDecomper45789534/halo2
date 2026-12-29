/*
ACTOR_TYPE_FLOOD.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "units/units.h"
#include "ai/actions.h"
#include "ai/actor_definitions.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/actor_combat.h"
#include "ai/actor_moving.h"
#include "ai/props.h"
#include "tag_files/tag_groups.h"

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actor_type_flood.c"

/* ---------- prototypes */

void flood_decide_action(long actor_index);
boolean actor_type_flood_desire_shamble(long actor_index);

/* ---------- globals */

struct actor_type_definition actor_type_flood =
{
	"flood",
	8,
	0,
	0,
	0,
	TRUE,
	FALSE,
	NULL,
	flood_decide_action
};

/* ---------- code */

void flood_decide_action(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);

	actor_action_handle_initial_action(actor_index);
	actor_action_handle_pending_command_list(actor_index);
	actor_action_handle_surprise(actor_index, 4);

	if (!actor_action_deny_transition(actor_index))
	{
		actor_action_handle_berserking_from_damage(actor_index);
		actor_action_handle_berserk_transition(actor_index, 3);
		actor_action_handle_combat_transition(actor_index);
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

	case _actor_action_flee:
		if (actor->state.action_data.flee.unable_to_flee)
		{
			actor_action_handle_combat_status(actor_index, TRUE, TRUE);
		}
		else
		{
			actor_action_handle_done_fleeing(actor_index);
		}
		break;

	case _actor_action_guard:
		actor_action_handle_combat_status(actor_index, actor_action_can_stop_guarding(actor_index, 3, 6), FALSE);
		break;

	case _actor_action_uncover:
	case _actor_action_search:
	case _actor_action_wait:
		if (!actor_action_handle_combat_status(actor_index, TRUE, FALSE))
		{
			actor_action_handle_exit_pursuit(actor_index);
		}
		break;

	case _actor_action_obey:
		actor_action_handle_combat_status(actor_index, actor->state.action_data.obey.initiative, actor->state.action_data.obey.finished);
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

boolean actor_type_flood_desire_shamble(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_variant_definition *actor_variant_definition = actor_variant_definition_get(actor->meta.variant_definition_index);
	struct actor_variant_definition *actor_firing_variant_definition = actor_combat_get_firing_variant_definition(actor_index);
	boolean shamble = FALSE;
	boolean compute = FALSE;

	if (!unit_is_busy(actor->meta.unit_index) && !actor_path_has_path(actor_index))
	{
		shamble = TRUE;
	}
	else if (actor->state.mode < 3)
	{
		shamble = TRUE;
	}
	else if (actor->state.combat_status < 5)
	{
		shamble = FALSE;
	}
	else
	{
		struct unit_datum *unit = unit_get(actor->meta.unit_index);
		struct prop_datum *prop = actor->target.target_prop_index == NONE ? NULL : prop_get(actor->target.target_prop_index);

		if (unit->unit.animation.state == _unit_state_hard_ping && !actor->emotions.berserk)
		{
			shamble = TRUE;
		}
		else if (prop && prop->distance > actor_firing_variant_definition->ranged_combat.maximum_firing_range)
		{
			shamble = FALSE;
		}
		else if (actor->emotions.berserk && prop && prop->distance > actor_firing_variant_definition->ranged_combat.berserk_firing_range_upper_bound)
		{
			shamble = FALSE;
		}
		else if (TEST_FLAG(unit->object.damage_flags, _object_melee_attack_inhibited_bit))
		{
			shamble = TRUE;
		}
		else if (actor->emotions.berserk ||
			(actor->state.action == _actor_action_charge && (actor->state.action_data.charge.goal == 2 || actor->state.action_data.charge.goal == 3)))
		{
			shamble = FALSE;
		}
		else if (!actor_has_ranged_weapon(actor_index) || actor->input.underwater)
		{
			shamble = FALSE;
		}
		else if (actor_variant_definition->movement_switching.movement_type == 0)
		{
			shamble = FALSE;
		}
		else if (actor_variant_definition->movement_switching.movement_type == 1)
		{
			shamble = TRUE;
		}
		else if (prop && prop->distance < actor_firing_variant_definition->ranged_combat.combat_range_upper_bound)
		{
			shamble = TRUE;
		}
		else
		{
			compute = TRUE;
		}
	}

	if (compute)
	{
		boolean reset_timers = FALSE;

		if (actor->emotions.crouch_switching_active)
		{
			boolean toggle = FALSE;

			if (actor->emotions.crouch_switching_stay_timer > 0)
			{
				actor->emotions.crouch_switching_stay_timer--;
			}
			else if (TEST_FLAG(actor_variant_definition->flags, 3) && actor->situation.close_friends > 0)
			{
				struct prop_datum *target;
				struct prop_datum *friend_prop;
				struct prop_iterator iterator;
				short friends_ahead;
				short friends_nearby;
				short friends_behind;

				friends_behind = friends_nearby = friends_ahead = 0;

				match_assert(THIS_FILE, 191, actor->target.target_prop_index != NONE);
				target = prop_get(actor->target.target_prop_index);

				prop_iterator_new(&iterator, actor_index);
				while ((friend_prop = prop_iterator_next(&iterator)) != NULL)
				{
					if (prop_acknowledged(friend_prop) && !friend_prop->enemy && !friend_prop->dead &&
						friend_prop->distance < 15.0f && friend_prop->actor_index != NONE)
					{
						struct actor_datum *friend_actor = actor_get(friend_prop->actor_index);

						if (friend_actor->emotions.crouch_switching_active)
						{
							real_vector3d vector;
							real dot;

							vector_from_points3d(&actor->input.position.body_position, &friend_actor->input.position.body_position, &vector);
							dot = dot_product3d(&vector, &target->actor_to_prop);

							if (dot > 1.4f)
							{
								friends_ahead++;
							}
							else if (dot < -1.4f)
							{
								friends_behind++;
							}
							else
							{
								friends_nearby++;
							}
						}
					}
				}

				if (actor->emotions.crouch_switching_current_value)
				{
					if (friends_behind == 0 && friends_ahead > friends_nearby)
					{
						toggle = TRUE;
					}
				}
				else
				{
					if (friends_ahead == 0 && friends_behind > friends_nearby)
					{
						toggle = TRUE;
					}
				}
			}

			if (!toggle)
			{
				match_assert(THIS_FILE, 246, actor->emotions.crouch_switching_change_timer > 0);
				if (--actor->emotions.crouch_switching_change_timer == 0)
				{
					toggle = TRUE;
				}
			}

			if (toggle)
			{
				actor->emotions.crouch_switching_current_value = !actor->emotions.crouch_switching_current_value;
				reset_timers = TRUE;
			}
		}
		else
		{
			real chance = actor_variant_definition->movement_switching.initial_crouch_chance;

			if (actor->situation.area_friends > 0)
			{
				struct prop_datum *friend_prop;
				struct prop_iterator iterator;
				short friends_standing;
				short friends_crouching;
				real bias;

				friends_crouching = friends_standing = 0;

				prop_iterator_new(&iterator, actor_index);
				while ((friend_prop = prop_iterator_next(&iterator)) != NULL)
				{
					if (prop_acknowledged(friend_prop) && !friend_prop->enemy && !friend_prop->dead && friend_prop->actor_index != NONE)
					{
						struct actor_datum *friend_actor = actor_get(friend_prop->actor_index);

						if (friend_actor->meta.type == actor->meta.type && friend_actor->state.combat_status >= 5)
						{
							if (friend_actor->emotions.defensive_crouch)
							{
								friends_crouching++;
							}
							else
							{
								friends_standing++;
							}
						}
					}
				}

				bias = 0.0f;
				bias += friends_crouching * (1.0f - chance);
				bias += friends_standing * (0.0f - chance);
				chance -= 0.5f * bias;
			}

			{
				real random = real_random();

				actor->emotions.crouch_switching_active = TRUE;
				actor->emotions.crouch_switching_current_value = random < chance;
			}
			reset_timers = TRUE;
		}

		if (reset_timers)
		{
			real time;

			if (actor->emotions.crouch_switching_current_value)
			{
				time = real_random_range(actor_variant_definition->movement_switching.crouch_time_lower_bound,
					actor_variant_definition->movement_switching.crouch_time_upper_bound);
			}
			else
			{
				time = real_random_range(actor_variant_definition->movement_switching.run_time_lower_bound,
					actor_variant_definition->movement_switching.run_time_upper_bound);
			}

			actor->emotions.crouch_switching_change_timer = (short)MAX(time * 30.0f, 31.0f);
			actor->emotions.crouch_switching_stay_timer = 30;
		}

		shamble = actor->emotions.crouch_switching_current_value;
	}
	else
	{
		actor->emotions.crouch_switching_active = FALSE;
	}

	return shamble;
}
