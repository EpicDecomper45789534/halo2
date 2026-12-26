/*
ACTOR_MOVING.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "ai/actor_definitions.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/actions.h"
#include "ai/ai_debug.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/path.h"
#include "ai/path_structure_bsp.h"
#include "ai/props.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_bsp.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\actor_moving.c"

enum
{
	NUMBER_OF_SENSE_RAYS = 9,
	NUMBER_OF_AVOIDANCE_DIRECTIONS = 8,
	VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS = NUMBER_OF_AVOIDANCE_DIRECTIONS,
	NUMBER_OF_AVOIDANCE_RAYS = 2,
	MAXIMUM_NUMBER_OF_AVOIDANCE_OBJECTS = 1024
};

enum
{
	_actor_vector_avoidance_clear = 0,
	_actor_vector_avoidance_obstructed_object,
	_actor_vector_avoidance_obstructed_structure
};

enum
{
	_vector_avoidance_decision_clear = 0,
	_vector_avoidance_decision_sensed,
	_vector_avoidance_decision_sign_no_danger,
	_vector_avoidance_decision_sign_too_far,
	_vector_avoidance_decision_sign_rotated,
	_vector_avoidance_decision_sharp_new_turn,
	_vector_avoidance_decision_sharp_change_direction,
	_vector_avoidance_decision_sharp_continue
};

/* ---------- types */

struct vector_avoidance_ray
{
	real length;
	real_vector3d offset;
	real_vector3d divergence;
};

struct vehicle_avoidance_cylinder
{
	long object_index;
	real_point3d base;
	real height;
	real width;
};

struct vector_avoidance_data
{
	struct structure_bsp const *structure;
	struct collision_bsp const *bsp;
	long object_index;
	real_point3d origin;
	real_vector3d forward;
	real_vector3d left;
	real_vector3d up;
	short avoidance_object_count;
	struct vehicle_avoidance_cylinder avoidance_objects[MAXIMUM_NUMBER_OF_AVOIDANCE_OBJECTS];
	real avoid_width;
	real avoid_distance;
};

/* ---------- prototypes */

static void actor_move_avoidance_setup(struct vector_avoidance_data *avoidance_data);
static short actor_move_test_avoidance_vector(struct vector_avoidance_data *avoidance_data, struct vector_avoidance_ray const *avoidance_ray, real_point3d *ray_origin, real_vector3d *ray_direction, real *collision_t, byte *collision_timer);
static boolean actor_move_vector_avoidance_find_direction(short direction_count, real_vector3d const *avoidance_directions, real const *avoidance_weights, real_vector3d const *direction_vector, real *approximate_direction_reference, real *approximate_weight_reference);
static void actor_move_vector_avoidance(long actor_index, real_vector3d const *movement_direction, real_vector3d *avoidance_rotation, real *emergency_amount);

/* ---------- globals */

real sense_ray_length = 1.0f;
real sense_ray_offset = 0.7f;
real sense_ray_divergence = 0.0523598776f;
real sense_ray_offsets[NUMBER_OF_SENSE_RAYS] = { 0.0f, 0.5f, 0.5f, 0.5f, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f };
real sense_ray_divergences[NUMBER_OF_SENSE_RAYS] = { 0.0f, 0.3f, 0.3f, 0.3f, 0.3f, 1.0f, 1.0f, 1.0f, 1.0f };
real sense_ray_angles[NUMBER_OF_SENSE_RAYS] =
{
	0.0f, 0.0f, 1.57079637f, 3.14159274f, 4.71238898f, 0.0f, 1.57079637f, 3.14159274f, 4.71238898f
};
real avoidance_ray_length = 0.7f;
real avoidance_ray_angles[NUMBER_OF_AVOIDANCE_DIRECTIONS] =
{
	0.0f, 0.785398163f, 1.57079637f, 2.35619449f, 3.14159274f, 3.92699099f, 4.71238898f, 5.49778748f
};
real avoidance_ray_offsets[NUMBER_OF_AVOIDANCE_RAYS] = { 0.7f, 1.0f };
real avoidance_ray_divergence[NUMBER_OF_AVOIDANCE_RAYS] = { 0.523598776f, 0.959931089f };

real sense_ray_avoidance_weights[NUMBER_OF_SENSE_RAYS][NUMBER_OF_AVOIDANCE_DIRECTIONS] =
{
	{ 0.0f },
	{ 0.0f },
	{ 0.0f },
	{ 0.0f },
	{ 0.0f },
	{ -0.5f, -0.5f, 0.0f, 0.7f, 1.0f, 0.7f, 0.0f, -0.5f },
	{ 0.0f, -0.5f, -0.5f, -0.5f, 0.0f, 0.7f, 1.0f, 0.7f },
	{ 1.0f, 0.7f, 0.0f, -0.5f, -0.5f, -0.5f, 0.0f, 0.7f },
	{ 0.0f, 0.7f, 1.0f, 0.7f, 0.0f, -0.5f, -0.5f, -0.5f }
};
real avoid_ray_avoidance_weights[NUMBER_OF_AVOIDANCE_RAYS] = { 0.8f, 1.2f };
real avoid_ray_clear_bias_time = 0.0f;
real avoid_ray_adjacent_fractions[NUMBER_OF_AVOIDANCE_RAYS] = { 0.8f, 0.5f };
real avoid_ray_fully_obstructed_t = 0.5f;

struct vector_avoidance_ray sense_rays[NUMBER_OF_SENSE_RAYS];
struct vector_avoidance_ray avoidance_rays[NUMBER_OF_AVOIDANCE_DIRECTIONS][NUMBER_OF_AVOIDANCE_RAYS];
real_vector3d avoidance_directions[NUMBER_OF_AVOIDANCE_DIRECTIONS];

/* ---------- code */

void actor_move_keep_moving_past_destination(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->orders.move.destination.keep_moving = TRUE;
	actor->control.path.destination_orders.keep_moving = TRUE;
}

boolean actor_move_animation_busy(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	boolean busy = actor->orders.move.animation.impulse != NONE ||
		(actor->meta.unit_index != NONE && unit_is_busy(actor->meta.unit_index));

	return busy;
}

void actor_path_clear(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	actor->control.path.path.valid = FALSE;
	actor->control.path.at_destination = TRUE;
	actor->control.path.destination_original_distance = 0.0f;
}

boolean actor_path_has_path(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	return actor->control.path.path.valid;
}

boolean actor_path_at_destination(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	return !actor->control.path.path.valid || actor->control.path.at_destination;
}

short actor_path_get_destination_firing_position_index(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	short firing_position_index = NONE;

	if (actor->control.path.destination_orders.destination_type == _destination_firing_position)
	{
		firing_position_index = actor->control.path.destination_orders.firing_position_index;
	}

	return firing_position_index;
}

void actor_path_input_new(long actor_index, struct path_input *input)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	real pathfinding_radius = actor_definition->moving.pathfinding_radius;
	long ignore_object_index = actor->meta.unit_index;

	if (actor->input.vehicle_driver_type > 0)
	{
		struct unit_datum *vehicle = (struct unit_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
		struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

		ignore_object_index = actor->input.vehicle_index;
		if (vehicle_definition->vehicle.ai_pathfinding_radius > 0.0f)
		{
			pathfinding_radius = vehicle_definition->vehicle.ai_pathfinding_radius;
		}
	}

	actor_find_pathfinding_location(actor_index);
	path_input_new(input, pathfinding_radius, actor->emotions.ignorant_of_broken_surfaces, ignore_object_index);
	path_input_set_start(input, &actor->input.pathfinding_point, actor->input.pathfinding_surface_index);
}

boolean actor_test_destination(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->control.path.destination_orders.destination_type == _destination_none ||
		actor->control.path.destination_orders.destination_type == _destination_halt)
	{
		actor->control.path.at_destination = TRUE;
	}
	else
	{
		real destination_tolerance = actor_destination_tolerance(actor_index);

		if (distance_squared3d(&actor->input.position.body_position, &actor->control.path.destination.point) < destination_tolerance * destination_tolerance)
		{
			actor->control.path.at_destination = TRUE;
		}
	}

	return actor->control.path.at_destination;
}

void actor_get_stopping_distances(long actor_index, real *current_stopping_distance_reference, real *maximum_stopping_distance_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	real current_velocity = 0.0f;
	real maximum_velocity = 2.5f / TICKS_PER_SECOND;
	real acceleration_delta = 0.5f / TICKS_PER_SECOND;
	real deceleration_delta = 0.8f / TICKS_PER_SECOND;

	if (actor->input.vehicle_index != NONE)
	{
		switch (actor->input.vehicle_driver_type)
		{
		case _actor_vehicle_driver_nondirectional_flying:
		case _actor_vehicle_driver_nondirectional_ground:
			{
				struct unit_datum *vehicle = (struct unit_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
				struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

				current_velocity = dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward);
				maximum_velocity = vehicle_definition->vehicle.maximum_forward_speed;
				acceleration_delta = vehicle_definition->vehicle.speed_acceleration;
				deceleration_delta = acceleration_delta;
			}
			break;
		}
	}
	else if (actor->meta.unit_index != NONE)
	{
		struct biped_datum *biped = (struct biped_datum *)object_try_and_get_and_verify_type(actor->meta.unit_index, _object_mask_biped);

		if (biped)
		{
			struct biped_definition *biped_definition = biped_definition_get(biped->definition_index);

			current_velocity = dot_product3d(&biped->object.translational_velocity, &biped->object.forward);
			if (TEST_FLAG(biped_definition->biped.flags, _biped_definition_flying_bit))
			{
				maximum_velocity = biped_definition->biped.flying_velocity / TICKS_PER_SECOND;
				acceleration_delta = biped_definition->biped.flying_acceleration / TICKS_PER_SECOND;
				deceleration_delta = biped_definition->biped.flying_deceleration / TICKS_PER_SECOND;
				if (actor->control.crouching && biped_definition->biped.flying_crouch_velocity_modifier > 0.0f)
				{
					maximum_velocity *= biped_definition->biped.flying_crouch_velocity_modifier;
					acceleration_delta *= biped_definition->biped.flying_crouch_velocity_modifier;
					deceleration_delta *= biped_definition->biped.flying_crouch_velocity_modifier;
				}
			}
		}
	}

	if (current_stopping_distance_reference)
	{
		*current_stopping_distance_reference = current_velocity * current_velocity / (2.0f * deceleration_delta);
	}

	if (maximum_stopping_distance_reference)
	{
		real peak_velocity = MAX(current_velocity, maximum_velocity);

		*maximum_stopping_distance_reference =
			(peak_velocity * peak_velocity - current_velocity * current_velocity) / (2.0f * acceleration_delta) +
			peak_velocity * peak_velocity / (2.0f * deceleration_delta);
	}
}

boolean actor_move_animation_impulse(long actor_index, short animation_impulse, real_vector2d const *alignment_vector)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success = FALSE;

	actor_set_dormant(actor_index, FALSE);

	if (!actor_move_animation_busy(actor_index))
	{
		actor->orders.move.animation.impulse = animation_impulse;
		actor->orders.move.animation.alignment_vector = *alignment_vector;
		success = TRUE;
	}

	return success;
}

boolean actor_move_force_stop(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success = FALSE;

	if (!actor_move_animation_busy(actor_index) && !actor_action_deny_transition(actor_index))
	{
		actor->control.moving = FALSE;
		actor->output.throttle = *global_zero_vector3d;
		actor_unit_control_stop_animation_impulse(actor_index);
		success = TRUE;
	}

	return success;
}

boolean actor_move_try_evasion_vector(long actor_index, real_vector2d *evasion_vector, real evade_distance, real maximum_ledge_height, boolean *evasion_is_ledge_reference, struct path_collision_result *result)
{
	struct actor_datum *actor = actor_get(actor_index);
	struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
	boolean found_evasion = FALSE;
	boolean evasion_is_ledge = FALSE;

	match_assert(THIS_FILE, 1156, evasion_vector && result);

	if (!actor->state.flying)
	{
		real_point2d evasion_point;

		evasion_point.x = evade_distance * evasion_vector->i + actor->input.position.body_position.x;
		evasion_point.y = evade_distance * evasion_vector->j + actor->input.position.body_position.y;
		actor_find_pathfinding_location(actor_index);

		if (!structure_test_pill2d(global_structure_bsp_get(), actor->emotions.ignorant_of_broken_surfaces,
			(real_point2d const *)&actor->input.pathfinding_point, actor->input.pathfinding_surface_index,
			&evasion_point, NONE, actor_definition->moving.pathfinding_radius, 0, result))
		{
			real height_difference = result->point.z - actor->input.position.body_position.z;

			found_evasion = TRUE;
			if (height_difference > evade_distance * 0.5f)
			{
				found_evasion = FALSE;
			}
			else if (maximum_ledge_height == 0.0f && height_difference < evade_distance * -0.5f)
			{
				found_evasion = FALSE;
			}
		}

		if (!found_evasion && maximum_ledge_height > 0.0f)
		{
			struct collision_bsp *collision_bsp = global_collision_bsp_get();
			struct collision_bsp_test_vector_result collision_result;
			real_point3d actor_midpoint;
			real_vector3d collision_vector;

			midpoint3d(&actor->input.position.head_position, &actor->input.position.body_position, &actor_midpoint);
			collision_vector.i = evade_distance * evasion_vector->i;
			collision_vector.j = evade_distance * evasion_vector->j;
			collision_vector.k = 0.0f;
			if (!collision_bsp_test_vector(3, collision_bsp, 0, NULL, &actor_midpoint, &collision_vector, REAL_MAX, &collision_result))
			{
				found_evasion = TRUE;
				evasion_is_ledge = TRUE;
				if (maximum_ledge_height < REAL_MAX)
				{
					real_point3d down_ray_start;
					real_vector3d down_ray_vector;

					point_from_line3d(&actor_midpoint, &collision_vector, 1.0f, &down_ray_start);
					scale_vector3d(global_down3d, maximum_ledge_height, &down_ray_vector);
					if (!collision_bsp_test_vector(3, collision_bsp, 0, NULL, &down_ray_start, &down_ray_vector, REAL_MAX, &collision_result))
					{
						found_evasion = FALSE;
					}
				}
			}
		}
	}

	if (evasion_is_ledge_reference)
	{
		*evasion_is_ledge_reference = evasion_is_ledge;
	}

	return found_evasion;
}

boolean actor_move_try_evasion_direction(long actor_index, real_vector2d *alignment_vector, real evade_distance, short *evade_direction_reference, real maximum_ledge_height, boolean *evasion_is_ledge_reference, struct path_collision_result *result)
{
	struct actor_datum *actor = actor_get(actor_index);
	short attempt_count = 1;
	real_vector2d evasion_vector;
	short evade_direction;
	short attempt_index;
	boolean success = FALSE;

	match_assert(THIS_FILE, 1252, alignment_vector && evade_direction_reference && result);

	evade_direction = *evade_direction_reference;

	switch (evade_direction)
	{
	case _actor_evade_left:
		set_real_vector2d(&evasion_vector, -alignment_vector->j, alignment_vector->i);
		break;
	case _actor_evade_right:
		set_real_vector2d(&evasion_vector, alignment_vector->j, -alignment_vector->i);
		break;
	case _actor_evade_forward:
		set_real_vector2d(&evasion_vector, alignment_vector->i, alignment_vector->j);
		break;
	case _actor_evade_back:
		set_real_vector2d(&evasion_vector, -alignment_vector->i, -alignment_vector->j);
		break;
	case _actor_evade_random_side:
		if (random_boolean())
		{
			evade_direction = _actor_evade_left;
			set_real_vector2d(&evasion_vector, -alignment_vector->j, alignment_vector->i);
		}
		else
		{
			evade_direction = _actor_evade_right;
			set_real_vector2d(&evasion_vector, alignment_vector->j, -alignment_vector->i);
		}
		attempt_count = 2;
		break;
	default:
		match_halt(THIS_FILE, 1288);
		break;
	}

	for (attempt_index = 0; attempt_index < attempt_count; )
	{
		if (actor_move_try_evasion_vector(actor_index, &evasion_vector, evade_distance, maximum_ledge_height, evasion_is_ledge_reference, result))
		{
			success = TRUE;
			break;
		}

		negate_vector2d(&evasion_vector, &evasion_vector);
		attempt_index++;
		evade_direction ^= 1;
	}

	*evade_direction_reference = success ? evade_direction : NONE;

	return success;
}

boolean actor_aim_jump(long actor_index, long unit_index, boolean leap, real jump_magnitude, real_vector3d *jump_velocity)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->input.vehicle_index == NONE)
	{
		if (actor->meta.swarm)
		{
			actor_type_swarm_aim_jump(actor_index, unit_index, jump_magnitude, jump_velocity);
		}
		else if (actor->control.jumping_targeted)
		{
			real desired_jump_magnitude;

			if (actor->state.action == _actor_action_charge && actor->state.action_data.charge.goal == 3)
			{
				leap = TRUE;
			}

			set_real_vector3d(
				jump_velocity,
				actor->control.jump_target_horizontal_vel * actor->control.jump_alignment_vector.i,
				actor->control.jump_target_horizontal_vel * actor->control.jump_alignment_vector.j,
				actor->control.jump_target_vertical_vel);
			desired_jump_magnitude = magnitude3d(jump_velocity);

			if (!leap && desired_jump_magnitude > jump_magnitude)
			{
				scale_vector3d(jump_velocity, jump_magnitude / desired_jump_magnitude, jump_velocity);
			}
		}
	}

	actor->control.jumping_targeted = FALSE;

	return TRUE;
}

static void actor_move_avoidance_setup(struct vector_avoidance_data *avoidance_data)
{
	long object_indices[MAXIMUM_OBJECTS_PER_MAP];
	struct object_datum *object = object_get(avoidance_data->object_index);
	short avoid_object_count = objects_in_sphere(
		FLAG(_object_class_collideable),
		_object_mask_vehicle | _object_mask_scenery | _object_mask_machine,
		&object->object.location,
		&avoidance_data->origin,
		MAX(avoidance_ray_length, sense_ray_length) * avoidance_data->avoid_distance,
		object_indices,
		MAXIMUM_OBJECTS_PER_MAP);
	short object_index_index;

	avoidance_data->avoidance_object_count = 0;

	for (object_index_index = 0; object_index_index < avoid_object_count; object_index_index++)
	{
		long avoid_object_index = object_indices[object_index_index];
		struct object_datum *avoid_object = object_get(avoid_object_index);

		if (avoid_object_index != NONE && avoid_object_index != avoidance_data->object_index)
		{
			struct object_definition *object_definition = object_definition_get(avoid_object->definition_index);
			struct collision_model *collision_model = (struct collision_model *)tag_get(COLLISION_MODEL_DEFINITION_TAG, object_definition->object.collision_model.index);

			if (collision_model->pathfinding_spheres.count > 0)
			{
				real_matrix4x3 world_matrix;
				real_point3d bounding_sphere_center;
				real bounding_sphere_radius;
				real maximum_sphere_radius = 0.0f;
				short sphere_index;

				object_get_bounding_sphere(avoid_object_index, &bounding_sphere_center, &bounding_sphere_radius);
				object_get_world_matrix(avoid_object_index, &world_matrix);

				for (sphere_index = 0; sphere_index < collision_model->pathfinding_spheres.count; sphere_index++)
				{
					real_point3d transformed_center;
					real radius;
					real distance;
					struct collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, struct collision_model_pathfinding_sphere);

					if (sphere->node_index != NONE)
					{
						real_matrix4x3 *node_matrix = object_get_node_matrix(avoid_object_index, sphere->node_index);

						matrix4x3_transform_point(node_matrix, &sphere->center, &transformed_center);
						radius = node_matrix->scale * sphere->radius;
					}
					else
					{
						matrix4x3_transform_point(&world_matrix, &sphere->center, &transformed_center);
						radius = world_matrix.scale * sphere->radius;
					}

					distance = distance2d((real_point2d *)&bounding_sphere_center, (real_point2d *)&transformed_center);
					maximum_sphere_radius = MAX(maximum_sphere_radius, distance + radius);
				}

				if (avoidance_data->avoidance_object_count < MAXIMUM_NUMBER_OF_AVOIDANCE_OBJECTS)
				{
					short cylinder_index = avoidance_data->avoidance_object_count++;

					avoidance_data->avoidance_objects[cylinder_index].object_index = avoid_object_index;
					avoidance_data->avoidance_objects[cylinder_index].width = maximum_sphere_radius;
					avoidance_data->avoidance_objects[cylinder_index].base = bounding_sphere_center;
					avoidance_data->avoidance_objects[cylinder_index].base.z -= bounding_sphere_radius - maximum_sphere_radius;
					avoidance_data->avoidance_objects[cylinder_index].height = MAX(0.0f, 2.0f * bounding_sphere_radius - 2.0f * maximum_sphere_radius);
				}
			}
		}
	}
}

static short actor_move_test_avoidance_vector(struct vector_avoidance_data *avoidance_data, struct vector_avoidance_ray const *avoidance_ray, real_point3d *ray_origin, real_vector3d *ray_direction, real *collision_t, byte *collision_timer)
{
	real_vector3d origin_offset;
	real_vector3d divergence_direction;
	short result = _actor_vector_avoidance_clear;
	short object_index;

	match_assert(THIS_FILE, 2039, avoidance_data && avoidance_ray);
	match_assert(THIS_FILE, 2040, ray_origin && ray_direction);
	match_assert(THIS_FILE, 2041, collision_t);

	*collision_t = REAL_MAX;

	origin_offset = *global_zero_vector3d;
	point_from_line3d((real_point3d *)&origin_offset, &avoidance_data->forward, avoidance_ray->offset.i, (real_point3d *)&origin_offset);
	point_from_line3d((real_point3d *)&origin_offset, &avoidance_data->left, avoidance_ray->offset.j, (real_point3d *)&origin_offset);
	point_from_line3d((real_point3d *)&origin_offset, &avoidance_data->up, avoidance_ray->offset.k, (real_point3d *)&origin_offset);

	divergence_direction = *global_zero_vector3d;
	point_from_line3d((real_point3d *)&divergence_direction, &avoidance_data->forward, avoidance_ray->divergence.i, (real_point3d *)&divergence_direction);
	point_from_line3d((real_point3d *)&divergence_direction, &avoidance_data->left, avoidance_ray->divergence.j, (real_point3d *)&divergence_direction);
	point_from_line3d((real_point3d *)&divergence_direction, &avoidance_data->up, avoidance_ray->divergence.k, (real_point3d *)&divergence_direction);

	point_from_line3d(&avoidance_data->origin, &origin_offset, avoidance_data->avoid_width, ray_origin);
	scale_vector3d(&divergence_direction, avoidance_ray->length * avoidance_data->avoid_distance, ray_direction);

	{
		struct collision_bsp_test_vector_result collision_result;
		real_vector3d vector_to_origin;

		vector_from_points3d(&avoidance_data->origin, ray_origin, &vector_to_origin);

		if (collision_bsp_test_vector(3, avoidance_data->bsp, 0, NULL, &avoidance_data->origin, &vector_to_origin, 1.0f, &collision_result))
		{
			result = _actor_vector_avoidance_obstructed_structure;
			*collision_t = 0.0f;
		}
		else if (collision_bsp_test_vector(3, avoidance_data->bsp, 0, NULL, ray_origin, ray_direction, 1.0f, &collision_result))
		{
			result = _actor_vector_avoidance_obstructed_structure;
			*collision_t = collision_result.t;
		}
	}

	for (object_index = 0; object_index < avoidance_data->avoidance_object_count; object_index++)
	{
		struct vehicle_avoidance_cylinder *avoidance_object = &avoidance_data->avoidance_objects[object_index];
		real_vector3d dummy_normal;
		real intersect_t;

		if (pill_test_vector3d(&avoidance_object->base, avoidance_object->height, avoidance_object->width, ray_origin, ray_direction, &intersect_t, &dummy_normal))
		{
			if (intersect_t < *collision_t)
			{
				result = _actor_vector_avoidance_obstructed_object;
				*collision_t = intersect_t;
			}
		}
	}

	if (collision_timer)
	{
		if (result > _actor_vector_avoidance_clear)
		{
			*collision_timer = 0;
		}
		else if (*collision_timer < UNSIGNED_CHAR_MAX)
		{
			*collision_timer += 1;
		}
	}

	return result;
}

static boolean actor_move_vector_avoidance_find_direction(short direction_count, real_vector3d const *avoidance_directions, real const *avoidance_weights, real_vector3d const *direction_vector, real *approximate_direction_reference, real *approximate_weight_reference)
{
	boolean found = FALSE;
	short last_direction_index = direction_count - 1;
	real_vector3d temp_vector;
	real last_cross_product;
	real cross_product;
	short direction_index;

	cross_product3d(&avoidance_directions[last_direction_index], direction_vector, &temp_vector);
	last_cross_product = temp_vector.i;

	for (direction_index = 0; direction_index < direction_count; direction_index++)
	{
		cross_product3d(&avoidance_directions[direction_index], direction_vector, &temp_vector);
		cross_product = temp_vector.i;

		if (cross_product * last_cross_product <= 0.0f && dot_product3d(&avoidance_directions[direction_index], direction_vector) > 0.0f)
		{
			long next_direction = direction_index == 0 ? direction_count : direction_index;

			*approximate_direction_reference = ((real)last_direction_index * cross_product - (real)next_direction * last_cross_product) / (cross_product - last_cross_product);
			*approximate_weight_reference = (cross_product * avoidance_weights[last_direction_index] - last_cross_product * avoidance_weights[direction_index]) / (cross_product - last_cross_product);
			found = TRUE;
			break;
		}

		last_cross_product = cross_product;
		last_direction_index = direction_index;
	}

	return found;
}

void actor_move_transform_avoidance_vector(struct vector_avoidance_data *data, real_vector3d const *in_vector, real_vector3d *out_vector)
{
	*out_vector = *global_zero_vector3d;
	point_from_line3d((real_point3d *)out_vector, &data->forward, in_vector->i, (real_point3d *)out_vector);
	point_from_line3d((real_point3d *)out_vector, &data->left, in_vector->j, (real_point3d *)out_vector);
	point_from_line3d((real_point3d *)out_vector, &data->up, in_vector->k, (real_point3d *)out_vector);
}

void actor_move_get_avoidance_direction(struct vector_avoidance_data *data, real direction, real_vector3d *out_vector)
{
	real angle = REAL_MAX;
	short ray_index;

	if (direction < 0.0f || direction >= (real)NUMBER_OF_AVOIDANCE_DIRECTIONS)
	{
		direction = 0.0f;
	}

	for (ray_index = 0; ray_index < NUMBER_OF_AVOIDANCE_DIRECTIONS; ray_index++)
	{
		if ((real)ray_index + 1.0f > direction)
		{
			real fraction = direction - (real)ray_index;

			real lower_angle = avoidance_ray_angles[ray_index];
			real upper_angle = ray_index == NUMBER_OF_AVOIDANCE_DIRECTIONS - 1 ? avoidance_ray_angles[0] : avoidance_ray_angles[ray_index + 1];

			angle = (1.0f - fraction) * lower_angle + fraction * upper_angle;
			break;
		}
	}

	if (angle == REAL_MAX)
	{
		error(2, "warning: actor_move_get_avoidance_vector couldn't find out-of-bounds direction %.4f", direction);
		angle = 0.0f;
	}
	else
	{
		match_assert(THIS_FILE, 2743, (angle >= 0.0f) && (angle < _full_circle));
	}

	{
		real_vector3d vector;

		set_real_vector3d(&vector, 0.0f, cosine(angle), sine(angle));
		actor_move_transform_avoidance_vector(data, &vector, out_vector);
	}
}

void actor_move_initialize(void)
{
	short ray_index;
	short direction_index;

	for (ray_index = 0; ray_index < NUMBER_OF_SENSE_RAYS; ray_index++)
	{
		struct vector_avoidance_ray *ray = &sense_rays[ray_index];
		real angle_sine = sine(sense_ray_angles[ray_index]);
		real angle_cosine = cosine(sense_ray_angles[ray_index]);
		real divergence = sense_ray_divergence * sense_ray_divergences[ray_index];
		real divergence_sine = sine(divergence);
		real offset = sense_ray_offset * sense_ray_offsets[ray_index];

		ray->length = sense_ray_length;
		set_real_vector3d(&ray->offset, 0.0f, offset * angle_cosine, offset * angle_sine);
		set_real_vector3d(&ray->divergence, cosine(divergence), divergence_sine * angle_cosine, divergence_sine * angle_sine);
	}

	for (ray_index = 0; ray_index < NUMBER_OF_AVOIDANCE_RAYS; ray_index++)
	{
		real divergence_sine = sine(avoidance_ray_divergence[ray_index]);
		real divergence_cosine = cosine(avoidance_ray_divergence[ray_index]);
		real offset = avoidance_ray_offsets[ray_index];
		struct vector_avoidance_ray *ray = &avoidance_rays[0][ray_index];
		real_vector3d *direction = avoidance_directions;

		for (direction_index = 0; direction_index < NUMBER_OF_AVOIDANCE_DIRECTIONS; direction_index++)
		{
			set_real_vector3d(direction, 0.0f, cosine(avoidance_ray_angles[direction_index]), sine(avoidance_ray_angles[direction_index]));
			ray->length = avoidance_ray_length;
			scale_vector3d(direction, offset, &ray->offset);
			scale_vector3d(direction, divergence_sine, &ray->divergence);
			ray->divergence.i = divergence_cosine;
			ray += NUMBER_OF_AVOIDANCE_RAYS;
			direction++;
		}
	}
}

boolean actor_path_3d_available(long actor_index, real_point3d const *destination_point, real *avoidance_distance_reference)
{
	struct actor_datum *actor = actor_get(actor_index);
	real avoidance_distance = 0.0f;
	boolean available = TRUE;

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		struct unit_datum *vehicle = (struct unit_datum *)object_get_and_verify_type(actor->input.vehicle_index, _object_mask_vehicle);
		struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

		avoidance_distance = vehicle_definition->vehicle.ai_avoidance_distance;
		if (avoidance_distance > 0.0f && actor->control.vector_avoidance_rotation_emergency_instantaneous > 0.9f)
		{
			real_vector3d vector;

			vector_from_points3d(&actor->input.position.body_position, destination_point, &vector);
			if (normalize3d(&vector) > 0.0f && dot_product3d(&actor->input.facing_vector, &vector) > 0.984f)
			{
				available = FALSE;
			}
		}
	}

	if (avoidance_distance_reference)
	{
		*avoidance_distance_reference = avoidance_distance;
	}

	return available;
}

static void actor_move_vector_avoidance(long actor_index, real_vector3d const *movement_direction, real_vector3d *avoidance_rotation, real *emergency_amount)
{
	struct actor_datum *actor = actor_get(actor_index);
	real_vector3d rotation_vector = *global_zero_vector3d;
	real rotation_emergency = 0.0f;
	long object_index = actor->input.vehicle_index != NONE ? actor->input.vehicle_index : actor->meta.unit_index;

	match_assert(THIS_FILE, 2183, avoidance_rotation && emergency_amount);

	if (object_index != NONE)
	{
		struct object_datum *object = object_get(object_index);
		real avoidance_weights[VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS];
		real best_avoidance_weight;
		boolean avoiding = FALSE;
		struct vector_avoidance_data avoidance_data;
		short best_avoidance_direction;
		real sense_rays_obstruction;
		short sense_ray_index;
		short direction_index;
#ifdef DEBUG
		struct actor_debug_info *debug_info = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

		debug_info->vector_avoidance_time = game_time_get();
#endif

		avoidance_data.structure = global_structure_bsp_get();
		avoidance_data.bsp = global_collision_bsp_get();
		avoidance_data.object_index = object_index;
		object_get_origin(avoidance_data.object_index, &avoidance_data.origin);
		avoidance_data.forward = object->object.forward;
		avoidance_data.up = object->object.up;
		cross_product3d(&object->object.up, &object->object.forward, &avoidance_data.left);
		avoidance_data.avoid_distance = 12.0f;
		avoidance_data.avoid_width = 1.0f;
		actor_move_avoidance_setup(&avoidance_data);

		sense_rays_obstruction = 0.0f;
		csmemset(avoidance_weights, 0, sizeof(avoidance_weights));

		if (actor->control.vector_avoidance_current_direction >= 0 && actor->control.vector_avoidance_current_direction < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS)
		{
			short current_direction = actor->control.vector_avoidance_current_direction;
			short next_index = (current_direction + 1) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
			short next2_index = (current_direction + 2) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
			short prev_index = (current_direction + 7) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
			short prev2_index = (current_direction + 6) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;

			avoidance_weights[current_direction] += 0.4f;
			avoidance_weights[next_index] += avoid_ray_adjacent_fractions[0] * 0.4f;
			avoidance_weights[next2_index] += avoid_ray_adjacent_fractions[1] * 0.4f;
			avoidance_weights[prev_index] += avoid_ray_adjacent_fractions[0] * 0.4f;
			avoidance_weights[prev2_index] += avoid_ray_adjacent_fractions[1] * 0.4f;
		}

		for (sense_ray_index = 0; sense_ray_index < NUMBER_OF_SENSE_RAYS; sense_ray_index++)
		{
			real sense_ray_t;
			real_point3d ray_origin;
			real_vector3d ray_direction;
			short sense_ray_result = actor_move_test_avoidance_vector(&avoidance_data, &sense_rays[sense_ray_index], &ray_origin, &ray_direction, &sense_ray_t, NULL);

#ifdef DEBUG
			debug_info->sense_ray_origin[sense_ray_index] = ray_origin;
			debug_info->sense_ray_direction[sense_ray_index] = ray_direction;
			debug_info->sense_ray_result[sense_ray_index] = sense_ray_result;
			debug_info->sense_ray_t[sense_ray_index] = sense_ray_t;
#endif

			if (sense_ray_result > _actor_vector_avoidance_clear)
			{
				for (direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
				{
					real obstruction = (1.0f - sense_ray_t) * 2.0f;

					obstruction = MIN(obstruction, 1.0f);
					avoidance_weights[direction_index] += obstruction * sense_ray_avoidance_weights[sense_ray_index][direction_index];
				}

				sense_rays_obstruction = MAX(sense_rays_obstruction, 1.0f - sense_ray_t);
			}
		}

		for (direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
		{
			short avoid_ray_result[NUMBER_OF_AVOIDANCE_RAYS];
			real avoid_ray_t[NUMBER_OF_AVOIDANCE_RAYS];
			short ring_index;
			boolean obstructed;
			real direction_weight;

			for (ring_index = 0; ring_index < NUMBER_OF_AVOIDANCE_RAYS; ring_index++)
			{
				real_point3d ray_origin;
				real_vector3d ray_direction;

				avoid_ray_result[ring_index] = actor_move_test_avoidance_vector(
					&avoidance_data,
					&avoidance_rays[direction_index][ring_index],
					&ray_origin,
					&ray_direction,
					&avoid_ray_t[ring_index],
					&actor->control.vector_avoidance_clear_times[direction_index][ring_index]);

#ifdef DEBUG
				debug_info->avoid_ray_origin[direction_index][ring_index] = ray_origin;
				debug_info->avoid_ray_direction[direction_index][ring_index] = ray_direction;
				debug_info->avoid_ray_result[direction_index][ring_index] = avoid_ray_result[ring_index];
				debug_info->avoid_ray_t[direction_index][ring_index] = avoid_ray_t[ring_index];
#endif
			}

			obstructed = FALSE;
			direction_weight = 0.0f;

			for (ring_index = NUMBER_OF_AVOIDANCE_RAYS - 1; ring_index >= 0; ring_index--)
			{
				if (avoid_ray_result[ring_index] == _actor_vector_avoidance_clear)
				{
					real clear_fraction = 1.0f;

					if (!obstructed)
					{
						if (actor->control.vector_avoidance_clear_times[direction_index][ring_index] < 75)
						{
							clear_fraction = 0.0f;
						}
						else
						{
							clear_fraction = 1.0f - 75.0f / (real)actor->control.vector_avoidance_clear_times[direction_index][ring_index];
						}

						clear_fraction = PIN(clear_fraction, 0.0f, 1.0f);
					}

					direction_weight += clear_fraction * avoid_ray_avoidance_weights[ring_index];
				}
				else
				{
					real obstruction = (1.0f - avoid_ray_t[ring_index]) * 2.0f;

					obstruction = MIN(obstruction, 1.0f);
					direction_weight -= obstruction * avoid_ray_avoidance_weights[ring_index];
					obstructed = TRUE;
				}
			}

			{
				short next_index = (direction_index + 1) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
				short next2_index = (direction_index + 2) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
				short prev_index = (direction_index + 7) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;
				short prev2_index = (direction_index + 6) % VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS;

				avoidance_weights[direction_index] += direction_weight;
				avoidance_weights[next_index] += avoid_ray_adjacent_fractions[0] * direction_weight;
				avoidance_weights[next2_index] += avoid_ray_adjacent_fractions[1] * direction_weight;
				avoidance_weights[prev_index] += avoid_ray_adjacent_fractions[0] * direction_weight;
				avoidance_weights[prev2_index] += avoid_ray_adjacent_fractions[1] * direction_weight;
			}
		}

		{
			real turn_speed = magnitude3d(&object->object.angular_velocity);

#ifdef DEBUG
			debug_info->turn_valid = FALSE;
#endif

			if (turn_speed > 0.02f)
			{
				real bonus_amount = (turn_speed - 0.02f) / 0.08f;
				real_vector3d turn_direction_in_vector_space;
				real turn_direction_approximation;
				real turn_avoidance_weight_approximation;
				boolean direction_valid = FALSE;

				bonus_amount = 0.8f * MIN(bonus_amount, 1.0f);
				turn_direction_in_vector_space.i = 0.0f;
				turn_direction_in_vector_space.j = dot_product3d(&avoidance_data.up, &object->object.angular_velocity);
				turn_direction_in_vector_space.k = -dot_product3d(&avoidance_data.left, &object->object.angular_velocity);

				if (normalize3d(&turn_direction_in_vector_space) > 0.0f)
				{
					direction_valid = actor_move_vector_avoidance_find_direction(
						VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS,
						avoidance_directions,
						avoidance_weights,
						&turn_direction_in_vector_space,
						&turn_direction_approximation,
						&turn_avoidance_weight_approximation);
				}

				if (direction_valid && turn_avoidance_weight_approximation > 0.5f)
				{
					for (direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
					{
						real projection = dot_product3d(&turn_direction_in_vector_space, &avoidance_directions[direction_index]);

						if (projection < 0.0f)
						{
							avoidance_weights[direction_index] += bonus_amount * projection;
						}
					}
				}
				else
				{
					bonus_amount = 0.0f;
				}

#ifdef DEBUG
				debug_info->turn_valid = TRUE;
				debug_info->turn_weight = bonus_amount;
				debug_info->turn_speed = turn_speed;
				debug_info->turn_direction = turn_direction_in_vector_space;
				debug_info->turn_avoidance_weight_approximation = turn_avoidance_weight_approximation;
#endif
			}
		}

		best_avoidance_weight = -REAL_MAX;
		best_avoidance_direction = NONE;

		for (direction_index = 0; direction_index < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS; direction_index++)
		{
			if (avoidance_weights[direction_index] > best_avoidance_weight)
			{
				best_avoidance_weight = avoidance_weights[direction_index];
				best_avoidance_direction = direction_index;
			}
		}

		match_assert(THIS_FILE, 2435, (best_avoidance_direction >= 0) && (best_avoidance_direction < VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS));

#ifdef DEBUG
		csmemcpy(debug_info->avoidance_weights, avoidance_weights, sizeof(avoidance_weights));
#endif

		{
			real_vector3d movement_vector = *movement_direction;
			real turn_angle_cosine = 1.0f;
			real_vector3d movement_in_vector_space = *global_zero_vector3d;
			real movement_direction_approximation = 0.0f;
			real movement_avoidance_weight_approximation = 0.0f;

			if (normalize3d(&movement_vector) > 0.0f)
			{
				turn_angle_cosine = dot_product3d(&avoidance_data.forward, &movement_vector);
				movement_in_vector_space.i = 0.0f;
				movement_in_vector_space.j = dot_product3d(&avoidance_data.left, &movement_vector);
				movement_in_vector_space.k = dot_product3d(&avoidance_data.up, &movement_vector);

				if (normalize3d(&movement_in_vector_space) > 0.0f)
				{
					actor_move_vector_avoidance_find_direction(
						VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS,
						avoidance_directions,
						avoidance_weights,
						&movement_in_vector_space,
						&movement_direction_approximation,
						&movement_avoidance_weight_approximation);
				}
			}

			match_assert(THIS_FILE, 2466, (movement_direction_approximation >= 0) && (movement_direction_approximation <= ((real) VECTOR_AVOIDANCE_NUMBER_OF_DIRECTIONS)));

#ifdef DEBUG
			debug_info->forward = avoidance_data.forward;
			debug_info->movement_direction = *movement_direction;
			debug_info->best_avoidance_weight = best_avoidance_weight;
			debug_info->best_avoidance_direction = best_avoidance_direction;
			debug_info->movement_direction_approximation = movement_direction_approximation;
			debug_info->movement_avoidance_weight_approximation = movement_avoidance_weight_approximation;
#endif

			{
				real danger_amount = best_avoidance_weight - movement_avoidance_weight_approximation;
				boolean turn_sharply = FALSE;
				real obstruction_emergency;

				if (sense_rays_obstruction > 0.6f)
				{
					obstruction_emergency = 1.0f + MIN(1.0f, (sense_rays_obstruction - 0.6f) / (1.0f - 0.6f));
				}
				else
				{
					obstruction_emergency = MIN(1.0f, sense_rays_obstruction / 0.3f);
				}

#ifdef DEBUG
				debug_info->avoidance_weight_difference = danger_amount;
				debug_info->forward_projection = turn_angle_cosine;
#endif

				if (turn_angle_cosine < -0.2f)
				{
					if (actor->control.vector_avoidance_sharp_turn_timer != NONE && actor->control.vector_avoidance_sharp_turn_timer < 90)
					{
						turn_sharply = TRUE;
#ifdef DEBUG
						debug_info->avoidance_decision = _vector_avoidance_decision_sharp_continue;
#endif
					}
					else if (magnitude_squared3d(&object->object.angular_velocity) > 0.05f * 0.05f)
					{
						turn_sharply = danger_amount > 2.0f && best_avoidance_weight > 2.0f;
						if (turn_sharply)
						{
#ifdef DEBUG
							debug_info->avoidance_decision = _vector_avoidance_decision_sharp_change_direction;
#endif
						}
					}
					else
					{
						turn_sharply = obstruction_emergency > 0.5f;
						if (turn_sharply)
						{
#ifdef DEBUG
							debug_info->avoidance_decision = _vector_avoidance_decision_sharp_new_turn;
#endif
						}
					}
				}

				if (turn_sharply)
				{
					if (actor->control.vector_avoidance_sharp_turn_timer == NONE)
					{
						actor->control.vector_avoidance_sharp_turn_timer = 0;
					}
					else
					{
						actor->control.vector_avoidance_sharp_turn_timer += 1;
					}
				}
				else
				{
					actor->control.vector_avoidance_sharp_turn_timer = NONE;
				}

				if (turn_sharply)
				{
					real_vector3d worldspace_best_direction;
					real_vector3d rotation_axis;

					actor_move_transform_avoidance_vector(&avoidance_data, &avoidance_directions[best_avoidance_direction], &worldspace_best_direction);
					cross_product3d(movement_direction, &worldspace_best_direction, &rotation_axis);

					if (normalize3d(&rotation_axis) > 0.0f)
					{
						real rotation_angle = angle_between_vectors3d(movement_direction, &worldspace_best_direction);

						scale_vector3d(&rotation_axis, rotation_angle, &rotation_vector);
					}

					rotation_emergency = (2.0f - movement_avoidance_weight_approximation) / 2.0f;
					rotation_emergency = PIN(rotation_emergency - 0.5f, 0.0f, 1.0f);
					rotation_emergency = MAX(rotation_emergency, obstruction_emergency);
					avoiding = TRUE;
				}
				else if (turn_angle_cosine < 0.5f)
				{
					if (danger_amount > 1.3f)
					{
						real direction_cosangle = dot_product3d(&movement_in_vector_space, &avoidance_directions[best_avoidance_direction]);

						if (direction_cosangle > 0.5f)
						{
							real roll_angle;
							real_vector3d cross_vector;

							rotation_emergency = danger_amount / 1.3f - 0.5f;
							rotation_emergency = PIN(rotation_emergency, 0.0f, 1.0f);
							rotation_emergency = MAX(rotation_emergency, obstruction_emergency);
							roll_angle = (_pi / 3.0f) * rotation_emergency;
							cross_product3d(&avoidance_directions[best_avoidance_direction], &movement_in_vector_space, &cross_vector);

							if (cross_vector.i > 0.0f)
							{
								roll_angle = -roll_angle;
							}

							scale_vector3d(&avoidance_data.forward, roll_angle, &rotation_vector);
							avoiding = TRUE;
#ifdef DEBUG
							debug_info->avoidance_decision = _vector_avoidance_decision_sign_rotated;
							debug_info->rotation_angle = roll_angle;
#endif
						}
						else
						{
#ifdef DEBUG
							debug_info->avoidance_decision = _vector_avoidance_decision_sign_too_far;
							debug_info->direction_cosangle = direction_cosangle;
#endif
						}
					}
					else
					{
#ifdef DEBUG
						debug_info->avoidance_decision = _vector_avoidance_decision_sign_no_danger;
#endif
					}
				}
				else if (sense_rays_obstruction > 0.0f)
				{
					real rotation_angle = 0.0f;

					rotation_emergency = obstruction_emergency;
					rotation_vector = *global_zero_vector3d;
					point_from_line3d((real_point3d *)&rotation_vector, &avoidance_data.left, -avoidance_directions[best_avoidance_direction].k, (real_point3d *)&rotation_vector);
					point_from_line3d((real_point3d *)&rotation_vector, &avoidance_data.up, avoidance_directions[best_avoidance_direction].j, (real_point3d *)&rotation_vector);

					if (normalize3d(&rotation_vector) > 0.0f)
					{
						rotation_angle = (_pi / 3.0f) * obstruction_emergency;
						scale_vector3d(&rotation_vector, rotation_angle, &rotation_vector);
					}

					avoiding = TRUE;
#ifdef DEBUG
					debug_info->avoidance_decision = _vector_avoidance_decision_sensed;
					debug_info->turn_rotation_angle = rotation_angle;
					debug_info->maximum_obstruction = sense_rays_obstruction;
#endif
				}
				else
				{
#ifdef DEBUG
					debug_info->avoidance_decision = _vector_avoidance_decision_clear;
#endif
				}
			}
		}

#ifdef DEBUG
		debug_info->sharp_turn = avoiding;
#endif

		if (avoiding)
		{
			actor->control.vector_avoidance_current_direction = best_avoidance_direction;
		}
		else
		{
			actor->control.vector_avoidance_current_direction = NONE;
		}

#ifdef DEBUG
		*(struct vector_avoidance_data *)&debug_info->avoidance_data = avoidance_data;
		debug_info->avoidance_rotation = rotation_vector;
		debug_info->emergency_amount = rotation_emergency;
#endif
	}

	*avoidance_rotation = rotation_vector;
	*emergency_amount = rotation_emergency;
}

boolean actor_path_refresh(long actor_index, boolean new_destination, struct path_state *cached_path_state)
{
	struct actor_datum *actor = actor_get(actor_index);
	short destination_type = actor->control.path.destination_orders.destination_type;
	boolean had_destination = FALSE;
	boolean success = TRUE;
	real_point3d previous_destination;

	if (destination_type != _destination_none && destination_type != _destination_halt)
	{
		had_destination = TRUE;
		previous_destination = actor->control.path.destination.point;
	}

	if (actor->input.vehicle_passenger ||
		destination_type == _destination_none ||
		destination_type == _destination_halt ||
		(destination_type == _destination_firing_position && actor->firing_positions.moved_away_from_firing_position))
	{
		actor_path_clear(actor_index);
	}
	else
	{
		real avoidance_distance;

		actor->control.path.path.valid = FALSE;
		actor->control.path.at_destination = FALSE;
		actor->control.path.destination_original_distance = 0.0f;
		actor->control.movement_complete = FALSE;

		switch (destination_type)
		{
		case _destination_raw_location:
			actor->control.path.destination.point = actor->control.path.destination_orders.raw.point;
			actor->control.path.destination.surface_index = actor->control.path.destination_orders.raw.surface_index;
			actor->control.path.destination.target_radius = 0.0f;
			success = TRUE;
			break;
		case _destination_move_position:
			success = FALSE;
			if (actor->meta.encounter_index != NONE)
			{
				struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
				struct squad_definition *squad = TAG_BLOCK_GET_ELEMENT(&encounter->squads, actor->meta.squad_index, struct squad_definition);
				short move_position_index = actor->control.path.destination_orders.move_position_index;

				if (move_position_index >= 0 && move_position_index < squad->move_positions.count)
				{
					struct move_position_definition *move_position = TAG_BLOCK_GET_ELEMENT(&squad->move_positions, move_position_index, struct move_position_definition);

					actor->control.path.destination.point = move_position->position;
					actor->control.path.destination.surface_index = move_position->surface_index;
					actor->control.path.destination.target_radius = 0.0f;
					success = TRUE;
				}
			}
			break;
		case _destination_firing_position:
			if (actor->meta.encounter_index != NONE)
			{
				struct encounter_definition *encounter = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->ai_encounters, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.encounter_index), struct encounter_definition);
				struct firing_position_definition *firing_position = TAG_BLOCK_GET_ELEMENT(&encounter->firing_positions, actor->control.path.destination_orders.firing_position_index, struct firing_position_definition);

				actor->control.path.destination.point = firing_position->position;
				actor->control.path.destination.surface_index = firing_position->surface_index;
				actor->control.path.destination.target_radius = 0.0f;
				success = TRUE;
			}
			else
			{
				success = FALSE;
			}
			break;
		case _destination_prop:
			{
				struct prop_datum *prop = prop_get(actor->control.path.destination_orders.prop.prop_index);

				if (prop->state < 4 || prop->state > 5)
				{
					actor_perception_find_prop_pathfinding_location(actor_index, actor->control.path.destination_orders.prop.prop_index);
				}
				if (actor->state.flying)
				{
					actor->control.path.destination.point = prop->center_of_mass;
				}
				else
				{
					actor->control.path.destination.point = prop->pathfinding_point;
				}
				actor->control.path.destination.surface_index = prop->pathfinding_surface_index;
				actor->control.path.destination.target_radius = actor->control.path.destination_orders.prop.accept_radius;
			}
			break;
		default:
			match_halt(THIS_FILE, 2943);
			success = FALSE;
			break;
		}

		if (success)
		{
			boolean destination_valid = TRUE;

			if (actor->state.flying)
			{
				destination_valid = actor_path_3d_available(actor_index, &actor->control.path.destination.point, &avoidance_distance);
			}
			else if (actor->control.path.destination.target_radius == 0.0f)
			{
				destination_valid = actor->control.path.destination.surface_index != NONE;
			}

			if (!destination_valid)
			{
				success = FALSE;
			}
		}

		if (success)
		{
			if (!actor_test_destination(actor_index) ||
				(had_destination && distance_squared3d(&previous_destination, &actor->control.path.destination.point) > 0.1f * 0.1f))
			{
				struct actor_definition *actor_definition = actor_definition_get(actor->meta.definition_index);
				real destination_distance = distance3d(&actor->input.position.body_position, &actor->control.path.destination.point);
				struct actor_debug_info *debug_info = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];

				debug_info->last_path_refresh_time = game_time_get();

				if (actor->state.flying)
				{
					success = path_3d_build_path(global_structure_bsp_get(), &actor->input.position.body_position, 0.0f,
						&actor->control.path.destination.point, &actor->control.path.path);
				}
				else if (cached_path_state)
				{
					match_assert(THIS_FILE, 3004, actor->control.path.destination_orders.ignore_target_object_index == NONE);

					path_state_destination(cached_path_state, &actor->control.path.destination.point,
						actor->control.path.destination.surface_index, actor->control.path.destination.target_radius);
					success = path_state_build_path(cached_path_state, &actor->control.path.path);
				}
				else
				{
					struct path_input input;
					struct path_state state;

					actor_path_input_new(actor_index, &input);
					if (actor->control.path.destination_orders.ignore_target_object_index != NONE)
					{
						path_input_set_target_object(&input, actor->control.path.destination_orders.ignore_target_object_index);
					}
					if (actor->danger_zone.danger_type > 0 && !actor->danger_zone.attached_to_us && !(actor_definition->flags2 & 0x10))
					{
						path_input_set_attractor(&input, &actor->danger_zone.position, actor->danger_zone.danger_radius, actor->danger_zone.object_index, 10.0f);
					}
					path_state_new(&input, &state, ai_debug_get_path_storage(actor_index));
					path_state_destination(&state, &actor->control.path.destination.point,
						actor->control.path.destination.surface_index, actor->control.path.destination.target_radius);
					success = FALSE;
					if (path_state_find(&state) && path_state_build_path(&state, &actor->control.path.path))
					{
						success = TRUE;
					}
				}

				actor->control.path.refreshed_this_tick = TRUE;
				if (new_destination)
				{
					actor->control.path.destination_original_distance = destination_distance;
				}

				if (success)
				{
					if (actor->control.path.path.endpoint.target_radius > 0.0f &&
						destination_distance < actor->control.path.destination.target_radius &&
						destination_distance - actor->control.path.path.endpoint.target_radius < 0.5f)
					{
						actor_path_clear(actor_index);
					}
				}
			}
		}

		if (!success)
		{
			actor_path_clear(actor_index);
		}
	}

	return success;
}

void actor_destination_update(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);

	if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick && !actor->meta.dormant)
	{
		actor_path_refresh(actor_index, FALSE, NULL);
	}

	actor_test_destination(actor_index);

	if (actor->control.path.path.valid)
	{
		struct path_result *path = &actor->control.path.path;
		boolean final_step = FALSE;
		boolean advance_step;

		do
		{
			real_vector2d actor_to_point;
			real_vector2d next_step;

			if (path->step_index + 1 >= path->step_count)
			{
				final_step = TRUE;
				break;
			}

			vector_from_points2d((real_point2d *)&actor->input.position.body_position,
				(real_point2d *)&path->steps[path->step_index].point, &actor_to_point);
			vector_from_points2d((real_point2d *)&path->steps[path->step_index].point,
				(real_point2d *)&path->steps[path->step_index + 1].point, &next_step);
			advance_step = FALSE;

			if (actor->control.movement_complete)
			{
				advance_step = TRUE;
			}
			else if (actor->control.moving && actor->control.movement_thwarted)
			{
				real step_dot = dot_product2d(&actor_to_point, &next_step);
				real forward_dot = dot_product2d((real_vector2d *)&actor->input.facing_vector, &next_step);

				if (forward_dot > 0.0f && step_dot < 0.0f)
				{
					point_from_line2d((real_point2d *)&actor_to_point, &next_step, -step_dot, (real_point2d *)&actor_to_point);
					if (magnitude_squared2d(&actor_to_point) < 0.25f * 0.25f)
					{
						advance_step = TRUE;
					}
				}
			}
			else if (magnitude_squared2d(&actor_to_point) < 0.15f * 0.15f)
			{
				advance_step = TRUE;
			}

			if (advance_step)
			{
				path->step_index += 1;
				actor->control.movement_complete = FALSE;
			}
		} while (advance_step);

		if (actor->control.movement_complete)
		{
			match_assert(THIS_FILE, 180, final_step);

			if (actor->control.path.path.steps_finish_path)
			{
				actor_path_clear(actor_index);
			}
			else if (ai_debug.print_unfinished_paths)
			{
				char buffer[512];

				ai_debug_describe_actor(actor_index, NONE, TRUE, buffer, sizeof(buffer));
				error(2, "%s: fell off end of unfinished path %d/%d", buffer, actor->control.path.path.step_count, MAXIMUM_SMOOTHED_PATH_STEPS);
			}
		}
	}

	if (actor->control.path.path.valid && (actor->control.moving || !actor->control.path.at_destination))
	{
		actor->control.moving = TRUE;
		actor->control.moving_towards_point = actor->control.path.path.steps[actor->control.path.path.step_index].point;
		vector_from_points3d(&actor->input.position.body_position, &actor->control.moving_towards_point, &actor->control.moving_towards_vector);
		if (magnitude3d(&actor->control.moving_towards_vector) >= 1000000.0f)
		{
			error(2, "pathfinding is attempting to walk to tau ceti");
			actor->control.path.path.valid = FALSE;
		}
	}
	else if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		boolean reverse = actor->control.vector_avoidance_rotation_emergency_instantaneous > 0.9f;

		actor->control.moving = TRUE;
		actor->control.movement_complete = FALSE;
		scale_vector3d(&actor->input.facing_vector, (reverse ? -1 : 1) * 3.0f, &actor->control.moving_towards_vector);
		point_from_line3d(&actor->input.position.body_position, &actor->control.moving_towards_vector, 1.0f, &actor->control.moving_towards_point);
	}
	else
	{
		actor->control.moving = FALSE;
		actor->control.movement_complete = FALSE;
		actor->control.path.at_destination = TRUE;
		actor_path_clear(actor_index);
	}
}

boolean actor_move_to_point(long actor_index, real_point3d *destination, long surface_index, long ignore_target_object_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success = TRUE;

	match_assert(THIS_FILE, 951, destination);

	actor->firing_positions.current_position_index = NONE;
	actor_set_dormant(actor_index, FALSE);

	if (actor->control.path.destination_orders.destination_type != _destination_raw_location ||
		actor->control.path.destination_orders.raw.surface_index != surface_index ||
		distance_squared3d(destination, &actor->control.path.destination_orders.raw.point) > 0.1f * 0.1f)
	{
		actor->orders.move.destination.destination_type = _destination_raw_location;
		actor->orders.move.destination.keep_moving = FALSE;
		actor->orders.move.destination.raw.point = *destination;
		actor->orders.move.destination.raw.surface_index = surface_index;
		actor->orders.move.destination.ignore_target_object_index = ignore_target_object_index;
		actor->control.path.destination_orders = actor->orders.move.destination;
		success = actor_path_refresh(actor_index, TRUE, NULL);
	}
	else if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick)
	{
		success = actor_path_refresh(actor_index, FALSE, NULL);
	}

	return success;
}

boolean actor_move_to_move_position(long actor_index, short move_position_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success = TRUE;

	actor->firing_positions.current_position_index = NONE;
	actor_set_dormant(actor_index, FALSE);

	if (actor->control.path.destination_orders.destination_type != _destination_move_position ||
		actor->control.path.destination_orders.move_position_index != move_position_index)
	{
		actor->orders.move.destination.destination_type = _destination_move_position;
		actor->orders.move.destination.keep_moving = FALSE;
		actor->orders.move.destination.move_position_index = move_position_index;
		actor->orders.move.destination.ignore_target_object_index = NONE;
		actor->control.path.destination_orders = actor->orders.move.destination;
		success = actor_path_refresh(actor_index, TRUE, NULL);
	}
	else if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick)
	{
		success = actor_path_refresh(actor_index, FALSE, NULL);
	}

	return success;
}

boolean actor_move_to_firing_position(long actor_index, short firing_position_index, struct path_state *cached_path_state)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success = TRUE;

	actor_set_dormant(actor_index, FALSE);

	if (actor->control.path.destination_orders.destination_type != _destination_firing_position ||
		actor->control.path.destination_orders.firing_position_index != firing_position_index)
	{
		actor->orders.move.destination.destination_type = _destination_firing_position;
		actor->orders.move.destination.keep_moving = FALSE;
		actor->orders.move.destination.firing_position_index = firing_position_index;
		actor->orders.move.destination.ignore_target_object_index = NONE;
		actor->firing_positions.moved_away_from_firing_position = FALSE;
		actor->control.path.destination_orders = actor->orders.move.destination;
		success = actor_path_refresh(actor_index, TRUE, cached_path_state);
	}
	else if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick)
	{
		success = actor_path_refresh(actor_index, FALSE, cached_path_state);
	}

	return success;
}

boolean actor_move_to_prop(long actor_index, long prop_index, real accept_radius)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success = TRUE;

	actor->firing_positions.current_position_index = NONE;
	actor_set_dormant(actor_index, FALSE);

	if (actor->control.path.destination_orders.destination_type != _destination_prop ||
		actor->control.path.destination_orders.prop.prop_index != prop_index ||
		actor->control.path.destination_orders.prop.accept_radius != accept_radius)
	{
		struct prop_datum *prop = prop_get(prop_index);

		actor->orders.move.destination.destination_type = _destination_prop;
		actor->orders.move.destination.keep_moving = FALSE;
		actor->orders.move.destination.prop.prop_index = prop_index;
		actor->orders.move.destination.prop.accept_radius = accept_radius;
		actor->orders.move.destination.ignore_target_object_index = prop->vehicle_index == NONE ? prop->unit_index : prop->vehicle_index;
		actor->control.path.destination_orders = actor->orders.move.destination;
		success = actor_path_refresh(actor_index, TRUE, NULL);
	}
	else if (actor->meta.timeslice && !actor->control.path.refreshed_this_tick)
	{
		success = actor_path_refresh(actor_index, FALSE, NULL);
	}

	return success;
}

boolean actor_move_halt(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success;

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying && actor->control.moving)
	{
		success = actor_move_to_point(actor_index, &actor->input.position.body_position, actor->input.pathfinding_surface_index, NONE);
	}
	else
	{
		actor->firing_positions.current_position_index = NONE;
		if (actor->control.path.destination_orders.destination_type != _destination_halt)
		{
			actor->orders.move.destination.destination_type = _destination_halt;
			actor->control.path.destination_orders = actor->orders.move.destination;
		}
		success = actor_path_refresh(actor_index, TRUE, NULL);
	}

	return success;
}

boolean actor_move_halt_at_firing_position(long actor_index)
{
	struct actor_datum *actor = actor_get(actor_index);
	boolean success;

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		if (actor->firing_positions.current_position_index == NONE)
		{
			success = actor_move_halt(actor_index);
		}
		else
		{
			success = actor_move_to_firing_position(actor_index, actor->firing_positions.current_position_index, NULL);
		}
	}
	else
	{
		if (actor->control.path.destination_orders.destination_type != _destination_halt)
		{
			actor->orders.move.destination.destination_type = _destination_halt;
			actor->control.path.destination_orders = actor->orders.move.destination;
		}
		success = actor_path_refresh(actor_index, TRUE, NULL);
	}

	return success;
}
