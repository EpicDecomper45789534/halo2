#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"
#include "ai/actor_structures.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_looking.cpp"

static real const k_major_axis_aim_pitch_deviation = 10.0f * k_degrees_to_radians;
static real const k_major_axis_look_yaw_deviation = 20.0f * k_degrees_to_radians;
static real const k_major_axis_look_pitch_deviation = 20.0f * k_degrees_to_radians;
static real const k_minor_axis_look_yaw_deviation = 10.0f * k_degrees_to_radians;
static real const k_minor_axis_look_pitch_deviation = 5.0f * k_degrees_to_radians;

/* ---------- prototypes */

bool actor_look_find_random_vector(real_point3d const *center_point, real_vector3d const *base_vector, bool avoid_obstructions, real yaw_min, real yaw_max, real pitch_min, real pitch_max, real_vector3d *result_vector);
long idle_time_get(long actor_index, bool major, bool aiming);
bool allow_idle_looking(long actor_index, bool aiming);

/* ---------- code */

void actor_look_affect_movement(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	if (actor->orders.look.aim_direction.type == _direction_specification_movement && !actor_path_has_path(actor_index))
	{
		actor->orders.look.aim_type = _aim_type_none;
	}
	else if (actor->orders.look.aim_type >= _aim_type_facing &&
		actor_look_decode_direction(actor_index, &actor->orders.look.aim_direction, true, &actor->control.moving_forced_aim_direction, NULL, NULL))
	{
		actor->control.moving_forced_by_aiming = true;
	}
	else
	{
		actor->control.moving_forced_by_aiming = false;
	}
}

bool actor_look_decode_direction(
	long actor_index,
	direction_specification *specification,
	bool aiming,
	real_vector3d *direction,
	bool *gaze_point_valid,
	real_point3d *gaze_point);

void reset_idle_timers(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short ticks = (short)game_seconds_to_ticks_round(1.0f);

	actor->control.idle_major_timer = ticks;
	actor->control.idle_minor_timer = ticks;
	actor->control.idle_major_direction.type = _direction_specification_vector;
	actor->control.idle_major_direction.vector = actor->input.facing_vector;
	actor->control.idle_minor_direction.type = _direction_specification_vector;
	actor->control.idle_minor_direction.vector = actor->input.facing_vector;
}

void advance_idle_timers(
	long actor_index)
{
	actor_datum *actor = actor_get(actor_index);

	actor->control.idle_major_timer = (long)MAX((real)(actor->control.idle_major_timer - 1), 0.0f);
	actor->control.idle_minor_timer = (long)MAX((real)(actor->control.idle_minor_timer - 1), 0.0f);
}

bool find_new_random_vector(
	long actor_index,
	bool major,
	bool aiming,
	direction_specification *direction)
{
	bool success = false;
	bool object_found = false;
	actor_datum *actor = actor_get(actor_index);

	if (object_found)
	{
		success = true;
	}
	else
	{
		real_vector3d base_vector;
		real yaw_min = 0.0f;
		real yaw_max = 0.0f;
		real pitch_min = 0.0f;
		real pitch_max = 0.0f;
		real bounds_modifier = 1.0f;
		character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

		if (look_properties == NULL)
		{
		}
		else
		{
			if (actor->input.vehicle_driver_type > _actor_vehicle_driver_unknown)
			{
				bounds_modifier = 0.6f;
			}

			if (aiming)
			{
				base_vector = actor->input.facing_vector;
				base_vector.k = 0.0f;
				if (normalize3d(&base_vector) == 0.0f)
				{
					base_vector = *global_forward3d;
				}

				yaw_min = -look_properties->maximum_aiming_deviation.yaw * bounds_modifier;
				yaw_max = look_properties->maximum_aiming_deviation.yaw * bounds_modifier;
				pitch_min = MAX(-k_major_axis_aim_pitch_deviation, -look_properties->maximum_aiming_deviation.pitch * bounds_modifier);
				pitch_max = MIN(k_major_axis_aim_pitch_deviation, look_properties->maximum_aiming_deviation.pitch * bounds_modifier);
			}
			else
			{
				if (major)
				{
					base_vector = actor->control.desired_aiming_vector;
				}
				else if (!actor_look_decode_direction(actor_index, &actor->control.idle_major_direction, false, &base_vector, NULL, NULL))
				{
					base_vector = actor->input.facing_vector;
				}

				real_vector3d planar_direction = base_vector;
				planar_direction.k = 0.0f;

				if (normalize3d(&planar_direction) != 0.0f)
				{
					real_vector3d planar_aiming = actor->control.desired_aiming_vector;
					planar_aiming.k = 0.0f;

					if (normalize3d(&planar_aiming) != 0.0f)
					{
						real *look_delta_angles = actor->state.mode == _actor_mode_combat ?
							look_properties->combat_looking_delta_angles :
							look_properties->noncombat_looking_delta_angles;

						if (major)
						{
							yaw_min = -look_delta_angles[0];
							yaw_max = look_delta_angles[1];
							pitch_min = -10.0f * k_degrees_to_radians;
							pitch_max = 10.0f * k_degrees_to_radians;
						}
						else
						{
							real aim_yaw = signed_angle_between_vectors2d((real_vector2d *)&planar_aiming, (real_vector2d *)&planar_direction);
							real aim_pitch = dot_product3d(&planar_direction, &base_vector);

							aim_pitch = PIN(aim_pitch, -1.0f, 1.0f);
							aim_pitch = arccosine(aim_pitch);

							if (base_vector.k < 0.0f)
							{
								aim_pitch = -aim_pitch;
							}

							yaw_min = aim_yaw - k_minor_axis_look_yaw_deviation;
							yaw_max = aim_yaw + k_minor_axis_look_yaw_deviation;
							pitch_min = aim_pitch - k_minor_axis_look_pitch_deviation;
							pitch_max = aim_pitch + k_minor_axis_look_pitch_deviation;

							/* an original bug: both sides are limited by [0], the delta angle to the left; [1], to the right, is not used */
							yaw_min = MAX(yaw_min, -look_delta_angles[0] * bounds_modifier);
							yaw_max = MIN(yaw_max, look_delta_angles[0] * bounds_modifier);
							pitch_min = MAX(pitch_min, -10.0f * k_degrees_to_radians * bounds_modifier);
							pitch_max = MIN(pitch_max, 10.0f * k_degrees_to_radians * bounds_modifier);

							yaw_min -= aim_yaw;
							yaw_max -= aim_yaw;
							pitch_min -= aim_pitch;
							pitch_max -= aim_pitch;
						}
					}
				}
			}

			direction->type = _direction_specification_vector;
			success = actor_look_find_random_vector(&actor->input.position.head_position, &base_vector, true, yaw_min, yaw_max, pitch_min, pitch_max, &direction->vector);
		}
	}

	if (!success)
	{
		direction->type = _direction_specification_vector;
		direction->vector = actor->input.facing_vector;
	}

	return success;
}

bool actor_look_find_random_vector(
	real_point3d const *center_point,
	real_vector3d const *base_vector,
	bool avoid_obstructions,
	real yaw_min,
	real yaw_max,
	real pitch_min,
	real pitch_max,
	real_vector3d *result_vector);

bool test_stupid_aiming_direction(
	long actor_index,
	direction_specification *direction)
{
	bool modified = false;
	actor_datum *actor = actor_get(actor_index);
	pathfinding_data *pf_data = global_pathfinding_data_get();

	if (actor->input.root_vehicle_index == NONE && !actor->state.flying && !actor->input.in_midair)
	{
		actor_find_pathfinding_location(actor_index);

		if (actor->input.pathfinding_sector_index != NONE)
		{
			path_collision_result collision_result;
			real_vector3d test_vector = actor->input.facing_vector;

			test_vector.k = 0.0f;

			if (normalize3d(&test_vector) > 0.0f)
			{
				ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &test_vector, &test_vector);
				pathfinding_test_ray2d(pf_data, &actor->input.pathfinding_point.point, actor->input.pathfinding_sector_index, NONE, &test_vector, 1.25f, &collision_result);

				if (collision_result.collision)
				{
					short best_direction = NONE;
					real_vector3d directions[8];
					real best_weight = 0.0f;

					for (short ray_index = 0; ray_index < (short)NUMBEROF(directions); ray_index++)
					{
						real angle = ray_index * (2.0f * _pi) / (real)NUMBEROF(directions);
						real weight = 1.0f;

						/* an original bug: this should be test_vector; facing_vector is not in the reference frame of the pathfinding point,
							so on a moving object the rays go in the wrong directions */
						directions[ray_index] = actor->input.facing_vector;
						rotate_vector_about_axis(&directions[ray_index], global_up3d, sine(angle), cosine(angle));
						pathfinding_test_ray2d(pf_data, &actor->input.pathfinding_point.point, actor->input.pathfinding_sector_index, NONE, &directions[ray_index], 5.0f, &collision_result);

						if (collision_result.collision)
						{
							weight *= collision_result.t / 5.0f;
						}

						weight *= FLOOR(dot_product3d(&directions[ray_index], &test_vector), 0.6f);

						if (weight > best_weight)
						{
							best_weight = weight;
							best_direction = ray_index;
						}
					}

					if (best_direction != NONE && dot_product3d(&directions[best_direction], &test_vector) < 0.7f)
					{
						ai_reference_frame_transform_vector(actor->input.pathfinding_point.reference_frame, &directions[best_direction], &directions[best_direction]);
						direction->type = _direction_specification_vector;
						direction->vector = directions[best_direction];
						modified = true;
					}
				}
			}
		}
	}

	return modified;
}

long idle_time_get(
	long actor_index,
	bool major,
	bool aiming)
{
	actor_datum *actor = actor_get(actor_index);
	long result = game_seconds_integer_to_ticks(3);
	character_look_properties *look_properties = character_definition_look_properties_get(actor->meta.character_definition_index);

	if (look_properties != NULL)
	{
		real min;
		real max;

		if (actor->state.combat_status >= _actor_combat_status_alert)
		{
			if (aiming)
			{
				min = look_properties->combat_aiming_times[0];
				max = look_properties->combat_aiming_times[1];
			}
			else
			{
				min = look_properties->combat_looking_times[0];
				max = look_properties->combat_looking_times[1];
			}
		}
		else
		{
			if (aiming)
			{
				min = look_properties->noncombat_aiming_times[0];
				max = look_properties->noncombat_aiming_times[1];
			}
			else
			{
				min = look_properties->noncombat_looking_times[0];
				max = look_properties->noncombat_looking_times[1];
			}
		}

		if (major)
		{
			min *= 1.5f;
			max *= 1.5f;
		}

		real look_time = _real_random_range(get_random_seed_address(), "ai-look-time", THIS_FILE, 1221, min, max);
		result = game_seconds_to_ticks_round(look_time);
	}

	return result;
}

bool allow_idle_looking(
	long actor_index,
	bool aiming)
{
	actor_datum *actor = actor_get(actor_index);
	object_datum *unit = (object_datum *)object_get_and_verify_type(actor->meta.unit_index, _object_mask_unit);
	bool result = true;

	if (actor->input.in_midair ||
		(unit->object.object_identifier.get_type() == _object_type_biped &&
			biped_get_movement_type(actor->meta.unit_index) == c_character_physics_component::_mode_climbing))
	{
		result = false;
	}
	else if (actor->state.mode >= _actor_mode_combat && actor->control.moving)
	{
		result = false;
	}
	else if (unit_is_busy(actor->meta.unit_index))
	{
		result = false;
	}

	return result;
}

bool aiming_at_target(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (actor->control.aiming_succeeded &&
		actor->orders.look.aim_type >= _aim_type_default &&
		(actor->orders.look.aim_direction.type == _direction_specification_target ||
			(actor->orders.look.aim_direction.type == _direction_specification_prop &&
				actor->orders.look.aim_direction.prop_index == actor->target.target_prop_index)))
	{
		result = true;
	}

	return result;
}

bool looking_at_target(
	long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	if (actor->orders.look.look_type == _look_type_none)
	{
		if (actor->state.combat_status >= _actor_combat_status_active)
		{
			result = aiming_at_target(actor_index);
		}
	}
	else if (actor->orders.look.look_type == _look_type_default &&
		(actor->orders.look.look_direction.type == _direction_specification_target ||
			(actor->orders.look.look_direction.type == _direction_specification_prop &&
				actor->orders.look.look_direction.prop_index == actor->target.target_prop_index)))
	{
		result = true;
	}

	return result;
}

bool actor_look_find_random_vector(
	real_point3d const *center_point,
	real_vector3d const *base_vector,
	bool avoid_obstructions,
	real yaw_min,
	real yaw_max,
	real pitch_min,
	real pitch_max,
	real_vector3d *result_vector)
{
	real_vector3d pitch_axis;
	bool success = false;
	real_vector3d best_random_vector = *global_forward3d;
	real best_t = 0.0f;
	bool valid_vector = false;
	short ray_cast_count;

	set_real_vector3d(&pitch_axis, -base_vector->j, base_vector->i, 0.0f);

	if (normalize3d(&pitch_axis) == 0.0f)
	{
		pitch_axis = *global_left3d;
	}

	for (ray_cast_count = 0; ray_cast_count < 10; ray_cast_count++)
	{
		real_vector3d random_vector;
		real random_yaw;
		real random_pitch;

		valid_vector = true;
		random_yaw = (_real_random_range(get_random_seed_address(), "ai-look-yaw", THIS_FILE, 816, yaw_min, yaw_max));
		random_pitch = (_real_random_range(get_random_seed_address(), "ai-look-pitch", THIS_FILE, 817, pitch_min, pitch_max));
		random_vector = *base_vector;
		rotate_vector_about_axis(&random_vector, &pitch_axis, sine(random_pitch), cosine(random_pitch));
		rotate_vector_about_axis(&random_vector, global_up3d, sine(random_yaw), cosine(random_yaw));

		if (avoid_obstructions)
		{
			collision_result result;
			real_vector3d test_vector;

			ai_profile.meters[_ai_meter_collision_vector].current_count += 1;
			collision_log_begin_user(THIS_FILE, 831, _collision_user_ai_look);
			scale_vector3d(&random_vector, 3.0f, &test_vector);
			valid_vector = !collision_test_vector(k_trivial_obstruction_collision_flags, center_point, &test_vector, NONE, NONE, &result);
			collision_log_end_user(THIS_FILE, 835);

			if (valid_vector)
			{
				match_assert(THIS_FILE, 840, result_vector);

				normalize3d(&random_vector);
				*result_vector = random_vector;
				success = true;
				break;
			}

			if (result.t > best_t)
			{
				best_t = result.t;
				best_random_vector = random_vector;
			}
		}
	}

	if (!valid_vector && best_t > 0.0f)
	{
		match_assert(THIS_FILE, 856, result_vector);

		normalize3d(&best_random_vector);
		*result_vector = best_random_vector;
		success = true;
	}

	return success;
}
