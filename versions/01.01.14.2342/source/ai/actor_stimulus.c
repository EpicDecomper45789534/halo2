/*
ACTOR_STIMULUS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "main/console.h"
#include "math/real_math.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "tag_files/tag_groups.h"
#include "objects/objects.h"
#include "units/units.h"
#include "game/game_time.h"
#include "game/game_allegiance.h"
#include "game/cheats.h"
#include "game/players.h"
#include "ai/actions.h"
#include "ai/actors.h"
#include "ai/actor_definitions.h"
#include "ai/actor_looking.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/ai_communication.h"
#include "ai/ai_debug.h"
#include "ai/props.h"

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actor_stimulus.c"

/* ---------- prototypes */

static void actor_stimulus_combat(long actor_index, short combat_transition, real_point3d const *guard_point,
	long guard_point_surface_index, real guard_point_distance, real_vector3d const *vector, long guard_timer,
	long prop_index, long prop_look_timer, boolean prop_look_while_moving);

/* ---------- code */

void actor_stimulus_clear(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	csmemset(&actor->stimuli, 0, sizeof(actor->stimuli));

	return;
}

static void actor_stimulus_combat(
	long actor_index,
	short combat_transition,
	real_point3d const *guard_point,
	long guard_point_surface_index,
	real guard_point_distance,
	real_vector3d const *vector,
	long guard_timer,
	long prop_index,
	long prop_look_timer,
	boolean prop_look_while_moving)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->state.mode < 3 && combat_transition >= actor->stimuli.combat_transition)
	{
		actor->stimuli.combat_transition = combat_transition;
		if (!guard_point)
		{
			actor->stimuli.combat_transition_guard_at_point = FALSE;
		}
		else
		{
			actor->stimuli.combat_transition_guard_at_point = TRUE;
			actor->stimuli.combat_transition_guard_point = *guard_point;
			actor->stimuli.combat_transition_guard_point_surface_index = guard_point_surface_index;
			actor->stimuli.combat_transition_guard_point_distance = guard_point_distance;
		}
		if (!vector)
		{
			actor->stimuli.combat_transition_has_vector = FALSE;
		}
		else
		{
			actor->stimuli.combat_transition_has_vector = TRUE;
			actor->stimuli.combat_transition_vector = *vector;
		}
		actor->stimuli.combat_transition_prop_index = prop_index;
		actor->stimuli.combat_transition_prop_look_timer = prop_look_timer;
		actor->stimuli.combat_transition_prop_look_while_moving = prop_look_while_moving;
		actor->stimuli.combat_transition_guard_timer = guard_timer;
	}

	return;
}

void actor_stimulus_surprise(
	long actor_index,
	short surprise_level,
	long prop_index,
	real_vector3d const *surprise_vector)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (surprise_level > actor->stimuli.surprise_level)
	{
		actor->stimuli.surprise_level = surprise_level;
		actor->stimuli.surprise_prop_index = prop_index;

		if (!surprise_vector)
		{
			actor->stimuli.surprise_has_vector = FALSE;
		}
		else
		{
			actor->stimuli.surprise_has_vector = TRUE;
			actor->stimuli.surprise_vector = *surprise_vector;
		}
	}

	return;
}

void actor_stimulus_suspicion(
	long actor_index,
	short suspicion_combat_status,
	long suspicion_timer)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->stimuli.suspicion_combat_status < suspicion_combat_status)
	{
		actor->stimuli.suspicion_combat_status = suspicion_combat_status;
		actor->stimuli.suspicion_timer = suspicion_timer;
	}
	else if (actor->stimuli.suspicion_combat_status == suspicion_combat_status)
	{
		actor->stimuli.suspicion_timer = MAX(actor->stimuli.suspicion_timer, suspicion_timer);
	}

	return;
}

void actor_stimulus_prop_sighted(
	long actor_index,
	long prop_index,
	boolean new_enemy)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_index);

	if (!prop->dead && actor->meta.unit_index != NONE && prop->enemy)
	{
		ai_communication_event((short)(new_enemy ? 4 : 5), actor->meta.unit_index, prop->unit_index, 3, NONE, NONE, NULL);
	}

	return;
}

void actor_stimulus_prop_acknowledged(
	long actor_index,
	long prop_index,
	boolean reappearance,
	boolean expected)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	struct prop_datum *prop = prop_get(prop_index);

	if (!prop->dead)
	{
		{
			struct direction_specification direction;

			direction.type = _direction_specification_prop;
			direction.prop_index = prop_index;
			actor_look_secondary(actor_index, 4, 1, &direction);
		}

		if (prop->enemy)
		{
			short surprise_level = 0;
			boolean flank = dot_product3d(&prop->actor_to_prop, &actor->input.facing_vector) < 0.5f;
			short combat_status = actor->state.combat_status;

			if (combat_status == 0)
			{
				short mode = actor->state.mode;

				expected = FALSE;

				if (mode < 3)
				{
					if (prop->shooting)
					{
						surprise_level = 1;
					}

					if (prop->distance < actor_definition->panic.surprise_distance)
					{
						surprise_level = MAX(surprise_level, 3);
					}
				}
			}
			else if (combat_status >= 5 && !flank)
			{
				expected = TRUE;
			}

			if (!expected && prop->shooting && prop->distance < actor_definition->panic.surprise_distance)
			{
				if (flank)
				{
					surprise_level = MAX(surprise_level, 7);
				}
				else
				{
					surprise_level = MAX(surprise_level, 6);
				}
			}

#ifdef DEBUG
			if (ai_debug.print_surprise && prop->player)
			{
				char const *surprise_level_names[8];

				surprise_level_names[0] = "none";
				surprise_level_names[1] = "enemy-shoot";
				surprise_level_names[2] = "impact";
				surprise_level_names[3] = "enemy-close";
				surprise_level_names[4] = "grenade";
				surprise_level_names[5] = "damage";
				surprise_level_names[6] = "unexp-close-shoot";
				surprise_level_names[7] = "unexp-behind-shoot";

				console_printf(FALSE, "%s %d: surprise %s: %s %sexp %s %sshoot %s (%.1f%c%.1f)",
					actor_type_get_name(actor->meta.type),
					actor_index & 0xffff,
					surprise_level_names[surprise_level],
					combat_status == 0 ? "noncom" : "combat",
					expected ? "" : "un",
					flank ? "flank" : "front",
					prop->shooting ? "" : "not",
					prop->distance < actor_definition->panic.surprise_distance ? "close" : "far",
					prop->distance,
					prop->distance < actor_definition->panic.surprise_distance ? '<' : '>',
					actor_definition->panic.surprise_distance);
			}
#endif

			if (surprise_level > 0)
			{
				actor_stimulus_surprise(actor_index, surprise_level, prop_index, &prop->actor_to_prop);
			}

			if (actor->state.combat_status < 3 && !expected && prop->visibility < 2 && actor->meta.unit_index != NONE)
			{
				ai_communication_event(6, actor->meta.unit_index, prop->unit_index, 3, NONE, NONE, NULL);
			}
		}
	}

	if (prop->player && prop->enemy && !prop->dead && actor->meta.type != _actor_type_mounted_weapon && cheat.medusa)
	{
		actor_kill(actor_index, FALSE, TRUE);
	}

	return;
}

void actor_stimulus_damage(
	long actor_index,
	long prop_index,
	real damage,
	real_vector3d const *damage_vector)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = NULL;
	real_vector3d const *surprise_vector = NULL;
	real_vector3d direction;
	boolean has_direction = FALSE;

	if (prop_index != NONE)
	{
		prop = prop_get(prop_index);
		match_assert(THIS_FILE, 340, prop_acknowledged(prop));
	}

	if (prop)
	{
		surprise_vector = &prop->actor_to_prop;
	}
	else if (damage_vector)
	{
		real magnitude_squared = magnitude_squared3d(damage_vector);

		if (magnitude_squared > 0.25f)
		{
			scale_vector3d(damage_vector, -1.0f / (real)sqrt(magnitude_squared), &direction);
			surprise_vector = &direction;
			has_direction = TRUE;
		}
	}

	actor->stimuli.was_damaged = TRUE;

	if ((!prop || prop->enemy) && actor->state.mode < 3)
	{
		actor_stimulus_surprise(actor_index, 5, prop_index, surprise_vector);
		actor_stimulus_combat(actor_index, 5, NULL, NONE, 0.0f, surprise_vector, 90, prop_index, 150, FALSE);
	}

	{
		struct direction_specification look_direction;

		if (prop_index != NONE)
		{
			look_direction.type = _direction_specification_prop;
			look_direction.prop_index = prop_index;
		}
		else if (has_direction)
		{
			look_direction.type = _direction_specification_vector;
			look_direction.vector = direction;
		}
		else
		{
			return;
		}

		actor_look_secondary(actor_index, 11, 1, &look_direction);
	}

	return;
}

void actor_stimulus_weapon_impact(
	long actor_index,
	long object_index,
	real_point3d const *position,
	short count)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);

	if (actor->danger_zone.danger_type > 0 && actor->danger_zone.object_index == object_index && actor->danger_zone.acknowledgement_timer > 0)
	{
		ai_communication_event(10, actor->meta.unit_index, NONE, NONE, NONE, NONE, NULL);
	}
	else
	{
		real_vector3d vector;
		real distance;

		vector_from_points3d(&actor->input.position.head_position, position, &vector);
		distance = normalize3d(&vector);

		if (fabs(distance) < _real_epsilon)
		{
			vector = actor->input.facing_vector;
		}

		if (actor->state.mode < 3 && distance < actor_definition->panic.surprise_distance)
		{
			actor_stimulus_surprise(actor_index, 2, NONE, &vector);
		}

		actor_stimulus_combat(actor_index, 3, NULL, NONE, 0.0f, &vector, 90, NONE, 0, FALSE);
	}

	{
		struct direction_specification direction;

		direction.type = _direction_specification_point;
		direction.point = *position;
		actor_look_secondary(actor_index, 3, 1, &direction);
	}

	return;
}

void actor_stimulus_weapon_detonation(
	long actor_index,
	long object_index,
	real_point3d const *position,
	short count)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	{
		real_vector3d vector;
		real distance;

		vector_from_points3d(&actor->input.position.head_position, position, &vector);
		distance = normalize3d(&vector);

		if (fabs(distance) < _real_epsilon)
		{
			vector = actor->input.facing_vector;
		}

		if (actor->state.mode < 3 && distance < actor_definition->panic.surprise_distance)
		{
			actor_stimulus_surprise(actor_index, 4, NONE, &vector);
		}

		actor_stimulus_combat(actor_index, 3, NULL, NONE, 0.0f, &vector, 90, NONE, 0, FALSE);

		if (object_index != NONE && game_team_is_enemy(actor->meta.team_index,
			((struct object_datum *)object_get_and_verify_type(object_index, NONE))->object.owner_team_index))
		{
			actor_stimulus_suspicion(actor_index, 2, 900);
		}
	}

	{
		struct direction_specification direction;

		direction.type = _direction_specification_point;
		direction.point = *position;
		actor_look_secondary(actor_index, 6, 1, &direction);
	}

	return;
}

void actor_stimulus_prop_just_killed(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_index);

	actor->state.been_in_combat = TRUE;

	if (!prop->enemy)
	{
		struct actor_datum *actor = actor_get(actor_index);
		struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
		long killer_prop_index = actor_perception_find_killer_prop_index(actor_index, prop_index, TRUE);

		if (prop->type == actor_definition->panic.panic_leader_type && actor->stimuli.panic_type < 8 &&
			real_seed_random(get_global_random_seed_address()) < actor_definition->panic.panic_chance_leader_type_killed)
		{
			actor->stimuli.panic_type = 8;
			actor->stimuli.panic_prop_index = killer_prop_index;
		}

		if (prop->distance < 8.0f && killer_prop_index != NONE)
		{
			struct prop_datum *killer_prop = prop_get(killer_prop_index);

			if (killer_prop->enemy)
			{
				if (killer_prop->visibility > 0 && killer_prop->quantized_facing <= 2)
				{
					real flee_chance = actor_definition->panic.panic_chance_friend_killed;

					if ((TEST_FLAG(actor_definition->flags2, 5) && game_time_get() > actor->emotions.flee_with_friends_disable_time &&
						actor_emotion_flee_with_friends(actor_index, &flee_chance)) ||
						real_seed_random(get_global_random_seed_address()) < flee_chance)
					{
						if (actor->stimuli.panic_type < 3)
						{
							actor->stimuli.panic_type = 3;
							actor->stimuli.panic_prop_index = killer_prop_index;
						}
					}
				}

				if (killer_prop->unopposable_enemy)
				{
					killer_prop->unopposable_casualties_inflicted++;
					killer_prop->unopposable_casualty_decay_timer = 750;
				}
			}
		}
	}

	return;
}

void actor_stimulus_prop_fleeing(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	struct prop_datum *prop = prop_get(prop_index);

	if (!prop->enemy && TEST_FLAG(actor_definition->flags2, 5) && game_time_get() > actor->emotions.flee_with_friends_disable_time)
	{
		real flee_chance = actor_definition->panic.panic_chance_friend_killed;

		if (actor_emotion_flee_with_friends(actor_index, &flee_chance) ||
			real_seed_random(get_global_random_seed_address()) < flee_chance)
		{
			if (actor->stimuli.panic_type < 3)
			{
				long panic_prop_index = actor->target.target_prop_index;

				if (prop->actor_index != NONE)
				{
					struct actor_datum *friend_actor = actor_get(prop->actor_index);

					if (friend_actor->state.action == _actor_action_flee && friend_actor->state.action_data.flee.flee_prop_index != NONE)
					{
						struct prop_datum *flee_prop = prop_get(friend_actor->state.action_data.flee.flee_prop_index);

						panic_prop_index = prop_get_active_by_unit_index(actor_index, flee_prop->unit_index);
					}

					actor->stimuli.panic_type = 2;
					actor->stimuli.panic_prop_index = panic_prop_index;
				}

			}
		}
	}

	return;
}

void actor_stimulus_enter_combat_found_body(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_index);

	actor->emotions.corpse_ignore_time = game_time_get();
	actor_perception_find_prop_pathfinding_location(actor_index, prop_index);
	actor_stimulus_combat(actor_index, 2, &prop->pathfinding_point, prop->pathfinding_surface_index, 1.5f, NULL, 90, prop_index, 90, TRUE);

	return;
}

void actor_stimulus_enter_combat_perceived_enemy(
	long actor_index,
	long prop_index)
{
	struct prop_datum *prop = prop_get(prop_index);

	actor_stimulus_combat(actor_index, 6, NULL, NONE, 0.0f, &prop->actor_to_prop, 90, prop_index, 150, FALSE);

	return;
}

void actor_stimulus_enter_combat_friend_in_combat(
	long actor_index,
	long prop_index)
{
	struct prop_datum *prop = prop_get(prop_index);

	actor_stimulus_combat(actor_index, 1, NULL, NONE, 0.0f, &prop->actor_to_prop, 90, prop_index, 150, FALSE);

	if (prop->actor_index != NONE)
	{
		struct actor_datum *friend_actor = actor_get(prop->actor_index);

		if (friend_actor->state.suspicion_combat_status > 0)
		{
			actor_stimulus_suspicion(actor_index, friend_actor->state.suspicion_combat_status, 450);
		}
	}

	return;
}

void actor_stimulus_bumped(
	long actor_index,
	long prop_index)
{
	struct direction_specification direction;

	direction.type = _direction_specification_prop;
	direction.prop_index = prop_index;
	actor_look_secondary(actor_index, 5, 1, &direction);

	return;
}

void actor_stimulus_environmental_noise(
	long actor_index,
	long object_index,
	real_point3d const *position,
	short count)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->state.mode != 1)
	{
		struct direction_specification direction;

		direction.type = _direction_specification_point;
		direction.point = *position;
		actor_look_secondary(actor_index, 1, 1, &direction);
	}

	return;
}

void actor_stimulus_heard_shooting(
	long actor_index,
	long prop_index)
{
	struct prop_datum *prop = prop_get(prop_index);
	struct direction_specification direction;

	if (prop->enemy)
	{
		actor_stimulus_enter_combat_perceived_enemy(actor_index, prop_index);
	}
	else
	{
		struct unit_datum *unit = unit_get(prop->unit_index);

		actor_stimulus_enter_combat_friend_in_combat(actor_index, prop_index);

		if (unit->unit.player_index != NONE)
		{
			struct player_datum *player = player_get(unit->unit.player_index);

			if (player->aim_assist_unit_index != NONE && player->aim_assist_timestamp + 90 >= game_time_get())
			{
				struct actor_datum *actor = actor_get(actor_index);
				struct unit_datum *aim_assist_unit = unit_get(player->aim_assist_unit_index);

				if (game_team_is_enemy(actor->meta.team_index, aim_assist_unit->object.owner_team_index))
				{
					actor_perception_create_orphan_from_friend(actor_index, player->aim_assist_unit_index, NONE, NONE);
				}
			}
		}
		else if (unit->unit.actor_index != NONE)
		{
			struct actor_datum *friend_actor = actor_get(unit->unit.actor_index);

			if (friend_actor->state.combat_status >= 4)
			{
				actor_derive_target_information(actor_index, unit->unit.actor_index);
			}
		}
	}

	direction.type = _direction_specification_prop;
	direction.prop_index = prop_index;
	actor_look_secondary(actor_index, 7, 1, &direction);

	return;
}

void actor_stimulus_was_surprised(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->stimuli.was_surprised = TRUE;

	return;
}

void actor_stimulus_maneuvering(
	long actor_index,
	boolean advancing,
	boolean flee)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.unit_index != NONE)
	{
		ai_communication_event((short)(advancing ? 22 : 23), actor->meta.unit_index, NONE, NONE, NONE, NONE, NULL);
	}

	if (flee && actor->stimuli.panic_type < 6)
	{
		actor->stimuli.panic_type = 6;
		actor->stimuli.panic_prop_index = NONE;
	}

	return;
}

void actor_stimulus_vehicle_eviction(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->stimuli.vehicle_eviction = TRUE;

	return;
}

void actor_stimulus_noticed_danger_zone(
	long actor_index,
	short danger_type,
	short danger_hostility,
	long danger_object_index,
	real_point3d const *position)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);

	if (actor->meta.unit_index != NONE)
	{
		real_vector3d vector;
		real distance;

		if (danger_type == 2)
		{
			short hostility = NONE;

			switch (danger_hostility)
			{
			case 2:
				hostility = 1;
				break;
			case 1:
				hostility = 2;
				break;
			case 0:
				hostility = 3;
				break;
			}

			ai_communication_event(11, actor->meta.unit_index, NONE, hostility, NONE, NONE, NULL);
		}

		vector_from_points3d(&actor->input.position.head_position, position, &vector);
		distance = normalize3d(&vector);

		if (actor->state.mode < 3 && distance < actor_definition->panic.surprise_distance && danger_type == 2)
		{
			actor_stimulus_surprise(actor_index, 4, NONE, &vector);
		}

		actor_stimulus_combat(actor_index, 4, NULL, NONE, 0.0f, &vector, 0, NONE, 0, FALSE);
	}

	return;
}

void actor_stimulus_abandon_stationary_facing(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);

	if (actor->emotions.defensive_crouch && actor_definition->defensive.change_facing_stand_time > 0.0f)
	{
		actor->emotions.defensive_crouch = FALSE;
		actor->emotions.defensive_crouch_timer = (short)(actor_definition->defensive.change_facing_stand_time * 30.0f);

		if (actor->target.target_prop_index != NONE && prop_get(actor->target.target_prop_index)->distance < 4.0f)
		{
			actor->emotions.perceived_danger = MAX(actor->emotions.perceived_danger, 1.8f);
		}
	}

	return;
}
