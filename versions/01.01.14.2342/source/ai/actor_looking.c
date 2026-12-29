/*
ACTOR_LOOKING.C
*/

/* ---------- headers */

#include <stdio.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "ai/actor_combat.h"
#include "ai/actor_definitions.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_stimulus.h"
#include "ai/actions.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "items/weapon_definitions.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actor_looking.c"

enum
{
	NUMBER_OF_SECONDARY_LOOK_TYPES = 14,
	NUMBER_OF_SECONDARY_LOOK_PRIORITIES = 9
};

enum
{
	_idle_look_timer_facing = 0,
	_idle_look_timer_aiming,
	_idle_look_timer_looking
};

/* ---------- prototypes */

static struct actor_idle_looking *actor_look_get_looking_definition(long actor_index);
static boolean actor_look_valid_aim_vector(real yaw_deviation, real_vector3d *facing_vector, real_vector3d *attempted_aiming_vector);
static boolean actor_look_valid_look_vector(real yaw_deviation, real *look_delta_deviations, real_vector3d *facing_vector, real_vector3d *aiming_vector, real_vector3d *attempted_looking_vector);
static boolean actor_look_decode_direction(long actor_index, struct direction_specification *specification, real_vector3d *direction);
static boolean actor_look_idle_find_prop(long actor_index, boolean aiming_available, boolean aiming, struct direction_specification *direction, boolean *interesting_reference);
static long actor_look_idle_timer(long actor_index, struct actor_idle_looking *looking, short timer_type, boolean interesting);
static boolean actor_look_find_random_vector(real_point3d const *center_point, real_vector3d const *base_vector, boolean avoid_obstructions, real yaw_min, real yaw_max, real pitch_min, real pitch_max, real_vector3d *result_vector);
static boolean actor_look_idle_new_major_direction(long actor_index, struct actor_idle_looking *looking, real_vector3d const *base_vector, boolean turn_around, boolean aiming, boolean force_random);
static void actor_look_idle_new_minor_direction(long actor_index, struct actor_idle_looking *looking, real_vector3d const *base_vector);

/* ---------- globals */

short global_secondary_look_priorities[NUMBER_OF_SECONDARY_LOOK_TYPES][2] =
{
	{ 1, 1 }, { 2, 2 }, { 2, 2 }, { 3, 3 }, { 5, 3 }, { 4, 4 }, { 5, 4 }, { 5, 4 }, { 4, 3 }, { 5, 5 }, { 6, 3 }, { 6, 3 }, { 7, 5 }, { 7, 2 }
};

real global_secondary_look_times[NUMBER_OF_SECONDARY_LOOK_TYPES] =
{
	0.0f, 1.3f, 0.9f, 0.9f, 0.9f, 0.7f, 0.9f, 0.9f, 1.2f, 2.0f, 2.0f, 2.5f, 1.5f, 1000.0f
};

/* ---------- code */

void actor_look_secondary_stop(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->control.secondary_look_type > _secondary_look_none && ai_debug.print_secondary_looking)
	{
		console_printf(FALSE, "%s: look-stop", ai_debug_describe_actor(actor_index, NONE, FALSE, temporary, sizeof(temporary)));
	}

	actor->control.secondary_look_priority = 0;
	actor->control.secondary_look_type = _secondary_look_none;
	actor->control.secondary_look_timer = 0;
}

real actor_look_compute_prop_interest(long actor_index, long prop_ref_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct prop_datum *prop = prop_get(prop_ref_index);
	real interest = 0.0f;
	real modifier;

	if (prop->state >= _prop_state_acknowledged && prop->state <= _prop_state_acknowledged_becoming_orphan)
	{
		if (prop->dead)
		{
			interest = prop->dead_ticks < 210 ? 1.8f : 0.4f;
		}
		else if (prop->enemy)
		{
			interest = 2.0f;
		}
		else
		{
			interest = 1.0f;
		}
	}
	else if (prop->enemy && prop->state >= 4 && prop->state <= 5)
	{
		interest = 1.5f;
	}

	if (prop->unit_index == actor->input.vehicle_index || prop->vehicle_index == actor->input.vehicle_index)
	{
		interest = 0.0f;
	}

	modifier = prop->vehicle_index != NONE ? 1.5f : 1.0f;

	switch (prop->quantized_speed)
	{
	case 1:
		interest += 0.5f * modifier;
		break;
	case 2:
		interest += 1.0f * modifier;
		break;
	case 3:
		interest += 2.0f * modifier;
		break;
	}

	if (prop->shooting)
	{
		interest += 2.0f * modifier;
	}

	switch (prop->quantized_distance)
	{
	case 1:
		interest *= 0.6f;
		break;
	case 3:
		interest *= 0.4f;
		break;
	case 4:
		interest *= 0.2f;
		break;
	}

	return interest;
}

static struct actor_idle_looking *actor_look_get_looking_definition(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	struct actor_idle_looking *looking;

	switch (actor->orders.look.idle_look_type)
	{
	case 2:
		looking = &actor_definition->looking.idle_look_guard;
		break;
	case 3:
	case 4:
		looking = &actor_definition->looking.idle_look_search_combat;
		break;
	default:
		looking = &actor_definition->looking.idle_look_noncombat;
		break;
	}

	return looking;
}

boolean actor_look_secondary(long actor_index, short type, short priority, struct direction_specification *direction)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean override;
	real look_time;
	short ticks;

	match_assert(THIS_FILE, 135, (type >= 0) && (type < NUMBER_OF_SECONDARY_LOOK_TYPES));

	if (actor->state.mode <= _actor_mode_asleep && type < 13)
	{
		return FALSE;
	}

	if (actor->control.secondary_look_type > type)
	{
		return FALSE;
	}

	override = actor->orders.look.primary_priority >= 7;

	if (type < 13 && actor->state.action == _actor_action_obey && !actor->state.action_data.obey.allow_looking)
	{
		return FALSE;
	}

	if (override && type < 4)
	{
		return FALSE;
	}

	if (direction->type == _direction_specification_prop)
	{
		struct prop_datum *prop = (struct prop_datum *)datum_try_and_get(prop_data, direction->prop_index);
		long time;

		if (!prop)
		{
			return FALSE;
		}

		if (type < _secondary_look_communicating_prop &&
			((!prop->enemy && !prop->dead) || (prop->dead && actor->state.mode >= _actor_mode_combat)))
		{
			time = game_time_get();
			if (override)
			{
				return FALSE;
			}
			if ((!prop->player || type < 4) && prop->last_idle_look_time != NONE && prop->last_idle_look_time + 600 > time)
			{
				return FALSE;
			}
			prop->last_idle_look_time = time;
			prop->last_idle_look_interest = MAX(prop->last_idle_look_interest, prop->look_interest);
		}
	}

	look_time = global_secondary_look_times[type];

	if (actor->state.mode < _actor_mode_combat || actor->state.combat_status == 0)
	{
		look_time *= 2.0f;
	}

	if (actor_definition->looking.event_look_modifier_lower_bound != 0.0f || actor_definition->looking.event_look_modifier_upper_bound != 0.0f)
	{
		real lower_bound = MAX(actor_definition->looking.event_look_modifier_lower_bound, 0.5f);
		real upper_bound = MIN(actor_definition->looking.event_look_modifier_upper_bound, 2.0f);

		look_time *= real_random_range(lower_bound, upper_bound);
	}

	{
		long long_ticks = fast_ftol(look_time * 30.0f);

		ticks = (short)MIN(long_ticks, SHORT_MAX);
	}

	if (priority == 1)
	{
		boolean certain_combat = actor->state.combat_status >= 4;

		priority = global_secondary_look_priorities[type][certain_combat];
	}

	if (ai_debug.print_secondary_looking)
	{
		char const *type_names[NUMBER_OF_SECONDARY_LOOK_TYPES - 2] =
		{
			"none", "environment", "moving-prop", "impact", "new-prop", "shooting-prop",
			"comm-prop", "comm-direction", "combat-prop", "damage", "danger", "scripted"
		};
		char const *priority_names[NUMBER_OF_SECONDARY_LOOK_PRIORITIES] =
		{
			"none", "default", "idle-look", "idle-aim", "aim", "turn-and-aim", "stop-and-aim", "override", "override-facing"
		};

		console_printf(FALSE, "%s: look %s %s %d",
			ai_debug_describe_actor(actor_index, NONE, FALSE, temporary, sizeof(temporary)),
			type_names[type], priority_names[priority], ticks);
	}

	actor->control.secondary_look_priority = priority;
	actor->control.secondary_look_timer = ticks;
	actor->control.secondary_look_type = type;
	actor->control.secondary_look_direction = *direction;

	return TRUE;
}

static boolean actor_look_valid_aim_vector(real yaw_deviation, real_vector3d *facing_vector, real_vector3d *attempted_aiming_vector)
{
	real_vector2d looking_vector2d = *(real_vector2d *)attempted_aiming_vector;
	boolean valid = FALSE;

	if (normalize2d(&looking_vector2d) > 0.0f &&
		dot_product2d(&looking_vector2d, (real_vector2d *)facing_vector) > yaw_deviation)
	{
		valid = TRUE;
	}

	return valid;
}

static boolean actor_look_valid_look_vector(real yaw_deviation, real *look_delta_deviations, real_vector3d *facing_vector, real_vector3d *aiming_vector, real_vector3d *attempted_looking_vector)
{
	real_vector2d looking_vector2d = *(real_vector2d *)attempted_looking_vector;
	real_vector2d aiming_vector2d = *(real_vector2d *)aiming_vector;
	boolean valid = FALSE;

	if (normalize2d(&looking_vector2d) > 0.0f &&
		dot_product2d(&looking_vector2d, (real_vector2d *)facing_vector) > yaw_deviation &&
		normalize2d(&aiming_vector2d) > 0.0f)
	{
		boolean right = cross_product2d(&looking_vector2d, &aiming_vector2d) > 0.0f;

		if (dot_product2d(&looking_vector2d, &aiming_vector2d) > look_delta_deviations[right])
		{
			valid = TRUE;
		}
	}

	return valid;
}

void actor_looking_test_validity(long actor_index, real_vector3d *direction, boolean *valid_aim, boolean *valid_look)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	real look_delta_angles[2];

	*valid_aim = actor_look_valid_aim_vector(actor_definition->looking.runtime_maximum_aiming_deviation_cosine.yaw, &actor->input.facing_vector, direction);

	if (actor->state.mode == _actor_mode_combat)
	{
		look_delta_angles[0] = cosine(actor_definition->looking.combat_looking_delta_angles[0]);
		look_delta_angles[1] = cosine(actor_definition->looking.combat_looking_delta_angles[1]);
	}
	else
	{
		look_delta_angles[0] = cosine(actor_definition->looking.noncombat_looking_delta_angles[0]);
		look_delta_angles[1] = cosine(actor_definition->looking.noncombat_looking_delta_angles[1]);
	}

	*valid_look = actor_look_valid_look_vector(actor_definition->looking.runtime_maximum_looking_deviation_cosine.yaw, look_delta_angles, &actor->input.facing_vector, &actor->input.aiming_vector, direction);
}

static boolean actor_look_idle_find_prop(long actor_index, boolean aiming_available, boolean aiming, struct direction_specification *direction, boolean *interesting_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	long best_prop_index = NONE;
	real best_interest = 0.0f;
	struct prop_datum *best_prop = NULL;
	boolean best_prop_is_new = FALSE;
	long time = game_time_get();
	real aiming_cosine = actor_definition->looking.runtime_maximum_aiming_deviation_cosine.yaw;
	real looking_cosine = actor_definition->looking.runtime_maximum_looking_deviation_cosine.yaw;
	real look_delta_angles[2];
	struct prop_iterator iterator;
	struct prop_datum *prop;

	if (actor->state.mode == _actor_mode_combat)
	{
		look_delta_angles[0] = cosine(actor_definition->looking.combat_looking_delta_angles[0]);
		look_delta_angles[1] = cosine(actor_definition->looking.combat_looking_delta_angles[1]);
	}
	else
	{
		look_delta_angles[0] = cosine(actor_definition->looking.noncombat_looking_delta_angles[0]);
		look_delta_angles[1] = cosine(actor_definition->looking.noncombat_looking_delta_angles[1]);
	}

	if (actor_index == ai_debug.selected_actor_index)
	{
		ai_debug_idle_look_clear(actor_index);
	}

	prop_iterator_new(&iterator, actor_index);

	while ((prop = prop_iterator_next(&iterator)) != NULL)
	{
		real interest = 0.0f;
		boolean prop_is_new = FALSE;

		if (prop->state >= _prop_state_acknowledged && prop->state <= _prop_state_acknowledged_becoming_orphan && prop->visibility)
		{
			if (prop->look_interest > 0.0f)
			{
				long last_time = prop->last_idle_look_time;
				real fraction;

				if (last_time != NONE)
				{
					fraction = ((real)time - (real)last_time) * (1.0f / 600.0f) - 1.0f +
						(prop->look_interest - prop->last_idle_look_interest) / prop->look_interest;
				}
				else
				{
					fraction = 1.0f;
				}

				interest = MIN(fraction, 1.0f) * prop->look_interest;
				prop_is_new = prop->look_interest > prop->last_idle_look_interest;
			}
		}
		else
		{
			prop->last_idle_look_interest = 0.0f;
		}

		if (actor_index == ai_debug.selected_actor_index)
		{
			ai_debug_idle_look_addprop(iterator.index, interest);
		}

		if (interest > 0.0f)
		{
			boolean valid;

			if (aiming)
			{
				if (aiming_available && prop_is_new)
				{
					valid = TRUE;
				}
				else
				{
					valid = actor_look_valid_aim_vector(aiming_cosine, &actor->control.desired_facing_vector, &prop->actor_to_prop);
				}
			}
			else
			{
				valid = actor_look_valid_look_vector(looking_cosine, look_delta_angles, &actor->control.desired_facing_vector,
					&actor->control.desired_aiming_vector, &prop->actor_to_prop);
			}

			if (valid && interest > best_interest)
			{
				best_prop = prop;
				best_prop_index = iterator.index;
				best_interest = interest;
				best_prop_is_new = prop_is_new;
			}
		}
	}

	if (best_prop_index != NONE)
	{
		best_prop->last_idle_look_time = time;
		best_prop->last_idle_look_interest = best_prop->look_interest;
		direction->prop_index = best_prop_index;
		direction->type = _direction_specification_prop;
		*interesting_reference = best_prop_is_new;

		return TRUE;
	}

	return FALSE;
}

static long actor_look_idle_timer(long actor_index, struct actor_idle_looking *looking, short timer_type, boolean interesting)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	struct weapon_definition *weapon_definition = actor_get_weapon_definition(actor_index);
	real lower_bound;
	real upper_bound;
	real time;
	long ticks;

	switch (timer_type)
	{
	case _idle_look_timer_facing:
		lower_bound = looking->idle_facing_time_lower_bound;
		upper_bound = looking->idle_facing_time_upper_bound;
		break;
	case _idle_look_timer_aiming:
		lower_bound = looking->idle_aim_time_lower_bound;
		upper_bound = looking->idle_aim_time_upper_bound;
		break;
	case _idle_look_timer_looking:
		lower_bound = looking->idle_look_time_lower_bound;
		upper_bound = looking->idle_look_time_upper_bound;
		break;
	default:
		match_halt(THIS_FILE, 986);
		break;
	}

	if (lower_bound <= 0.0f && upper_bound <= 0.0f)
	{
		char const *timer_names[3] = { "facing", "aiming", "looking" };

		error(2, "%s: logic error in actor looking: %s mode should be disabled (%.1f %.1f)",
			ai_debug_describe_actor(actor_index, NONE, TRUE, temporary, sizeof(temporary)),
			timer_names[timer_type], lower_bound, upper_bound);
		time = 0.5f;
	}
	else
	{
		time = real_random_range(lower_bound, upper_bound);
	}

	if (weapon_definition && weapon_definition->weapon.ai_idle_look_time_modifier > 0.0f)
	{
		time *= weapon_definition->weapon.ai_idle_look_time_modifier;
	}

	if (interesting)
	{
		time *= 1.5f;
	}

	ticks = fast_ftol(time * 30.0f);

	return MAX(ticks, 1);
}

static boolean actor_look_find_random_vector(real_point3d const *center_point, real_vector3d const *base_vector, boolean avoid_obstructions, real yaw_min, real yaw_max, real pitch_min, real pitch_max, real_vector3d *result_vector)
{
	real_vector3d pitch_axis;
	real_vector3d random_vector;
	boolean success = FALSE;
	short ray_cast_count;

	set_real_vector3d(&pitch_axis, -base_vector->j, base_vector->i, 0.0f);

	if (normalize3d(&pitch_axis) == 0.0f)
	{
		pitch_axis = *global_left3d;
	}

	for (ray_cast_count = 0; ray_cast_count < 10; ray_cast_count++)
	{
		real random_yaw = real_random_range(yaw_min, yaw_max);
		real random_pitch = real_random_range(pitch_min, pitch_max);
		boolean clear;

		random_vector = *base_vector;
		rotate_vector_about_axis(&random_vector, &pitch_axis, sine(random_pitch), cosine(random_pitch));
		rotate_vector_about_axis(&random_vector, global_up3d, sine(random_yaw), cosine(random_yaw));
		clear = TRUE;

		if (avoid_obstructions)
		{
			struct collision_result collision;
			real_vector3d test_vector;

			ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
			collision_log_begin_user(THIS_FILE, 1066, _collision_user_ai_look);
			scale_vector3d(&random_vector, 3.0f, &test_vector);
			clear = !collision_test_vector(0x21, center_point, &test_vector, NONE, &collision);
			collision_log_end_user(THIS_FILE, 1070);
		}

		if (clear)
		{
			match_assert(THIS_FILE, 1077, result_vector);

			normalize3d(&random_vector);
			*result_vector = random_vector;
			success = TRUE;
			break;
		}
	}

	return success;
}

static boolean actor_look_decode_direction(long actor_index, struct direction_specification *specification, real_vector3d *direction)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success = FALSE;

	match_assert(THIS_FILE, 349, specification);
	match_assert(THIS_FILE, 350, direction);

	switch (specification->type)
	{
	case _direction_specification_movement:
		if (actor->control.moving)
		{
			*direction = actor->control.moving_towards_vector;
			success = normalize3d(direction) > 0.0f;
		}
		break;

	case _direction_specification_target:
		if (actor->control.fire_state == 2)
		{
			*direction = actor->control.burst_aim_vector;
			success = TRUE;
		}
		else if (actor->control.aiming_at_fire_target)
		{
			*direction = actor->control.current_fire_target_aim_vector;
			success = TRUE;
		}
		else if (actor->target.target_prop_index != NONE)
		{
			struct prop_datum *prop = prop_get(actor->target.target_prop_index);

			vector_from_points3d(&actor->input.position.head_position, &prop->center_of_mass, direction);
			success = normalize3d(direction) > 0.0f;
		}
		break;

	case _direction_specification_prop:
		{
			struct prop_datum *prop = (struct prop_datum *)datum_try_and_get(prop_data, specification->prop_index);

			if (prop)
			{
				vector_from_points3d(&actor->input.position.head_position, &prop->head_position, direction);
				success = normalize3d(direction) > 0.0f;
			}
		}
		break;

	case _direction_specification_point:
		vector_from_points3d(&actor->input.position.head_position, &specification->point, direction);
		success = normalize3d(direction) > 0.0f;
		break;

	case _direction_specification_vector:
		*direction = specification->vector;
		success = TRUE;
		break;

	case _direction_specification_danger:
		if (actor->danger_zone.danger_type > 0)
		{
			vector_from_points3d(&actor->input.position.head_position, &actor->danger_zone.position, direction);
			success = normalize3d(direction) > 0.0f;
		}
		break;

	case _direction_specification_object:
		{
			struct object_datum *object = (struct object_datum *)object_try_and_get_and_verify_type(specification->object_index, _object_mask_all);

			if (object)
			{
				real_point3d look_point;

				if (TEST_FLAG(_object_mask_unit, object->object.type))
				{
					unit_get_head_position(specification->object_index, &look_point);
				}
				else
				{
					object_get_origin(specification->object_index, &look_point);
				}

				vector_from_points3d(&actor->input.position.head_position, &look_point, direction);
				success = normalize3d(direction) > 0.0f;
			}
		}
		break;

	default:
		match_halt(THIS_FILE, 449);
		break;
	}

	if (success)
	{
		real magnitude_squared = magnitude_squared3d(direction);

		if (!valid_realcmp(magnitude_squared, 1.0f))
		{
			real magnitude = square_root(magnitude_squared);

			switch (specification->type)
			{
			case _direction_specification_movement:
				sprintf(temporary, "denormalized %f: %smoving (p%f %f %f) (v%f %f %f)",
					magnitude,
					actor->control.moving ? "" : "not ",
					actor->control.moving_towards_point.x,
					actor->control.moving_towards_point.z,
					actor->control.moving_towards_point.z,
					actor->control.moving_towards_vector.i,
					actor->control.moving_towards_vector.j,
					actor->control.moving_towards_vector.k);
				break;

			case _direction_specification_target:
				if (actor->control.fire_state == 2)
				{
					sprintf(temporary, "denormalized %f: target type %d (burst aim vector %f %f %f)",
						magnitude,
						actor->control.current_fire_target_type,
						actor->control.burst_aim_vector.i,
						actor->control.burst_aim_vector.j,
						actor->control.burst_aim_vector.k);
				}
				else if (actor->control.aiming_at_fire_target)
				{
					sprintf(temporary, "denormalized %f: target type %d (fire target aim vector %f %f %f)",
						magnitude,
						actor->control.current_fire_target_type,
						actor->control.current_fire_target_aim_vector.i,
						actor->control.current_fire_target_aim_vector.j,
						actor->control.current_fire_target_aim_vector.k);
				}
				else if (actor->target.target_prop_index != NONE)
				{
					struct prop_datum *prop = prop_get(actor->target.target_prop_index);

					sprintf(temporary, "denormalized %f: target (prop 0x%08X center %f %f %f)",
						magnitude,
						actor->target.target_prop_index,
						prop->center_of_mass.x,
						prop->center_of_mass.y,
						prop->center_of_mass.z);
				}
				else
				{
					sprintf(temporary, "denormalized %f: target (none)", magnitude);
				}
				break;

			case _direction_specification_prop:
				{
					struct prop_datum *prop = (struct prop_datum *)datum_try_and_get(prop_data, specification->prop_index);

					sprintf(temporary, "denormalized %f: prop 0x%08X%s (actor 0x%08X / us 0x%08X)",
						magnitude,
						specification->prop_index,
						prop == NULL ? " (invalid)" : "",
						prop == NULL ? 0 : prop->owner_actor_index,
						actor_index);
				}
				break;

			case _direction_specification_point:
				sprintf(temporary, "denormalized %f: point (%f %f %f)",
					magnitude,
					specification->point.x,
					specification->point.y,
					specification->point.z);
				break;

			case _direction_specification_vector:
				sprintf(temporary, "denormalized %f: vector (%f %f %f)",
					magnitude,
					specification->vector.i,
					specification->vector.j,
					specification->vector.k);
				break;

			case _direction_specification_danger:
				if (actor->danger_zone.danger_type > 0)
				{
					sprintf(temporary, "denormalized %f: danger (%f %f %f)",
						magnitude,
						actor->danger_zone.position.x,
						actor->danger_zone.position.y,
						actor->danger_zone.position.z);
				}
				else
				{
					sprintf(temporary, "denormalized %f: danger (none)", magnitude);
				}
				break;

			case _direction_specification_object:
				sprintf(temporary, "denormalized %f: object (0x%08X)", magnitude, specification->object_index);
				break;

			default:
				sprintf(temporary, "denormalized %f: <error> (type %d)", magnitude, specification->type);
				break;
			}

			match_vwarn(THIS_FILE, 526, FALSE, temporary);
		}

		match_assert_valid_real_normal3d(THIS_FILE, 529, direction);
	}

	return success;
}

static boolean actor_look_idle_new_major_direction(long actor_index, struct actor_idle_looking *looking, real_vector3d const *base_vector, boolean turn_around, boolean aiming, boolean force_random)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean interesting = FALSE;

	actor->control.idle_major_active = FALSE;

	if (force_random || !actor_look_idle_find_prop(actor_index, turn_around, aiming, &actor->control.idle_major_direction, &interesting))
	{
		real_vector3d vector = *base_vector;
		real yaw;
		real pitch;
		real pitch_min;

		if (aiming)
		{
			if (turn_around)
			{
				yaw = 3.14159274f;
			}
			else
			{
				yaw = MIN(actor_definition->looking.maximum_aiming_deviation.yaw, actor_definition->looking.idle_aiming_deviation.yaw);
			}
			pitch = MIN(actor_definition->looking.maximum_aiming_deviation.pitch, actor_definition->looking.idle_aiming_deviation.pitch);

			vector.k = 0.0f;
			if (normalize3d(&vector) == 0.0f)
			{
				vector = *global_forward3d;
			}
		}
		else
		{
			yaw = MIN(actor_definition->looking.maximum_looking_deviation.yaw, actor_definition->looking.idle_looking_deviation.yaw);
			pitch = MIN(actor_definition->looking.maximum_looking_deviation.pitch, actor_definition->looking.idle_looking_deviation.pitch);
		}

		pitch_min = -pitch;
		if (actor->input.vehicle_gunner)
		{
			pitch_min *= 0.5f;
		}

		actor->control.idle_major_direction.type = _direction_specification_vector;
		if (!actor_look_find_random_vector(&actor->input.position.head_position, &vector, TRUE, -yaw, yaw, pitch_min, pitch,
			&actor->control.idle_major_direction.vector))
		{
			return interesting;
		}
	}

	actor->control.idle_major_timer = actor_look_idle_timer(actor_index, looking,
		aiming ? _idle_look_timer_aiming : _idle_look_timer_looking, interesting);
	if (actor->control.idle_major_timer)
	{
		actor->control.idle_major_active = TRUE;
		actor->control.idle_major_is_aiming = aiming;
	}

	return interesting;
}

static void actor_look_idle_new_minor_direction(long actor_index, struct actor_idle_looking *looking, real_vector3d const *base_vector)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean interesting = FALSE;

	actor->control.idle_minor_active = FALSE;

	if (!actor_look_idle_find_prop(actor_index, FALSE, FALSE, &actor->control.idle_minor_direction, &interesting))
	{
		real yaw = MIN(actor_definition->looking.maximum_looking_deviation.yaw, actor_definition->looking.idle_looking_deviation.yaw);
		real pitch = MIN(actor_definition->looking.maximum_looking_deviation.pitch, actor_definition->looking.idle_looking_deviation.pitch);
		real const *look_delta_angles = actor->state.mode == _actor_mode_combat ?
			actor_definition->looking.combat_looking_delta_angles : actor_definition->looking.noncombat_looking_delta_angles;
		real yaw_min = MAX(-yaw, -look_delta_angles[0]);
		real yaw_max = MIN(yaw, look_delta_angles[1]);
		real_vector3d vector;

		if (!actor_look_find_random_vector(&actor->input.position.head_position, base_vector, FALSE, yaw_min, yaw_max, -pitch, pitch, &vector))
		{
			return;
		}

		actor->control.idle_minor_direction.type = _direction_specification_vector;
		actor->control.idle_minor_direction.vector = vector;
		interesting = FALSE;
	}

	actor->control.idle_minor_timer = actor_look_idle_timer(actor_index, looking, _idle_look_timer_looking, interesting);
	if (actor->control.idle_minor_timer)
	{
		actor->control.idle_minor_active = TRUE;
	}
}

void actor_look_update(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean primary_is_target = FALSE;

	match_assert_valid_real_normal3d(THIS_FILE, 1103, &actor->control.desired_facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1104, &actor->control.desired_aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1105, &actor->control.desired_looking_vector);

	if (actor->output.movement_type != 1)
	{
		boolean can_aim;
		boolean aiming_available = TRUE;
		boolean looking_available;
		boolean free_facing;
		boolean optional_facing;
		boolean idle_forbidden = FALSE;
		boolean force_aim = FALSE;
		real aiming_cosine;
		real looking_cosine;
		real look_delta_angles[2];
		real_vector3d primary_vector;
		real_vector3d secondary_vector;
		short primary_priority;
		short secondary_priority;

		if (actor->input.vehicle_gunner)
		{
			can_aim = TRUE;
		}
		else if (actor->output.movement_type == 0 || actor->output.movement_type == 2)
		{
			can_aim = actor_get_weapon(actor_index) != NONE;
		}
		else
		{
			can_aim = FALSE;
		}

		looking_available = can_aim;
		optional_facing = actor->control.optional_facing_vector;
		free_facing = actor->control.free_facing_vector;
		aiming_cosine = actor_definition->looking.runtime_maximum_aiming_deviation_cosine.yaw;
		looking_cosine = actor_definition->looking.runtime_maximum_looking_deviation_cosine.yaw;

		if (actor->state.mode == _actor_mode_combat)
		{
			look_delta_angles[0] = cosine(actor_definition->looking.combat_looking_delta_angles[0]);
			look_delta_angles[1] = cosine(actor_definition->looking.combat_looking_delta_angles[1]);
		}
		else
		{
			look_delta_angles[0] = cosine(actor_definition->looking.noncombat_looking_delta_angles[0]);
			look_delta_angles[1] = cosine(actor_definition->looking.noncombat_looking_delta_angles[1]);
		}

		{
			struct direction_specification target_direction;

			target_direction.type = _direction_specification_target;
			if (actor_combat_currently_firing_burst(actor_index) && !actor->orders.combat.abort_burst &&
				actor_look_decode_direction(actor_index, &target_direction, &primary_vector))
			{
				primary_priority = 7;
				primary_is_target = TRUE;
			}
			else
			{
				primary_priority = actor->orders.look.primary_priority;
				if (primary_priority != 0 && primary_priority != 1)
				{
					if (actor_look_decode_direction(actor_index, &actor->orders.look.primary_direction, &primary_vector))
					{
						primary_is_target = actor->orders.look.primary_direction.type == _direction_specification_target;
					}
					else
					{
						primary_priority = 0;
					}
				}
			}
		}

		secondary_priority = 0;
		if (actor->control.secondary_look_type >= 0 && actor->control.secondary_look_timer > 0 &&
			actor_look_decode_direction(actor_index, &actor->control.secondary_look_direction, &secondary_vector))
		{
			secondary_priority = actor->control.secondary_look_priority;
		}

		if (actor->control.moving && actor_action_class(actor_index) == 2)
		{
			secondary_priority = MIN(secondary_priority, 5);
		}

		if (primary_priority != 0 && primary_priority != 1)
		{
			match_assert_valid_real_normal3d(THIS_FILE, 1226, &primary_vector);
		}
		if (secondary_priority != 0)
		{
			match_assert_valid_real_normal3d(THIS_FILE, 1230, &secondary_vector);
		}

		if (actor->control.secondary_look_timer > 0)
		{
			actor->control.secondary_look_timer--;
			if (actor->control.secondary_look_timer == 0)
			{
				if (ai_debug.print_secondary_looking)
				{
					console_printf(FALSE, "%s: look timer expire", ai_debug_describe_actor(actor_index, NONE, FALSE, temporary, sizeof(temporary)));
				}
				actor->control.secondary_look_type = _secondary_look_none;
				actor->control.secondary_look_priority = 0;
			}
		}

		actor->control.aiming_away_from_primary = FALSE;

		if (primary_priority >= 2)
		{
			boolean take = (primary_priority >= 5 && free_facing) ||
				actor_look_valid_aim_vector(aiming_cosine, &actor->control.desired_facing_vector, &primary_vector);

			if (!take && primary_priority >= 3 && optional_facing)
			{
				optional_facing = FALSE;
				free_facing = TRUE;
				take = TRUE;
			}

			if (take)
			{
				actor->control.desired_aiming_vector = primary_vector;
				aiming_available = FALSE;
				looking_available = can_aim;
				if (primary_priority >= 7)
				{
					idle_forbidden = TRUE;
					if (can_aim)
					{
						actor->control.desired_looking_vector = primary_vector;
					}
				}
			}

			if (primary_priority == 2)
			{
				primary_priority = free_facing ? 5 : 0;
			}

			if (free_facing)
			{
				actor->control.desired_facing_vector = primary_vector;
				actor->control.face_exactly |= primary_priority == 4;
				free_facing = FALSE;
				optional_facing = FALSE;
			}

			if ((actor->control.free_facing_vector || actor->control.optional_facing_vector) && primary_priority < 6)
			{
				force_aim = FALSE;
			}
			else
			{
				force_aim = TRUE;
			}
		}

		switch (secondary_priority)
		{
		case 2:
		case 3:
		case 4:
		case 5:
		case 6:
			{
				boolean secondary_aim_valid = actor_look_valid_aim_vector(aiming_cosine, &actor->control.desired_facing_vector, &secondary_vector);

				if (!force_aim && !idle_forbidden &&
					((secondary_priority >= 6 && actor_move_force_stop(actor_index)) ||
					(secondary_priority >= 5 && optional_facing) ||
					actor->control.free_facing_vector ||
					(secondary_priority >= 4 && !secondary_aim_valid && free_facing)) &&
					aiming_available)
				{
					if (!actor->control.face_exactly || !secondary_aim_valid)
					{
						actor->control.desired_facing_vector = secondary_vector;
						actor->control.face_exactly = FALSE;
					}
					actor->control.desired_aiming_vector = secondary_vector;
					actor->control.desired_looking_vector = secondary_vector;
					looking_available = can_aim;
					free_facing = FALSE;
					actor->control.aiming_away_from_primary = TRUE;
					idle_forbidden = FALSE;
					aiming_available = FALSE;
				}
				else if (!idle_forbidden && secondary_aim_valid &&
					(secondary_priority >= 5 || (secondary_priority >= 3 && aiming_available)))
				{
					actor->control.desired_aiming_vector = secondary_vector;
					actor->control.desired_looking_vector = secondary_vector;
					looking_available = can_aim;
					actor->control.aiming_away_from_primary = TRUE;
					idle_forbidden = FALSE;
					aiming_available = FALSE;
				}
				else if (can_aim && actor_look_valid_look_vector(looking_cosine, look_delta_angles, &actor->control.desired_facing_vector,
					&actor->control.desired_aiming_vector, &secondary_vector))
				{
					actor->control.desired_looking_vector = secondary_vector;
					looking_available = FALSE;
				}
				else if (aiming_available && secondary_aim_valid)
				{
					actor->control.desired_aiming_vector = secondary_vector;
					actor->control.desired_looking_vector = secondary_vector;
					looking_available = TRUE;
					aiming_available = FALSE;
				}
			}
			break;

		case 7:
		case 8:
			{
				boolean copy_facing = TRUE;
				boolean face_exactly = secondary_priority == 8;

				force_aim = face_exactly;
				if (!actor->control.free_facing_vector)
				{
					if (actor_look_valid_aim_vector(aiming_cosine, &actor->control.desired_facing_vector, &secondary_vector))
					{
						copy_facing = face_exactly;
					}
					else
					{
						if (!actor_move_force_stop(actor_index))
						{
							break;
						}
						force_aim = TRUE;
					}
				}

				if (copy_facing)
				{
					actor->control.desired_facing_vector = secondary_vector;
					actor->control.face_exactly = force_aim;
				}
				actor->control.desired_aiming_vector = secondary_vector;
				actor->control.desired_looking_vector = secondary_vector;
				looking_available = can_aim;
				free_facing = FALSE;
				actor->control.aiming_away_from_primary = TRUE;
				idle_forbidden = FALSE;
				aiming_available = FALSE;
			}
			break;
		}

		if (primary_priority == 2 && aiming_available &&
			actor_look_valid_aim_vector(aiming_cosine, &actor->control.desired_facing_vector, &primary_vector))
		{
			actor->control.desired_aiming_vector = primary_vector;
			if (looking_available)
			{
				actor->control.desired_looking_vector = primary_vector;
			}
			actor->control.aiming_away_from_primary = FALSE;
			aiming_available = FALSE;
		}

		{
			struct actor_idle_looking *looking = actor_look_get_looking_definition(actor_index);
			boolean facing_allowed = looking->idle_facing_time_upper_bound > 0.0f;
			boolean aim_allowed = looking->idle_aim_time_upper_bound > 0.0f;
			boolean look_allowed = looking->idle_look_time_upper_bound > 0.0f;

			if (actor->orders.look.idle_look_type > 0 && !idle_forbidden && (aiming_available || looking_available) &&
				(facing_allowed || aim_allowed || look_allowed))
			{
				boolean new_major_direction = FALSE;
				boolean face_trigger = facing_allowed && free_facing && primary_priority == 1 && actor->control.idle_facing_timer == 0;

				idle_forbidden = FALSE;

				if (actor->control.idle_facing_timer > 0)
				{
					actor->control.idle_facing_timer--;
				}

				if (actor->control.idle_major_active && actor->control.idle_major_is_aiming && !aiming_available)
				{
					actor->control.idle_major_active = TRUE;
					actor->control.idle_major_timer = actor_look_idle_timer(actor_index, looking, _idle_look_timer_looking, TRUE);
					actor->control.idle_major_direction.type = _direction_specification_vector;
					actor->control.idle_major_direction.vector = actor->control.desired_aiming_vector;
				}

				if (!actor->control.idle_major_active || actor->control.idle_major_timer == 0)
				{
					boolean new_is_aiming = TRUE;
					boolean wanted = FALSE;

					if (aiming_available && aim_allowed)
					{
						new_is_aiming = TRUE;
						wanted = TRUE;
					}
					else if (looking_available && look_allowed)
					{
						new_is_aiming = FALSE;
						wanted = TRUE;
					}

					if (wanted)
					{
						boolean force_random = FALSE;
						real_vector3d const *base_vector;

						if (aiming_available && aim_allowed && looking_available && look_allowed)
						{
							base_vector = &actor->control.desired_facing_vector;
							force_random = TRUE;
						}
						else
						{
							base_vector = new_is_aiming ? &actor->control.desired_facing_vector : &actor->control.desired_aiming_vector;
						}

						actor->control.idle_major_direction_is_interesting = actor_look_idle_new_major_direction(actor_index, looking,
							base_vector, face_trigger, new_is_aiming, force_random);
						match_assert(THIS_FILE, 1501, !actor->control.idle_major_active || (actor->control.idle_major_timer > 0));
						new_major_direction = TRUE;
					}
				}

				if (actor->control.idle_major_active)
				{
					actor->control.idle_major_timer--;
				}

				if (actor->control.idle_major_active &&
					actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, &primary_vector))
				{
					boolean valid = TRUE;

					match_assert_valid_real_normal3d(THIS_FILE, 1512, &primary_vector);

					if (aiming_available)
					{
						if (free_facing && facing_allowed && actor->state.flying)
						{
							face_trigger = TRUE;
							idle_forbidden = TRUE;
						}

						if (face_trigger)
						{
							actor->control.desired_facing_vector = primary_vector;
							actor->control.desired_aiming_vector = primary_vector;
							actor->control.aiming_away_from_primary = TRUE;
						}
						else if (actor_look_valid_aim_vector(aiming_cosine, &actor->control.desired_facing_vector, &primary_vector))
						{
							actor->control.desired_aiming_vector = primary_vector;
							actor->control.aiming_away_from_primary = TRUE;
						}
						else
						{
							valid = FALSE;
						}
					}
					else if (actor_look_valid_look_vector(looking_cosine, look_delta_angles, &actor->control.desired_facing_vector,
						&actor->control.desired_aiming_vector, &primary_vector))
					{
						actor->control.desired_looking_vector = primary_vector;
					}
					else
					{
						valid = FALSE;
					}

					if (!valid)
					{
						primary_vector = actor->control.desired_aiming_vector;
						actor->control.idle_major_active = FALSE;
					}
					else if (new_major_direction && look_allowed)
					{
						actor->control.idle_minor_active = TRUE;
						actor->control.idle_minor_timer = actor_look_idle_timer(actor_index, looking, _idle_look_timer_looking,
							actor->control.idle_major_direction_is_interesting);
						actor->control.idle_minor_direction = actor->control.idle_major_direction;
						if (face_trigger)
						{
							actor->control.idle_facing_timer = actor_look_idle_timer(actor_index, looking, _idle_look_timer_facing,
								actor->control.idle_major_direction_is_interesting);
						}
					}
				}
				else
				{
					primary_vector = actor->control.desired_aiming_vector;
					actor->control.idle_major_active = FALSE;
				}

				if (aiming_available && ((looking_available && look_allowed) || idle_forbidden) && aim_allowed)
				{
					if (actor->control.idle_minor_timer == 0)
					{
						actor_look_idle_new_minor_direction(actor_index, looking, &primary_vector);
						match_assert(THIS_FILE, 1581, actor->control.idle_minor_timer > 0);
					}
					actor->control.idle_minor_timer--;

					if (actor->control.idle_minor_active)
					{
						if (actor_look_decode_direction(actor_index, &actor->control.idle_minor_direction, &primary_vector) &&
							(idle_forbidden ?
								actor_look_valid_aim_vector(aiming_cosine, &actor->control.desired_facing_vector, &primary_vector) :
								actor_look_valid_look_vector(looking_cosine, look_delta_angles, &actor->control.desired_facing_vector,
									&actor->control.desired_aiming_vector, &primary_vector)))
						{
							match_assert_valid_real_normal3d(THIS_FILE, 1605, &primary_vector);

							if (idle_forbidden)
							{
								actor->control.desired_aiming_vector = primary_vector;
							}
							actor->control.desired_looking_vector = primary_vector;
						}
						else
						{
							actor->control.idle_minor_active = FALSE;
						}
					}
				}
				else
				{
					actor->control.idle_minor_active = FALSE;
				}
			}
			else
			{
				actor->control.idle_major_active = FALSE;
				actor->control.idle_major_direction_is_interesting = FALSE;
				actor->control.idle_minor_active = FALSE;
			}
		}

		if (!actor->control.moving && !actor->control.moving_forced_by_aiming &&
			!unit_is_busy(actor->meta.unit_index) && actor->input.vehicle_index == NONE)
		{
			if (actor_look_valid_aim_vector(aiming_cosine, &actor->control.desired_facing_vector, &actor->control.desired_aiming_vector) &&
				!actor_look_valid_aim_vector(aiming_cosine, &actor->input.facing_vector, &actor->control.desired_aiming_vector))
			{
				actor->control.face_exactly = TRUE;
			}
			else if (can_aim &&
				actor_look_valid_look_vector(looking_cosine, look_delta_angles, &actor->control.desired_facing_vector,
					&actor->control.desired_aiming_vector, &actor->control.desired_looking_vector) &&
				!actor_look_valid_look_vector(looking_cosine, look_delta_angles, &actor->input.facing_vector,
					&actor->control.desired_aiming_vector, &actor->control.desired_looking_vector))
			{
				actor->control.face_exactly = TRUE;
			}
		}

		if (!can_aim)
		{
			actor->control.desired_looking_vector = actor->control.desired_aiming_vector;
		}
	}
	else
	{
		actor->control.desired_aiming_vector = actor->control.desired_facing_vector;
		actor->control.desired_looking_vector = actor->control.desired_facing_vector;
	}

	if (!actor->state.flying)
	{
		if (!realcmp(actor->control.desired_facing_vector.k, 0.0f))
		{
			actor->control.desired_facing_vector.k = 0.0f;
			if (normalize2d((real_vector2d *)&actor->control.desired_facing_vector) == 0.0f)
			{
				actor->control.desired_facing_vector = actor->input.facing_vector;
			}
		}

		match_assert_valid_real_normal2d(THIS_FILE, 1673, (real_vector2d *) &actor->output.facing_vector);
	}

	if (actor->control.desire_stationary_facing)
	{
		if (!actor->control.fixed_stationary_facing)
		{
			if (!actor->control.moving && dot_product3d(&actor->input.aiming_vector, &actor->control.desired_aiming_vector) > 0.9f)
			{
				actor->control.fixed_stationary_facing_vector = actor->control.desired_facing_vector;
				actor->control.fixed_stationary_facing = TRUE;
			}
		}
		else if (actor_definition->defensive.stationary_facing_angle > 0.0f)
		{
			real facing_cosine = cosine(actor_definition->defensive.stationary_facing_angle);
			boolean still_valid = FALSE;

			if (actor->state.flying)
			{
				still_valid = dot_product3d(&actor->control.desired_facing_vector, &actor->control.fixed_stationary_facing_vector) > facing_cosine &&
					dot_product3d(&actor->control.desired_aiming_vector, &actor->control.fixed_stationary_facing_vector) > facing_cosine;
			}
			else
			{
				real_vector2d facing = *(real_vector2d *)&actor->control.desired_facing_vector;
				real_vector2d aiming = *(real_vector2d *)&actor->control.desired_aiming_vector;
				real_vector2d fixed = *(real_vector2d *)&actor->control.fixed_stationary_facing_vector;

				still_valid = normalize2d(&facing) != 0.0f && normalize2d(&aiming) != 0.0f && normalize2d(&fixed) != 0.0f &&
					dot_product2d(&fixed, &facing) > facing_cosine && dot_product2d(&fixed, &aiming) > facing_cosine;
			}

			if (!still_valid)
			{
				actor->control.fixed_stationary_facing = FALSE;
				actor_stimulus_abandon_stationary_facing(actor_index);
			}
		}
	}
	else
	{
		actor->control.fixed_stationary_facing = FALSE;
	}

	actor->output.facing_vector = actor->control.desired_facing_vector;
	actor->output.aiming_vector = actor->control.desired_aiming_vector;
	actor->output.looking_vector = actor->control.desired_looking_vector;
	actor_unit_control_exact_facing(actor_index, actor->control.face_exactly);

	match_assert_valid_real_normal3d(THIS_FILE, 1736, &actor->output.facing_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1737, &actor->output.aiming_vector);
	match_assert_valid_real_normal3d(THIS_FILE, 1738, &actor->output.looking_vector);

	if (!primary_is_target && actor->orders.look.idle_look_type != 4)
	{
		switch (actor->control.secondary_look_type)
		{
		case 4:
		case 5:
		case 7:
		case 8:
		case 9:
		default:
			actor->output.aiming_speed = 1;
			break;
		case 3:
		case 6:
		case 10:
		case 11:
		case 12:
			actor->output.aiming_speed = 0;
			break;
		}
	}
	else
	{
		actor->output.aiming_speed = 0;
	}
}

void actor_look_affect_movement(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->orders.look.primary_direction.type == _direction_specification_movement && !actor_path_has_path(actor_index))
	{
		actor->orders.look.primary_priority = 0;
	}

	if (actor->orders.look.primary_priority >= 3 &&
		actor->orders.look.primary_direction.type != _direction_specification_movement &&
		actor_look_decode_direction(actor_index, &actor->orders.look.primary_direction, &actor->control.moving_forced_aim_direction))
	{
		actor->control.moving_forced_by_aiming = TRUE;
	}
	else
	{
		actor->control.moving_forced_by_aiming = FALSE;
	}
}
