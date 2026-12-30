/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_bsp.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "physics/physics_definitions.h"
#include "physics/physics_variables.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/vehicles.h"

/* ---------- constants */

enum
{
	MAXIMUM_THRUSTERS_PER_VEHICLE = 16,
	_collision_test_environment_flags = 0x61
};

enum
{
	_material_effect_vehicle_slip_nonmetallic = 9,
	_material_effect_vehicle_slip_metallic
};

enum
{
	_mass_point_metallic_bit = 0
};

enum
{
	_vehicle_animation_steering = 0,
	_vehicle_animation_roll,
	_vehicle_animation_throttle,
	_vehicle_animation_velocity,
	_vehicle_animation_unused,
	_vehicle_animation_ground_speed
};

#define THIS_FILE "c:\\halo\\SOURCE\\units\\vehicles.c"

/* ---------- prototypes */

static void update_turret_physics(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void compute_airborne_ticks(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static real_vector3d *compute_acceleration(real_vector3d const *current_velocity, real_vector3d const *desired_velocity, real maximum_acceleration, real maximum_deceleration, real_vector3d *acceleration);
static void update_human_tank_physics(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void update_human_jeep_physics(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void slowly_stop_vehicle(long vehicle_index);
static void update_human_boat_physics(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void update_human_plane_physics(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void update_alien_scout_physics(long vehicle_index, real steering, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void update_alien_fighter_physics(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void update_alien_fighter_physics_new(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void update_alien_fighter_physics_old(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);
static void create_pelican_effect(long vehicle_index);
static void create_ghost_effect(long vehicle_index);
static void create_crashing_effects(long vehicle_index, real_vector3d const *old_velocity, struct mass_point_datum *mass_points);
static boolean update_suspension(long vehicle_index);
static void create_slipping_effects(long vehicle_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points);

/* ---------- globals */

boolean debug_objects_vehicle_powered_mass_points;

/* ---------- code */

void vehicles_initialize(void)
{
}

void vehicles_initialize_for_new_map(void)
{
}

void vehicles_dispose_from_old_map(void)
{
}

void vehicles_dispose(void)
{
}

void vehicle_place(
	long vehicle_index,
	struct scenario_vehicle_datum *scenario_vehicle)
{
	unit_place(vehicle_index, &scenario_vehicle->unit);
	object_add_scenario_permutation(vehicle_index, &scenario_vehicle->permutation);
}

void vehicle_delete(
	long vehicle_index)
{
}

boolean vehicle_causes_collision_damage(
	long vehicle_index)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	return TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_causes_collision_damage_bit);
}

boolean vehicle_build_update(
	long vehicle_index,
	void *buffer,
	short *offset,
	short size)
{
	return TRUE;
}

boolean vehicle_parse_update(
	long vehicle_index,
	void *buffer,
	short *offset,
	short size)
{
	return TRUE;
}

void vehicle_hover(
	long vehicle_index,
	boolean hover)
{
	if (vehicle_index != NONE)
	{
		struct vehicle_datum *vehicle = vehicle_get(vehicle_index);

		if (hover)
		{
			object_get_origin(vehicle_index, &vehicle->vehicle.hover_position);
		}
		SET_FLAG(vehicle->vehicle.flags, _vehicle_hovering_bit, hover);
	}
}

static void update_turret_physics(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
}

long vehicle_is_flipped(
	long vehicle_index)
{
	return vehicle_get(vehicle_index)->object.up.k < 0.2f;
}

static void compute_airborne_ticks(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);
	short mass_point_index;

	if (vehicle->vehicle.airborne_ticks < UNSIGNED_CHAR_MAX)
	{
		vehicle->vehicle.airborne_ticks++;
	}

	for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
	{
		struct mass_point_datum *mass_point = &mass_points[mass_point_index];

		if (TEST_FLAG(mass_point->flags, _point_on_ground_bit))
		{
			vehicle->vehicle.airborne_ticks = 0;
			if (vehicle->vehicle.on_ground_ticks < UNSIGNED_CHAR_MAX)
			{
				vehicle->vehicle.on_ground_ticks++;
			}
			return;
		}

		if (TEST_FLAG(mass_point->flags, _point_antigraving_bit))
		{
			vehicle->vehicle.airborne_ticks = 0;
		}
	}

	vehicle->vehicle.on_ground_ticks = 0;
}

real_quaternion *set_real_quaternion(real_quaternion *q, real i, real j, real k, real w);

void vehicle_reset(
	long vehicle_index)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);

	vehicle->vehicle.flags = 0;
	vehicle->vehicle.stop_time = 0;
	vehicle->vehicle.airborne_ticks = 0;
	vehicle->vehicle.upending_type = 0;
	vehicle->vehicle.upending_ticks = 0;
	vehicle->vehicle.on_ground_ticks = 0;
	vehicle->vehicle.speed = 0.0f;
	vehicle->vehicle.slide = 0.0f;
	vehicle->vehicle.turn = 0.0f;
	vehicle->vehicle.wheel = 0.0f;
	vehicle->vehicle.left_tread = 0.0f;
	vehicle->vehicle.right_tread = 0.0f;
	vehicle->vehicle.thrust = 0.0f;
	vehicle->vehicle.hover = 0.0f;
	csmemset(vehicle->vehicle.suspension, 0, sizeof(vehicle->vehicle.suspension));
	set_real_vector3d(&vehicle->vehicle.collision_force, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&vehicle->vehicle.collision_torque, 0.0f, 0.0f, 0.0f);
	vehicle->vehicle.stuck_mass_point_flags = 0;
}

boolean vehicle_new(
	long vehicle_index)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	vehicle_reset(vehicle_index);

	SET_FLAG(vehicle->object.flags, _object_at_rest_bit, vehicle_definition->object.physics.index == NONE);
	if (vehicle_definition->object.physics.index != NONE)
	{
		vehicle->object.position.z += vehicle_definition->object.bounding_radius * 0.5f;
	}

	return TRUE;
}

void vehicle_preprocess_node_orientations(
	long vehicle_index,
	real_orientation *node_orientations)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (vehicle_definition->object.animation_graph.index != NONE)
	{
		struct animation_graph *graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, vehicle_definition->object.animation_graph.index);

		if (graph->vehicle_animations.count)
		{
			struct animation_graph_vehicle_animations *vehicle_animations = TAG_BLOCK_GET_ELEMENT(&graph->vehicle_animations, 0, struct animation_graph_vehicle_animations);

			if (vehicle_animations)
			{
				short suspension_index;

				if (vehicle_animations->animations.count > _vehicle_animation_steering)
				{
					short animation_index = ((short *)vehicle_animations->animations.address)[_vehicle_animation_steering];

					if (animation_index != NONE)
					{
						aiming_screen_apply(TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation), &vehicle_animations->steering_screen_bounds, vehicle->vehicle.turn, 0.0f, node_orientations);
					}
				}

				if (vehicle_animations->animations.count > _vehicle_animation_roll)
				{
					short animation_index = ((short *)vehicle_animations->animations.address)[_vehicle_animation_roll];

					if (animation_index != NONE)
					{
						struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation);
						real roll = triple_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle->object.translational_velocity);
						real frame = (roll / vehicle_definition->vehicle.maximum_forward_speed + 1.0f) * 0.5f;

						frame = PIN(frame, 0.0f, 1.0f);
						overlay_animation_apply_continuous(animation, (animation->frame_count - 1) * frame, node_orientations);
					}
				}

				if (vehicle_animations->animations.count > _vehicle_animation_throttle)
				{
					short animation_index = ((short *)vehicle_animations->animations.address)[_vehicle_animation_throttle];

					if (animation_index != NONE)
					{
						struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation);
						real frame = vehicle->vehicle.speed < 0.0f ?
							0.5f - vehicle->vehicle.speed / vehicle_definition->vehicle.maximum_reverse_speed * 0.5f :
							(vehicle->vehicle.speed / vehicle_definition->vehicle.maximum_forward_speed + 1.0f) * 0.5f;

						overlay_animation_apply_continuous(animation, (animation->frame_count - 1) * frame, node_orientations);
					}
				}

				if (vehicle_animations->animations.count > _vehicle_animation_velocity)
				{
					short animation_index = ((short *)vehicle_animations->animations.address)[_vehicle_animation_velocity];

					if (animation_index != NONE)
					{
						struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation);
						real velocity = dot_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity);
						real frame = PIN(velocity, 0.0f, 1.0f) / (real)fabs(vehicle_definition->vehicle.maximum_forward_speed);

						frame = PIN(frame, 0.0f, 1.0f);
						overlay_animation_apply_continuous(animation, (animation->frame_count - 1) * frame, node_orientations);
					}
				}

				if (vehicle_animations->animations.count > _vehicle_animation_unused)
				{
					short animation_index = ((short *)vehicle_animations->animations.address)[_vehicle_animation_unused];

					if (animation_index != NONE)
					{
						struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation);
					}
				}

				if (vehicle_animations->animations.count > _vehicle_animation_ground_speed)
				{
					short animation_index = ((short *)vehicle_animations->animations.address)[_vehicle_animation_ground_speed];

					if (animation_index != NONE)
					{
						struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation);
						real frame = vehicle_definition->vehicle.wheel_circumference > 0.0f ? vehicle->vehicle.wheel / vehicle_definition->vehicle.wheel_circumference : 0.0f;

						overlay_animation_apply_continuous(animation, animation->frame_count * frame, node_orientations);
					}
				}

				for (suspension_index = 0; suspension_index < vehicle_animations->suspension_animations.count; suspension_index++)
				{
					struct animation_graph_vehicle_suspension_animation *suspension = TAG_BLOCK_GET_ELEMENT(&vehicle_animations->suspension_animations, suspension_index, struct animation_graph_vehicle_suspension_animation);

					if (suspension->animation_index != NONE)
					{
						struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, suspension->animation_index, struct animation);
						real frame = dequantize_byte_to_real(0.0f, 1.0f, vehicle->vehicle.suspension[suspension_index]);

						overlay_animation_apply_continuous(animation, (animation->frame_count - 1) * frame, node_orientations);
					}
				}
			}
		}
	}
}

void vehicle_accelerate(
	long vehicle_index,
	real_vector3d const *acceleration)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (vehicle_definition->object.physics.index != NONE)
	{
		struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);
		real_vector3d axis;
		real magnitude;

		add_vectors3d(&vehicle->object.translational_velocity, acceleration, &vehicle->object.translational_velocity);
		cross_product3d(global_up3d, acceleration, &axis);
		if ((magnitude = normalize3d(&axis)) > 0.0f)
		{
			scale_vector3d(&axis, magnitude * _pi, &axis);
			add_vectors3d(&axis, &vehicle->object.angular_velocity, &vehicle->object.angular_velocity);
		}

		SET_FLAG(vehicle->object.flags, _object_at_rest_bit, FALSE);
	}
}

void vehicle_render_debug(
	long vehicle_index)
{
#ifdef DEBUG
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (vehicle_definition->object.physics.index != NONE)
	{
		struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);

		if (debug_objects_vehicle_powered_mass_points)
		{
			short mass_point_index;

			for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
			{
			}
		}
	}
#endif
}

long vehicle_find_pathfinding_surface_index(
	long vehicle_index,
	real_point3d *pathfinding_point)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	long surface_index = NONE;

	object_get_origin(vehicle_index, pathfinding_point);

	switch (vehicle_definition->vehicle.type)
	{
	case _vehicle_type_human_tank:
	case _vehicle_type_human_jeep:
	case _vehicle_type_alien_scout:
	case _vehicle_type_turret:
		{
			struct collision_bsp const *collision_bsp = global_collision_bsp_get();
			struct collision_bsp_test_vector_result result;
			real_point3d collision_origin;
			real_vector3d collision_vector;

			object_get_origin(vehicle_index, &collision_origin);
			point_from_line3d(&collision_origin, global_up3d, 0.4f, &collision_origin);
			scale_vector3d(global_down3d, 2.0f, &collision_vector);

			if (collision_bsp_test_vector(FLAG(_collision_bsp_test_front_facing_surfaces_bit), collision_bsp, 0, NULL, &collision_origin, &collision_vector, FLT_MAX, &result))
			{
				surface_index = result.surface_index;
				point_from_line3d(&collision_origin, &collision_vector, result.t, pathfinding_point);
			}
		}
		break;
	}

	return surface_index;
}

static real_vector3d *compute_acceleration(
	real_vector3d const *current_velocity,
	real_vector3d const *desired_velocity,
	real maximum_acceleration,
	real maximum_deceleration,
	real_vector3d *acceleration)
{
	real dot;

	subtract_vectors3d(desired_velocity, current_velocity, acceleration);
	acceleration->k += global_gravity;

	dot = dot_product3d(acceleration, desired_velocity);
	if (dot > _real_epsilon)
	{
		real fraction = dot * dot / magnitude_squared3d(acceleration) / magnitude_squared3d(desired_velocity);

		maximum_acceleration = (maximum_acceleration - maximum_deceleration) * fraction + maximum_deceleration;
	}
	else
	{
		maximum_acceleration = maximum_deceleration;
	}

	limit3d(acceleration, maximum_acceleration);

	return acceleration;
}

static void update_human_tank_physics(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);
	real left_tread_speed = vehicle->vehicle.speed - vehicle->vehicle.turn;
	real right_tread_speed = vehicle->vehicle.speed + vehicle->vehicle.turn;

	vehicle->vehicle.left_tread += left_tread_speed;
	vehicle->vehicle.left_tread = (real)fmod(vehicle->vehicle.left_tread, vehicle_definition->vehicle.wheel_circumference);
	if (vehicle->vehicle.left_tread < 0.0f)
	{
		vehicle->vehicle.left_tread += vehicle_definition->vehicle.wheel_circumference;
	}

	vehicle->vehicle.right_tread += right_tread_speed;
	vehicle->vehicle.right_tread = (real)fmod(vehicle->vehicle.right_tread, vehicle_definition->vehicle.wheel_circumference);
	if (vehicle->vehicle.right_tread < 0.0f)
	{
		vehicle->vehicle.right_tread += vehicle_definition->vehicle.wheel_circumference;
	}

	if (physics->powered_mass_points.count == 2)
	{
		powered_mass_points[0].ground_friction_velocity = left_tread_speed;
		set_real_quaternion(&powered_mass_points[0].rotation, 0.0f, 0.0f, 0.0f, 1.0f);
		powered_mass_points[1].ground_friction_velocity = right_tread_speed;
		set_real_quaternion(&powered_mass_points[1].rotation, 0.0f, 0.0f, 0.0f, 1.0f);

		physics_update(vehicle_index, powered_mass_points, mass_points, NULL, NULL);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static void update_human_jeep_physics(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);

	vehicle->vehicle.wheel += vehicle->vehicle.speed;
	vehicle->vehicle.wheel = (real)fmod(vehicle->vehicle.wheel, vehicle_definition->vehicle.wheel_circumference);
	if (vehicle->vehicle.wheel < 0.0f)
	{
		vehicle->vehicle.wheel += vehicle_definition->vehicle.wheel_circumference;
	}

	if (physics->powered_mass_points.count == 2)
	{
		real half_angle = 0.5f * vehicle->vehicle.turn;
		real cosine_half_angle = cosine(half_angle);
		real sine_half_angle = sine(half_angle);

		powered_mass_points[0].ground_friction_velocity = vehicle->vehicle.speed;
		set_real_quaternion(&powered_mass_points[0].rotation, 0.0f, 0.0f, sine_half_angle, cosine_half_angle);
		powered_mass_points[1].ground_friction_velocity = vehicle->vehicle.speed;
		set_real_quaternion(&powered_mass_points[1].rotation, 0.0f, 0.0f, -sine_half_angle, cosine_half_angle);

		physics_update(vehicle_index, powered_mass_points, mass_points, NULL, NULL);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static void slowly_stop_vehicle(
	long vehicle_index)
{
	real const slowdown_factor = 0.835f;
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;

	vehicle->vehicle.stop_time -= 1;
	scale_vector3d(&vehicle->object.translational_velocity, slowdown_factor, &vehicle->object.translational_velocity);
	scale_vector3d(&vehicle->object.angular_velocity, slowdown_factor, &vehicle->object.angular_velocity);
	add_vectors3d((real_vector3d *)&vehicle->object.position, &vehicle->object.translational_velocity, (real_vector3d *)&position);

	{
		real_vector3d axis = vehicle->object.angular_velocity;
		real angle = normalize3d(&axis);

		if (angle != 0.0f)
		{
			real_matrix4x3 rotation;

			matrix4x3_rotation_from_axis_and_angle(&rotation, &axis, sine(angle), cosine(angle));
			matrix4x3_transform_vector(&rotation, &vehicle->object.forward, &forward);
			matrix4x3_transform_vector(&rotation, &vehicle->object.up, &up);
		}
		else
		{
			forward = vehicle->object.forward;
			up = vehicle->object.up;
		}
	}

	if (vehicle->vehicle.stop_time == 0)
	{
		vehicle->object.translational_velocity = *global_zero_vector3d;
		vehicle->object.angular_velocity = *global_zero_vector3d;
	}

	object_set_position(vehicle_index, &position, &forward, &up);
}

static void update_human_boat_physics(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);

	if (physics->powered_mass_points.count == 3)
	{
		real const fast_speed = 0.4f;
		real speed = fabs(magnitude3d(&vehicle->object.translational_velocity) / fast_speed);
		real half_angle = 0.5f * vehicle->vehicle.turn;
		real_vector3d magic_force;
		real_vector3d magic_torque;

		if (speed > 1.0f)
		{
			speed = 1.0f;
		}
		half_angle = (1.0f - speed) * half_angle;

		powered_mass_points[0].water_friction_velocity = vehicle->vehicle.speed;
		powered_mass_points[0].water_lift_ratio = 0.003f;
		set_real_quaternion(&powered_mass_points[0].rotation, 0.0f, 0.0f, sine(half_angle), cosine(half_angle));
		powered_mass_points[1].water_lift_ratio = 0.003f;
		set_real_quaternion(&powered_mass_points[1].rotation, 0.0f, 0.0f, 0.0f, 1.0f);
		powered_mass_points[2].water_lift_ratio = 0.005f;
		set_real_quaternion(&powered_mass_points[2].rotation, 0.0f, 0.0f, 0.0f, 1.0f);

		set_real_vector3d(&magic_force, 0.0f, 0.0f, 0.0f);

		{
			real_vector3d desired_up;

			point_from_line3d((real_point3d const *)global_up3d, &vehicle->object.forward, (-vehicle->object.forward.k), (real_point3d *)&desired_up);
			if (normalize3d(&desired_up) != 0.0f)
			{
				real const scale = 2.0f * _pi;
				real const max_alpha = 4.0f * _pi / (TICKS_PER_SECOND * TICKS_PER_SECOND);
				real_vector3d left;
				real_vector3d forward_cross_velocity;
				real roll;
				real theta;
				real omega;
				real desired_omega;
				real alpha;
				real torque;

				cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);
				roll = dot_product3d(cross_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity, &forward_cross_velocity), global_up3d) * scale;
				rotate_vector_about_axis(&desired_up, &vehicle->object.forward, sine(roll), cosine(roll));
				theta = angle_between_vectors3d(&desired_up, &vehicle->object.up);
				if (dot_product3d(&desired_up, &left) > 0.0f)
				{
					theta = -theta;
				}

				omega = dot_product3d(&vehicle->object.angular_velocity, &vehicle->object.forward);
				desired_omega = SGN(theta) * square_root(2.0f * max_alpha * fabs(theta));
				alpha = PIN(desired_omega - omega, -max_alpha, max_alpha);
				torque = physics->xx_moment * alpha;
				scale_vector3d(&vehicle->object.forward, torque, &magic_torque);
			}
			else
			{
				set_real_vector3d(&magic_torque, 0.0f, 0.0f, 0.0f);
			}
		}

		physics_update(vehicle_index, powered_mass_points, mass_points, &magic_force, &magic_torque);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static void update_alien_fighter_physics_new(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);

	if (physics->powered_mass_points.count == 2)
	{
		real_vector3d magic_force;
		real_vector3d magic_torque;

		{
			real_vector3d desired_velocity;
			real_vector3d acceleration;
			real throttle;

			scale_vector3d(&vehicle->object.forward, vehicle->vehicle.speed, &desired_velocity);
			throttle = vehicle->vehicle.speed > 0.0f ?
				vehicle->vehicle.speed / vehicle_definition->vehicle.maximum_forward_speed :
				-(vehicle->vehicle.speed / vehicle_definition->vehicle.maximum_reverse_speed);

			compute_acceleration(&vehicle->object.translational_velocity, &desired_velocity, throttle * vehicle_definition->vehicle.speed_acceleration, throttle * vehicle_definition->vehicle.speed_deceleration, &acceleration);
			scale_vector3d(&acceleration, physics->mass, &magic_force);
			scale_vector3d(&magic_force, vehicle->unit.seat_power[_powered_seat_driver], &magic_force);
		}

		{
			real_matrix3x3 current_rotation;
			real_matrix3x3 desired_rotation;
			real_matrix3x3 rotation;
			real_quaternion rotation_quaternion;
			real angle;
			real_vector3d axis;
			real_vector3d desired_angular_velocity;
			real_vector3d angular_acceleration;
			real yaw;

			matrix3x3_from_forward_and_up(&current_rotation, &vehicle->object.forward, &vehicle->object.up);
			desired_rotation.forward = vehicle->unit.desired_facing_vector;
			point_from_line3d((real_point3d const *)global_up3d, &desired_rotation.forward, -desired_rotation.forward.k, (real_point3d *)&desired_rotation.up);
			if (normalize3d(&desired_rotation.up) == 0.0f)
			{
				desired_rotation.up = *global_forward3d;
			}

			if (!unit_driven_by_ai(vehicle_index))
			{
				pitch_vectors(&desired_rotation.forward, &desired_rotation.up, sine(vehicle_definition->vehicle.fixed_gun_pitch), cosine(vehicle_definition->vehicle.fixed_gun_pitch));
			}

			yaw = cross_product2d((real_vector2d const *)&desired_rotation.forward, (real_vector2d const *)&vehicle->object.translational_velocity) / vehicle_definition->vehicle.maximum_forward_speed * vehicle_definition->vehicle.turn.maximum_position;
			yaw_vectors(&desired_rotation.up, &desired_rotation.forward, sine(yaw), cosine(yaw));
			cross_product3d(&desired_rotation.up, &desired_rotation.forward, &desired_rotation.left);

			matrix3x3_transpose(&current_rotation, &current_rotation);
			matrix3x3_multiply(&desired_rotation, &current_rotation, &rotation);
			matrix3x3_rotation_to_quaternion(&rotation, &rotation_quaternion);
			quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);
			angle = -angle;
			scale_vector3d(&axis, angle * vehicle_definition->vehicle.turn_rate / _pi, &desired_angular_velocity);

			subtract_vectors3d(&desired_angular_velocity, &vehicle->object.angular_velocity, &angular_acceleration);
			scale_vector3d(&angular_acceleration, (physics->xx_moment + physics->yy_moment + physics->zz_moment) * (1.0f / 3.0f), &magic_torque);
			scale_vector3d(&magic_torque, vehicle->unit.seat_power[_powered_seat_driver], &magic_torque);
		}

		{
			real const thrust_decay_scale = 0.05f;
			real const thrust_increase_scale = 0.2f;
			real const minimum_thrust_decay = 0.005f;
			real const minimum_thrust_increase = 0.01f;
			real const maximum_thrust_increase = 0.05f;
			real desired_thrust = magnitude3d(&vehicle->object.angular_velocity) / vehicle_definition->vehicle.turn_rate;
			real thrust_delta;

			if (desired_thrust > vehicle->vehicle.thrust)
			{
				thrust_delta = PIN(SQR(1.0f - vehicle->vehicle.thrust) * thrust_increase_scale, minimum_thrust_increase, maximum_thrust_increase);
				thrust_delta = MIN(desired_thrust - vehicle->vehicle.thrust, thrust_delta);
			}
			else
			{
				thrust_delta = -MAX(SQR(vehicle->vehicle.thrust) * thrust_decay_scale, minimum_thrust_decay);
				thrust_delta = MAX(desired_thrust - vehicle->vehicle.thrust, thrust_delta);
			}
			vehicle->vehicle.thrust += thrust_delta;
		}

		powered_mass_points[0].antigrav_fraction = vehicle->unit.seat_power[_powered_seat_driver];
		powered_mass_points[0].rotation = *global_identity_quaternion;
		powered_mass_points[1].antigrav_fraction = vehicle->unit.seat_power[_powered_seat_driver];
		powered_mass_points[1].rotation = *global_identity_quaternion;

		physics_update(vehicle_index, powered_mass_points, mass_points, &magic_force, &magic_torque);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static void update_alien_fighter_physics_old(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);

	if (physics->powered_mass_points.count == 2)
	{
		real_vector3d desired_forward;
		real_vector3d desired_up;
		real_vector3d magic_force;
		real_vector3d magic_torque;

		desired_forward = vehicle->unit.desired_facing_vector;
		desired_up = *global_up3d;
		set_real_vector3d(&desired_up, -desired_forward.i * desired_forward.k, -desired_forward.j * desired_forward.k, 1.0f - desired_forward.k * desired_forward.k);
		if (normalize3d(&desired_up) == 0.0f)
		{
			set_real_vector3d(&desired_up, 1.0f, 0.0f, 0.0f);
		}

		{
			real vehicle_speed = dot_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity);
			real forward_force = (vehicle->vehicle.speed - vehicle_speed) * physics->mass * 0.05f;
			real upward_force = (real)fabs(vehicle_speed / vehicle_definition->vehicle.maximum_forward_speed) * physics->mass * global_gravity * 1.05f;

			set_real_vector2d((real_vector2d *)&magic_force, forward_force * vehicle->object.forward.i + upward_force * vehicle->object.up.i, forward_force * vehicle->object.forward.j + upward_force * vehicle->object.up.j);
			magic_force.k = forward_force * vehicle->object.forward.k + upward_force * vehicle->object.up.k;
		}

		{
			real_matrix4x3 current_matrix;
			real_matrix4x3 desired_matrix;
			real_matrix4x3 rotation_matrix;
			real_vector2d forward2d;
			real_vector2d velocity2d;
			real yaw;
			real_quaternion rotation_quaternion;
			real_vector3d axis;
			real angle;
			real_vector3d desired_angular_velocity;
			real torque;

			forward2d.i = desired_forward.i;
			forward2d.j = desired_forward.j;
			velocity2d = *(real_vector2d const *)&vehicle->object.translational_velocity;
			yaw = cross_product2d(&forward2d, &velocity2d) * (0.5f * _pi) / (real)fabs(vehicle_definition->vehicle.maximum_forward_speed);
			yaw_vectors(&desired_up, &desired_forward, sine(yaw), cosine(yaw));

			matrix4x3_rotation_from_vectors(&current_matrix, &vehicle->object.forward, &vehicle->object.up);
			matrix4x3_rotation_from_vectors(&desired_matrix, &desired_forward, &desired_up);
			matrix4x3_inverse(&desired_matrix, &desired_matrix);
			matrix4x3_multiply(&current_matrix, &desired_matrix, &rotation_matrix);
			matrix4x3_rotation_to_quaternion(&rotation_matrix, &rotation_quaternion);
			quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);

			scale_vector3d(&axis, angle * (4.0f * SECONDS_PER_TICK), &desired_angular_velocity);

			torque = physics->radius * physics->radius * physics->mass * 0.05f;
			magic_torque.i = (desired_angular_velocity.i - vehicle->object.angular_velocity.i) * torque;
			magic_torque.j = (desired_angular_velocity.j - vehicle->object.angular_velocity.j) * torque;
			magic_torque.k = (desired_angular_velocity.k - vehicle->object.angular_velocity.k) * torque;
		}

		powered_mass_points[0].antigrav_fraction = vehicle->unit.seat_power[_powered_seat_driver];
		set_real_quaternion(&powered_mass_points[0].rotation, 0.0f, 0.0f, 0.0f, 1.0f);
		powered_mass_points[1].antigrav_fraction = vehicle->unit.seat_power[_powered_seat_driver];
		set_real_quaternion(&powered_mass_points[1].rotation, 0.0f, 0.0f, 0.0f, 1.0f);

		scale_vector3d(&magic_force, vehicle->unit.seat_power[_powered_seat_driver], &magic_force);
		scale_vector3d(&magic_torque, vehicle->unit.seat_power[_powered_seat_driver], &magic_torque);

		physics_update(vehicle_index, powered_mass_points, mass_points, &magic_force, &magic_torque);
	}
	else
	{
		physics_update(vehicle_index, NULL, mass_points, NULL, NULL);
	}
}

static void create_pelican_effect(
	long vehicle_index)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (vehicle_definition->vehicle.effect.index != NONE)
	{
		struct object_marker thrusters[MAXIMUM_THRUSTERS_PER_VEHICLE];
		short hover_count = object_get_marker_by_name(vehicle_index, "hover thrusters", thrusters, MAXIMUM_THRUSTERS_PER_VEHICLE - 1);
		short jet_count = object_get_marker_by_name(vehicle_index, "jet thrusters", &thrusters[hover_count], MAXIMUM_THRUSTERS_PER_VEHICLE - hover_count);
		short thruster_index;

		for (thruster_index = 0; thruster_index < hover_count + jet_count; thruster_index++)
		{
			struct object_marker *thruster = &thrusters[thruster_index];
			real_vector3d direction;
			real_vector3d vector;
			struct collision_result collision;
			real power;

			seed_random_vector_in_cone3d(get_global_local_random_seed_address(), &thruster->matrix.forward, 0.0f, _pi / 12.0f, &direction);
			power = thruster_index < hover_count ? vehicle->vehicle.hover : vehicle->vehicle.thrust;
			scale_vector3d(&direction, power * 6.0f + 2.0f, &vector);

			if (collision_test_vector(_collision_test_environment_flags, &thruster->matrix.position, &vector, vehicle_index, &collision))
			{
				char const *fake_marker_names[3];
				real_point3d fake_marker_points[3];
				real_vector3d fake_marker_forwards[3];

				fake_marker_names[0] = "incident";
				fake_marker_points[0] = collision.point;
				negate_vector3d(&direction, &fake_marker_forwards[0]);

				fake_marker_names[1] = "normal";
				fake_marker_points[1] = collision.point;
				fake_marker_forwards[1] = collision.plane.n;

				fake_marker_names[2] = "reflected";
				fake_marker_points[2] = collision.point;
				reflect_vector3d(&direction, &collision.plane.n, &fake_marker_forwards[2]);

				effect_new_unattached_from_markers(vehicle_definition->vehicle.effect.index, NONE, NULL, NUMBEROF(fake_marker_names), fake_marker_names, fake_marker_points, fake_marker_forwards, 1.0f - collision.t, 1.0f - collision.t, NULL, NULL, TRUE);
			}
		}
	}
}

static void create_ghost_effect(
	long vehicle_index)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (vehicle_definition->vehicle.effect.index != NONE && vehicle->unit.seat_power[_powered_seat_driver] > 0.0f)
	{
		struct object_marker thrusters[MAXIMUM_THRUSTERS_PER_VEHICLE];
		short hover_count = object_get_marker_by_name(vehicle_index, "hover thrusters", thrusters, MAXIMUM_THRUSTERS_PER_VEHICLE - 1);
		short jet_count = 0;
		short thruster_index;

		for (thruster_index = 0; thruster_index < hover_count + jet_count; thruster_index++)
		{
			struct object_marker *thruster = &thrusters[thruster_index];
			real_vector3d direction;
			real_vector3d vector;
			struct collision_result collision;

			seed_random_vector_in_cone3d(get_global_local_random_seed_address(), &thruster->matrix.forward, 0.0f, 15.0f, &direction);
			scale_vector3d(&direction, 1.0f, &vector);

			if (collision_test_vector(_collision_test_environment_flags, &thruster->matrix.position, &vector, vehicle_index, &collision))
			{
				real down = -thruster->matrix.forward.k;
				real effect_intensity = PIN(down * (1.0f - collision.t) * vehicle->unit.seat_power[_powered_seat_driver], 0.0f, 1.0f);

				if (effect_intensity > 0.0f)
				{
					real_point3d midpoint;
					char const *fake_marker_names[4];
					real_point3d fake_marker_points[4];
					real_vector3d fake_marker_forwards[4];

					midpoint.x = (collision.point.x + thruster->matrix.position.x) * 0.5f;
					midpoint.y = (collision.point.y + thruster->matrix.position.y) * 0.5f;
					midpoint.z = (collision.point.z + thruster->matrix.position.z) * 0.5f;

					fake_marker_names[0] = "incident";
					fake_marker_points[0] = collision.point;
					negate_vector3d(&direction, &fake_marker_forwards[0]);

					fake_marker_names[1] = "normal";
					fake_marker_points[1] = collision.point;
					fake_marker_forwards[1] = collision.plane.n;

					fake_marker_names[2] = "reflected";
					fake_marker_points[2] = collision.point;
					reflect_vector3d(&direction, &collision.plane.n, &fake_marker_forwards[2]);

					fake_marker_names[3] = "midpoint";
					fake_marker_points[3] = midpoint;
					reflect_vector3d(&direction, &collision.plane.n, &fake_marker_forwards[3]);

					effect_new_unattached_from_markers(vehicle_definition->vehicle.effect.index, NONE, NULL, NUMBEROF(fake_marker_names), fake_marker_names, fake_marker_points, fake_marker_forwards, effect_intensity, effect_intensity, NULL, NULL, TRUE);
				}
			}
		}
	}
}

static void create_crashing_effects(
	long vehicle_index,
	real_vector3d const *old_velocity,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);
	struct game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, struct game_globals_falling_damage);

	if (falling_damage->vehicle_hit_environment_damage_effect.index != NONE || vehicle_definition->vehicle.crash_sound.index != NONE)
	{
		real const minimum_velocity = 0.02f;
		real const maximum_velocity = 0.042f;
		real_vector3d acceleration;
		real acceleration_magnitude;

		subtract_vectors3d(&vehicle->object.translational_velocity, old_velocity, &acceleration);
		acceleration_magnitude = magnitude3d(&acceleration);
		if (acceleration_magnitude > minimum_velocity)
		{
			boolean on_ground = FALSE;
			short mass_point_index;

			for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
			{
				struct mass_point_definition *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, struct mass_point_definition);
				struct mass_point_datum *mass_point = &mass_points[mass_point_index];

				if (TEST_FLAG(mass_point->flags, _point_on_ground_bit))
				{
					on_ground = TRUE;
					break;
				}
			}

			if (on_ground)
			{
				real effect_scale = (acceleration_magnitude - minimum_velocity) / (maximum_velocity - minimum_velocity);

				if (falling_damage->vehicle_hit_environment_damage_effect.index != NONE)
				{
					struct damage_data damage_data;

					damage_data_new(&damage_data, falling_damage->vehicle_hit_environment_damage_effect.index);
					damage_data.scale = PIN(effect_scale, 0.0f, 1.0f);
					damage_data.origin = vehicle->object.bounding_sphere_center;
					damage_data.direction = acceleration;
					object_cause_damage(&damage_data, vehicle_index, NONE, NONE, NONE, NULL);
				}

				if (vehicle_definition->vehicle.crash_sound.index != NONE)
				{
					object_impulse_sound_new(vehicle_index, vehicle_definition->vehicle.crash_sound.index, NONE, global_origin3d, global_forward3d, PIN(effect_scale, 0.0f, 1.0f));
				}
			}
		}
	}
}

static boolean update_suspension(
	long vehicle_index)
{
	boolean played_sound = FALSE;
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);

	if (vehicle_definition->object.animation_graph.index != NONE)
	{
		struct animation_graph *graph = (struct animation_graph *)tag_get('antr', vehicle_definition->object.animation_graph.index);

		if (graph->vehicle_animations.count)
		{
			struct animation_graph_vehicle_animations *vehicle_animations = TAG_BLOCK_GET_ELEMENT(&graph->vehicle_animations, 0, struct animation_graph_vehicle_animations);

			if (vehicle_animations)
			{
				struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);
				real_matrix4x3 world_matrix;
				real max_compression_change = 0.0f;
				short suspension_index;

				matrix4x3_from_point_and_vectors(&world_matrix, &vehicle->object.position, &vehicle->object.forward, &vehicle->object.up);

				for (suspension_index = 0; suspension_index < vehicle_animations->suspension_animations.count; suspension_index++)
				{
					struct animation_graph_vehicle_suspension_animation *suspension = TAG_BLOCK_GET_ELEMENT(&vehicle_animations->suspension_animations, suspension_index, struct animation_graph_vehicle_suspension_animation);

					if (suspension->mass_point_index >= 0 && suspension->mass_point_index < physics->mass_points.count && suspension->animation_index != NONE)
					{
						struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, suspension->animation_index, struct animation);
						struct mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, suspension->mass_point_index, struct mass_point_definition);
						real previous_compression;
						real compression_amount;
						real_point3d position;
						real_vector3d up;
						real_point3d start_position;
						real_vector3d collision_vector;
						struct collision_result collision;
						real offset;
						real extension;

						previous_compression = vehicle->vehicle.suspension[suspension_index] == UNSIGNED_CHAR_MAX ? 1.0f : vehicle->vehicle.suspension[suspension_index] / (real)UNSIGNED_CHAR_MAX;
						matrix4x3_transform_point(&world_matrix, &mass_point->position, &position);
						matrix4x3_transform_normal(&world_matrix, &mass_point->up, &up);

						extension = suspension->full_extension_ground_depth - suspension->full_compression_ground_depth;
						offset = suspension->full_compression_ground_depth - physics->center_of_mass.z;
						point_from_line3d(&position, &up, (offset - extension), &start_position);
						scale_vector3d(&up, 2.0f * extension, &collision_vector);
						collision_test_vector(_collision_test_for_vehicles_flags, &start_position, &collision_vector, vehicle_index, &collision);

						compression_amount = 2.0f * (1.0f - collision.t);
						compression_amount = PIN(compression_amount, 0.0f, 1.0f);
						max_compression_change = MAX(compression_amount - previous_compression, max_compression_change);
						compression_amount = 0.5f * (compression_amount + previous_compression);
						vehicle->vehicle.suspension[suspension_index] = quantize_real_to_byte_lower_bound(0.0f, 1.0f, compression_amount);
					}
				}

				{
					real const minimum_sound_compression = 0.3f;
					real const maximum_sound_compression = 0.9f;

					if (vehicle_definition->vehicle.suspension_sound.index != NONE && max_compression_change > minimum_sound_compression)
					{
						real scale = (max_compression_change - minimum_sound_compression) / (maximum_sound_compression - minimum_sound_compression);

						object_impulse_sound_new(vehicle_index, vehicle_definition->vehicle.suspension_sound.index, NONE, global_origin3d, global_forward3d, PIN(scale, 0.0f, 1.0f));
						played_sound = TRUE;
					}
				}
			}
		}
	}

	return played_sound;
}

static void create_slipping_effects(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	short mass_point_index;
	real const min_velocity = 0.03f;
	real const max_velocity = 0.25f;
	real const forward_scale = 0.8660254f;
	real const up_amount = 0.5f;
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);

	if (vehicle_definition->vehicle.material_effects.index != NONE)
	{
		for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
		{
			struct mass_point_datum *mass_point = &mass_points[mass_point_index];
			struct mass_point_definition *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, struct mass_point_definition);

			if (TEST_FLAG(mass_point->flags, _point_on_ground_bit))
			{
				real velocity_magnitude = magnitude3d(&mass_point->velocity_relative_to_ground);

				if (velocity_magnitude > min_velocity)
				{
					real const ground_offset = 0.003f;
					real scale = (velocity_magnitude - min_velocity) / (max_velocity - min_velocity);
					real_point3d position;
					real_vector3d direction;

					point_from_line3d(&mass_point->position, &mass_point->ground_plane.n, mass_point->ground_depth - mass_point_definition->radius + ground_offset, &position);
					scale_vector3d(&mass_point->velocity_relative_to_ground, forward_scale / velocity_magnitude, &direction);
					point_from_line3d((real_point3d *)&direction, &mass_point->ground_plane.n, up_amount, (real_point3d *)&direction);

					material_effect_new(
						vehicle_definition->vehicle.material_effects.index,
						TEST_FLAG(mass_point_definition->flags, _mass_point_metallic_bit) ? _material_effect_vehicle_slip_metallic : _material_effect_vehicle_slip_nonmetallic,
						mass_point->ground_material_type,
						&position,
						&direction,
						&vehicle->object.location,
						PIN(scale, 0.0f, 1.0f));
				}
			}
		}
	}
}

void vehicle_export_function_values(
	long vehicle_index)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	real maximum_speed_forward = (real)fabs(vehicle_definition->vehicle.maximum_forward_speed);
	real maximum_speed_reverse = (real)fabs(vehicle_definition->vehicle.maximum_reverse_speed);
	real maximum_speed = MAX(maximum_speed_forward, maximum_speed_reverse);
	real maximum_slide_left = (real)fabs(vehicle_definition->vehicle.slide.maximum_forward_speed);
	real maximum_slide_right = (real)fabs(vehicle_definition->vehicle.slide.maximum_reverse_speed);
	real maximum_slide = MAX(maximum_slide_left, maximum_slide_right);
	real maximum_turn_left = (real)fabs(vehicle_definition->vehicle.turn.maximum_position);
	real maximum_turn_right = (real)fabs(vehicle_definition->vehicle.turn.minimum_position);
	real maximum_turn = MAX(maximum_turn_left, maximum_turn_right);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		if (vehicle_definition->vehicle.function_modes[function_index] != _vehicle_function_none)
		{
			real value = 0.0f;

			switch (vehicle_definition->vehicle.function_modes[function_index])
			{
			case _vehicle_function_speed_absolute:
				value = (real)fabs(vehicle->vehicle.speed) / maximum_speed;
				break;

			case _vehicle_function_speed_forward:
				value = FLOOR(vehicle->vehicle.speed, 0.0f) / maximum_speed_forward;
				break;

			case _vehicle_function_speed_backward:
				value = (real)fabs(MIN(vehicle->vehicle.speed, 0.0f)) / maximum_speed_reverse;
				break;

			case _vehicle_function_slide_absolute:
				value = (real)fabs(vehicle->vehicle.slide) / maximum_slide;
				break;

			case _vehicle_function_slide_left:
				value = (real)fabs(vehicle->vehicle.slide) / maximum_slide_left;
				break;

			case _vehicle_function_slide_right:
				value = (real)fabs(vehicle->vehicle.slide) / maximum_slide_right;
				break;

			case _vehicle_function_speed_slide_maximum:
				value = MAX(fabs(vehicle->vehicle.speed) / maximum_speed, fabs(vehicle->vehicle.slide) / maximum_slide);
				break;

			case _vehicle_function_turn_absolute:
				value = (real)fabs(vehicle->vehicle.turn) / maximum_turn;
				break;

			case _vehicle_function_turn_left:
				value = (real)fabs(vehicle->vehicle.turn) / maximum_turn_left;
				break;

			case _vehicle_function_turn_right:
				value = (real)fabs(vehicle->vehicle.turn) / maximum_turn_right;
				break;

			case _vehicle_function_crouch:
				value = TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_crouch_bit) ? 1.0f : 0.0f;
				break;

			case _vehicle_function_jump:
				value = TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit) ? 1.0f : 0.0f;
				break;

			case _vehicle_function_velocity_air:
				value = magnitude3d(&vehicle->object.translational_velocity) / maximum_speed;
				break;

			case _vehicle_function_velocity_water:
				value = vehicle->object.flags & (FLAG(_object_on_media_bit) | FLAG(_object_partially_under_media_bit) | FLAG(_object_wholly_under_media_bit)) ?
					magnitude3d(&vehicle->object.translational_velocity) / maximum_speed : 0.0f;
				break;

			case _vehicle_function_velocity_ground:
				value = TEST_FLAG(vehicle->object.flags, _object_on_ground_bit) ?
					magnitude3d(&vehicle->object.translational_velocity) / maximum_speed : 0.0f;
				break;

			case _vehicle_function_velocity_forward:
				value = (real)fabs(dot_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity)) / maximum_speed;
				break;

			case _vehicle_function_velocity_left:
			case _vehicle_function_velocity_up:
				value = (real)fabs(dot_product3d(&vehicle->object.up, &vehicle->object.translational_velocity)) / maximum_speed;
				break;

			case _vehicle_function_left_tread_position:
				value = vehicle->vehicle.left_tread / vehicle_definition->vehicle.wheel_circumference;
				break;

			case _vehicle_function_right_tread_position:
				value = vehicle->vehicle.right_tread / vehicle_definition->vehicle.wheel_circumference;
				break;

			case _vehicle_function_left_tread_velocity:
				value = (real)fabs(vehicle->vehicle.speed - vehicle->vehicle.turn) / maximum_speed;
				break;

			case _vehicle_function_right_tread_velocity:
				value = (real)fabs(vehicle->vehicle.speed + vehicle->vehicle.turn) / maximum_speed;
				break;

			case _vehicle_function_front_left_tire_position:
			case _vehicle_function_front_right_tire_position:
			case _vehicle_function_back_left_tire_position:
			case _vehicle_function_back_right_tire_position:
				value = vehicle->vehicle.wheel / vehicle_definition->vehicle.wheel_circumference;
				break;

			case _vehicle_function_front_left_tire_velocity:
			case _vehicle_function_front_right_tire_velocity:
			case _vehicle_function_back_left_tire_velocity:
			case _vehicle_function_back_right_tire_velocity:
				value = (real)fabs(vehicle->vehicle.speed) / maximum_speed;
				break;

			case _vehicle_function_wingtip_contrail:
				{
					real const maximum_velocity = 0.3f;
					real_vector3d parallel_velocity;
					real_vector3d perpendicular_velocity;

					component_vectors_from_normal3d(&vehicle->object.translational_velocity, &vehicle->object.forward, &parallel_velocity, &perpendicular_velocity);
					value = magnitude3d(&perpendicular_velocity) / maximum_velocity;
					value = value * value;
				}
				break;

			case _vehicle_function_thrust:
				value = vehicle->vehicle.thrust;
				break;

			case _vehicle_function_hover:
				value = vehicle->vehicle.hover;
				break;

			case _vehicle_function_engine_hack:
				{
					real velocity = (real)fabs(dot_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity)) / maximum_speed;
					real speed = (real)fabs(vehicle->vehicle.speed) / maximum_speed_forward;
					real airborne_fraction = (vehicle->vehicle.airborne_ticks / 5.0f + 1.0f) * 0.5f;

					airborne_fraction = PIN(airborne_fraction, 0.0f, 1.0f);
					value = velocity * (1.0f - airborne_fraction) + airborne_fraction * speed;
				}
				break;

			case _vehicle_function_wingtip_contrail_new:
				{
					real const maximum_bank = 0.9f;
					real const minimum_bank = 0.05f;
					real velocity = magnitude3d(&vehicle->object.translational_velocity) / vehicle_definition->vehicle.maximum_forward_speed;

					value = (velocity * vehicle->vehicle.thrust - minimum_bank) / (maximum_bank - minimum_bank);
				}
				break;
			}

			vehicle->object.incoming_function_values[function_index] = PIN(value, 0.0f, 1.0f);
		}
	}
}

boolean vehicle_moving_near_any_player(void)
{
	short player_count = 0;
	boolean safe = TRUE;
	long unit_indices[4];
	real_point3d players_centers[4];
	short local_player_index;

	for (local_player_index = local_player_get_next(NONE); local_player_index != NONE; local_player_index = local_player_get_next(local_player_index))
	{
		if (local_player_get_player_index(local_player_index) != NONE)
		{
			struct player_datum *player = DATUM_GET(player_data, local_player_get_player_index(local_player_index), struct player_datum);

			long unit_index = player->unit_index;

			if (unit_index != NONE && unit_get(unit_index)->object.parent_object_index == NONE)
			{
				real radius;

				unit_indices[player_count] = unit_index;
				object_get_bounding_sphere(unit_index, &players_centers[player_count], &radius);
				player_count++;
			}
		}
	}

	if (player_count)
	{
		struct object_iterator iterator;
		struct vehicle_datum *vehicle;

		object_iterator_new(&iterator, _object_mask_vehicle, 0);
		while (safe && (vehicle = (struct vehicle_datum *)object_iterator_next(&iterator)) != NULL)
		{
			short player_index;

			for (player_index = 0; player_index < player_count; player_index++)
			{
				if (unit_get(unit_indices[player_index])->object.parent_object_index != iterator.index
					&& distance_squared3d(&players_centers[player_index], &vehicle->object.bounding_sphere_center) < 100.0f
					&& magnitude_squared3d(&vehicle->object.translational_velocity) >= (1.0f / 30.0f) * (1.0f / 30.0f))
				{
					safe = FALSE;
					break;
				}
			}
		}
	}

	return !safe;
}

boolean vehicle_stuck(
	long vehicle_index,
	real_vector3d *approximate_direction)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	boolean stuck = FALSE;

	if (vehicle->vehicle.stuck_mass_point_flags)
	{
		struct physics_instance instance;

		if (physics_instance_new(&instance, vehicle_index))
		{
			short stuck_count = 0;
			real_point3d stuck_centroid = *global_origin3d;
			short mass_point_index;

			for (mass_point_index = 0; mass_point_index < instance.physics->mass_points.count; mass_point_index++)
			{
				if (TEST_FLAG(vehicle->vehicle.stuck_mass_point_flags, mass_point_index))
				{
					struct mass_point_definition *mass_point = TAG_BLOCK_GET_ELEMENT(&instance.physics->mass_points, mass_point_index, struct mass_point_definition);

					point_from_line3d(&stuck_centroid, (real_vector3d *)&mass_point->position, 1.0f, &stuck_centroid);
					stuck_count += 1;
				}
			}

			if (stuck_count > 0)
			{
				real_point3d vehicle_origin;
				real_point3d stuck_point;

				scale_vector3d((real_vector3d *)&stuck_centroid, 1.0f / stuck_count, (real_vector3d *)&stuck_centroid);
				matrix4x3_transform_point(&instance.world_matrix, &stuck_centroid, &stuck_point);
				object_get_origin(vehicle_index, &vehicle_origin);
				vector_from_points3d(&vehicle_origin, &stuck_point, approximate_direction);
				if (normalize3d(approximate_direction) != 0.0f)
				{
					stuck = TRUE;
				}
			}
		}
	}

	return stuck;
}

static void update_human_plane_physics(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);

	if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_hovering_bit))
	{
		csmemset(mass_points, 0, physics->mass_points.count * sizeof(struct mass_point_datum));
	}
	else
	{
		real_vector3d desired_forward;
		real_vector3d desired_up;
		real_vector3d magic_force;
		real_vector3d magic_torque;
		real forward_throttle;

		{
			real desired_hover;

			forward_throttle = PIN(vehicle->vehicle.speed, 0.0f, vehicle_definition->vehicle.maximum_forward_speed) / vehicle_definition->vehicle.maximum_forward_speed;
			forward_throttle = forward_throttle * forward_throttle;
			desired_hover = (!TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_crouch_bit) ? (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit) ? 1.0f : 0.75f) : 0.25f) *
				(1.0f - forward_throttle) * vehicle->unit.seat_power[_powered_seat_driver];
			interpolate_scalar(&vehicle->vehicle.hover, desired_hover, 0.05f);
			forward_throttle *= vehicle->unit.seat_power[_powered_seat_driver];
			vehicle->vehicle.thrust = forward_throttle;
		}

		desired_forward = vehicle->unit.desired_facing_vector;
		set_real_vector3d(&desired_up, -desired_forward.i * desired_forward.k, -desired_forward.j * desired_forward.k, 1.0f - desired_forward.k * desired_forward.k);
		if (normalize3d(&desired_up) == 0.0f)
		{
			set_real_vector3d(&desired_up, 1.0f, 0.0f, 0.0f);
		}

		{
			real vehicle_speed = dot_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity);
			real forward_force = (vehicle->vehicle.speed - vehicle_speed) * forward_throttle * physics->mass * 0.05f;
			real upward_force = ((real)fabs(vehicle_speed / vehicle_definition->vehicle.maximum_forward_speed) * 1.05f + vehicle->vehicle.hover * 1.3f) * global_gravity * physics->mass;

			set_real_vector2d((real_vector2d *)&magic_force, forward_force * vehicle->object.forward.i + upward_force * vehicle->object.up.i, forward_force * vehicle->object.forward.j + upward_force * vehicle->object.up.j);
			magic_force.k = forward_force * vehicle->object.forward.k + upward_force * vehicle->object.up.k;
		}

		{
			real_matrix4x3 current_matrix;
			real_matrix4x3 desired_matrix;
			real_matrix4x3 rotation_matrix;
			real_vector2d forward2d;
			real_vector2d velocity2d;
			real yaw;
			real_quaternion rotation_quaternion;
			real_vector3d axis;
			real angle;
			real_vector3d desired_angular_velocity;
			real torque;

			forward2d.i = desired_forward.i;
			forward2d.j = desired_forward.j;
			velocity2d = *(real_vector2d const *)&vehicle->object.translational_velocity;
			yaw = cross_product2d(&forward2d, &velocity2d) * (0.5f * _pi) / (real)fabs(vehicle_definition->vehicle.maximum_forward_speed);
			yaw_vectors(&desired_up, &desired_forward, sine(yaw), cosine(yaw));

			matrix4x3_rotation_from_vectors(&current_matrix, &vehicle->object.forward, &vehicle->object.up);
			matrix4x3_rotation_from_vectors(&desired_matrix, &desired_forward, &desired_up);
			matrix4x3_inverse(&desired_matrix, &desired_matrix);
			matrix4x3_multiply(&current_matrix, &desired_matrix, &rotation_matrix);
			matrix4x3_rotation_to_quaternion(&rotation_matrix, &rotation_quaternion);
			quaternion_to_angle_and_vector(&rotation_quaternion, &angle, &axis);

			scale_vector3d(&axis, angle * SECONDS_PER_TICK, &desired_angular_velocity);

			torque = physics->radius * physics->radius * physics->mass * 0.05f;
			magic_torque.i = (desired_angular_velocity.i - vehicle->object.angular_velocity.i) * torque;
			magic_torque.j = (desired_angular_velocity.j - vehicle->object.angular_velocity.j) * torque;
			magic_torque.k = (desired_angular_velocity.k - vehicle->object.angular_velocity.k) * torque;
		}

		scale_vector3d(&magic_force, vehicle->unit.seat_power[_powered_seat_driver], &magic_force);
		scale_vector3d(&magic_torque, vehicle->unit.seat_power[_powered_seat_driver], &magic_torque);

		physics_update(vehicle_index, NULL, mass_points, &magic_force, &magic_torque);
	}

	create_pelican_effect(vehicle_index);
}

static void update_alien_scout_physics(
	long vehicle_index,
	real steering,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);
	real const usable_water_depth = 0.5f;
	real water_depth = scenario_location_water_depth(&vehicle->object.location, &vehicle->object.position);
	real_vector3d magic_force = *global_zero_vector3d;
	real_vector3d magic_torque = *global_zero_vector3d;
	real driver_fraction = vehicle->unit.seat_power[_powered_seat_driver];
	short powered_mass_point_index;

	for (powered_mass_point_index = 0; powered_mass_point_index < physics->powered_mass_points.count; powered_mass_point_index++)
	{
		struct powered_mass_point_datum *powered_mass_point = &powered_mass_points[powered_mass_point_index];

		powered_mass_point->antigrav_fraction = driver_fraction;
		set_real_quaternion(&powered_mass_point->rotation, 0.0f, 0.0f, 0.0f, 1.0f);
	}

	if (water_depth < usable_water_depth && vehicle->object.up.k > -0.2f)
	{
		real_matrix4x3 vehicle_matrix;
		real_vector3d velocity;

		matrix4x3_from_point_and_vectors(&vehicle_matrix, &vehicle->object.position, &vehicle->object.forward, &vehicle->object.up);
		matrix4x3_inverse_transform_vector(&vehicle_matrix, &vehicle->object.translational_velocity, &velocity);

		if (vehicle->vehicle.hover > 0.0f)
		{
			real_vector3d desired_velocity;
			real_vector3d desired_acceleration;
			real acceleration;
			real maximum_speed = vehicle_definition->vehicle.maximum_forward_speed;

			if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit))
			{
				real const boost_scale = 0.8f;

				maximum_speed *= boost_scale;
			}

			scale_vector3d(&vehicle->unit.throttle, maximum_speed, &desired_velocity);
			subtract_vectors3d(&desired_velocity, &velocity, &desired_acceleration);
			desired_acceleration.k = 0.0f;
			acceleration = vehicle_definition->vehicle.speed_acceleration;
			if (vehicle->vehicle.on_ground_ticks > 0 && fabs(steering) > _pi / 4.0f)
			{
				real const decay_rate = 0.05f;
				real const decay_max = 0.98f;
				real decay = MIN(vehicle->vehicle.on_ground_ticks * decay_rate, decay_max);

				acceleration *= 1.0f - decay;
			}

			limit3d(&desired_acceleration, acceleration);
			matrix4x3_transform_vector(&vehicle_matrix, &desired_acceleration, &desired_acceleration);
			point_from_line3d((real_point3d *)&magic_force, &desired_acceleration, physics->mass * vehicle->vehicle.hover, (real_point3d *)&magic_force);
		}

		if (vehicle->vehicle.hover > 0.0f)
		{
			real const maximum_alpha = _pi / (TICKS_PER_SECOND * TICKS_PER_SECOND);
			real omega = dot_product3d(&vehicle->object.up, &vehicle->object.angular_velocity);
			real desired_omega = SGN(steering) * square_root(2.0f * maximum_alpha * fabs(steering));
			real alpha;
			real torque;

			if (fabs(desired_omega) > _real_epsilon && steering / desired_omega < 2.0f)
			{
				desired_omega = 0.5f * steering;
			}

			alpha = PIN(desired_omega - omega, -maximum_alpha, maximum_alpha);
			torque = physics->zz_moment * alpha;
			point_from_line3d((real_point3d *)&magic_torque, &vehicle->object.up, torque * vehicle->vehicle.hover, (real_point3d *)&magic_torque);
		}

		if (vehicle->vehicle.hover < 1.0f)
		{
			real const maximum_angular_acceleration = (80.0f * (_pi / 180.0f)) / (TICKS_PER_SECOND * TICKS_PER_SECOND);
			real_vector3d vehicle_left;
			real_vector2d vehicle_forward_horizontal;
			real_vector2d vehicle_left_horizontal;
			real_vector2d applied_alpha = *global_zero_vector2d;

			cross_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle_left);
			vehicle_forward_horizontal = *(real_vector2d const *)&vehicle->object.forward;
			vehicle_left_horizontal = *(real_vector2d const *)&vehicle_left;
			normalize2d(&vehicle_forward_horizontal);
			normalize2d(&vehicle_left_horizontal);

			if (vehicle->object.up.k > 0.0f)
			{
				real_vector2d offset_from_vertical;
				real_vector2d omega;
				real_vector2d desired_alpha;
				real_vector2d alpha_bonus;

				offset_from_vertical.i = dot_product2d((real_vector2d const *)&vehicle->object.up, &vehicle_forward_horizontal);
				offset_from_vertical.j = dot_product2d((real_vector2d const *)&vehicle->object.up, &vehicle_left_horizontal);
				omega.i = dot_product2d((real_vector2d const *)&vehicle->object.angular_velocity, &vehicle_left_horizontal);
				omega.j = -dot_product2d((real_vector2d const *)&vehicle->object.angular_velocity, &vehicle_forward_horizontal);

				desired_alpha = *global_zero_vector2d;
				point_from_line2d((real_point2d *)&desired_alpha, &offset_from_vertical, -1.0f, (real_point2d *)&desired_alpha);
				point_from_line2d((real_point2d *)&desired_alpha, &omega, -15.0f, (real_point2d *)&desired_alpha);

				alpha_bonus.i = SGN(desired_alpha.i * vehicle->unit.throttle.i) * (real)fabs(desired_alpha.i);
				alpha_bonus.j = SGN(desired_alpha.j * vehicle->unit.throttle.j) * (real)fabs(desired_alpha.j);
				applied_alpha.i += maximum_angular_acceleration * vehicle->unit.throttle.i * PIN(1.0f + alpha_bonus.i, 0.3f, 2.5f);
				applied_alpha.j += maximum_angular_acceleration * vehicle->unit.throttle.j * PIN(1.0f + alpha_bonus.j, 0.3f, 2.5f);

				{
					real const leveling_alpha = (200.0f * (_pi / 180.0f)) / (TICKS_PER_SECOND * TICKS_PER_SECOND);

					point_from_line2d((real_point2d *)&applied_alpha, &desired_alpha, leveling_alpha * (1.0f - vehicle->object.up.k), (real_point2d *)&applied_alpha);
				}
			}
			else
			{
				applied_alpha.i += maximum_angular_acceleration * vehicle->unit.throttle.i;
				applied_alpha.j += maximum_angular_acceleration * vehicle->unit.throttle.j;
			}

			{
				real_vector3d turning_torque = *global_zero_vector3d;

				point_from_line3d((real_point3d *)&turning_torque, &vehicle_left, applied_alpha.i * physics->yy_moment, (real_point3d *)&turning_torque);
				point_from_line3d((real_point3d *)&turning_torque, &vehicle->object.forward, -(applied_alpha.j * physics->xx_moment), (real_point3d *)&turning_torque);
				point_from_line3d((real_point3d *)&magic_torque, &turning_torque, 1.0f - vehicle->vehicle.hover, (real_point3d *)&magic_torque);
			}
		}

		if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit))
		{
			real speed_fraction = dot_product3d(&vehicle->object.translational_velocity, &vehicle->object.forward) / vehicle_definition->vehicle.maximum_forward_speed;
			real_vector3d vehicle_left;

			speed_fraction = PIN(speed_fraction, 0.0f, 1.0f);
			cross_product3d(&vehicle->object.up, &vehicle->object.forward, &vehicle_left);
			if (speed_fraction > 0.0f)
			{
				real const jump_pitch_alpha = (300.0f * (_pi / 180.0f)) / (TICKS_PER_SECOND * TICKS_PER_SECOND);
				real const jump_lift_acceleration = 0.004f;

				point_from_line3d((real_point3d *)&magic_torque, &vehicle_left, physics->yy_moment * vehicle->vehicle.hover * speed_fraction * -jump_pitch_alpha, (real_point3d *)&magic_torque);
				point_from_line3d((real_point3d *)&magic_force, global_up3d, physics->mass * vehicle->vehicle.hover * speed_fraction * jump_lift_acceleration, (real_point3d *)&magic_force);
			}

			if (vehicle->vehicle.airborne_ticks > 0)
			{
				real_vector3d vehicle_horizontal_forward;

				cross_product3d(&vehicle_left, global_up3d, &vehicle_horizontal_forward);
				if (normalize3d(&vehicle_horizontal_forward) > 0.0f)
				{
					real const forward_boost = 0.002f;
					real const lift_boost = 0.001f;
					real const maximum_airborne_ticks = 30.0f;
					real scale = PIN(1.0f - vehicle->vehicle.airborne_ticks / maximum_airborne_ticks, 0.0f, 1.0f);

					point_from_line3d((real_point3d *)&magic_force, &vehicle_horizontal_forward, (1.0f - vehicle->vehicle.hover) * physics->mass * scale * forward_boost, (real_point3d *)&magic_force);
					point_from_line3d((real_point3d *)&magic_force, global_up3d, (1.0f - vehicle->vehicle.hover) * physics->mass * scale * lift_boost, (real_point3d *)&magic_force);
				}
			}
		}

		scale_vector3d(&magic_force, driver_fraction, &magic_force);
		scale_vector3d(&magic_torque, driver_fraction, &magic_torque);
	}

	physics_update(vehicle_index, powered_mass_points, mass_points, &magic_force, &magic_torque);

	{
		real maximum_hover_fraction = MAX(0.4f, vehicle->object.up.k);
		real hover = 0.0f;
		short powered_points = 0;
		short antigrav_points = 0;
		short mass_point_index;
		real desired_hover;

		for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
		{
			struct mass_point_definition *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, struct mass_point_definition);

			if (mass_point_definition->powered_mass_point_index != NONE)
			{
				struct mass_point_datum *mass_point = &mass_points[mass_point_index];

				powered_points += 1;
				if (TEST_FLAG(mass_point->flags, _point_antigraving_bit))
				{
					antigrav_points += 1;
				}
			}
		}

		if (powered_points > 0)
		{
			hover = (real)antigrav_points / (real)powered_points;
		}

		desired_hover = PIN(maximum_hover_fraction * hover, 0.0f, 1.0f);

		{
			real const maximum_hover_change = 0.1f;
			real hover_change = desired_hover - vehicle->vehicle.hover;

			if (hover_change > maximum_hover_change)
			{
				vehicle->vehicle.hover += maximum_hover_change;
			}
			else if (hover_change < -maximum_hover_change)
			{
				vehicle->vehicle.hover -= maximum_hover_change;
			}
			else
			{
				vehicle->vehicle.hover = desired_hover;
			}
		}
	}

	create_ghost_effect(vehicle_index);
}

static void update_alien_fighter_physics(
	long vehicle_index,
	struct powered_mass_point_datum *powered_mass_points,
	struct mass_point_datum *mass_points)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	struct physics_definition *physics = physics_definition_get(vehicle_definition->object.physics.index);

	if (physics->radius > 0.0f)
	{
		update_alien_fighter_physics_old(vehicle_index, powered_mass_points, mass_points);
	}
	else
	{
		update_alien_fighter_physics_new(vehicle_index, powered_mass_points, mass_points);
	}

	create_ghost_effect(vehicle_index);
}

boolean vehicle_update(
	long vehicle_index)
{
	struct vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	static struct profile_section profile_section_vehicle_update = { "vehicle_update", NONE, TRUE };

	profile_enter(profile_section_vehicle_update);

	if (vehicle->object.parent_object_index != NONE)
	{
		set_real_vector3d(&vehicle->object.angular_velocity, 0.0f, 0.0f, 0.0f);
		set_real_vector3d(&vehicle->object.translational_velocity, 0.0f, 0.0f, 0.0f);
		SET_FLAG(vehicle->object.flags, _object_at_rest_bit, FALSE);
	}
	else
	{
		real_vector3d left;
		real steering;

		SET_FLAG(vehicle->vehicle.flags, _vehicle_control_crouch_bit, TEST_FLAG(vehicle->unit.control_flags, 0));
		SET_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit, TEST_FLAG(vehicle->unit.control_flags, 1) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_control_opposite_speed_sets_brake_bit) &&
				((vehicle->unit.throttle.i > 0.0f && vehicle->vehicle.speed < 0.0f) ||
				(vehicle->unit.throttle.i < 0.0f && vehicle->vehicle.speed > 0.0f))));

		cross_product3d(&vehicle->object.up, &vehicle->object.forward, &left);
		steering = arctangent(dot_product3d(&vehicle->unit.desired_facing_vector, &left), dot_product3d(&vehicle->unit.desired_facing_vector, &vehicle->object.forward));

		if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit) &&
			vehicle->vehicle.upending_type != _vehicle_not_upending &&
			vehicle->vehicle.upending_ticks < TICKS_PER_SECOND &&
			vehicle->object.up.k <= 0.9f)
		{
			real scale = vehicle->vehicle.upending_type == _vehicle_upending_along_forward || vehicle->vehicle.upending_type == _vehicle_upending_along_right ? 0.3 : -0.3;
			real_vector3d axis;

			if (vehicle->vehicle.upending_type == _vehicle_upending_along_right || vehicle->vehicle.upending_type == _vehicle_upending_along_left)
			{
				cross_product3d(&vehicle->object.forward, &vehicle->object.up, &axis);
			}
			else
			{
				axis = vehicle->object.forward;
			}

			scale *= PIN(-2.0f * vehicle->object.up.k, vehicle_definition->vehicle.flipping_angular_velocity_min, vehicle_definition->vehicle.flipping_angular_velocity_max);
			SET_FLAG(vehicle->object.flags, _object_at_rest_bit, FALSE);

			if (vehicle->vehicle.upending_type == _vehicle_upending_along_forward || vehicle->vehicle.upending_type == _vehicle_upending_along_back)
			{
				real_vector3d object_right;

				cross_product3d(&vehicle->object.forward, &vehicle->object.up, &object_right);
				point_from_line3d((real_point3d *)&axis, &object_right, -vehicle->object.forward.k, (real_point3d *)&axis);
			}

			scale_vector3d(&axis, scale, &vehicle->object.angular_velocity);

			switch (vehicle_definition->vehicle.type)
			{
			case _vehicle_type_human_tank:
				scale_vector3d(&vehicle->object.forward, dot_product3d(&vehicle->object.forward, &vehicle->object.translational_velocity), &vehicle->object.translational_velocity);
				break;

			case _vehicle_type_alien_fighter:
				vehicle->object.translational_velocity.k = MIN(-0.01f, vehicle->object.translational_velocity.k);
				break;
			}

			vehicle->vehicle.upending_ticks++;
		}
		else
		{
			vehicle->vehicle.upending_ticks = 0;
			vehicle->vehicle.upending_type = _vehicle_not_upending;
			SET_FLAG(vehicle->vehicle.flags, _vehicle_upending_bit, FALSE);
		}

		if (TEST_FLAG(vehicle->vehicle.flags, _vehicle_control_jump_bit))
		{
			physics_variable_speed_update_seek(&vehicle->vehicle.speed, (struct physics_variable_speed const *)&vehicle_definition->vehicle.maximum_forward_speed, 0.0f, 1.0f);
		}
		else
		{
			physics_variable_speed_update_seek(&vehicle->vehicle.speed, (struct physics_variable_speed const *)&vehicle_definition->vehicle.maximum_forward_speed, vehicle->unit.throttle.i, 1.0f);
			physics_variable_speed_update_seek(&vehicle->vehicle.slide, &vehicle_definition->vehicle.slide, vehicle->unit.throttle.j, 1.0f);
		}

		if (vehicle_definition->vehicle.type != _vehicle_type_human_tank)
		{
			real desired_turn = vehicle->vehicle.speed < 0.0f ? -steering : steering;

			desired_turn = PIN(desired_turn, vehicle_definition->vehicle.turn.minimum_position * (_pi / 180.0f), vehicle_definition->vehicle.turn.maximum_position * (_pi / 180.0f));
			{
				real turn_rate = vehicle_definition->vehicle.turn_rate * (_pi / 180.0f);

				physics_variable_position_update_seek(&vehicle->vehicle.turn, &vehicle_definition->vehicle.turn, FALSE, desired_turn, turn_rate * SECONDS_PER_TICK);
			}
		}
		else if (vehicle->vehicle.speed == 0.0f)
		{
			physics_variable_speed_update_seek(&vehicle->vehicle.turn, (struct physics_variable_speed const *)&vehicle_definition->vehicle.maximum_forward_speed, 0.0f, 1.0f);
		}
		else
		{
			physics_variable_speed_update_seek(&vehicle->vehicle.turn, (struct physics_variable_speed const *)&vehicle_definition->vehicle.maximum_forward_speed, PIN(steering * (2.0f / _pi), -1.0f, 1.0f) * vehicle_definition->vehicle.maximum_forward_speed, 2.0f);
		}

		if (vehicle_definition->object.physics.index != NONE &&
			((TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_speed_wakes_physics_bit) && vehicle->vehicle.speed != 0.0f) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_turn_wakes_physics_bit) && vehicle->vehicle.turn != 0.0f) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_driver_power_wakes_physics_bit) && vehicle->unit.seat_power[_powered_seat_driver] != 0.0f) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_gunner_power_wakes_physics_bit) && vehicle->unit.seat_power[_powered_seat_gunner] != 0.0f) ||
			(TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_slide_wakes_physics_bit) && vehicle->vehicle.slide != 0.0f)))
		{
			SET_FLAG(vehicle->object.flags, _object_at_rest_bit, FALSE);
		}

		collision_log_begin_user(THIS_FILE, 308, _collision_user_vehicles);

		if (vehicle_definition->object.physics.index == NONE || TEST_FLAG(vehicle->object.flags, _object_at_rest_bit))
		{
			if (vehicle->vehicle.stop_time > 0)
			{
				slowly_stop_vehicle(vehicle_index);
				update_suspension(vehicle_index);
			}
		}
		else
		{
			struct powered_mass_point_datum powered_mass_points[MAXIMUM_POWERED_MASS_POINTS_PER_PHYSICS];
			struct mass_point_datum mass_points[MAXIMUM_MASS_POINTS_PER_PHYSICS];
			real_vector3d old_velocity = vehicle->object.translational_velocity;

			switch (vehicle_definition->vehicle.type)
			{
			case _vehicle_type_human_tank:
				update_human_tank_physics(vehicle_index, powered_mass_points, mass_points);
				break;

			case _vehicle_type_human_jeep:
				update_human_jeep_physics(vehicle_index, powered_mass_points, mass_points);
				break;

			case _vehicle_type_human_boat:
				update_human_boat_physics(vehicle_index, powered_mass_points, mass_points);
				break;

			case _vehicle_type_human_plane:
				update_human_plane_physics(vehicle_index, powered_mass_points, mass_points);
				break;

			case _vehicle_type_alien_scout:
				update_alien_scout_physics(vehicle_index, steering, powered_mass_points, mass_points);
				break;

			case _vehicle_type_alien_fighter:
				update_alien_fighter_physics(vehicle_index, powered_mass_points, mass_points);
				break;

			case _vehicle_type_turret:
				update_turret_physics(vehicle_index, powered_mass_points, mass_points);
				break;
			}

			create_slipping_effects(vehicle_index, powered_mass_points, mass_points);
			if (!update_suspension(vehicle_index))
			{
				create_crashing_effects(vehicle_index, &old_velocity, mass_points);
			}
			compute_airborne_ticks(vehicle_index, powered_mass_points, mass_points);

			if (TEST_FLAG(vehicle->object.flags, _object_at_rest_bit))
			{
				vehicle->vehicle.stop_time = 15;
			}

			if (!TEST_FLAG(vehicle->object.flags, _object_no_collisions_bit) && TEST_FLAG(_vehicle_mask_flying, vehicle_definition->vehicle.type))
			{
				real vehicle_floor = global_structure_bsp_get()->vehicle_floor;
				real vehicle_ceiling = global_structure_bsp_get()->vehicle_ceiling;

				if (vehicle_floor != 0.0f && vehicle->object.position.z < vehicle_floor)
				{
					vehicle->object.translational_velocity.k += ((vehicle_floor - vehicle->object.position.z) * (1.0f / 64.0f) - (1.0f / 16.0f) * vehicle->object.translational_velocity.k) * vehicle->unit.seat_power[_powered_seat_driver];
				}
				if (vehicle_ceiling != 0.0f && vehicle->object.position.z > vehicle_ceiling)
				{
					vehicle->object.translational_velocity.k -= ((vehicle->object.position.z - vehicle_ceiling) * (1.0f / 64.0f) + (1.0f / 16.0f) * vehicle->object.translational_velocity.k) * vehicle->unit.seat_power[_powered_seat_driver];
				}
			}
		}

		collision_log_end_user(THIS_FILE, 372);

		if (TEST_FLAG(vehicle_definition->vehicle.flags, _vehicle_kills_riders_at_terminal_velocity_bit))
		{
			struct game_globals_falling_damage *falling_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->falling_damage, 0, struct game_globals_falling_damage);

			if (-falling_damage->runtime_maximum_falling_velocity > vehicle->object.translational_velocity.k)
			{
				long child_object_index;

				for (child_object_index = vehicle->object.first_child_object_index; child_object_index != NONE; )
				{
					struct object_datum *child_object = object_get(child_object_index);
					struct damage_data damage_data;

					damage_data_new(&damage_data, falling_damage->maximum_distance_damage.index);
					object_cause_damage(&damage_data, child_object_index, NONE, NONE, NONE, NULL);
					child_object_index = child_object->object.next_object_index;
				}
			}
		}
	}

	if (vehicle_definition->object.animation_graph.index != NONE)
	{
		struct unit_animation_update_data update;

		update.state_desired = _unit_state_idle;
		update.crouching = FALSE;
		unit_update_animation(vehicle_index, &update);
	}

	{
		boolean blurred = fabs(vehicle->vehicle.speed) >= vehicle_definition->vehicle.blur_speed;

		if (blurred != TEST_FLAG(vehicle->vehicle.flags, _vehicle_blurred_bit))
		{
			object_permute_region(vehicle_index, "~blur", NONE, blurred);
			SET_FLAG(vehicle->vehicle.flags, _vehicle_blurred_bit, blurred);
		}
	}

	profile_exit(profile_section_vehicle_update);

	return TRUE;
}
