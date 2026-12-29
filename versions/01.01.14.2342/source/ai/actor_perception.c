/*
ACTOR_PERCEPTION.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "objects/objects.h"
#include "units/units.h"
#include "units/unit_definitions.h"
#include "units/bipeds.h"
#include "units/vehicles.h"
#include "items/weapon_definitions.h"
#include "items/projectiles.h"
#include "items/projectile_definitions.h"
#include "ai/ai.h"
#include "ai/ai_communication.h"
#include "ai/ai_information.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/ai_script.h"
#include "ai/actions.h"
#include "ai/actors.h"
#include "ai/actor_combat.h"
#include "ai/actor_definitions.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_looking.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_types.h"
#include "ai/encounters.h"
#include "ai/props.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actor_perception.c"

/* prop_datum.state, besides those of props.h */
enum
{
	_prop_state_unacknowledged = 0,
	_prop_state_becoming_aware,
	_prop_state_orphaned = 4,
	_prop_state_orphan_inspected
};

enum
{
	_actor_knowledge_noncombat = 0,
	_actor_knowledge_guard,
	_actor_knowledge_searching,
	_actor_knowledge_definite,
	NUMBER_OF_ACTOR_KNOWLEDGE_TYPES
};

enum
{
	NUMBER_OF_ACTOR_PERCEPTION_TYPES = 4,
	NUMBER_OF_ACTOR_TARGET_TYPES = 12,
	MAXIMUM_UNOPPOSABLE_ENEMIES = 16
};

/* ai_profile.meters */
enum
{
	_ai_meter_prop_dead_acknowledged = 9,
	_ai_meter_prop_dead_orphaned,
	_ai_meter_prop_dead_unacknowledged,
	_ai_meter_prop_enemy_acknowledged,
	_ai_meter_prop_enemy_orphaned,
	_ai_meter_prop_enemy_unacknowledged,
	_ai_meter_prop_friend_acknowledged,
	_ai_meter_prop_friend_orphaned,
	_ai_meter_prop_friend_unacknowledged
};

/* ---------- prototypes */

static int __cdecl actor_perception_qsort_compare_optional_props(void const *a, void const *b);
static boolean actor_perception_assess_suicide_danger(long actor_index, long unit_index, real suicide_radius, real distance, boolean enemy, boolean currently_perceived);
static short actor_emotion_get_unopposable_enemy(long actor_index, long unit_index, short *enemy_count, short maximum_enemy_count, struct actor_unopposable_enemy *enemies);
static short actor_emotion_assess_unopposable_danger(long actor_index, long prop_index);
static void actor_emotion_unopposable_retreat(long actor_index);
static long actor_perception_unit_from_swarm(long actor_index, struct actor_position_data *sense_position, long swarm_actor_index, long existing_unit_index, boolean mark_units);
static boolean actor_perception_assess_vehicle_danger(struct actor_position_data *sense_position, long actor_index, long vehicle_index, boolean currently_perceived);
static void actor_perception_refresh_danger_zone(long actor_index);
static void actor_perception_refresh_test_object(long actor_index, long object_index, struct actor_prop_environment *enemies, struct actor_prop_environment *friends);
static void actor_perception_refresh(long actor_index);

boolean actor_type_flood_desire_shamble(long actor_index);

/* ---------- globals */

extern long global_object_marker;
short const global_combat_status_table[NUMBER_OF_ACTOR_TARGET_TYPES] =
{
	0, 0, 0, 1, 2, 2, 3, 4, 5, 5, 7, 7
};

short const global_acknowledgement_speeds[NUMBER_OF_ACTOR_KNOWLEDGE_TYPES][NUMBER_OF_ACTOR_PERCEPTION_TYPES] =
{
	{ 0, 0, 1, 3 },
	{ 0, 1, 2, 3 },
	{ 0, 2, 3, 4 },
	{ 0, 3, 4, 4 }
};

/* ---------- code */

#ifdef DEBUG
#define object_mark(object_index) object_mark_function(object_index)
#else
__inline boolean object_mark(long object_index)
{
	struct object_datum *object = object_get(object_index);

	if (object->object.magic_number != global_object_marker)
	{
		object->object.magic_number = global_object_marker;
		return TRUE;
	}

	return FALSE;
}
#endif

void actor_perception_acknowledge(
	long actor_index,
	long prop_index,
	boolean orphan,
	boolean expected)
{
	struct prop_datum *prop = prop_get(prop_index);

	match_assert(THIS_FILE, 0x40d, prop->owner_actor_index == actor_index);
	match_assert(THIS_FILE, 0x40e, prop_acknowledged(prop));
	match_assert(THIS_FILE, 0x40f, prop->orphan_prop_index == NONE);

	prop->tried_to_search = FALSE;
	prop->tried_to_uncover = FALSE;
	prop->abandoned_search = FALSE;
	prop->refresh_stimuli = TRUE;

	actor_stimulus_prop_acknowledged(actor_index, prop_index, orphan, expected);
}

short actor_get_perception_knowledge(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	short knowledge = NONE;

	if (prop_index != NONE)
	{
		struct prop_datum *prop = prop_get(prop_index);

		match_assert(THIS_FILE, 0x56d, prop->owner_actor_index == actor_index);

		if ((prop_acknowledged(prop) || prop->unit_effect == 1 || prop->unit_effect == 2) || (!prop->enemy && (!prop->dead || actor->state.mode >= 3)))
		{
			knowledge = _actor_knowledge_definite;
		}

		if (knowledge == NONE && prop->orphan_prop_index != NONE)
		{
			struct prop_datum *orphan = prop_get(prop->orphan_prop_index);

			knowledge = orphan->definitely_located ? _actor_knowledge_definite : _actor_knowledge_searching;
		}
	}

	if (knowledge == NONE)
	{
		if (actor->state.combat_status >= 2)
		{
			knowledge = _actor_knowledge_searching;
		}
		else
		{
			knowledge = actor->state.mode >= 3;
		}
	}

	return knowledge;
}

void actor_get_vision_distances(
	long actor_index,
	real maximum_vision_distance,
	real perception_factor,
	real horizontal_angle,
	real *full_distance_reference,
	real *partial_distance_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);
	real maximum_full_distance;
	real peripheral_partial_distance;
	real peripheral_full_distance;
	real central_full_angle;
	real partial_distance;
	real full_distance;

	if (horizontal_angle > definition->perception.peripheral_vision_angle)
	{
		partial_distance = 0.0f;
		full_distance = 0.0f;
	}
	else
	{
		maximum_vision_distance *= perception_factor;
		peripheral_partial_distance = perception_factor * definition->perception.peripheral_distance;
		maximum_full_distance = maximum_vision_distance * 0.7f;
		peripheral_full_distance = peripheral_partial_distance * 0.7f;
		peripheral_full_distance = MIN(peripheral_full_distance, 3.5f);

		if (horizontal_angle > definition->perception.maximum_vision_angle)
		{
			partial_distance = peripheral_partial_distance;
			full_distance = peripheral_full_distance;
		}
		else
		{
			real central_partial_angle = definition->perception.central_vision_angle;
			central_full_angle = central_partial_angle * 0.8f;

			if (horizontal_angle < central_partial_angle)
			{
				partial_distance = maximum_vision_distance;
			}
			else
			{
				real t = (horizontal_angle - central_partial_angle) / (definition->perception.maximum_vision_angle - central_partial_angle);

				partial_distance = (1.0f - t) * maximum_vision_distance + t * peripheral_partial_distance;
			}

			if (horizontal_angle < central_full_angle)
			{
				full_distance = maximum_full_distance;
			}
			else
			{
				real t = (horizontal_angle - central_full_angle) / (definition->perception.maximum_vision_angle - central_full_angle);

				full_distance = (1.0f - t) * maximum_full_distance + t * peripheral_full_distance;
			}
		}
	}

	*partial_distance_reference = partial_distance;
	*full_distance_reference = full_distance;
}

static int __cdecl actor_perception_qsort_compare_optional_props(
	void const *a,
	void const *b)
{
	real distance_a = ((struct actor_optional_prop const *)a)->distance_squared;
	real distance_b = ((struct actor_optional_prop const *)b)->distance_squared;

	if (distance_a < distance_b)
	{
		return -1;
	}
	if (distance_a > distance_b)
	{
		return 1;
	}
	return 0;
}

static boolean actor_perception_assess_suicide_danger(
	long actor_index,
	long unit_index,
	real suicide_radius,
	real distance,
	boolean enemy,
	boolean currently_perceived)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (distance < suicide_radius + 10.0f
		&& (actor->danger_zone.danger_type < _actor_danger_zone_suicide
			|| (actor->danger_zone.danger_type == _actor_danger_zone_suicide
				&& actor->danger_zone.object_index != unit_index
				&& distance < actor->danger_zone.current_distance_from_actor)))
	{
		struct unit_datum *unit = object_get_and_verify_type(unit_index, _object_mask_unit);

		csmemset(&actor->danger_zone, 0, sizeof(actor->danger_zone));
		actor->danger_zone.danger_type = _actor_danger_zone_suicide;
		actor->danger_zone.object_index = unit_index;
		actor->danger_zone.danger_radius = suicide_radius;
		object_get_origin(unit_index, &actor->danger_zone.initial_position);
		actor->danger_zone.initial_velocity = unit->object.translational_velocity;
		actor->danger_zone.acknowledgement_timer = 6;
		actor->danger_zone.currently_perceived = currently_perceived;
		actor->danger_zone.hostility = !enemy;

		result = TRUE;
	}

	return result;
}

boolean actor_perception_desire_prop(
	long actor_index,
	short state,
	long unit_index,
	long prop_actor_index,
	boolean in_use,
	boolean player,
	boolean enemy,
	boolean dead,
	short dead_ticks,
	real suicide_radius,
	real distance_squared,
	short required_ticks,
	boolean *tracked_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_datum *prop_actor = prop_actor_index == NONE ? NULL : actor_get(prop_actor_index);
	boolean tracked = FALSE;
	boolean result;

	if ((!enemy || dead) && state >= _prop_state_orphaned && state <= _prop_state_orphan_inspected)
	{
		result = FALSE;
	}
	else if (player)
	{
		result = TRUE;
	}
	else if (prop_actor && (!prop_actor->meta.active || prop_actor->meta.dormant))
	{
		result = FALSE;
	}
	else if (state == NONE && (in_use || required_ticks > 0))
	{
		result = TRUE;
	}
	else if (distance_squared > 1600.0f)
	{
		result = FALSE;
	}
	else if (dead)
	{
		boolean ignore_distance = FALSE;

		result = TRUE;

		if (actor->meta.encounter_index != NONE)
		{
			struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);
			struct unit_datum *unit = unit_get(unit_index);
			long corpse_ignore_time = MAX(encounter->corpse_ignore_time, actor->emotions.corpse_ignore_time);

			if (corpse_ignore_time != NONE
				&& (unit->unit.time_of_death == NONE || unit->unit.time_of_death < corpse_ignore_time))
			{
				result = FALSE;
			}
			ignore_distance = !encounter->enemy_visible && !encounter->enemy_alive && !encounter->stand_down;
		}

		if (result)
		{
			if (ignore_distance)
			{
				result = distance_squared < 225.0f;
			}
			else if (suicide_radius > 0.0f)
			{
				result = TRUE;
			}
			else if (enemy && dead_ticks > 150)
			{
				result = FALSE;
			}
			else if (actor_action_class(actor_index) > 1)
			{
				result = FALSE;
			}
			else
			{
				real maximum_distance_squared = 16.0f;

				if (!enemy && actor->state.mode < 3)
				{
					maximum_distance_squared = 64.0f;
				}
				if (distance_squared < maximum_distance_squared)
				{
					result = TRUE;
				}
				else
				{
					result = FALSE;
				}
			}
		}
	}
	else if (enemy)
	{
		result = TRUE;
		tracked = distance_squared > 36.0f;
	}
	else
	{
		result = distance_squared < 225.0f;
		if (actor->state.combat_status >= 4)
		{
			tracked = TRUE;
		}
		else if (actor->external_orders.pursuit_is_coordinator)
		{
			tracked = FALSE;
		}
		else
		{
			tracked = distance_squared > 16.0f;
		}
	}

	if (tracked_reference)
	{
		*tracked_reference = tracked;
	}

	return result;
}

void actor_perception_find_prop_pathfinding_location(
	long actor_index,
	long prop_index)
{
	struct prop_datum *prop = prop_get(prop_index);

	match_assert(THIS_FILE, 0xe01, prop->owner_actor_index == actor_index);

	if (prop->pathfinding_surface_index == NONE)
	{
		if (prop->vehicle_index != NONE)
		{
			prop->pathfinding_surface_index = vehicle_find_pathfinding_surface_index(prop->vehicle_index, &prop->pathfinding_point);
		}
		else if (object_try_and_get_and_verify_type(prop->unit_index, _object_mask_biped))
		{
			prop->pathfinding_surface_index = biped_find_pathfinding_surface_index(prop->unit_index, &prop->pathfinding_point);
		}
	}
}

long actor_perception_find_killer_prop_index(
	long actor_index,
	long killed_prop_index,
	boolean skip_friendlies)
{
	struct prop_datum *killed_prop = prop_get(killed_prop_index);
	struct unit_datum *unit = object_get_and_verify_type(killed_prop->unit_index, _object_mask_unit);
	long killer_prop_index = NONE;
	long latest_damage_time = 0;
	short attacker_index;

	for (attacker_index = 0; attacker_index < 4; attacker_index++)
	{
		long damage_time = unit->unit.attackers[attacker_index].game_time_stamp;
		long responsible_unit_index = ai_get_responsible_unit(unit->unit.attackers[attacker_index].damage_owner_object_index, TRUE);

		if (responsible_unit_index != NONE)
		{
			long prop_index = prop_get_active_by_unit_index(actor_index, responsible_unit_index);

			if (prop_index != NONE)
			{
				struct prop_datum *prop = prop_get(prop_index);

				if (prop_acknowledged(prop) && (prop->enemy || !skip_friendlies) && damage_time > latest_damage_time)
				{
					killer_prop_index = prop_index;
					latest_damage_time = damage_time;
				}
			}
		}
	}

	return killer_prop_index;
}

long actor_perception_find_recent_damaging_prop_index(
	long actor_index,
	boolean skip_friendlies)
{
	struct actor_datum *actor = actor_get(actor_index);
	long damaging_prop_index = NONE;

	if (actor->meta.unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(actor->meta.unit_index);
		unsigned long latest_damage_time = 0;
		short attacker_index;

		for (attacker_index = 0; attacker_index < 4; attacker_index++)
		{
			long responsible_unit_index = ai_get_responsible_unit(unit->unit.attackers[attacker_index].damage_owner_object_index, TRUE);

			if (responsible_unit_index != NONE)
			{
				long prop_index = prop_get_active_by_unit_index(actor_index, responsible_unit_index);

				if (prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(prop_index);

					if (prop_acknowledged(prop) && (prop->enemy || !skip_friendlies)
						&& unit->unit.attackers[attacker_index].game_time_stamp > latest_damage_time)
					{
						damaging_prop_index = prop_index;
						latest_damage_time = unit->unit.attackers[attacker_index].game_time_stamp;
					}
				}
			}
		}

		match_assert(THIS_FILE, 0xe8e, damaging_prop_index != 0x00000000);
	}

	return damaging_prop_index;
}

void actor_perception_forget_recent_damage(
	long actor_index)
{
	struct prop_iterator iterator;
	struct prop_datum *prop;

	prop_iterator_new(&iterator, actor_index);
	for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
	{
		prop->currently_damaging_me = FALSE;
		prop->ticks_since_damage = NONE;
	}
}

void actor_perception_retreat_successful(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_iterator iterator;
	struct prop_datum *prop;

	prop_iterator_new(&iterator, actor_index);
	for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
	{
		prop->unopposable_trigger_hysteresis = 0;
		prop->unopposable_trigger_threshold = 0;
		prop->unopposable_trigger_timer = 0;
	}
}

boolean actor_compute_prop_unopposable(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_index);
	boolean unopposable = FALSE;

	if (prop_acknowledged(prop) && prop->enemy && !prop->dead)
	{
		if (prop->unreachable_ticks && (actor->target.target_prop_index == prop_index || !actor->situation.visible_reachable_enemies))
		{
			unopposable = TRUE;
		}
		else if (((prop->vehicle_gunner || prop->dangerous_vehicle_driver) && !actor->input.vehicle_gunner && !actor->situation.area_fire_support_friends)
			|| prop->type == _actor_type_mounted_weapon)
		{
			unopposable = TRUE;
		}
	}

	if (prop->unopposable_enemy && !unopposable)
	{
		prop->unopposable_trigger_hysteresis = 0;
		prop->unopposable_trigger_threshold = 0;
		prop->unopposable_trigger_timer = 0;
	}

	if (prop_acknowledged(prop) && !unopposable && actor->emotions.unopposable_retreat_timer > 0
		&& actor->emotions.unopposable_retreat_prop_index == prop_index)
	{
		actor->emotions.unopposable_retreat_timer = 0;
		actor->emotions.unopposable_retreat_prop_index = NONE;
	}

	prop->unopposable_enemy = unopposable;

	return unopposable;
}

real actor_compute_prop_target_weight(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_index);
	struct actor_definition *definition;
	struct actor_variant_definition *variant;
	short target_tokens;
	short preference_tokens;
	real orphan_bonus;
	short distance_class;
	short state_class;

	if (prop->ignore || !prop->enemy
		|| (prop->state >= _prop_state_unacknowledged && prop->state <= _prop_state_becoming_aware)
		|| (prop->dead && prop->dead_ticks >= 150)
		|| prop->type == _actor_type_mounted_weapon)
	{
		return 0.0f;
	}

	definition = actor_definition_get(actor->meta.definition_index);
	variant = actor_variant_definition_get(actor->meta.variant_definition_index);
	target_tokens = 0;
	preference_tokens = 0;
	orphan_bonus = 0.0f;

	if (actor->meta.swarm)
	{
		distance_class = 0;
	}
	else if (prop->unreachable_ticks > 0)
	{
		distance_class = 0;
	}
	else if (!actor_has_ranged_weapon(actor_index))
	{
		real melee_range = actor->emotions.berserk ? variant->ranged_combat.melee_range : variant->ranged_combat.berserk_melee_range;

		if (prop->distance < 2.0f && prop->state != _prop_state_orphan_inspected)
		{
			distance_class = 5;
		}
		else if (prop->vehicle_index != NONE)
		{
			distance_class = 0;
		}
		else if (prop->flying && definition->berserk.melee_leap_velocity == 0.0f)
		{
			distance_class = 0;
		}
		else if (prop->underwater == actor->input.underwater)
		{
			if (prop->distance < melee_range)
			{
				distance_class = 3;
			}
			else
			{
				distance_class = 2;
			}
		}
		else
		{
			distance_class = 1;
		}
	}
	else
	{
		struct weapon_definition *weapon = actor_get_weapon_definition(actor_index);
		struct actor_variant_definition *firing_variant = actor_combat_get_firing_variant_definition(actor_index);

		if (weapon && prop->distance < weapon->weapon.ai_minimum_target_range)
		{
			distance_class = 2;
		}
		else if (prop->underwater != actor->input.underwater)
		{
			distance_class = 2;
		}
		else if (prop->distance < 2.0f && prop->state != _prop_state_orphan_inspected)
		{
			distance_class = 5;
		}
		else if (prop->distance < firing_variant->ranged_combat.combat_range_upper_bound)
		{
			distance_class = 3;
		}
		else
		{
			distance_class = 2;
			if (!(prop->distance < firing_variant->ranged_combat.maximum_firing_range))
			{
				distance_class = 1;
			}
		}
	}

	if (prop->dead)
	{
		state_class = 1;
	}
	else if (!actor->meta.swarm && prop->currently_damaging_me && !prop->unreachable_ticks)
	{
		state_class = 6;
	}
	else if (prop_acknowledged(prop))
	{
		if (actor->meta.swarm)
		{
			state_class = 4;
		}
		else if (prop->unreachable_ticks > 0)
		{
			state_class = 3;
		}
		else if (prop->line_of_sight != 0 && prop->line_of_sight != 1)
		{
			state_class = 3;
		}
		else if (prop->shooting && prop->quantized_facing <= 1)
		{
			state_class = 5;
		}
		else
		{
			state_class = 4;
		}
	}
	else
	{
		match_assert(THIS_FILE, 0x107e, prop_orphaned(prop));

		if (prop->definitely_located)
		{
			state_class = 3;
		}
		else
		{
			state_class = (prop->state == _prop_state_orphaned) + 1;
		}
	}

	if (actor->target.target_prop_index == NONE)
	{
		if (prop->player || prop_index == actor->meta.interesting_orphan_index)
		{
			orphan_bonus = 3.0f;
		}
	}
	else if (prop_index == actor->target.target_prop_index && actor->state.combat_status >= 3)
	{
		target_tokens = 1;
	}

	if (prop->preferred_target)
	{
		preference_tokens = 2;
	}

	return (5.0f / (prop->distance * 0.1f + 1.0f) + orphan_bonus) + 10.0f * (preference_tokens + target_tokens + distance_class + state_class);
}

void actor_situation_update_target_status(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->target.target_prop_index == NONE)
	{
		actor->target.target_type = 0;
		actor->target.target_last_visible_time = NONE;
		actor->target.target_really_alive = FALSE;
	}
	else
	{
		struct prop_datum *target_prop = prop_get(actor->target.target_prop_index);
		struct unit_datum *unit = object_get_and_verify_type(target_prop->unit_index, _object_mask_unit);
		short target_type;

		match_assert(THIS_FILE, 0x10c3, target_prop->enemy);

		switch (target_prop->state)
		{
		case _prop_state_unacknowledged:
			target_type = 0;
			actor->target.target_prop_index = NONE;
			actor->target.target_last_visible_time = NONE;
			break;
		case _prop_state_becoming_aware:
			target_type = 1;
			break;
		case _prop_state_acknowledged:
		case _prop_state_acknowledged_becoming_orphan:
			if (target_prop->dead)
			{
				target_type = 2;
			}
			else if (target_prop->currently_damaging_me)
			{
				target_type = 11;
			}
			else if (target_prop->visibility >= _actor_perception_full)
			{
				target_type = 10;
			}
			else if (target_prop->line_of_sight != 0 && target_prop->line_of_sight != 1)
			{
				target_type = 7;
			}
			else if (target_prop->quantized_facing <= 2 && target_prop->distance < 6.0f)
			{
				target_type = 9;
			}
			else
			{
				target_type = 8;
			}
			break;
		case _prop_state_orphan_inspected:
			if (target_prop->dead)
			{
				target_type = 2;
			}
			else
			{
				target_type = target_prop->abandoned_search ? 3 : 4;
			}
			break;
		case _prop_state_orphaned:
			target_type = (target_prop->definitely_located != 0) + 5;
			break;
		default:
			match_halt(THIS_FILE, 0x110a);
		}

		actor->target.target_type = target_type;

		if (prop_acknowledged(target_prop))
		{
			actor->target.target_really_alive = !target_prop->dead;

			if (target_prop->visibility > 0)
			{
				actor->target.target_last_visible_time = target_prop->last_visible_time;
			}
		}
		else
		{
			actor->target.target_really_alive = !TEST_FLAG(unit->object.damage_flags, _object_dead_bit);
		}
	}
}

void actor_situation_combat_status_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->stimuli.suspicion_combat_status > 0)
	{
		if (actor->state.suspicion_combat_status < actor->stimuli.suspicion_combat_status)
		{
			actor->state.suspicion_combat_status = actor->stimuli.suspicion_combat_status;
			actor->state.suspicion_timer = actor->stimuli.suspicion_timer;
		}
		else if (actor->state.suspicion_combat_status == actor->stimuli.suspicion_combat_status)
		{
			actor->state.suspicion_timer = MAX(actor->state.suspicion_timer, actor->stimuli.suspicion_timer);
		}
		actor->stimuli.suspicion_combat_status = 0;
	}

	match_assert(THIS_FILE, 0x1130, (actor->target.target_type >= 0) && (actor->target.target_type < NUMBER_OF_ACTOR_TARGET_TYPES));

	actor->state.combat_status = MAX(actor->state.suspicion_combat_status, MAX(actor->state.artificial_combat_status, global_combat_status_table[actor->target.target_type]));

	if (actor->state.combat_status > actor->state.suspicion_combat_status)
	{
		actor->state.suspicion_combat_status = 0;
	}

	if (actor->state.mode < 3)
	{
		actor->state.combat_mode_timer = 0;
	}
	else
	{
		actor->state.combat_mode_timer++;
	}

	if (actor->state.combat_status == 0)
	{
		actor->state.in_combat_timer = 0;
	}
	else
	{
		actor->state.in_combat_timer++;
	}

	if (actor->state.combat_status >= _actor_combat_status_certain)
	{
		actor->state.certain_combat_timer++;
		actor->state.uncertain_combat_timer = 0;
	}
	else
	{
		actor->state.certain_combat_timer = 0;
		if (actor->state.uncertain_combat_timer != NONE)
		{
			actor->state.uncertain_combat_timer++;
		}
	}

	if (actor->state.combat_status >= 7)
	{
		actor->state.had_visible_enemy = TRUE;
	}
}

void actor_situation_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	long best_target_prop_index = NONE;
	real best_target_weight = 0.0f;
	boolean attempting_to_get_close = actor->emotions.berserk || actor->state.action == _actor_action_charge;
	struct prop_iterator iterator;
	struct prop_datum *prop;

	csmemset(&actor->situation, 0, sizeof(actor->situation));

	prop_iterator_new(&iterator, actor_index);
	for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
	{
		if (prop_acknowledged(prop) && !prop->dead)
		{
			if (prop->enemy)
			{
				boolean visible = prop->visibility >= _actor_perception_full;
				short threat_level = 0;

				actor->situation.known_enemies++;

				if (visible)
				{
					if (!prop->unreachable_ticks)
					{
						actor->situation.visible_reachable_enemies++;
					}
					actor->situation.cumulative_threats[1]++;
					threat_level = 1;
				}

				if (visible || (prop->shooting && prop->line_of_sight == 0))
				{
					if (prop->currently_damaging_me)
					{
						actor->situation.cumulative_threats[8]++;
						threat_level = MAX(threat_level, 8);
					}
					if (prop->shooting)
					{
						actor->situation.cumulative_threats[4]++;
						threat_level = MAX(threat_level, 4);
					}
					if (prop->quantized_facing <= 2)
					{
						if (visible)
						{
							actor->situation.cumulative_threats[2]++;
							threat_level = MAX(threat_level, 2);
							if (!attempting_to_get_close && prop->distance < 2.0f)
							{
								actor->situation.cumulative_threats[7]++;
								threat_level = MAX(threat_level, 7);
							}
						}
						if (prop->quantized_facing <= 1)
						{
							if (prop->shooting)
							{
								actor->situation.cumulative_threats[5]++;
								threat_level = MAX(threat_level, 5);
							}
							if (prop->quantized_facing <= 0)
							{
								if (visible)
								{
									actor->situation.cumulative_threats[3]++;
									threat_level = MAX(threat_level, 3);
								}
								if (prop->shooting)
								{
									actor->situation.cumulative_threats[6]++;
									threat_level = MAX(threat_level, 6);
								}
							}
						}
					}
				}

				actor->situation.specific_threats[threat_level]++;
			}
			else
			{
				struct unit_datum *unit = object_get_and_verify_type(prop->unit_index, _object_mask_unit);
				struct actor_datum *friend_actor = unit->unit.actor_index == NONE ? NULL : actor_get(unit->unit.actor_index);
				short actor_type = unit->unit.player_index != NONE ? _actor_type_player : (friend_actor ? friend_actor->meta.type : _actor_type_none);
				boolean area = FALSE;
				boolean visible = FALSE;
				boolean close = FALSE;

				match_assert(THIS_FILE, 0x11d4, (actor_type >= 0) && (actor_type < NUMBER_OF_ACTOR_TYPES));

				if (prop->distance < 8.0f)
				{
					area = TRUE;
				}
				else if (prop->fighting && friend_actor && actor->target.target_prop_index != NONE && friend_actor->target.target_prop_index != NONE)
				{
					struct prop_datum *target_prop = prop_get(actor->target.target_prop_index);
					struct prop_datum *friend_target_prop = prop_get(friend_actor->target.target_prop_index);

					if (target_prop->unit_index == friend_target_prop->unit_index)
					{
						area = TRUE;
					}
				}

				if (prop->line_of_sight == 0 || prop->line_of_sight == 1)
				{
					visible = TRUE;
					close = prop->distance < 3.0f;
				}

				if (area)
				{
					actor->situation.area_friends++;
					if (prop->fighting)
					{
						actor->situation.area_fighting_friends++;
					}
					if (prop->fighting && prop->vehicle_gunner)
					{
						actor->situation.area_fire_support_friends++;
					}
					actor->situation.area_friends_by_type[actor_type]++;
					if (prop->fighting)
					{
						actor->situation.area_fighting_friends_by_type[actor_type]++;
					}
				}

				if (visible)
				{
					actor->situation.visible_friends++;
					if (prop->fighting)
					{
						actor->situation.visible_fighting_friends++;
					}
					actor->situation.visible_friends_by_type[actor_type]++;
					if (prop->fighting)
					{
						actor->situation.visible_fighting_friends_by_type[actor_type]++;
					}
				}

				if (close)
				{
					actor->situation.close_friends++;
					if (prop->fighting)
					{
						actor->situation.close_fighting_friends++;
					}
					actor->situation.close_friends_by_type[actor_type]++;
					if (prop->fighting)
					{
						actor->situation.close_fighting_friends_by_type[actor_type]++;
					}
				}
			}
		}

		if (prop->target_weight > best_target_weight)
		{
			best_target_prop_index = iterator.index;
			best_target_weight = prop->target_weight;
		}
	}

	if (best_target_prop_index != actor->target.target_prop_index)
	{
		long old_prop_index = actor->target.target_prop_index;

		actor->target.target_type = 0;
		actor->target.target_prop_index = best_target_prop_index;
		actor->target.target_last_visible_time = NONE;

		if (old_prop_index != NONE)
		{
			struct prop_datum *old_prop = prop_get(old_prop_index);

			old_prop->target_weight = actor_compute_prop_target_weight(actor_index, old_prop_index);
		}
		if (best_target_prop_index != NONE)
		{
			struct prop_datum *best_prop = prop_get(best_target_prop_index);

			best_prop->target_weight = actor_compute_prop_target_weight(actor_index, actor->target.target_prop_index);
		}
	}

	actor_situation_update_target_status(actor_index);
	actor_situation_combat_status_update(actor_index);
}

boolean actor_situation_try_new_target(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *new_prop = prop_get(prop_index);
	struct prop_datum *old_prop = actor->target.target_prop_index == NONE ? NULL : prop_get(actor->target.target_prop_index);

	new_prop->target_weight = actor_compute_prop_target_weight(actor_index, prop_index);

	if (new_prop->target_weight > 0.0f)
	{
		match_assert(THIS_FILE, 0x124d, new_prop->enemy);

		if (!old_prop || new_prop->target_weight >= old_prop->target_weight)
		{
			actor->target.target_type = 0;
			actor->target.target_prop_index = prop_index;
			actor->target.target_last_visible_time = NONE;
			actor_situation_update_target_status(actor_index);
			actor_situation_combat_status_update(actor_index);

			return TRUE;
		}
	}

	return FALSE;
}

boolean actor_perception_friend_prop_is_attacking(
	long actor_index,
	long friend_prop_index,
	real_vector3d *attack_vector)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *friend_prop = prop_get(friend_prop_index);
	boolean attacking = FALSE;

	match_assert(THIS_FILE, 0x1260, prop_acknowledged(friend_prop) && !friend_prop->enemy && !friend_prop->dead);

	if (friend_prop->swarm)
	{
		attacking = FALSE;
	}
	else
	{
		if (friend_prop->player)
		{
			attacking = friend_prop->shooting;
			unit_get_aiming_vector(friend_prop->unit_index, attack_vector);

			if (!attacking && actor->situation.known_enemies > 0)
			{
				struct prop_iterator iterator;
				struct prop_datum *prop;

				prop_iterator_new(&iterator, actor_index);
				for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
				{
					if (prop_acknowledged(prop) && prop->enemy)
					{
						real_vector3d vector_from_friend_to_enemy;

						vector_from_friend_to_enemy.i = prop->body_position.x - friend_prop->body_position.x;
						vector_from_friend_to_enemy.j = prop->body_position.y - friend_prop->body_position.y;
						vector_from_friend_to_enemy.k = prop->body_position.z - friend_prop->body_position.z;
						if (normalize3d(&vector_from_friend_to_enemy) > 0.0f && dot_product3d(&vector_from_friend_to_enemy, attack_vector) > 0.5f)
						{
							attacking = TRUE;
							break;
						}
					}
				}
			}
		}
		else if (friend_prop->actor_index != NONE)
		{
			attacking = actor_attacking_target(friend_prop->actor_index, attack_vector);
		}
	}

	return attacking;
}

short actor_perception_aiming_vector_test_blockage(
	real_point3d const *source_position,
	real_vector3d const *source_vector,
	real_point3d const *friend_position,
	real_vector3d *friend_direction_to_aiming_vector)
{
	real_vector2d direction;
	short result = 0;

	direction.i = source_vector->i;
	direction.j = source_vector->j;

	if (normalize2d(&direction) > 0.0f)
	{
		real_vector3d vector;
		real dot;

		vector_from_points3d(source_position, friend_position, &vector);
		dot = vector.i * direction.i + vector.j * direction.j;

		if (dot > square_root(vector.i * vector.i + vector.j * vector.j) * 0.8660254f)
		{
			real_vector3d offset;
			real horizontal_distance_squared;
			short level;

			dot = -dot;
			offset.i = source_vector->i * dot + vector.i;
			offset.j = source_vector->j * dot + vector.j;
			offset.k = source_vector->k * dot + vector.k;

			if (friend_direction_to_aiming_vector)
			{
				friend_direction_to_aiming_vector->i = -offset.i;
				friend_direction_to_aiming_vector->j = -offset.j;
				friend_direction_to_aiming_vector->k = -offset.k;
			}

			if (offset.k > -0.5f && offset.k < 0.9f)
			{
				result = 2;
			}
			else if (offset.k > -0.8f && offset.k < 1.2f)
			{
				result = 1;
			}
			else
			{
				result = 0;
			}

			if (result > 0)
			{
				horizontal_distance_squared = offset.i * offset.i + offset.j * offset.j;

				if (horizontal_distance_squared < 0.36f)
				{
				}
				else if (horizontal_distance_squared < 1.21f)
				{
					result = 1;
				}
				else
				{
					result = 0;
				}
			}
		}
	}

	return result;
}

boolean actor_emotion_flee_with_friends(
	long actor_index,
	real *flee_chance)
{
	struct actor_datum *actor = actor_get(actor_index);
	short fleeing_count = 0;
	short fighting_count = 0;
	struct prop_iterator iterator;
	struct prop_datum *prop;
	real factor;

	prop_iterator_new(&iterator, actor_index);
	for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
	{
		if (prop_acknowledged(prop) && !prop->enemy && prop->type == actor->meta.type && prop->actor_index != NONE)
		{
			struct actor_datum *friend_actor = actor_get(prop->actor_index);

			if (friend_actor->stimuli.panic_type > 0
				|| (friend_actor->state.action == _actor_action_flee && friend_actor->state.action_data.flee.panic_type > 0))
			{
				fleeing_count++;
			}
			else if (prop->in_combat)
			{
				fighting_count++;
			}
		}
	}

	if (fleeing_count > 1)
	{
		return TRUE;
	}

	if (fighting_count > 1)
	{
		factor = 1.0f - (fighting_count - 1) * 0.25f;
	}
	else
	{
		factor = (1 - fighting_count) * 0.5f + 1.0f;
	}

	*flee_chance *= PIN(factor, 0.0f, 2.0f);

	return FALSE;
}

static short actor_emotion_get_unopposable_enemy(
	long actor_index,
	long unit_index,
	short *enemy_count,
	short maximum_enemy_count,
	struct actor_unopposable_enemy *enemies)
{
	short result = NONE;
	short count = *enemy_count;
	short index;

	for (index = 0; index < count; index++)
	{
		if (enemies[index].unit_index == unit_index)
		{
			result = index;
			break;
		}
	}

	if (result == NONE && count < maximum_enemy_count)
	{
		struct actor_unopposable_enemy *enemy;

		result = count;
		enemy = &enemies[count];
		(*enemy_count)++;
		enemy->unopposable_type = 0;
		enemy->prop_index = NONE;
		enemy->unit_index = NONE;
		enemy->prop = NULL;
		enemy->friends_retreating = 0;
		enemy->closest_retreating_friend_dist_sq = REAL_MAX;
		enemy->closest_retreating_friend_actor_index = NONE;
	}

	return result;
}

static short actor_emotion_assess_unopposable_danger(
	long actor_index,
	long prop_index)
{
	struct prop_datum *prop = prop_get(prop_index);
	short danger = 0;

	if (prop_acknowledged(prop) && prop->unopposable_enemy)
	{
		if (prop->currently_damaging_me)
		{
			danger = 4;
		}
		else if (prop->shooting)
		{
			if (prop->quantized_facing <= 1)
			{
				danger = 3;
			}
			else
			{
				danger = 2;
			}
		}
		else if (prop->visibility >= _actor_perception_full)
		{
			danger = 1;
		}
	}

	return danger;
}

static void actor_emotion_unopposable_retreat(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);
	struct actor_unopposable_enemy enemies[MAXIMUM_UNOPPOSABLE_ENEMIES];
	short enemy_count = 0;
	short index;

	{
		struct prop_iterator iterator;
		struct prop_datum *prop;

		prop_iterator_new(&iterator, actor_index);
		for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
		{
			short type = actor_emotion_assess_unopposable_danger(actor_index, iterator.index);

			if (type > 0)
			{
				long unit_index = prop->unit_index;

				index = actor_emotion_get_unopposable_enemy(actor_index, unit_index, &enemy_count, MAXIMUM_UNOPPOSABLE_ENEMIES, enemies);
				if (index != NONE)
				{
					struct actor_unopposable_enemy *enemy = &enemies[index];

					if (enemy->unopposable_type < type)
					{
						enemy->prop_index = iterator.index;
						enemy->unit_index = unit_index;
						enemy->prop = prop;
						enemy->unopposable_type = type;
					}
				}
			}
			else if (prop_acknowledged(prop) && !prop->enemy && prop->actor_index != NONE && prop->distance < 8.0f)
			{
				struct actor_datum *friend_actor = actor_get(prop->actor_index);

				if (friend_actor->emotions.unopposable_retreat_timer && friend_actor->emotions.unopposable_retreat_prop_index != NONE
					&& (actor->emotions.unopposable_friend_ignore_time == NONE
						|| friend_actor->emotions.unopposable_retreat_start_time >= actor->emotions.unopposable_friend_ignore_time))
				{
					struct prop_datum *friend_retreat_prop = prop_get(friend_actor->emotions.unopposable_retreat_prop_index);
					long enemy_prop_index = prop_get_active_by_unit_index(actor_index, friend_retreat_prop->unit_index);

					if (enemy_prop_index != NONE)
					{
						struct prop_datum *enemy_prop = prop_get(enemy_prop_index);

						if (prop_acknowledged(enemy_prop) && enemy_prop->unopposable_enemy)
						{
							index = actor_emotion_get_unopposable_enemy(actor_index, friend_retreat_prop->unit_index, &enemy_count, MAXIMUM_UNOPPOSABLE_ENEMIES, enemies);
							if (index != NONE)
							{
								struct actor_unopposable_enemy *enemy = &enemies[index];

								enemy->friends_retreating++;
								if (SQR(friend_retreat_prop->distance) < enemy->closest_retreating_friend_dist_sq)
								{
									enemy->closest_retreating_friend_dist_sq = SQR(friend_retreat_prop->distance);
									enemy->closest_retreating_friend_actor_index = prop->actor_index;
								}
								if (enemy->prop_index == NONE)
								{
									enemy->prop_index = enemy_prop_index;
									enemy->unit_index = enemy_prop->unit_index;
									enemy->prop = enemy_prop;
								}
							}
						}
					}
				}
			}
		}
	}

	for (index = 0; index < enemy_count; index++)
	{
		struct prop_datum *enemy_prop = enemies[index].prop;
		boolean player_triggered = FALSE;
		short level = definition->unopposable.trigger_unreachable_level;

		if (enemy_prop->vehicle_gunner || enemy_prop->dangerous_vehicle_driver)
		{
			level = definition->unopposable.trigger_vehicle_level;
		}

		if (enemy_prop->player && definition->unopposable.trigger_player_level > 0
			&& level > definition->unopposable.trigger_player_level)
		{
			level = definition->unopposable.trigger_player_level;
		}

		if (level > 0 && enemies[index].unopposable_type >= level)
		{
			if (enemy_prop->player)
			{
				player_triggered = TRUE;
			}
			else
			{
				enemy_prop->unopposable_trigger_hysteresis = 22;
			}
		}
		else if (enemy_prop->player)
		{
			enemy_prop->unopposable_trigger_hysteresis = 22;
		}

		if (enemy_prop->unopposable_trigger_hysteresis > 0)
		{
			if (!enemy_prop->unopposable_trigger_timer)
			{
				enemy_prop->unopposable_trigger_threshold = (short)(real_random_range(
					definition->unopposable.trigger_time_lower_bound, definition->unopposable.trigger_time_upper_bound) * 30.0f);
			}
			enemy_prop->unopposable_trigger_hysteresis--;
			enemy_prop->unopposable_trigger_timer++;
		}

		if (enemy_prop->visible_ticks >= 45 || enemies[index].unopposable_type >= 4)
		{
			if (enemy_prop->unopposable_trigger_threshold > 0
				&& enemy_prop->unopposable_trigger_timer >= enemy_prop->unopposable_trigger_threshold)
			{
				enemies[index].unopposable_type = MAX(enemies[index].unopposable_type, 7);
			}
			if (player_triggered)
			{
				enemies[index].unopposable_type = MAX(enemies[index].unopposable_type, 8);
			}
			if (definition->unopposable.casualties_trigger > 0
				&& enemy_prop->unopposable_casualties_inflicted >= definition->unopposable.casualties_trigger)
			{
				enemies[index].unopposable_type = MAX(enemies[index].unopposable_type, 9);
			}
			if (definition->unopposable.retreating_friends_trigger > 0
				&& enemies[index].friends_retreating >= definition->unopposable.retreating_friends_trigger)
			{
				enemies[index].unopposable_type = MAX(enemies[index].unopposable_type, 6);
			}
		}
	}

	if (actor->emotions.unopposable_retreat_timer > 0)
	{
		if (--actor->emotions.unopposable_retreat_timer == 0)
		{
			actor->emotions.unopposable_friend_ignore_time = game_time_get();
		}
	}
	else
	{
		long best_prop_index = NONE;
		short best_type = 5;

		for (index = 0; index < enemy_count; index++)
		{
			struct actor_unopposable_enemy *enemy = &enemies[index];

			if (enemy->unopposable_type > best_type && enemy->prop_index != NONE)
			{
				best_type = enemy->unopposable_type;
				best_prop_index = enemy->prop_index;
			}
		}

		if (best_prop_index != NONE)
		{
			actor->emotions.unopposable_retreat_timer = (short)(real_random_range(
				definition->unopposable.retreat_time_lower_bound, definition->unopposable.retreat_time_upper_bound) * 30.0f);
			actor->emotions.unopposable_retreat_prop_index = best_prop_index;
			actor->emotions.unopposable_retreat_start_time = game_time_get();
		}
	}
}

void actor_berserk(
	long actor_index,
	boolean berserk)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (berserk != actor->emotions.berserk)
	{
		actor->emotions.berserk = berserk;
		actor->emotions.played_berserk_sound = FALSE;

		if (actor->meta.swarm)
		{
			long unit_index = actor->meta.swarm_unit_index;

			while (unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(unit_index);

				SET_FLAG(unit->object.damage_flags, _object_melee_attack_inhibited_bit, TRUE);
				unit_index = unit->unit.swarm_next_unit_index;
			}
		}
		else
		{
			struct unit_datum *unit = unit_get(actor->meta.unit_index);

			SET_FLAG(unit->unit.flags, _unit_ignore_hard_pings_bit, berserk);
		}

		if (berserk)
		{
			actor->emotions.forced_to_charge = TRUE;
		}
	}
}

short actor_visibility_at_point(
	long actor_index,
	struct actor_position_data *sense_position,
	real_point3d const *position,
	char lighting,
	short line_of_sight,
	boolean use_frustum,
	boolean store_debugging_information,
	short combat_knowledge_type)
{
	short result = 0;

	if (line_of_sight == 0 || line_of_sight == 1)
	{
		struct actor_datum *actor = actor_get(actor_index);
		struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);
		struct actor_variant_definition *variant = actor_combat_get_firing_variant_definition(actor_index);
		real maximum_vision_distance = definition->perception.maximum_vision_distance;
		real knowledge_factor = 1.0f;
		real_vector3d vector;
		real distance_squared;

		if (variant->ranged_combat.modified_vision_range > 0.0f)
		{
			maximum_vision_distance = variant->ranged_combat.modified_vision_range;
		}

		switch (combat_knowledge_type)
		{
		case _actor_knowledge_noncombat:
			knowledge_factor = 0.4f;
			break;
		case _actor_knowledge_guard:
			knowledge_factor = 0.6f;
			break;
		case _actor_knowledge_searching:
			knowledge_factor = 0.8f;
			break;
		case _actor_knowledge_definite:
			knowledge_factor = 1.0f;
			break;
		default:
			match_unreachable(THIS_FILE, 0x4ef);
		}

		maximum_vision_distance *= knowledge_factor;
		vector_from_points3d(&sense_position->head_position, position, &vector);
		distance_squared = magnitude_squared3d(&vector);

		if (distance_squared < maximum_vision_distance * maximum_vision_distance)
		{
			real light_factor = 1.0f;
			real partial_vision_distance;
			real full_vision_distance;

			if (!TEST_FLAG(definition->flags, 0))
			{
				switch (lighting)
				{
				case 0:
					light_factor = 0.3f;
					break;
				case 1:
					light_factor = 0.7f;
					break;
				}
			}

			{
				real fog = scenario_fog_at_point(&sense_position->body_location, &sense_position->head_position, position);

				if (fog > 0.8f)
				{
					light_factor = 0.15f;
				}
				else
				{
					if (fog > 0.2f)
					{
						light_factor = (0.8f - fog) * light_factor * 1.6666666f;
					}
					light_factor = MAX(light_factor, 0.15f);
				}
			}

#ifdef DEBUG
			{
				struct actor_debug_info *debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

				if (store_debugging_information)
				{
					debug->vision_last_time = game_time_get();
					debug->vision_last_maximum_distance = maximum_vision_distance;
					debug->vision_last_perception_factor = light_factor;
				}
			}
#endif

			if (distance_squared < SQR(maximum_vision_distance * light_factor))
			{
				if (!actor->meta.swarm && use_frustum)
				{
					real_vector3d head_relative_vector;
					real elevation;

					head_relative_vector.i = dot_product3d(&vector, &actor->input.looking_vector);
					head_relative_vector.j = dot_product3d(&vector, &actor->input.looking_left_vector);
					head_relative_vector.k = dot_product3d(&vector, &actor->input.looking_up_vector);
					elevation = arctangent(head_relative_vector.k, square_root(head_relative_vector.i * head_relative_vector.i + head_relative_vector.j * head_relative_vector.j));

					if (elevation > 0.5235988f || elevation < -0.7853982f)
					{
						partial_vision_distance = 0.0f;
						full_vision_distance = 0.0f;
					}
					else
					{
						actor_get_vision_distances(actor_index, maximum_vision_distance, light_factor,
							(real)fabs(arctangent(head_relative_vector.j, head_relative_vector.i)), &full_vision_distance, &partial_vision_distance);
					}
				}
				else
				{
					partial_vision_distance = maximum_vision_distance * light_factor;
					full_vision_distance = 0.7f * partial_vision_distance;
				}

				if (line_of_sight == 0 && distance_squared < full_vision_distance * full_vision_distance)
				{
					result = distance_squared < 36.0f ? 3 : 2;
				}
				else if (distance_squared < partial_vision_distance * partial_vision_distance)
				{
					result = 1;
				}
			}
		}
	}

	return result;
}

short actor_audibility_at_point(
	long actor_index,
	struct actor_position_data *sense_position,
	real_point3d const *position,
	struct location const *location,
	short sound_volume,
	real perception_factor,
	short line_of_sight)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);
	short result = 0;

	if (sound_volume && sense_position->body_location.cluster_index != NONE && location->cluster_index != NONE)
	{
		real hearing_distance = definition->perception.hearing_distance;
		real propagation_distance = -1.0f;
		real final_distance = -1.0f;
		real_vector3d vector;
		real distance_squared;

		vector_from_points3d(&sense_position->head_position, position, &vector);
		distance_squared = magnitude_squared3d(&vector);

		if (dot_product3d(&vector, &sense_position->body_facing) < 0.0f)
		{
			hearing_distance *= 0.8f;
		}

		if (actor->state.mode == 2)
		{
			hearing_distance *= 0.7f;
		}
		else if (actor->state.mode == 1)
		{
			hearing_distance *= 0.4f;
		}

		if (sound_volume == 4)
		{
			hearing_distance *= 0.2f;
		}
		else if (sound_volume == 1)
		{
			hearing_distance *= 0.45f;
		}
		else if (sound_volume == 3)
		{
			hearing_distance *= 0.7f;
		}

		if (scenario_location_deafening(&sense_position->body_location) || scenario_location_deafening(location))
		{
			hearing_distance *= 0.25f;
		}

		if (line_of_sight != 0 && line_of_sight != 1)
		{
			hearing_distance *= 0.7f;
		}

		if (distance_squared < hearing_distance * hearing_distance)
		{
			byte encoded_distance = structure_bsp_get_cluster_encoded_sound_distance(global_structure_bsp_get(),
				location->cluster_index, sense_position->body_location.cluster_index);

			if (!(encoded_distance & 0x80))
			{
				propagation_distance = (encoded_distance & ~0x80) * 2.0157480f;
				final_distance = MAX(2.0f * propagation_distance, square_root(distance_squared));

				if (final_distance < hearing_distance)
				{
					result = (sound_volume >= 3) + 2;
				}
			}
		}

#ifdef DEBUG
		{
			struct actor_debug_info *debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

			debug->audibility_perception_distance = hearing_distance;
			debug->audibility_straight_distance = square_root(distance_squared);
			debug->audibility_valid = TRUE;
			debug->audibility_result = result;
			debug->audibility_final_distance = final_distance;
			debug->audibility_propagation_distance = propagation_distance;
		}
#endif
	}

	return result;
}

void actor_perception_find_sense_position(
	long actor_index,
	real_point3d const *position,
	long prop_index,
	struct actor_position_data *sense_position)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.swarm)
	{
		struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		real best_distance_squared = REAL_MAX;
		long best_unit_index = NONE;
		short index;

		match_assert(THIS_FILE, 0x665, actor->meta.swarm_unit_count > 0);
		match_assert(THIS_FILE, 0x666, actor->meta.swarm_unit_index != NONE);

		for (index = 0; index < swarm->unit_count; index++)
		{
			struct swarm_component_datum *component = swarm_component_get(swarm->component_indices[index]);
			real distance_squared = distance_squared3d(&component->position, position);

			if (distance_squared < best_distance_squared)
			{
				best_distance_squared = distance_squared;
				best_unit_index = swarm->unit_indices[index];
			}
		}

		match_assert(THIS_FILE, 0x677, best_unit_index != NONE);

		actor_input_sample_position(actor_index, best_unit_index, sense_position);
	}
	else
	{
		*sense_position = actor->input.position;
	}
}

static long actor_perception_unit_from_swarm(
	long actor_index,
	struct actor_position_data *sense_position,
	long swarm_actor_index,
	long existing_unit_index,
	boolean mark_units)
{
	struct actor_datum *swarm_actor = actor_get(swarm_actor_index);
	long best_unit_index = NONE;

	match_assert(THIS_FILE, 0x688, swarm_actor->meta.swarm);

	if (swarm_actor->meta.swarm_cache_index != NONE)
	{
		struct swarm_datum *swarm = swarm_get(swarm_actor->meta.swarm_cache_index);
		real best_dist_sq = REAL_MAX;
		short index;

		for (index = 0; index < swarm->unit_count; index++)
		{
			struct swarm_component_datum *component = swarm_component_get(swarm->component_indices[index]);
			real distance_squared = distance_squared3d(&component->position, &sense_position->body_position);

			if (TEST_FLAG(component->flags, 1))
			{
				distance_squared *= 2.25f;
			}
			else if (swarm->unit_indices[index] == existing_unit_index)
			{
				distance_squared *= 0.36f;
			}

			if (distance_squared < best_dist_sq)
			{
				best_dist_sq = distance_squared;
				best_unit_index = swarm->unit_indices[index];
			}

			if (mark_units)
			{
				object_mark(swarm->unit_indices[index]);
			}
		}
	}
	else
	{
		long unit_index = swarm_actor->meta.swarm_unit_index;
		real best_dist_sq = REAL_MAX;

		while (unit_index != NONE)
		{
			struct unit_datum *unit = unit_get(unit_index);
			real_point3d unit_position;
			real distance_squared;

			object_get_origin(unit_index, &unit_position);
			distance_squared = distance_squared3d(&unit_position, &sense_position->body_position);

			if (unit_index == existing_unit_index)
			{
				distance_squared *= 0.36f;
			}

			if (distance_squared < best_dist_sq)
			{
				best_dist_sq = distance_squared;
				best_unit_index = unit_index;
			}

			if (mark_units)
			{
				object_mark(unit_index);
			}

			unit_index = unit->unit.swarm_next_unit_index;
		}
	}

	match_assert(THIS_FILE, 0x6d4, (existing_unit_index == NONE) || (best_unit_index != NONE));

	return best_unit_index;
}

void prop_position_refresh(
	long actor_index,
	long prop_index,
	struct actor_position_data *sense_position,
	boolean forced_position_update,
	boolean full_status_update)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.active)
	{
		struct prop_datum *prop = prop_get(prop_index);
		struct unit_datum *unit = object_get_and_verify_type(prop->unit_index, _object_mask_unit);
		boolean update = forced_position_update || !prop_orphaned(prop);

		if (!update && !prop->orphan_corpse_cheated)
		{
			boolean dead_at_rest = TEST_FLAG(unit->object.damage_flags, _object_dead_bit)
				&& !unit->unit.feign_death_timer
				&& !prop->perception
				&& magnitude_squared3d(&unit->object.translational_velocity) < 0.1f * 0.1f;

			if ((actor->target.target_prop_index != prop_index || (prop->tried_to_uncover && prop->tried_to_search))
				&& dead_at_rest)
			{
				prop->orphan_corpse_cheated = TRUE;
				prop->dead = TRUE;
				update = TRUE;
			}
		}

		if (update)
		{
			long child_index;

			if (prop->swarm && prop->actor_index != NONE && full_status_update)
			{
				long time = game_time_get();

				if (prop->swarm_unit_selected_time + 90 <= time)
				{
					long unit_index;

					prop->swarm_unit_selected_time = time;
					unit_index = actor_perception_unit_from_swarm(actor_index, &actor->input.position, prop->actor_index, prop->unit_index, FALSE);
	
					if (unit_index != prop->unit_index)
					{
						prop->unit_index = unit_index;
						unit = object_get_and_verify_type(unit_index, _object_mask_unit);
	
						if (prop_orphaned(prop))
						{
							prop_get(prop->parent_prop_index)->unit_index = prop->unit_index;
						}
						else if (prop->orphan_prop_index != NONE)
						{
							prop_get(prop->orphan_prop_index)->unit_index = prop->unit_index;
						}
					}
				}
			}

			unit_get_head_position(prop->unit_index, &prop->head_position);
			object_get_origin(prop->unit_index, &prop->body_position);
			unit_get_center_of_mass(prop->unit_index, &prop->center_of_mass);
			prop->velocity = unit->object.translational_velocity;
			prop->pathfinding_surface_index = NONE;
			prop->body_location = object_get(object_get_ultimate_parent(prop->unit_index))->object.location;
			prop->underwater = scenario_location_underwater(&prop->body_location, &prop->center_of_mass, NULL);
			prop->vehicle_index = NONE;
			prop->vehicle_gunner = FALSE;
			prop->dangerous_vehicle_driver = FALSE;
			prop->attached_to_unit_index = NONE;

			if (unit->object.parent_object_index != NONE)
			{
				struct vehicle_datum *vehicle = (struct vehicle_datum *)object_get(unit->object.parent_object_index);

				if (vehicle->object.type == _object_type_vehicle)
				{
					prop->vehicle_index = unit->object.parent_object_index;
					prop->vehicle_gunner = vehicle->unit.gunner_object_index == prop->unit_index || prop->type == _actor_type_mounted_weapon;
					prop->dangerous_vehicle_driver = vehicle->unit.driver_object_index == prop->unit_index
						&& vehicle_causes_collision_damage(prop->vehicle_index);
				}
				else if (FLAG(vehicle->object.type) & _object_mask_unit)
				{
					prop->attached_to_unit_index = unit->object.parent_object_index;
				}
			}

			prop->child_units_attached = 0;
			for (child_index = unit->object.first_child_object_index; child_index != NONE; )
			{
				struct object_datum *child = object_get(child_index);

				if (FLAG(child->object.type) & _object_mask_unit)
				{
					prop->child_units_attached++;
				}
				child_index = child->object.next_object_index;
			}
		}

		actor_perception_find_sense_position(actor_index, &prop->body_position, prop_index, sense_position);
		vector_from_points3d(&sense_position->body_position, &prop->body_position, &prop->actor_to_prop);
		prop->distance = normalize3d(&prop->actor_to_prop);
		if (prop->distance == 0.0f)
		{
			prop->actor_to_prop = *global_forward3d;
		}
	}
}

static boolean actor_perception_assess_vehicle_danger(
	struct actor_position_data *sense_position,
	long actor_index,
	long vehicle_index,
	boolean currently_perceived)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean result = FALSE;

	if (actor->input.vehicle_index == NONE)
	{
		struct vehicle_datum *vehicle = object_get_and_verify_type(vehicle_index, _object_mask_vehicle);
		struct vehicle_definition *definition = vehicle_definition_get(vehicle->definition_index);

		if (TEST_FLAG(definition->vehicle.flags, _vehicle_causes_collision_damage_bit)
			&& magnitude_squared3d(&vehicle->object.translational_velocity) > 1.0f / 900.0f)
		{
			real_point3d position;
			real distance;
			struct actor_position_data local_sense_position;

			object_get_origin(vehicle_index, &position);

			if (!sense_position)
			{
				actor_perception_find_sense_position(actor_index, &position, NONE, &local_sense_position);
				sense_position = &local_sense_position;
			}

			distance = distance3d(&sense_position->body_position, &position);

			if (distance < definition->object.bounding_radius + 10.0f
				&& (actor->danger_zone.danger_type < _actor_danger_zone_vehicle
					|| (actor->danger_zone.danger_type == _actor_danger_zone_vehicle
						&& actor->danger_zone.object_index != vehicle_index
						&& distance < actor->danger_zone.current_distance_from_actor)))
			{
				csmemset(&actor->danger_zone, 0, sizeof(actor->danger_zone));
				actor->danger_zone.danger_type = _actor_danger_zone_vehicle;
				actor->danger_zone.object_index = vehicle_index;
				actor->danger_zone.owner_unit_index = vehicle->unit.driver_object_index;
				actor->danger_zone.danger_radius = definition->object.bounding_radius;
				actor->danger_zone.initial_position = position;
				actor->danger_zone.initial_velocity = vehicle->object.translational_velocity;
				actor->danger_zone.acknowledgement_timer = 20;
				actor->danger_zone.currently_perceived = currently_perceived;
				actor->danger_zone.hostility = 0;

				if (actor->danger_zone.owner_unit_index != NONE
					&& !game_team_is_enemy(actor->meta.team_index, unit_get(vehicle->unit.driver_object_index)->object.owner_team_index))
				{
					actor->danger_zone.hostility = 1;
				}

				result = TRUE;
			}
		}
	}

	return result;
}

static void actor_perception_refresh_danger_zone(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->danger_zone.danger_type > 0)
	{
		struct object_datum *object = object_try_and_get(actor->danger_zone.object_index);

		if (!object)
		{
			actor->danger_zone.danger_type = 0;
		}
		else
		{
			struct actor_position_data sense_position;
			boolean perceived;
			boolean attached;

			match_assert(THIS_FILE, 0xc96,
				(actor->danger_zone.danger_type == _actor_danger_zone_projectile) || (actor->danger_zone.danger_type == _actor_danger_zone_vehicle) || (actor->danger_zone.danger_type == _actor_danger_zone_suicide));

			object_get_origin(actor->danger_zone.object_index, &actor->danger_zone.position);
			actor_perception_find_sense_position(actor_index, &actor->danger_zone.position, NONE, &sense_position);
			actor->danger_zone.velocity = object->object.translational_velocity;
			actor->danger_zone.current_distance_from_actor = distance3d(&sense_position.body_position, &actor->danger_zone.position);
			point_from_line3d(&actor->danger_zone.position, &actor->danger_zone.velocity, 45.0f, &actor->danger_zone.predict_danger_position);
			midpoint3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &actor->danger_zone.bounding_sphere_center);
			actor->danger_zone.bounding_sphere_radius = distance3d(&actor->danger_zone.bounding_sphere_center, &actor->danger_zone.position)
				+ actor->danger_zone.danger_radius;

			perceived = FALSE;
			attached = FALSE;

			switch (actor->danger_zone.danger_type)
			{
			case _actor_danger_zone_suicide:
				{
					short state;
					short frames_remaining;

					perceived = actor->danger_zone.currently_perceived;
					if (!perceived)
					{
						long prop_index = prop_get_active_by_unit_index(actor_index, actor->danger_zone.object_index);

						if (prop_index != NONE)
						{
							perceived = prop_get(prop_index)->perception >= _actor_perception_full;
						}
					}

					frames_remaining = unit_get_animation_frames_remaining(actor->danger_zone.object_index, &state);
					actor->danger_zone.suicide.time_until_death = state == 0x19 ? frames_remaining : NONE;
				}
				break;

			case _actor_danger_zone_projectile:
				{
					struct projectile_datum *projectile = (struct projectile_datum *)object;

					if (actor->meta.unit_index != NONE && object->object.parent_object_index == actor->meta.unit_index)
					{
						attached = TRUE;
					}

					match_assert(THIS_FILE, 0xcb4, object->object.type == _object_type_projectile);

					if (projectile->projectile.detonation_timer > 0.0f && projectile->projectile.detonation_timer_delta > 0.0f)
					{
						actor->danger_zone.projectile.time_until_explosion =
							(short)fast_ftol((1.0f - projectile->projectile.detonation_timer) / projectile->projectile.detonation_timer_delta);
					}
					else
					{
						actor->danger_zone.projectile.time_until_explosion = NONE;
					}

					if (actor->danger_zone.currently_perceived || attached)
					{
						perceived = TRUE;
					}
					else
					{
						struct encounter_datum *encounter;

						perceived = FALSE;
						encounter = actor->meta.encounter_index == NONE ? NULL : encounter_get(actor->meta.encounter_index);


						if (actor->state.mode != 1 && (!encounter || !encounter->blind))
						{
							struct projectile_definition *definition = projectile_definition_get(object->definition_index);

							if (actor->danger_zone.current_distance_from_actor < definition->projectile.danger_perception_radius)
							{
								short cluster_index;
								short line_of_sight;

								cluster_index = object->object.location.cluster_index;
								if (object->object.parent_object_index != NONE)
								{
									cluster_index = object_get(object_get_ultimate_parent(actor->danger_zone.object_index))->object.location.cluster_index;
								}

								line_of_sight = ai_test_line_of_sight(&sense_position.head_position, sense_position.body_location.cluster_index,
									&actor->danger_zone.position, cluster_index, 0, FALSE, actor->danger_zone.object_index,
									actor->input.vehicle_index != NONE);

								if (actor_visibility_at_point(actor_index, &sense_position, &actor->danger_zone.position, 0, line_of_sight,
									TRUE, FALSE, actor_get_perception_knowledge(actor_index, NONE)) >= _actor_perception_full)
								{
									perceived = TRUE;
								}
							}
						}
					}
				}
				break;

			case _actor_danger_zone_vehicle:
				{
					struct vehicle_definition *definition = vehicle_definition_get(object->definition_index);

					if (magnitude_squared3d(&object->object.translational_velocity) < 1.0f / 22500.0f
						|| definition->object.bounding_radius + 10.0f < actor->danger_zone.current_distance_from_actor)
					{
						actor->danger_zone.danger_type = 0;
						break;
					}

					perceived = actor->danger_zone.currently_perceived;
					if (!perceived)
					{
						struct vehicle_datum *vehicle = (struct vehicle_datum *)object;

						if (vehicle->unit.driver_object_index != NONE)
						{
							long prop_index = prop_get_active_by_unit_index(actor_index, vehicle->unit.driver_object_index);

							if (prop_index != NONE)
							{
								perceived = prop_get(prop_index)->perception >= _actor_perception_full;
								break;
							}
						}

						{
							struct encounter_datum *encounter = actor->meta.encounter_index == NONE ? NULL : encounter_get(actor->meta.encounter_index);
							boolean blind = FALSE;
							struct location const *vehicle_location;
							short line_of_sight;

							if (actor->state.mode == 1 || (encounter && encounter->blind))
							{
								blind = TRUE;
							}

							if (object->object.parent_object_index != NONE)
							{
								long parent_index = object_get_ultimate_parent(actor->danger_zone.object_index);

								vehicle_location = &object_get(parent_index)->object.location;
							}
							else
							{
								vehicle_location = &object->object.location;
							}

							line_of_sight = ai_test_line_of_sight(&sense_position.head_position, sense_position.body_location.cluster_index,
								&actor->danger_zone.position, vehicle_location->cluster_index, 0, FALSE, actor->danger_zone.object_index,
								actor->input.vehicle_index != NONE);

							if (!blind
								&& actor_visibility_at_point(actor_index, &sense_position, &actor->danger_zone.position, 0, line_of_sight,
									TRUE, FALSE, actor_get_perception_knowledge(actor_index, NONE)) >= _actor_perception_full)
							{
								perceived = TRUE;
							}
							else if (actor_audibility_at_point(actor_index, &sense_position, &actor->danger_zone.position, vehicle_location,
								definition->unit.constant_sound, 1.0f, line_of_sight) >= _actor_perception_full)
							{
								perceived = TRUE;
							}
						}
					}
				}
				break;
			}

			if (perceived && !actor->danger_zone.currently_perceived)
			{
				struct direction_specification direction;

				direction.type = _direction_specification_danger;
				actor_look_secondary(actor_index, 12, 1, &direction);
			}

			actor->danger_zone.currently_perceived = perceived;
			actor->danger_zone.attached_to_us = attached;
		}
	}
}

boolean actor_expected_acknowledgement(
	long actor_index,
	long prop_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_index);
	boolean expected = FALSE;
	struct prop_iterator iterator;
	struct prop_datum *other;

	match_assert(THIS_FILE, 0xe22, !prop_orphaned(prop));

	prop_iterator_new(&iterator, actor_index);
	for (other = prop_iterator_next(&iterator); other; other = prop_iterator_next(&iterator))
	{
		if (iterator.index != prop_index
			&& (other->unit_index == prop->unit_index
				|| other->actor_index == prop->actor_index
				|| (prop->enemy && other->enemy && (prop_orphaned(other) || prop_acknowledged(other))))
			&& distance_squared2d((real_point2d const *)&other->body_position, (real_point2d const *)&prop->body_position) < 6.25f
			&& fabs(other->body_position.z - prop->body_position.z) < 1.5
			&& dot_product3d(&prop->actor_to_prop, &other->actor_to_prop) > 0.5f)
		{
			expected = TRUE;
		}
	}

	return expected;
}

void actor_perception_unreachable(
	long actor_index,
	long prop_index,
	boolean unreachable)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_index);

	if (unreachable)
	{
		if (!prop->unreachable_ticks)
		{
			prop->unreachable_ticks = 1;
		}
		prop->last_unreachable_time = game_time_get();
	}
	else
	{
		prop->unreachable_ticks = 0;
		prop->last_unreachable_time = NONE;
	}

	prop->unopposable_enemy = actor_compute_prop_unopposable(actor_index, prop_index);
	prop->target_weight = actor_compute_prop_target_weight(actor_index, prop_index);
}

void actor_perception_tried_to_uncover(
	long actor_index,
	long prop_index)
{
	if (prop_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);

		prop_get(prop_index)->tried_to_uncover = TRUE;

		if (prop_index == actor->target.target_prop_index)
		{
			actor_situation_update_target_status(actor_index);
			actor_situation_combat_status_update(actor_index);
		}
	}
}

void actor_perception_tried_to_search(
	long actor_index,
	long prop_index)
{
	if (prop_index != NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);

		prop_get(prop_index)->tried_to_search = TRUE;

		if (prop_index == actor->target.target_prop_index)
		{
			actor_situation_update_target_status(actor_index);
			actor_situation_combat_status_update(actor_index);
		}
	}
}

void actor_perception_abandoned_search(
	long actor_index,
	long prop_index)
{
	if (prop_index == NONE)
	{
		struct actor_datum *actor = actor_get(actor_index);

		actor->firing_positions.pursuit_positions_count = 0;
		actor->firing_positions.pursuit_fired_at_orphan = FALSE;
		actor->firing_positions.pursuit_communicated_lost_contact = FALSE;
		actor->state.artificial_combat_status = 0;
		actor->state.suspicion_combat_status = 0;
		actor_situation_combat_status_update(actor_index);
	}
	else
	{
		struct actor_datum *actor = actor_get(actor_index);
		struct prop_datum *prop = prop_get(prop_index);

		if (prop->state == _prop_state_orphaned)
		{
			prop->state = _prop_state_orphan_inspected;
		}
		prop->abandoned_search = TRUE;

		if (prop_index == actor->target.target_prop_index)
		{
			actor_situation_update_target_status(actor_index);
			actor_situation_combat_status_update(actor_index);
		}
	}
}

void actor_emotion_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);
	short threat_level;

	if (actor->emotions.berserk
		&& !(actor->state.combat_status
			&& actor->state.mode >= 3
			&& (actor->input.shield_vitality != 1.0f || actor->state.combat_status >= 3)))
	{
		actor_berserk(actor_index, FALSE);
	}

	if (actor->emotions.currently_defending != actor->external_orders.defending)
	{
		actor->emotions.currently_defending = actor->external_orders.defending;

		if (actor->meta.unit_index != NONE)
		{
			ai_communication_event(actor->emotions.currently_defending ? 0x17 : 0x16, actor->meta.unit_index, NONE, NONE, NONE, NONE, NULL);
		}
	}

	actor->emotions.forced_to_charge = actor->emotions.berserk || TEST_FLAG(definition->flags, 11);

	if (actor->input.vehicle_index != NONE)
	{
		actor->emotions.forced_to_charge = FALSE;
	}
	else if (TEST_FLAG(definition->flags, 24) && !actor->emotions.currently_defending)
	{
		actor->emotions.forced_to_charge = TRUE;
	}

	for (threat_level = 9; threat_level > 0; threat_level--)
	{
		if (actor->situation.specific_threats[threat_level] > 0)
		{
			break;
		}
	}

	if (threat_level >= 8)
	{
		actor->emotions.instantaneous_danger = 2.0f;
	}
	else if (threat_level >= 7)
	{
		actor->emotions.instantaneous_danger = 1.8f;
	}
	else if (threat_level >= 6)
	{
		actor->emotions.instantaneous_danger = 1.6f;
	}
	else if (threat_level >= 5)
	{
		actor->emotions.instantaneous_danger = 1.2f;
	}
	else if (threat_level >= 3)
	{
		actor->emotions.instantaneous_danger = 0.7f;
	}
	else
	{
		actor->emotions.instantaneous_danger = 0.0f;
	}

	actor->emotions.perceived_danger += (1.0f - (real)exp(-0.69314718f / 15.0f))
		* (actor->emotions.instantaneous_danger - actor->emotions.perceived_danger);

	if (actor->external_orders.stand_down)
	{
		actor->emotions.original_body_vitality = actor->input.body_vitality;
	}

	if (definition->flags & (FLAG(30) | FLAG(31)))
	{
		if (actor->input.vehicle_index == NONE && actor->state.combat_status >= 3)
		{
			boolean attacking;
			real_vector3d attack_vector;
			struct prop_iterator iterator;
			struct prop_datum *prop;

			actor->emotions.crouch_blocking_line_of_fire = FALSE;
			actor->emotions.crouch_blocking_player_line_of_fire = FALSE;
			actor->emotions.crouch_friends_in_line_of_fire = FALSE;
			actor->emotions.moving_into_player_line_of_fire = FALSE;

			attacking = actor->target.target_type > 8;
			if (attacking)
			{
				struct prop_datum *target_prop = prop_get(actor->target.target_prop_index);

				attack_vector = target_prop->actor_to_prop;
			}

			prop_iterator_new(&iterator, actor_index);
			for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
			{
				if (prop_acknowledged(prop) && !prop->enemy && !prop->dead && !prop->swarm
					&& (prop->player || prop->vehicle_index == NONE))
				{
					real_vector3d friend_attack_vector;

					if (actor_perception_friend_prop_is_attacking(actor_index, iterator.index, &friend_attack_vector))
					{
						real_vector3d vector_to_line_of_fire;
						short occlusion = actor_perception_aiming_vector_test_blockage(&prop->body_position, &friend_attack_vector,
							&actor->input.position.body_position, &vector_to_line_of_fire);

						if (occlusion >= 1)
						{
							actor->emotions.crouch_blocking_line_of_fire = TRUE;
							if (prop->player)
							{
								actor->emotions.crouch_blocking_player_line_of_fire = TRUE;
							}
						}

						if (TEST_FLAG(definition->flags, 31) && prop->player && prop->shooting
							&& magnitude_squared3d(&vector_to_line_of_fire) < 1.0f
							&& (actor->control.moving || actor->emotions.moving_into_fire_timer > 0))
						{
							real_vector3d movement_direction = actor->control.moving_towards_vector;

							if (normalize3d(&movement_direction) > 0.0f)
							{
								real_point3d future_point;
								short future_occlusion;

								point_from_line3d(&actor->input.position.body_position, &movement_direction, 0.4f, &future_point);
								future_occlusion = actor_perception_aiming_vector_test_blockage(&prop->body_position, &friend_attack_vector, &future_point, NULL);
								occlusion = MAX(future_occlusion, occlusion);

								if (occlusion >= 1)
								{
									real movement_towards_aiming_vector = dot_product3d(&movement_direction, &vector_to_line_of_fire);
									real limit = magnitude_squared3d(&vector_to_line_of_fire) < 0.25f ? 0.0f : 0.8660254f;

									if (movement_towards_aiming_vector > limit)
									{
										actor->emotions.moving_into_player_line_of_fire = TRUE;
									}
								}
							}
						}
					}

					if (attacking && actor_perception_aiming_vector_test_blockage(&actor->input.position.body_position, &attack_vector,
						&prop->body_position, NULL) >= 2)
					{
						actor->emotions.crouch_friends_in_line_of_fire = TRUE;
					}
				}
			}
		}
		else
		{
			actor->emotions.crouch_blocking_line_of_fire = FALSE;
			actor->emotions.crouch_blocking_player_line_of_fire = FALSE;
			actor->emotions.crouch_friends_in_line_of_fire = FALSE;
			actor->emotions.moving_into_player_line_of_fire = FALSE;
		}
	}

	if (actor->emotions.moving_into_player_line_of_fire)
	{
		actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, TRUE);
		actor->emotions.moving_into_fire_timer = 22;
	}
	else if (actor->emotions.moving_into_fire_timer > 0)
	{
		actor->emotions.moving_into_fire_timer--;
	}

	if (actor->emotions.defensive_crouch_timer > 0)
	{
		actor->emotions.defensive_crouch_timer--;
	}
	else
	{
		real threshold = actor->emotions.currently_defending && !actor->emotions.berserk
			? definition->defensive.defensive_threshold_defending
			: definition->defensive.defensive_threshold_attacking;
		boolean crouch;

		switch (definition->defensive.defensive_crouch_type)
		{
		case 1:
			crouch = actor->emotions.perceived_danger > threshold;
			break;
		case 2:
			crouch = actor->input.shield_vitality < threshold;
			break;
		case 3:
			crouch = actor->input.shield_vitality > threshold && actor->situation.cumulative_threats[2] > 0;
			break;
		case 4:
			crouch = actor->state.combat_status > 0;
			break;
		case 5:
			crouch = actor_type_flood_desire_shamble(actor_index);
			break;
		default:
			crouch = FALSE;
			break;
		}

		if (TEST_FLAG(definition->flags, 30))
		{
			if (actor->emotions.crouch_blocking_player_line_of_fire)
			{
				crouch = TRUE;
			}
			else if (actor->emotions.crouch_friends_in_line_of_fire)
			{
				crouch = FALSE;
			}
			else if (actor->emotions.crouch_blocking_line_of_fire)
			{
				crouch = TRUE;
			}
		}

		if (actor->emotions.defensive_crouch && !crouch)
		{
			actor->emotions.defensive_crouch = FALSE;
			if (definition->defensive.defensive_crouch_min_stand_time > 0.0f)
			{
				actor->emotions.defensive_crouch_timer = (short)(definition->defensive.defensive_crouch_min_stand_time * 30.0f);
			}
			else
			{
				actor->emotions.defensive_crouch_timer = 45;
			}
		}
		else if (!actor->emotions.defensive_crouch && crouch)
		{
			actor->emotions.defensive_crouch = TRUE;
			if (definition->defensive.defensive_crouch_min_crouch_time > 0.0f)
			{
				actor->emotions.defensive_crouch_timer = (short)(definition->defensive.defensive_crouch_min_crouch_time * 30.0f);
			}
			else
			{
				actor->emotions.defensive_crouch_timer = 45;
			}
		}
	}

	if (actor->emotions.evasion_delay_timer > 0)
	{
		actor->emotions.evasion_delay_timer--;
	}

	actor_emotion_unopposable_retreat(actor_index);
}

boolean actor_perception_become_acknowledged(
	long actor_index,
	long prop_index,
	boolean *expected_reference)
{
	struct prop_datum *prop = prop_get(prop_index);
	boolean acknowledged = FALSE;
	boolean expected = FALSE;

	if (!prop_acknowledged(prop))
	{
		boolean reappearance = prop->orphan_prop_index != NONE;

		expected = actor_expected_acknowledgement(actor_index, prop_index);

		if (reappearance)
		{
			struct prop_datum *orphan = prop_get(prop->orphan_prop_index);

			prop->target_weight = orphan->target_weight;
			prop->look_interest = orphan->look_interest;
			prop->last_idle_look_interest = orphan->last_idle_look_interest;
			prop->last_idle_look_time = orphan->last_idle_look_time;
			prop->unreachable_ticks = orphan->unreachable_ticks;
			prop->last_unreachable_time = orphan->last_unreachable_time;
			prop->unopposable_enemy = orphan->unopposable_enemy;
			prop->unopposable_casualties_inflicted = orphan->unopposable_casualties_inflicted;
			prop->unopposable_casualty_decay_timer = orphan->unopposable_casualty_decay_timer;

			actor_switch_props(actor_index, prop->orphan_prop_index, prop_index);
			prop_delete(actor_index, prop->orphan_prop_index);
			prop->orphan_prop_index = NONE;
		}

		prop->state = _prop_state_acknowledged_becoming_orphan;
		actor_perception_acknowledge(actor_index, prop_index, reappearance, expected);
		acknowledged = TRUE;
	}

	if (expected_reference)
	{
		*expected_reference = expected;
	}

	return acknowledged;
}

void prop_status_refresh(
	long actor_index,
	long prop_index,
	struct actor_position_data *sense_position)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.active)
	{
		struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);
		struct encounter_datum *encounter = actor->meta.encounter_index == NONE ? NULL : encounter_get(actor->meta.encounter_index);
		struct prop_datum *prop = prop_get(prop_index);
		struct unit_datum *unit = object_get_and_verify_type(prop->unit_index, _object_mask_unit);
		long time = game_time_get();
		boolean blind = (encounter && encounter->blind) || actor->state.mode == 1;
		short old_quantized_speed;

		prop->ignore = TEST_FLAG(unit->unit.flags, _unit_ignored_by_actors_bit);
		if (prop->player && AI_BEHAVIOR(ignore_player))
		{
			prop->ignore = TRUE;
		}

		if (prop->enemy)
		{
			prop->preferred_target = TEST_FLAG(unit->unit.flags, _unit_preferred_target_bit);

			switch (actor->external_orders.desired_target_type)
			{
			case 1:
				if (prop->actor_index != NONE && actor->external_orders.desired_target_ai_index != NONE)
				{
					struct actor_datum *target_actor = actor_get(prop->actor_index);

					if ((target_actor->meta.encounter_index & 0xffff) == AI_INDEX_GET_ENCOUNTER(actor->external_orders.desired_target_ai_index))
					{
						switch (AI_INDEX_GET_TYPE(actor->external_orders.desired_target_ai_index))
						{
						case _ai_index_encounter:
							prop->preferred_target = TRUE;
							break;
						case _ai_index_platoon:
							if (AI_INDEX_GET_SUBINDEX_BYTE(actor->external_orders.desired_target_ai_index) == target_actor->meta.squad_index)
							{
								prop->preferred_target = TRUE;
							}
							break;
						case _ai_index_squad:
							if (AI_INDEX_GET_SUBINDEX_BYTE(actor->external_orders.desired_target_ai_index) == target_actor->meta.platoon_index)
							{
								prop->preferred_target = TRUE;
							}
							break;
						}
					}
				}
				break;
			case 2:
				if (prop->player)
				{
					prop->preferred_target = TRUE;
				}
				break;
			}
		}

		old_quantized_speed = prop->quantized_speed;
		{
			real_vector3d velocity;
			real_vector3d relative_velocity;
			real speed;
			real closing_speed;

			object_get_velocities(prop->unit_index, &velocity, NULL);
			speed = magnitude3d(&velocity);

			if (speed < 1.0f / 300.0f)
			{
				prop->quantized_speed = 0;
			}
			else if (speed < 1.0f / 60.0f)
			{
				prop->quantized_speed = 1;
			}
			else if (speed < 1.0f / 30.0f)
			{
				prop->quantized_speed = 2;
			}
			else
			{
				prop->quantized_speed = 3;
			}

			subtract_vectors3d(&velocity, &sense_position->velocity, &relative_velocity);
			closing_speed = -dot_product3d(&relative_velocity, &prop->actor_to_prop);

			if (closing_speed < -1.0f / 30.0f)
			{
				prop->quantized_closing_speed = 0;
			}
			else if (closing_speed < -1.0f / 60.0f)
			{
				prop->quantized_closing_speed = 1;
			}
			else if (closing_speed < -1.0f / 300.0f)
			{
				prop->quantized_closing_speed = 2;
			}
			else if (closing_speed < 1.0f / 300.0f)
			{
				prop->quantized_closing_speed = 3;
			}
			else if (closing_speed < 1.0f / 60.0f)
			{
				prop->quantized_closing_speed = 4;
			}
			else if (closing_speed < 1.0f / 30.0f)
			{
				prop->quantized_closing_speed = 5;
			}
			else
			{
				prop->quantized_closing_speed = 6;
			}

			if (prop_acknowledged(prop) && old_quantized_speed <= 1 && prop->quantized_speed > 1)
			{
				struct direction_specification direction;

				direction.type = 1;
				direction.prop_index = prop_index;
				actor_look_secondary(actor_index, 2, 1, &direction);
			}
		}

		if (prop->distance < 1.0f)
		{
			prop->quantized_distance = 0;
		}
		else if (prop->distance < 6.0f)
		{
			prop->quantized_distance = 1;
		}
		else if (prop->distance < 10.0f)
		{
			prop->quantized_distance = 2;
		}
		else if (prop->distance < 30.0f)
		{
			prop->quantized_distance = 3;
		}
		else
		{
			prop->quantized_distance = 4;
		}

		{
			real_vector3d aiming_vector;
			real facing;
			real perpendicular_distance;

			unit_get_aiming_vector(prop->unit_index, &aiming_vector);
			facing = -dot_product3d(&aiming_vector, &prop->actor_to_prop);

			if (facing <= 0.0f)
			{
				perpendicular_distance = REAL_MAX;
			}
			else if (facing >= 1.0f)
			{
				perpendicular_distance = 0.0f;
			}
			else
			{
				perpendicular_distance = square_root(1.0f - facing * facing) * prop->distance;
			}

			if (facing > 0.9925f || perpendicular_distance < 0.5f)
			{
				prop->quantized_facing = 0;
			}
			else if (facing > 0.9063f || perpendicular_distance < 1.5f)
			{
				prop->quantized_facing = 1;
			}
			else if (facing > 0.5f)
			{
				prop->quantized_facing = 2;
			}
			else if (facing > 0.0f)
			{
				prop->quantized_facing = 3;
			}
			else
			{
				prop->quantized_facing = 4;
			}
		}

		prop->shooting = prop->unit_effect == 1;

		if (prop_orphaned(prop))
		{
			prop->line_of_sight = ai_test_line_of_sight(&sense_position->head_position, sense_position->body_location.cluster_index,
				&prop->head_position, prop->body_location.cluster_index, prop->player && prop->enemy ? 2 : 0, FALSE,
				prop->vehicle_index, actor->input.vehicle_index != NONE);

			if (!prop->ignore && !blind)
			{
				short visibility = actor_visibility_at_point(actor_index, sense_position, &prop->head_position, prop->lighting,
					prop->line_of_sight, TRUE, FALSE, 2);

				prop->visibility = visibility;
				prop->audibility = 0;
				prop->ineffability = 0;
				prop->perception = visibility;
			}
			else
			{
				prop->perception = 0;
				prop->ineffability = 0;
				prop->audibility = 0;
				prop->visibility = 0;
			}
		}
		else
		{
			boolean surprised = FALSE;
			boolean dead;
			boolean really_dead;
			long prop_actor_index;
			boolean swarm;
			boolean noncombat;
			boolean in_combat;
			boolean fighting;

			prop->line_of_sight = ai_test_line_of_sight(&sense_position->head_position, sense_position->body_location.cluster_index,
				&prop->head_position, prop->body_location.cluster_index, prop->player && prop->enemy ? 2 : 0, FALSE,
				prop->vehicle_index, actor->input.vehicle_index != NONE);
			prop->lighting = _prop_lighting_bright;

			if (unit->object.type == _object_type_biped)
			{
				prop->flying = TEST_FLAG(biped_definition_get(unit->definition_index)->biped.flags, _biped_definition_flying_bit);
			}
			else
			{
				prop->flying = FALSE;
			}

			prop->active_camouflage = unit->unit.active_camouflage > 0.5f;
			prop->flashlight = TEST_FLAG(unit->unit.flags, _unit_integrated_light_on_bit);

			dead = TEST_FLAG(unit->object.damage_flags, _object_dead_bit);
			really_dead = dead && !unit->unit.feign_death_timer;
			prop->just_killed = dead && !prop->dead;
			prop->dead = dead;
			prop->really_dead = really_dead;

			if (prop->just_killed && !prop->enemy && actor->state.mode < 3)
			{
				surprised = TRUE;
			}
			if (dead)
			{
				prop->required_ticks = 0;
			}

			if (unit->unit.swarm_actor_index != NONE)
			{
				prop_actor_index = unit->unit.swarm_actor_index;
				swarm = TRUE;
			}
			else
			{
				prop_actor_index = unit->unit.actor_index;
				swarm = FALSE;
			}

			if (prop_actor_index != prop->actor_index)
			{
				prop->swarm = swarm;
				prop->actor_index = prop_actor_index;

				if (prop->orphan_prop_index != NONE)
				{
					struct prop_datum *orphan = prop_get(prop->orphan_prop_index);

					orphan->actor_index = prop->actor_index;
					orphan->swarm = prop->swarm;
				}
			}

			if (prop_actor_index == NONE)
			{
				noncombat = FALSE;
				in_combat = FALSE;
				fighting = !prop->dead;
			}
			else
			{
				noncombat = actor_is_noncombat(prop->actor_index);
				in_combat = actor_in_combat(prop->actor_index);
				fighting = actor_is_fighting(prop->actor_index);

				if (in_combat && !prop->in_combat && !prop->enemy && actor->state.mode < 3)
				{
					surprised = TRUE;
				}
			}

			prop->noncombat = noncombat;
			prop->in_combat = in_combat;
			prop->fighting = fighting;

			if (surprised)
			{
				short visibility = 0;

				if (!blind)
				{
					char lighting = prop->flashlight ? _prop_lighting_bright : prop->lighting;

					visibility = actor_visibility_at_point(actor_index, sense_position, &prop->head_position, lighting,
						prop->line_of_sight, TRUE, FALSE, actor_get_perception_knowledge(actor_index, prop_index));
				}

				if (visibility < _actor_perception_full)
				{
					prop->perception = visibility;
					prop->visibility = visibility;
					prop->state = _prop_state_unacknowledged;
				}
			}

			if (prop->ignore)
			{
				prop->perception = 0;
				prop->ineffability = 0;
				prop->audibility = 0;
				prop->visibility = 0;
			}
			else
			{
				boolean cannot_see = blind;

				if (AI_BEHAVIOR(blind) || (AI_BEHAVIOR(invisible_player) && prop->player))
				{
					cannot_see = TRUE;
				}

				if (prop->active_camouflage)
				{
					cannot_see = prop->enemy || (prop->player && prop->distance > 4.0f);
				}

				if (cannot_see)
				{
					prop->visibility = 0;
					prop->just_became_visible = FALSE;
				}
				else
				{
					boolean use_frustum = TRUE;
					char lighting;
					short visibility;

					if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying || actor->meta.type == _actor_type_mounted_weapon)
					{
						use_frustum = FALSE;
					}
					else if (!prop->enemy)
					{
						use_frustum = FALSE;
						if (actor->state.mode < 3 && (prop->dead || prop->in_combat))
						{
							use_frustum = TRUE;
						}
					}
					else if (prop_acknowledged(prop))
					{
						use_frustum = FALSE;
					}

					lighting = prop->flashlight ? _prop_lighting_bright : prop->lighting;
					visibility = actor_visibility_at_point(actor_index, sense_position, &prop->head_position, lighting,
						prop->line_of_sight, use_frustum, prop->player, actor_get_perception_knowledge(actor_index, prop_index));

					prop->just_became_visible = prop->visibility == 0 && visibility > 0;
					prop->visibility = visibility;
					if (prop->visibility)
					{
						prop->last_visible_head_position = prop->head_position;
						prop->last_visible_time = time;
					}
				}

				if (AI_BEHAVIOR(deaf) || (encounter && encounter->deaf))
				{
					prop->audibility = 0;
				}
				else if (prop->unit_effect == 1 || prop->unit_effect == 2)
				{
					prop->audibility = 3;
				}
				else
				{
					long sound_object_index = prop->vehicle_index != NONE ? prop->vehicle_index : prop->unit_index;
					struct unit_definition *unit_definition = unit_definition_get(((struct unit_datum *)object_get_and_verify_type(sound_object_index, _object_mask_unit))->definition_index);

					prop->audibility = actor_audibility_at_point(actor_index, sense_position, &prop->body_position, &prop->body_location,
						unit_definition->unit.constant_sound, 1.0f, prop->line_of_sight);
				}

				prop->ineffability = 0;
				if (prop->unit_effect == 0)
				{
					prop->ineffability = 3;
				}

				if (prop->flashlight && prop->quantized_facing <= 2 && prop->quantized_distance <= 2
					&& (prop->line_of_sight == 0 || prop->line_of_sight == 1))
				{
					prop->ineffability = MAX(prop->ineffability, 1);
				}

				prop->perception = MAX(prop->visibility, MAX(prop->audibility, prop->ineffability));
				if (prop->perception == 1 && prop_acknowledged(prop))
				{
					prop->perception = _actor_perception_full;
				}
			}

			if (prop->perception)
			{
				prop->last_perceived_body_position = prop->body_position;
				prop->last_perceived_time = time;
			}

			if (prop_acknowledged(prop))
			{
				boolean located = FALSE;

				if (prop->visibility >= _actor_perception_full)
				{
					located = TRUE;
				}
				else if (prop->definitely_located && prop->definite_knowledge_source_actor != NONE)
				{
					struct actor_datum *source = datum_try_and_get(actor_data, prop->definite_knowledge_source_actor);

					if (source && source->target.target_type >= 10 && source->target.target_prop_index != NONE
						&& source->orders.combat.shoot_at_target
						&& prop_get(source->target.target_prop_index)->unit_index == prop->unit_index)
					{
						located = TRUE;
					}
				}

				if (located)
				{
					prop->definitely_located = TRUE;
					prop->ticks_since_definitely_located = 0;
				}
			}
		}

		if (prop->dangerous_vehicle_driver)
		{
			actor_perception_assess_vehicle_danger(sense_position, actor_index, prop->vehicle_index, prop->perception >= _actor_perception_full);
		}

		if (prop->suicide_radius > 0.0f && (prop->dead || (byte)unit->unit.animation.state == 0x1e))
		{
			actor_perception_assess_suicide_danger(actor_index, prop->unit_index, prop->suicide_radius, prop->distance, prop->enemy,
				prop->perception >= _actor_perception_full);
		}

		if (prop->enemy && prop_acknowledged(prop))
		{
			if ((actor_has_ranged_weapon(actor_index) && prop->distance < actor->control.weapon_maximum_range)
				|| (TEST_FLAG(definition->flags, 27) && prop->distance < definition->berserk.melee_attack_range))
			{
				actor_perception_unreachable(actor_index, prop_index, FALSE);
			}
		}

		if (prop->last_unreachable_time != NONE && prop->last_unreachable_time + 150 < time)
		{
			actor_perception_unreachable(actor_index, prop_index, FALSE);
		}

		if (prop->delay_requirement_decision)
		{
			if (!actor_perception_desire_prop(actor_index, NONE, prop->unit_index, prop->actor_index, prop->in_use, prop->player,
				prop->enemy, prop->dead, prop->dead_ticks, prop->suicide_radius, prop->distance * prop->distance, 0, NULL))
			{
				prop->required_ticks = 0;
			}
			prop->delay_requirement_decision = FALSE;
		}

		prop->unopposable_enemy = actor_compute_prop_unopposable(actor_index, prop_index);
		prop->target_weight = actor_compute_prop_target_weight(actor_index, prop_index);
		prop->look_interest = actor_look_compute_prop_interest(actor_index, prop_index);
		prop->refresh_stimuli = TRUE;
	}
}

static void actor_perception_refresh_test_object(
	long actor_index,
	long object_index,
	struct actor_prop_environment *enemies,
	struct actor_prop_environment *friends)
{
	struct actor_datum *actor = actor_get(actor_index);

	while (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);

		if (object_mark(object_index))
		{
			if (object->object.type == _object_type_biped)
			{
					struct unit_datum *unit = (struct unit_datum *)object;
					long unit_index = object_index;
					long prop_actor_index;
					real_point3d position;
					struct actor_position_data sense_position;

					object_get_origin(unit_index, &position);
					actor_perception_find_sense_position(actor_index, &position, NONE, &sense_position);

					if (unit->unit.swarm_actor_index != NONE)
					{
						prop_actor_index = unit->unit.swarm_actor_index;
						unit_index = actor_perception_unit_from_swarm(actor_index, &sense_position, prop_actor_index, NONE, TRUE);
						if (unit_index != NONE)
						{
							unit = unit_get(unit_index);
							object_get_origin(unit_index, &position);
						}
					}
					else
					{
						prop_actor_index = unit->unit.actor_index;
					}

					if (unit_index != NONE && prop_actor_index != actor_index)
					{
						struct unit_definition *definition = unit_definition_get(unit->definition_index);
						boolean player = unit->unit.player_index != NONE;
						boolean enemy = game_team_is_enemy(actor->meta.team_index, unit->object.owner_team_index);
						boolean dead;
						short dead_ticks;
						real suicide_radius;
						real distance_squared;
						boolean tracked;

						dead = TEST_FLAG(unit->object.damage_flags, _object_dead_bit) && !unit->unit.feign_death_timer;
						if (!dead)
						{
							dead_ticks = 0;
						}
						else if (unit->unit.time_of_death == NONE)
						{
							dead_ticks = 0x7fff;
						}
						else
						{
							dead_ticks = game_time_get() - unit->unit.time_of_death;
						}

						suicide_radius = definition->unit.ai_danger_radius;
						distance_squared = distance_squared3d(&sense_position.body_position, &position);

						if (suicide_radius > 0.0f && (dead || (byte)unit->unit.animation.state == 0x1e))
						{
							actor_perception_assess_suicide_danger(actor_index, unit_index, suicide_radius,
								square_root(distance_squared), enemy, FALSE);
						}

						if (actor_perception_desire_prop(actor_index, NONE, unit_index, prop_actor_index, FALSE, player, enemy, dead,
							dead_ticks, suicide_radius, distance_squared, 0, &tracked))
						{
							struct actor_prop_environment *environment = enemy ? enemies : friends;

							if (tracked)
							{
								match_assert(THIS_FILE, 0xb91, !dead);

								if (environment->optional_count < MAXIMUM_OPTIONAL_PROPS)
								{
									environment->optional_props[environment->optional_count].prop_index = NONE;
									environment->optional_props[environment->optional_count].unit_index = unit_index;
									environment->optional_props[environment->optional_count].distance_squared = distance_squared;
									environment->optional_count++;
								}
							}
							else
							{
								long prop_index = prop_new_unacknowledged(actor_index, unit_index, enemy);

								if (prop_index != NONE)
								{
									prop_position_refresh(actor_index, prop_index, &sense_position, FALSE, FALSE);
									if (!dead)
									{
										environment->existing_count++;
									}
								}
							}
						}
					}
			}
			else if (object->object.type == _object_type_vehicle)
			{
					struct vehicle_datum *vehicle = (struct vehicle_datum *)object;

					if (vehicle->unit.driver_object_index == NONE)
					{
						actor_perception_assess_vehicle_danger(NULL, actor_index, object_index, FALSE);
					}
			}
			else if (object->object.type == _object_type_projectile)
			{
					struct projectile_definition *definition = projectile_definition_get(object->definition_index);
					struct projectile_datum *projectile = (struct projectile_datum *)object;

					if (definition->projectile.danger_radius > 0.0f
						&& (object->object.parent_object_index == NONE || TEST_FLAG(projectile->projectile.flags, 5)))
					{
						real_point3d position;
						struct actor_position_data sense_position;
						real distance;

						object_get_origin(object_index, &position);
						actor_perception_find_sense_position(actor_index, &position, NONE, &sense_position);
						distance = distance3d(&sense_position.body_position, &position);

						if (distance < definition->projectile.danger_radius + 10.0f
							&& (actor->danger_zone.danger_type < _actor_danger_zone_projectile
								|| (actor->danger_zone.danger_type == _actor_danger_zone_projectile
									&& actor->danger_zone.object_index != object_index
									&& distance < actor->danger_zone.current_distance_from_actor)))
						{
							long owner_unit_index;

							csmemset(&actor->danger_zone, 0, sizeof(actor->danger_zone));
							actor->danger_zone.danger_type = _actor_danger_zone_projectile;
							actor->danger_zone.object_index = object_index;
							actor->danger_zone.danger_radius = definition->projectile.danger_radius;
							actor->danger_zone.initial_position = position;
							actor->danger_zone.initial_velocity = object->object.translational_velocity;
							actor->danger_zone.acknowledgement_timer = 30;
							actor->danger_zone.currently_perceived = FALSE;
							actor->danger_zone.hostility = 0;

							owner_unit_index = NONE;
							if (object->object.owner_object_index != NONE)
							{
								struct object_datum *owner = object_try_and_get(object->object.owner_object_index);

								if (owner && (FLAG(owner->object.type) & _object_mask_unit))
								{
									owner_unit_index = object->object.owner_object_index;
									if (actor->meta.unit_index != NONE && owner_unit_index == actor->meta.unit_index)
									{
										actor->danger_zone.hostility = 2;
									}
									else if (!game_team_is_enemy(actor->meta.team_index, object->object.owner_team_index))
									{
										actor->danger_zone.hostility = 1;
									}
								}
							}

							actor->danger_zone.owner_unit_index = owner_unit_index;
						}
					}
			}

			if (object->object.first_child_object_index != NONE)
			{
				actor_perception_refresh_test_object(actor_index, object->object.first_child_object_index, enemies, friends);
			}
		}

		object_index = object->object.next_object_index;
	}
}

boolean actor_perception_create_orphan_from_friend(
	long actor_index,
	long unit_index,
	long friend_actor_index,
	long friend_prop_index)
{
	boolean used_information = TRUE;
	long prop_index = prop_get_base_by_unit_index(actor_index, unit_index, TRUE, FALSE);

	if (prop_index != NONE)
	{
		struct prop_datum *current_prop = prop_get(prop_index);
		struct prop_datum *prop = current_prop;
		if (prop_acknowledged(prop))
		{
			used_information = FALSE;
		}
		else if (prop->orphan_prop_index != NONE)
		{
			long current_prop_index = prop_index;
			long current_orphan_index = prop->orphan_prop_index;
			struct prop_datum *current_orphan = prop_get(current_orphan_index);
			boolean forced_position_update = FALSE;
			struct actor_position_data sense_position;

			match_assert(THIS_FILE, 0xeaf, prop_unacknowledged(current_prop));
			match_assert(THIS_FILE, 0xeb0, prop_orphaned(current_orphan));
			match_assert(THIS_FILE, 0xeb1, current_prop->owner_actor_index == actor_index);
			match_assert(THIS_FILE, 0xeb2, current_orphan->owner_actor_index == actor_index);
			match_assert(THIS_FILE, 0xeb3, current_prop->orphan_prop_index == current_orphan_index);
			match_assert(THIS_FILE, 0xeb4, current_orphan->parent_prop_index == current_prop_index);

			if (friend_prop_index != NONE)
			{
				prop_orphan_update_information(actor_index, current_orphan_index, friend_prop_index);
				current_prop->unit_index = current_orphan->unit_index;
			}
			else
			{
				current_orphan->state = _prop_state_orphaned;
				current_orphan->orphan_inspection_ticks = 0;
				forced_position_update = TRUE;
			}

			prop_position_refresh(actor_index, current_orphan_index, &sense_position, forced_position_update, TRUE);
			prop_status_refresh(actor_index, current_orphan_index, &sense_position);
			prop_index = current_orphan_index;
			prop = prop_get(current_orphan_index);
		}
		else
		{
			match_assert(THIS_FILE, 0xeda, prop_unacknowledged(current_prop));

			if (friend_prop_index != NONE)
			{
				long orphan_index = prop_orphan_from_friend(actor_index, prop_index, friend_prop_index);
				struct prop_datum *orphan = prop_get(orphan_index);

				orphan->unit_index = prop->unit_index;
				orphan->actor_index = prop->actor_index;
				orphan->swarm = prop->swarm;
				prop_index = orphan_index;
			}
			else
			{
				struct actor_position_data sense_position;

				prop_position_refresh(actor_index, prop_index, &sense_position, FALSE, FALSE);
				prop_index = prop_orphan_transition(actor_index, prop_index);
			}

			if (prop_index == NONE)
			{
				return FALSE;
			}
			prop = prop_get(prop_index);
		}

		if (prop)
		{
			if (friend_actor_index == NONE
				|| (friend_prop_index != NONE && prop_get(friend_prop_index)->visibility >= _actor_perception_full))
			{
				prop->definitely_located = TRUE;
				prop->ticks_since_definitely_located = 0;
				prop->definite_knowledge_source_actor = friend_actor_index;
			}

			prop->unopposable_enemy = actor_compute_prop_unopposable(actor_index, prop_index);
			prop->target_weight = actor_compute_prop_target_weight(actor_index, prop_index);
		}
	}

	return used_information;
}

static void actor_perception_refresh(
	long actor_index)
{
	static long last_overflow_error_time = NONE;

	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	struct actor_datum *actor = actor_get(actor_index);
	unsigned long *awareness_area = NULL;
	struct actor_prop_environment enemies;
	struct actor_prop_environment friends;
	unsigned long computed_pvs[16];
	struct prop_iterator iterator;
	struct prop_datum *prop;
	struct actor_position_data sense_position;
	short index;

	enemies.optional_count = 0;
	enemies.existing_count = 0;
	friends.optional_count = 0;
	friends.existing_count = 0;

	if (actor->meta.swarm)
	{
		struct swarm_datum *swarm = swarm_get(actor->meta.swarm_cache_index);
		boolean has_pvs = FALSE;

		csmemset(computed_pvs, 0, sizeof(computed_pvs));

		for (index = 0; index < swarm->unit_count; index++)
		{
			short cluster_index = unit_get(swarm->unit_indices[index])->object.location.cluster_index;

			if (cluster_index != NONE)
			{
				unsigned long *cluster_pvs = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index);

				bit_vector_or((short)structure_bsp->clusters.count, cluster_pvs, computed_pvs, computed_pvs);
				has_pvs = TRUE;
			}
		}

		if (has_pvs)
		{
			awareness_area = computed_pvs;
		}
	}
	else if (actor->input.position.body_location.cluster_index != NONE)
	{
		awareness_area = structure_bsp_get_cluster_pvs(structure_bsp, actor->input.position.body_location.cluster_index);
	}

	object_marker_begin();

	prop_iterator_new(&iterator, actor_index);
	for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
	{
		if (!prop_orphaned(prop))
		{
			boolean tracked;
			real distance_squared = prop->distance * prop->distance;
			boolean retain_prop = actor_perception_desire_prop(actor_index, NONE, prop->unit_index, prop->actor_index, prop->in_use,
				prop->player, prop->enemy, prop->dead, prop->dead_ticks, prop->suicide_radius,
				distance_squared, prop->required_ticks, &tracked);

			if (retain_prop && awareness_area)
			{
				struct object_cluster_iterator cluster_iterator;
				short cluster_index;

				retain_prop = FALSE;
				for (cluster_index = object_get_first_cluster(&cluster_iterator, prop->unit_index);
					cluster_index != NONE;
					cluster_index = object_get_next_cluster(&cluster_iterator, prop->unit_index))
				{
					if (BIT_VECTOR_TEST_FLAG(awareness_area, cluster_index))
					{
						retain_prop = TRUE;
						break;
					}
				}
			}

			if (prop->swarm && prop->actor_index != NONE)
			{
				struct actor_datum *prop_actor = actor_get(prop->actor_index);

				if (prop_actor->meta.swarm_cache_index != NONE)
				{
					struct swarm_datum *swarm = swarm_get(prop_actor->meta.swarm_cache_index);

					for (index = 0; index < swarm->unit_count; index++)
					{
						object_mark(swarm->unit_indices[index]);
					}
				}
				else
				{
					long unit_index = actor->meta.swarm_unit_index;

					while (unit_index != NONE)
					{
						struct unit_datum *unit = unit_get(unit_index);

						object_mark(unit_index);
						unit_index = unit->unit.swarm_next_unit_index;
					}
				}
			}

			object_mark(prop->unit_index);

			if (retain_prop)
			{
				struct actor_prop_environment *environment = prop->enemy ? &enemies : &friends;

				if (tracked)
				{
					match_assert(THIS_FILE, 0xa68, !prop->dead);

					if (environment->optional_count < MAXIMUM_OPTIONAL_PROPS)
					{
						environment->optional_props[environment->optional_count].unit_index = prop->unit_index;
						environment->optional_props[environment->optional_count].prop_index = iterator.index;
						environment->optional_props[environment->optional_count].distance_squared = distance_squared * (25.0f / 36.0f);
						environment->optional_count++;
					}
#ifdef DEBUG
					else if (last_overflow_error_time == NONE || game_time_get() > last_overflow_error_time + 150)
					{
						error(2, "actor_perception_refresh overflowed max %s (%d), discarding",
							prop->enemy ? "enemies" : "friends", MAXIMUM_OPTIONAL_PROPS);
						last_overflow_error_time = game_time_get();
					}
#endif
				}
				else if (!prop->dead)
				{
					environment->existing_count++;
				}
			}
			else
			{
				if (!prop_orphaned(prop) && prop->orphan_prop_index != NONE)
				{
					actor_switch_props(actor_index, prop->orphan_prop_index, NONE);
					prop_delete(actor_index, prop->orphan_prop_index);
				}

				actor_switch_props(actor_index, iterator.index, NONE);
				prop_delete(actor_index, iterator.index);
			}
		}
	}

	if (awareness_area)
	{
		for (index = 0; index < structure_bsp->clusters.count; index++)
		{
			if (BIT_VECTOR_TEST_FLAG(awareness_area, index))
			{
				long reference_index;
				long object_index;

				for (object_index = cluster_get_first_collideable_object(&reference_index, index);
					object_index != NONE;
					object_index = cluster_get_next_collideable_object(&reference_index))
				{
					actor_perception_refresh_test_object(actor_index, object_index, &enemies, &friends);
				}
				for (object_index = cluster_get_first_noncollideable_object(&reference_index, index);
					object_index != NONE;
					object_index = cluster_get_next_noncollideable_object(&reference_index))
				{
					actor_perception_refresh_test_object(actor_index, object_index, &enemies, &friends);
				}
			}
		}
	}

	if (enemies.optional_count > 0)
	{
		short index = 0;

		if (enemies.existing_count < 4)
		{
			qsort(enemies.optional_props, enemies.optional_count, sizeof(struct actor_optional_prop), actor_perception_qsort_compare_optional_props);

			for (; index < enemies.optional_count; index++)
			{
				if (enemies.optional_props[index].prop_index == NONE)
				{
					long prop_index = prop_new_unacknowledged(actor_index, enemies.optional_props[index].unit_index, TRUE);

					if (prop_index == NONE)
					{
						continue;
					}

					prop_position_refresh(actor_index, prop_index, &sense_position, FALSE, FALSE);
				}

				if (++enemies.existing_count >= 4)
				{
					break;
				}
			}
		}

		for (; index < enemies.optional_count; index++)
		{
			if (enemies.optional_props[index].prop_index != NONE)
			{
				struct prop_datum *discarded_prop = prop_get(enemies.optional_props[index].prop_index);

				if (!prop_orphaned(discarded_prop) && discarded_prop->orphan_prop_index != NONE)
				{
					actor_switch_props(actor_index, discarded_prop->orphan_prop_index, NONE);
					prop_delete(actor_index, discarded_prop->orphan_prop_index);
				}

				actor_switch_props(actor_index, enemies.optional_props[index].prop_index, NONE);
				prop_delete(actor_index, enemies.optional_props[index].prop_index);
			}
		}
	}

	if (friends.optional_count > 0)
	{
		short total = enemies.existing_count + friends.existing_count;
		short index = 0;
		short ideal_total_props = MAX(enemies.existing_count + 2, 4);

		if (total < ideal_total_props)
		{
			qsort(friends.optional_props, friends.optional_count, sizeof(struct actor_optional_prop), actor_perception_qsort_compare_optional_props);

			for (; index < friends.optional_count; index++)
			{
				if (friends.optional_props[index].prop_index == NONE)
				{
					long prop_index = prop_new_unacknowledged(actor_index, friends.optional_props[index].unit_index, FALSE);

					if (prop_index == NONE)
					{
						continue;
					}

					prop_position_refresh(actor_index, prop_index, &sense_position, FALSE, FALSE);
				}

				friends.existing_count++;
				if (++total >= ideal_total_props)
				{
					break;
				}
			}
		}

		for (; index < friends.optional_count; index++)
		{
			if (friends.optional_props[index].prop_index != NONE)
			{
				struct prop_datum *discarded_prop = prop_get(friends.optional_props[index].prop_index);

				if (!prop_orphaned(discarded_prop) && discarded_prop->orphan_prop_index != NONE)
				{
					actor_switch_props(actor_index, discarded_prop->orphan_prop_index, NONE);
					prop_delete(actor_index, discarded_prop->orphan_prop_index);
				}

				actor_switch_props(actor_index, friends.optional_props[index].prop_index, NONE);
				prop_delete(actor_index, friends.optional_props[index].prop_index);
			}
		}
	}

	object_marker_end();
}

void actor_perception_update(
	long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *definition = actor_definition_get(actor->meta.definition_index);
	struct prop_iterator iterator;
	struct prop_datum *prop;
	short highest_prop_timer = 1;
	boolean ping_used = FALSE;
	long interesting_orphan_index = NONE;
	real interesting_orphan_distance = REAL_MAX;

	if (!actor->meta.dormant)
	{
		if (actor->meta.timeslice)
		{
			actor_perception_refresh(actor_index);
		}
		actor_perception_refresh_danger_zone(actor_index);

		if (actor->danger_zone.danger_type > 0)
		{
			if (!actor->danger_zone.attached_to_us && actor->danger_zone.hostility == 0)
			{
				if (actor->danger_zone.acknowledgement_timer > 0 && actor->danger_zone.currently_perceived)
				{
					real random_chance;

					if (actor->state.uncertain_combat_timer != NONE && actor->state.uncertain_combat_timer < 60)
					{
						actor->danger_zone.acknowledgement_timer = 0;
					}
					else
					{
						actor->danger_zone.acknowledgement_timer--;
					}

					if (actor->danger_zone.acknowledgement_timer == 0)
					{
						switch (actor->danger_zone.danger_type)
						{
						case _actor_danger_zone_suicide:
							actor->danger_zone.noticed_danger = TRUE;
							break;
						case _actor_danger_zone_projectile:
							random_chance = definition->perception.notice_projectile_chance;
							if (random_chance > 0.0f && real_seed_random(get_global_random_seed_address()) < random_chance)
							{
								actor->danger_zone.noticed_danger = TRUE;
							}
							break;
						case _actor_danger_zone_vehicle:
							random_chance = definition->perception.notice_vehicle_chance;
							if (random_chance > 0.0f && real_seed_random(get_global_random_seed_address()) < random_chance)
							{
								actor->danger_zone.noticed_danger = TRUE;
							}
							break;
						}

						if (actor->danger_zone.noticed_danger)
						{
							if (actor->danger_zone.attached_to_us)
							{
								actor->danger_zone.allow_dive_evasion = FALSE;
							}
							else if (actor->danger_zone.hostility == 0
								&& actor->danger_zone.danger_type != _actor_danger_zone_vehicle
								&& actor->danger_zone.danger_type != _actor_danger_zone_suicide)
							{
								actor->danger_zone.allow_dive_evasion = real_seed_random(get_global_random_seed_address()) < definition->moving.grenade_dive_chance;
							}
							else
							{
								actor->danger_zone.allow_dive_evasion = TRUE;
							}

							actor_stimulus_noticed_danger_zone(actor_index, actor->danger_zone.danger_type, actor->danger_zone.hostility,
								actor->danger_zone.object_index, &actor->danger_zone.position);
						}
					}
				}
			}
			else
			{
				actor->danger_zone.noticed_danger = TRUE;
				actor->danger_zone.acknowledgement_timer = 0;
			}

			if (actor->danger_zone.acknowledgement_timer == 0)
			{
				if (actor->control.secondary_look_type == 12)
				{
					actor->control.secondary_look_priority = MIN(actor->control.secondary_look_priority, 5);
				}
				if (actor->danger_zone.attached_to_us)
				{
					actor->danger_zone.noticed_danger = TRUE;
					actor->danger_zone.allow_dive_evasion = FALSE;
				}
			}
		}
	}

	prop_iterator_new(&iterator, actor_index);
	for (prop = prop_iterator_next(&iterator); prop; prop = prop_iterator_next(&iterator))
	{
		struct actor_position_data sense_position;
		short new_state = NONE;
		boolean discard_orphan = FALSE;
		boolean refresh_position = FALSE;
		boolean refresh_status = FALSE;
		boolean just_became_acknowledged = FALSE;
		boolean became_acknowledged_from_orphan = FALSE;

		if (prop->unit_effect_decay_ticks > 0 && --prop->unit_effect_decay_ticks == 0)
		{
			prop->unit_effect = NONE;
		}
		if (prop->ticks_since_damage != NONE && ++prop->ticks_since_damage >= 45)
		{
			prop->currently_damaging_me = FALSE;
		}
		if (prop->ticks_since_definitely_located != NONE && ++prop->ticks_since_definitely_located >= 60)
		{
			prop->definitely_located = FALSE;
			prop->definite_knowledge_source_actor = NONE;
		}
		if (prop->dead)
		{
			prop->dead_ticks++;
		}
		else
		{
			prop->dead_ticks = 0;
		}
		if (prop->ticks_until_orphan > 0)
		{
			prop->ticks_until_orphan--;
		}
		if (prop->required_ticks > 0 && !prop->delay_requirement_decision)
		{
			prop->required_ticks--;
		}
		if (prop->unreachable_ticks > 0 && prop->unreachable_ticks < 0x7fff)
		{
			prop->unreachable_ticks++;
		}
		if (prop->unopposable_casualty_decay_timer > 0 && --prop->unopposable_casualty_decay_timer == 0)
		{
			match_assert(THIS_FILE, 0x137, prop->unopposable_casualties_inflicted > 0);

			prop->unopposable_casualties_inflicted--;
			if (prop->unopposable_casualties_inflicted > 0)
			{
				prop->unopposable_casualty_decay_timer = 750;
			}
		}
		if (prop->visibility >= _actor_perception_full)
		{
			if (prop->visible_ticks < 0x7fff)
			{
				prop->visible_ticks++;
			}
		}
		else
		{
			prop->visible_ticks = 0;
		}

		if (actor->meta.dormant)
		{
			prop->in_use = FALSE;
			prop->timer = 0;
		}
		else
		{
			short adjusted_timer;

			prop->timer++;
			adjusted_timer = prop->timer;
			if (!prop->enemy)
			{
				adjusted_timer >>= 3;
			}
			if (prop->quantized_distance >= 3)
			{
				adjusted_timer >>= 1;
			}

			if (!ping_used && adjusted_timer >= actor->meta.highest_prop_timer)
			{
				refresh_status = TRUE;
				refresh_position = TRUE;
				adjusted_timer = 0;
				prop->timer = 0;
				ping_used = TRUE;
			}

			if (adjusted_timer > highest_prop_timer)
			{
				highest_prop_timer = adjusted_timer;
			}

			if (!(prop->state >= _prop_state_unacknowledged && prop->state <= _prop_state_becoming_aware)
				|| prop->orphan_prop_index == NONE)
			{
				if (actor->meta.swarm)
				{
					prop->in_use = FALSE;
				}
				else
				{
					prop->in_use = actor->target.target_prop_index == iterator.index
						|| actor->meta.interesting_orphan_index == iterator.index
						|| actor->emotions.unopposable_retreat_prop_index == iterator.index
						|| actor->external_orders.pursuit_group_prop_index == iterator.index
						|| (actor->control.secondary_look_type && actor->control.secondary_look_direction.type == 1
							&& actor->control.secondary_look_direction.prop_index == iterator.index)
						|| (actor->control.idle_major_active && actor->control.idle_major_direction.type == 1
							&& actor->control.idle_major_direction.prop_index == iterator.index)
						|| (actor->control.idle_minor_active && actor->control.idle_minor_direction.type == 1
							&& actor->control.idle_minor_direction.prop_index == iterator.index);

					if (prop_orphaned(prop))
					{
						struct prop_datum *parent_prop = prop_get(prop->parent_prop_index);

						match_assert(THIS_FILE, 0x18d, parent_prop->orphan_prop_index == iterator.index);

						parent_prop->in_use = prop->in_use;
					}
				}
			}

			if (prop->in_use && !(prop->state >= _prop_state_unacknowledged && prop->state <= _prop_state_becoming_aware))
			{
				refresh_position = TRUE;
			}
		}

		match_assert(THIS_FILE, 0x19b, !refresh_status || refresh_position);

		if (refresh_position)
		{
			prop_position_refresh(actor_index, iterator.index, &sense_position, FALSE, refresh_status);
		}
		if (refresh_status)
		{
			prop_status_refresh(actor_index, iterator.index, &sense_position);
		}

		switch (prop->state)
		{
		case _prop_state_unacknowledged:
			if (prop->perception <= 0)
			{
				break;
			}
			new_state = _prop_state_becoming_aware;
			prop->awareness = 0.0f;
#ifdef DEBUG
			if (prop->player && ai_debug.print_acknowledgement)
			{
				char description[256];

				ai_debug_describe_actor(actor_index, actor->meta.unit_index, -1, description, sizeof(description));
				error(2, "%s: start to become aware", description);
			}
#endif
			/* fall through */
		case _prop_state_becoming_aware:
			{
#ifdef DEBUG
				struct actor_debug_info *debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif

				if (prop->perception == 0)
				{
					prop->awareness = 0.0f;
					new_state = _prop_state_unacknowledged;
#ifdef DEBUG
					if (prop->player)
					{
						debug->unknown_6578 = NONE;
						if (ai_debug.print_acknowledgement)
						{
							char description[256];

							ai_debug_describe_actor(actor_index, actor->meta.unit_index, -1, description, sizeof(description));
							error(2, "%s: stop becoming aware", description);
						}
					}
#endif
				}
				else
				{
					short knowledge_type = actor_get_perception_knowledge(actor_index, iterator.index);
					short speed;
					real delta;

					match_assert(THIS_FILE, 0x1e4, (knowledge_type >= 0) && (knowledge_type < NUMBER_OF_ACTOR_KNOWLEDGE_TYPES));
					match_assert(THIS_FILE, 0x1e5, (prop->perception >= 0) && (prop->perception < NUMBER_OF_ACTOR_PERCEPTION_TYPES));

					speed = global_acknowledgement_speeds[knowledge_type][prop->perception];

					switch (speed)
					{
					case 0:
						delta = 0.0f;
						break;
					case 1:
						delta = definition->perception.runtime_awareness_delta_non_combat;
						break;
					case 2:
						delta = definition->perception.runtime_awareness_delta_guard;
						break;
					case 3:
						delta = definition->perception.runtime_awareness_delta_combat;
						break;
					case 4:
						delta = 1.0f;
						break;
					default:
						match_unreachable(THIS_FILE, 0x1ff);
					}

#ifdef DEBUG
					if (prop->player && debug->unknown_6578 != speed)
					{
						debug->unknown_6578 = speed;
						if (ai_debug.print_acknowledgement)
						{
							char const *speed_names[] = { "never", "noncombat", "guard", "combat", "instant" };
							char const *knowledge_names[] = { "noncombat", "guard", "searching", "definite" };
							char const *perception_names[] = { "none", "partial", "full", "unmistakable" };
							char description[256];

							ai_debug_describe_actor(actor_index, actor->meta.unit_index, -1, description, sizeof(description));
							error(2, "%s: knowledge %s percep %s -> awareness %s", description,
								knowledge_names[knowledge_type], perception_names[prop->perception], speed_names[speed]);

							if (delta > 0.0f && delta < 1.0f)
							{
								error(2, "  awareness delta: %.2f (current awareness %.2f -> time %.2fsec)",
									delta, prop->awareness, (1.0f - prop->awareness) / (delta * 30.0f));
							}
						}
					}
#endif

					prop->awareness += delta;
					if (prop->awareness >= 1.0f)
					{
						new_state = _prop_state_acknowledged_becoming_orphan;
#ifdef DEBUG
						if (prop->player)
						{
							debug->unknown_6578 = NONE;
							if (ai_debug.print_acknowledgement)
							{
								char description[256];

								ai_debug_describe_actor(actor_index, actor->meta.unit_index, -1, description, sizeof(description));
								error(2, "%s: become aware!", description);
							}
						}
#endif
					}
				}
			}
			break;

		case _prop_state_acknowledged:
			if (prop->perception > 0)
			{
				new_state = _prop_state_acknowledged_becoming_orphan;
			}
			else if (prop->ticks_until_orphan == 0
				|| distance_squared2d((real_point2d const *)&prop->last_perceived_body_position, (real_point2d const *)&prop->body_position) > 1.0f)
			{
				long orphan_prop_index = NONE;

				if (actor_perception_desire_prop(actor_index, _prop_state_orphaned, prop->unit_index, prop->actor_index, prop->in_use,
					prop->player, prop->enemy, prop->dead, prop->dead_ticks, prop->suicide_radius, prop->distance * prop->distance,
					prop->required_ticks, NULL))
				{
					struct actor_position_data sense_position;

					prop_position_refresh(actor_index, iterator.index, &sense_position, FALSE, FALSE);
					actor_perception_find_prop_pathfinding_location(actor_index, iterator.index);
					orphan_prop_index = prop_orphan_transition(actor_index, iterator.index);
				}

				actor_switch_props(actor_index, iterator.index, orphan_prop_index);
				new_state = _prop_state_unacknowledged;
			}
			break;

		case _prop_state_acknowledged_becoming_orphan:
			if (prop->perception == 0)
			{
				if (actor_perception_desire_prop(actor_index, _prop_state_orphaned, prop->unit_index, prop->actor_index, prop->in_use,
					prop->player, prop->enemy, prop->dead, prop->dead_ticks, prop->suicide_radius, prop->distance * prop->distance,
					prop->required_ticks, NULL))
				{
					new_state = _prop_state_acknowledged;
				}
				else
				{
					actor_switch_props(actor_index, iterator.index, NONE);
					new_state = _prop_state_unacknowledged;
				}
			}
			break;

		case _prop_state_orphaned:
		case _prop_state_orphan_inspected:
			{
				long retreat_prop_index;
				short amount;

				if (prop->state == _prop_state_orphaned)
				{
					short inspection_limit = actor->input.vehicle_gunner_bombardment ? 300 : 45;

					if ((prop->visibility >= _actor_perception_full
						|| (actor->control.current_fire_target_type == 1 && actor->control.current_fire_target_prop_index == iterator.index
							&& game_time_get() % 3 == 0))
						&& ++prop->orphan_inspection_ticks >= inspection_limit)
					{
						new_state = _prop_state_orphan_inspected;
					}
				}

				retreat_prop_index = actor->emotions.unopposable_retreat_prop_index;
				if (iterator.index == retreat_prop_index
					|| (actor->state.action == _actor_action_flee && actor->state.action_data.flee.flee_prop_index == iterator.index))
				{
					amount = 0;
				}
				else if (iterator.index == actor->target.target_prop_index)
				{
					amount = prop->abandoned_search != 0;
				}
				else if (iterator.index == actor->meta.interesting_orphan_index)
				{
					amount = actor->state.combat_status >= 4 ? 6 : 1;
				}
				else
				{
					amount = 10;
				}

				prop->orphan_lifespan_ticks -= amount;
				if (prop->orphan_lifespan_ticks < 0)
				{
					discard_orphan = TRUE;
				}
			}
			break;
		}

		if (new_state != NONE)
		{
			match_assert(THIS_FILE, 0x2b1, new_state!=prop->state);

			switch (new_state)
			{
			case _prop_state_acknowledged:
				prop->ticks_until_orphan = prop->visibility >= _actor_perception_full ? 60 : 10;
				break;
			case _prop_state_acknowledged_becoming_orphan:
				just_became_acknowledged = actor_perception_become_acknowledged(actor_index, iterator.index, &became_acknowledged_from_orphan);
				iterator.next_index = prop->next_prop_index;
				break;
			case _prop_state_orphaned:
				match_halt(THIS_FILE, 0x2cc);
			case _prop_state_unacknowledged:
			case _prop_state_orphan_inspected:
				prop->definitely_located = FALSE;
				prop->definite_knowledge_source_actor = NONE;
				break;
			case _prop_state_becoming_aware:
				break;
			default:
				match_halt(THIS_FILE, 0x2d5);
				break;
			}

			prop->state = new_state;
			prop->unopposable_enemy = actor_compute_prop_unopposable(actor_index, iterator.index);
			prop->target_weight = actor_compute_prop_target_weight(actor_index, iterator.index);
		}

		if (discard_orphan)
		{
			struct prop_datum *parent_prop;

			match_assert(THIS_FILE, 0x2e5, prop->parent_prop_index != NONE);

			parent_prop = prop_get(prop->parent_prop_index);

			match_assert(THIS_FILE, 0x2ea, parent_prop->orphan_prop_index == iterator.index);

			parent_prop->orphan_prop_index = NONE;
			actor_switch_props(actor_index, iterator.index, NONE);
			prop_delete(actor_index, iterator.index);
		}
		else if (prop->refresh_stimuli && prop_acknowledged(prop))
		{
			if (prop->just_killed)
			{
				actor_stimulus_prop_just_killed(actor_index, iterator.index);
				prop->just_killed = FALSE;
			}

			if (prop->just_became_visible || (just_became_acknowledged && prop->visibility > 0))
			{
				{
					boolean sighted = just_became_acknowledged && !became_acknowledged_from_orphan;

					actor_stimulus_prop_sighted(actor_index, iterator.index, sighted);
				}
				prop->just_became_visible = FALSE;
			}

			if (!actor->emotions.sighted_friendly_player && !prop->enemy && prop->player
				&& prop->visibility >= _actor_perception_full && prop->quantized_facing <= 2 && prop->distance < 7.0f)
			{
				actor->emotions.sighted_friendly_player = TRUE;
				ai_communication_event(0x19, actor->meta.unit_index, prop->unit_index, 2, NONE, NONE, NULL);
				actor_stimulus_prop_sighted(actor_index, iterator.index, FALSE);
			}

			if (actor->meta.unit_index != NONE && !prop->dead && prop->ally && prop->ally_status_changed)
			{
				boolean enemy = game_team_is_enemy(actor->meta.team_index, prop->team_index);
				boolean nearby = prop->distance < (enemy ? 15.0f : (prop->quantized_facing <= 2 ? 10.0f : 3.0f));

				if ((enemy && prop->currently_damaging_me) || nearby)
				{
					union ai_information_data information;

					information.allegiance.team_index = actor->meta.team_index;
					information.allegiance.other_team_index = prop->team_index;
					information.allegiance.enemy = enemy;
					ai_communication_event(8, actor->meta.unit_index, prop->unit_index, enemy ? 4 : 2, NONE, _ai_information_allegiance, &information);
				}
			}

			if (actor->state.mode < 3)
			{
				if (prop->dead && !prop->enemy)
				{
					actor_stimulus_enter_combat_found_body(actor_index, iterator.index);
				}
				else if (prop->enemy)
				{
					actor_stimulus_enter_combat_perceived_enemy(actor_index, iterator.index);
				}
			}

			if (!prop->enemy && !prop->dead && !prop->player)
			{
				boolean notify = TRUE;

				if (actor->target.target_prop_index == NONE
					|| (actor->target.since_any_target_visible_timer != NONE && actor->target.since_any_target_visible_timer < 180))
				{
					if (actor->meta.encounter_index == NONE)
					{
						notify = FALSE;
					}
					else
					{
						struct encounter_datum *encounter = encounter_get(actor->meta.encounter_index);

						if (encounter->enemy_visible_timer != NONE
							&& (encounter->enemy_visible_timer < 180 || !encounter->enemy_alive))
						{
							notify = FALSE;
						}
					}
				}

				if (notify && actor->meta.unit_index != NONE)
				{
					if (actor->state.mode < 3)
					{
						if (prop->in_combat)
						{
							ai_communication_event(0xf, prop->unit_index, actor->meta.unit_index, 2, NONE, 2, NULL);
						}
					}
					else if (actor_in_combat(actor_index) && !actor_is_fighting(actor_index)
						&& prop->noncombat && prop->visibility >= _actor_perception_full)
					{
						ai_communication_event(0xf, actor->meta.unit_index, prop->unit_index, 2, NONE, 2, NULL);
					}
				}
			}
		}
		else if (prop_orphaned(prop) && prop->distance < interesting_orphan_distance)
		{
			interesting_orphan_index = iterator.index;
			interesting_orphan_distance = prop->distance;
		}

#ifdef DEBUG
		if (prop->dead)
		{
			if (prop_acknowledged(prop))
			{
				ai_profile.meters[_ai_meter_prop_dead_acknowledged].current_count++;
			}
			else if (prop_orphaned(prop))
			{
				ai_profile.meters[_ai_meter_prop_dead_orphaned].current_count++;
			}
			else if (prop->state >= _prop_state_unacknowledged && prop->state <= _prop_state_becoming_aware)
			{
				ai_profile.meters[_ai_meter_prop_dead_unacknowledged].current_count++;
			}
		}
		else if (prop->enemy)
		{
			if (prop_acknowledged(prop))
			{
				ai_profile.meters[_ai_meter_prop_enemy_acknowledged].current_count++;
			}
			else if (prop_orphaned(prop))
			{
				ai_profile.meters[_ai_meter_prop_enemy_orphaned].current_count++;
			}
			else if (prop->state >= _prop_state_unacknowledged && prop->state <= _prop_state_becoming_aware)
			{
				ai_profile.meters[_ai_meter_prop_enemy_unacknowledged].current_count++;
			}
		}
		else
		{
			if (prop_acknowledged(prop))
			{
				ai_profile.meters[_ai_meter_prop_friend_acknowledged].current_count++;
			}
			else if (prop_orphaned(prop))
			{
				ai_profile.meters[_ai_meter_prop_friend_orphaned].current_count++;
			}
			else if (prop->state >= _prop_state_unacknowledged && prop->state <= _prop_state_becoming_aware)
			{
				ai_profile.meters[_ai_meter_prop_friend_unacknowledged].current_count++;
			}
		}
#endif
	}

	if (actor->target.target_prop_index != NONE)
	{
		struct prop_datum *target_prop = prop_get(actor->target.target_prop_index);

		if (prop_orphaned(target_prop))
		{
			interesting_orphan_index = NONE;
		}
	}
	if (actor->target.target_type >= 6)
	{
		actor->target.any_target_ever = TRUE;
	}
	if (actor->target.target_type >= 10)
	{
		actor->target.since_any_target_visible_timer = 0;
	}
	else if (actor->external_orders.stand_down)
	{
		actor->target.since_any_target_visible_timer = NONE;
	}
	else if (actor->target.since_any_target_visible_timer != NONE)
	{
		actor->target.since_any_target_visible_timer++;
	}

	actor->meta.highest_prop_timer = highest_prop_timer;
	actor->meta.interesting_orphan_index = interesting_orphan_index;
}
