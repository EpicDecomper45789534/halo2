/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "physics/physics_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\physics\\physics.c"

enum
{
	_friction_type_point = 0,
	_friction_type_forward,
	_friction_type_left,
	_friction_type_up
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.017453292f)

/* ---------- prototypes */

static void compute_ground_plane(long object_index, struct mass_point_datum *mass_point, struct mass_point_definition const *mass_point_definition);
static void friction_evaluate(short type, real parallel_scale, real perpendicular_scale, struct friction_datum *friction, real_vector3d *forward, real_vector3d *up);
static void physics_update_old(long object_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points, real_vector3d const *magic_force, real_vector3d const *magic_torque);

/* ---------- globals */

real global_gravity = 0.0035651792f;
real global_water_density = 1.0f;
real global_air_density = 0.0011f;
real global_physics_collision_depth = 0.2f;
boolean debug_physics_disable_penetration_freeze = FALSE;

real_plane3d depths_of_hell = { { 0.0f, 0.0f, 1.0f }, -256.0f };

/* ---------- code */

static short get_material_type(long object_index, short material_index)
{
	if (material_index != NONE)
	{
		if (object_index != NONE)
		{
			struct object_datum *object = object_get(object_index);
			struct object_definition *definition = object_definition_get(object->definition_index);
			struct collision_model const *model = (struct collision_model const *)tag_get(COLLISION_MODEL_DEFINITION_TAG, definition->object.collision_model.index);

			return TAG_BLOCK_GET_ELEMENT(&model->resistance.materials, material_index, struct damage_material)->type;
		}
		else
		{
			return TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->collision_materials, material_index, struct structure_collision_material)->runtime_physics_material_type;
		}
	}

	return NONE;
}

real pin_fraction(real value, real value0, real value1)
{
	if (value0 < value1)
	{
		if (value <= value0)
		{
			return 0.0f;
		}
		else if (value >= value1)
		{
			return 1.0f;
		}
		else
		{
			return (value - value0) / (value1 - value0);
		}
	}
	else
	{
		if (value <= value1)
		{
			return 1.0f;
		}
		else if (value >= value0)
		{
			return 0.0f;
		}
		else
		{
			return (value0 - value) / (value0 - value1);
		}
	}
}

boolean physics_get_features_in_sphere(struct physics_instance const *instance, real_point3d const *center, real radius, real height, real width, struct collision_feature_list *features)
{
	short mass_point_index;

	for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
	{
		struct mass_point_definition const *mass_point = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, struct mass_point_definition);
		real_point3d mass_point_center;
		real scaled_radius;

		matrix4x3_transform_point(&instance->world_matrix, &mass_point->position, &mass_point_center);
		scaled_radius = instance->world_matrix.scale * mass_point->radius;
		collision_features_from_point(&mass_point_center, height, width + scaled_radius, instance->object_index, NONE, 0, NONE, NONE, features);
	}

	return features->count[_collision_feature_sphere] || features->count[_collision_feature_cylinder] || features->count[_collision_feature_prism];
}

void render_debug_physics(struct physics_instance const *instance)
{
	struct object_datum *object = object_get(instance->object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	real_point3d center_of_mass;
	short mass_point_index;

	matrix4x3_transform_point(&instance->world_matrix, &instance->physics->center_of_mass, &center_of_mass);
	render_debug_vectors(TRUE, &center_of_mass, &instance->world_matrix.forward, &instance->world_matrix.up, definition->object.bounding_radius);

	for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
	{
		struct mass_point_definition const *mass_point = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, struct mass_point_definition);
		real_point3d position;
		real_vector3d forward, up;

		matrix4x3_transform_point(&instance->world_matrix, &mass_point->position, &position);
		matrix4x3_transform_normal(&instance->world_matrix, &mass_point->forward, &forward);
		matrix4x3_transform_normal(&instance->world_matrix, &mass_point->up, &up);
		render_debug_sphere(TRUE, &position, mass_point->radius, global_real_argb_white);
		render_debug_vectors(TRUE, &position, &forward, &up, 0.5f * mass_point->radius);
	}
}

boolean physics_instance_new(struct physics_instance *instance, long object_index)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);

	if (definition->object.physics.index != NONE)
	{
		real_point3d negative_center_of_mass;

		instance->object_index = object_index;
		instance->physics = physics_definition_get(definition->object.physics.index);
		instance->world_matrix.scale = 1.0f;
		object_get_origin(object_index, &instance->world_matrix.position);
		object_get_orientation(object_index, &instance->world_matrix.forward, &instance->world_matrix.up);
		cross_product3d(&instance->world_matrix.up, &instance->world_matrix.forward, &instance->world_matrix.left);
		set_real_point3d(&negative_center_of_mass, -instance->physics->center_of_mass.x, -instance->physics->center_of_mass.y, -instance->physics->center_of_mass.z);
		matrix4x3_transform_point(&instance->world_matrix, &negative_center_of_mass, &negative_center_of_mass);
		instance->world_matrix.position = negative_center_of_mass;
		return TRUE;
	}

	return FALSE;
}

boolean physics_test_point(struct physics_instance const *instance, real_point3d const *point)
{
	real_point3d transformed_point;
	short mass_point_index;

	matrix4x3_inverse_transform_point(&instance->world_matrix, point, &transformed_point);
	for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
	{
		struct mass_point_definition const *mass_point = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, struct mass_point_definition);

		if (point_in_sphere(&transformed_point, &mass_point->position, mass_point->radius))
		{
			return TRUE;
		}
	}

	return FALSE;
}

boolean physics_test_vector(struct physics_instance const *instance, real_point3d const *point, real_vector3d const *vector, struct physics_test_vector_result *result)
{
	boolean hit = FALSE;
	real_point3d transformed_point;
	real_vector3d transformed_vector;
	short mass_point_index;

	result->t = REAL_MAX;

	matrix4x3_inverse_transform_point(&instance->world_matrix, point, &transformed_point);
	matrix4x3_inverse_transform_vector(&instance->world_matrix, vector, &transformed_vector);
	for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
	{
		struct mass_point_definition const *mass_point = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, struct mass_point_definition);
		real t;
		real_vector3d normal;

		if (sphere_test_vector3d(&mass_point->position, mass_point->radius, &transformed_point, &transformed_vector, &t, &normal) && result->t > t)
		{
			real_point3d intersection;

			point_from_line3d(&transformed_point, &transformed_vector, t, &intersection);
			result->t = t;
			plane3d_from_point_and_normal(&result->plane, &intersection, &normal);
			hit = TRUE;
		}
	}

	if (hit)
	{
		matrix4x3_transform_plane(&instance->world_matrix, &result->plane, &result->plane);
	}

	return hit;
}

static void compute_ground_plane(long object_index, struct mass_point_datum *mass_point, struct mass_point_definition const *mass_point_definition)
{
	struct collision_feature_list features;
	struct collision_plane collision;

	mass_point->ground_plane = depths_of_hell;
	mass_point->ground_material_type = NONE;
	mass_point->ground_depth = mass_point_definition->radius - plane3d_distance_to_point(&mass_point->ground_plane, &mass_point->position);

	global_current_collision_user = _collision_user_vehicles;

	if (collision_get_features_in_sphere(_collision_test_for_vehicles_flags, &mass_point->position, mass_point_definition->radius, 0.0f, mass_point_definition->radius, object_index, &features) &&
		collision_features_test_point(&features, &mass_point->position, &collision))
	{
		mass_point->ground_plane = collision.plane;
		mass_point->ground_depth = collision.t;
		mass_point->ground_material_type = get_material_type(collision.object_index, collision.material_index);
		SET_FLAG(mass_point->flags, _point_on_volatile_surface_bit, TEST_FLAG(collision.flags, _collision_surface_breakable_bit) ||
			(collision.object_index != NONE && !TEST_FLAG(_object_mask_scenery, object_get_type(collision.object_index))));

		if (collision.object_index != NONE)
		{
			object_deplete_shield(collision.object_index);
		}
	}

	global_current_collision_user = _collision_user_unknown;

	match_assert(THIS_FILE, 322, mass_point->ground_material_type==NONE || (mass_point->ground_material_type>=0 && mass_point->ground_material_type<NUMBER_OF_MATERIAL_TYPES));
}

static void friction_evaluate(short type, real parallel_scale, real perpendicular_scale, struct friction_datum *friction, real_vector3d *forward, real_vector3d *up)
{
	if (type == _friction_type_point)
	{
		friction->parallel = friction->friction;
		set_real_vector3d(&friction->perpendicular, 0.0f, 0.0f, 0.0f);
	}
	else
	{
		switch (type)
		{
		case _friction_type_forward:
			component_vectors_from_normal3d(&friction->friction, forward, &friction->parallel, &friction->perpendicular);
			break;
		case _friction_type_left:
			{
				real_vector3d left;

				cross_product3d(up, forward, &left);
				component_vectors_from_normal3d(&friction->friction, &left, &friction->parallel, &friction->perpendicular);
			}
			break;
		case _friction_type_up:
			component_vectors_from_normal3d(&friction->friction, up, &friction->parallel, &friction->perpendicular);
			break;
		default:
			match_vassert(THIS_FILE, 367, FALSE, NULL);
			break;
		}

		scale_vector3d(&friction->parallel, parallel_scale, &friction->parallel);
		scale_vector3d(&friction->perpendicular, perpendicular_scale, &friction->perpendicular);
		add_vectors3d(&friction->parallel, &friction->perpendicular, &friction->friction);
	}
}

void physics_compute_new(struct physics_instance const *instance, struct powered_mass_point_datum const *powered_mass_points, struct mass_point_datum *mass_points, real_vector3d *total_force, real_vector3d *total_torque)
{
	struct object_datum *object = object_get(instance->object_index);
	struct physics_definition const *physics = instance->physics;
	real gravity = global_gravity * physics->gravity_scale;
	short mass_point_index;

	set_real_vector3d(total_force, 0.0f, 0.0f, -physics->mass * gravity);
	set_real_vector3d(total_torque, 0.0f, 0.0f, 0.0f);
	csmemset(mass_points, 0, sizeof(struct mass_point_datum) * physics->mass_points.count);

	for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
	{
		struct mass_point_definition const *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, struct mass_point_definition);
		struct mass_point_datum *mass_point = &mass_points[mass_point_index];
		struct powered_mass_point_definition const *powered_mass_point_definition = mass_point_definition->powered_mass_point_index != NONE && powered_mass_points ? TAG_BLOCK_GET_ELEMENT(&physics->powered_mass_points, mass_point_definition->powered_mass_point_index, struct powered_mass_point_definition) : NULL;
		struct powered_mass_point_datum const *powered_mass_point = powered_mass_point_definition ? &powered_mass_points[mass_point_definition->powered_mass_point_index] : NULL;

		mass_point->flags = 0;
		matrix4x3_transform_point(&instance->world_matrix, &mass_point_definition->position, &mass_point->position);
		if (powered_mass_point)
		{
			real_matrix4x3 powered_world_matrix;

			matrix4x3_multiply(&instance->world_matrix, &powered_mass_point->rotation_matrix, &powered_world_matrix);
			matrix4x3_transform_normal(&powered_world_matrix, &mass_point_definition->forward, &mass_point->forward);
			matrix4x3_transform_normal(&powered_world_matrix, &mass_point_definition->up, &mass_point->up);
		}
		else
		{
			matrix4x3_transform_normal(&instance->world_matrix, &mass_point_definition->forward, &mass_point->forward);
			matrix4x3_transform_normal(&instance->world_matrix, &mass_point_definition->up, &mass_point->up);
		}
		scenario_location_from_point(&mass_point->location, &mass_point->position);
		vector_from_points3d(&object->object.position, &mass_point->position, &mass_point->radius);
		cross_product3d(&object->object.angular_velocity, &mass_point->radius, &mass_point->velocity);
		add_vectors3d(&mass_point->velocity, &object->object.translational_velocity, &mass_point->velocity);
		compute_ground_plane(instance->object_index, mass_point, mass_point_definition);
		mass_point->water_depth = scenario_location_water_depth(&mass_point->location, &mass_point->position);

		if (mass_point->ground_depth > 0.0f)
		{
			struct material_definition *material = scenario_material_definition_get(mass_point->ground_material_type);
			real ground_friction = material->physics_ground_friction_scale > 0.0f && physics->mass <= 7500.0f ? material->physics_ground_friction_scale * physics->ground_friction : physics->ground_friction;
			real ground_friction_normal_k1 = material->physics_ground_friction_normal_k1_scale > 0.0f ? material->physics_ground_friction_normal_k1_scale * physics->ground_normal_k1 : physics->ground_normal_k1;
			real ground_friction_normal_k0 = material->physics_ground_friction_normal_k0_scale > 0.0f ? material->physics_ground_friction_normal_k0_scale * physics->ground_normal_k0 : physics->ground_normal_k0;
			real ground_depth = material->physics_ground_depth_scale > 0.0f ? material->physics_ground_depth_scale * physics->ground_depth : physics->ground_depth;
			real ground_damp_fraction = material->physics_ground_damp_fraction_scale > 0.0f ? material->physics_ground_damp_fraction_scale * physics->ground_damp_fraction : physics->ground_damp_fraction;
			real normal_speed = dot_product3d(&mass_point->velocity, &mass_point->ground_plane.n);
			real ground_friction_magnitude;

			mass_point->normal_force_magnitude = (global_gravity * mass_point->ground_depth / ground_depth - ground_damp_fraction * normal_speed) * physics->mass;
			scale_vector3d(&mass_point->ground_plane.n, mass_point->normal_force_magnitude, &mass_point->normal_force);
			ground_friction_magnitude = -ground_friction * mass_point_definition->mass;
			point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->ground_plane.n, -normal_speed, (real_point3d *)&mass_point->velocity_relative_to_ground);
			scale_vector3d(&mass_point->velocity_relative_to_ground, ground_friction_magnitude, &mass_point->ground_friction.friction);

			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_ground_friction_bit) && powered_mass_point->ground_friction_velocity != 0.0f)
			{
				real ground_normal_fraction = pin_fraction(mass_point->ground_plane.n.k, ground_friction_normal_k0, ground_friction_normal_k1);
				real up_projection = dot_product3d(&mass_point->up, &mass_point->ground_plane.n);
				real pinned_up_fraction = PIN(up_projection, 0.0f, 1.0f);
				real powered_friction_scale = ground_normal_fraction * ground_normal_fraction * pinned_up_fraction * pinned_up_fraction * ground_friction_magnitude;
				real_vector3d desired_velocity, velocity_parallel;
				real desired_normal_component;

				scale_vector3d(&mass_point->forward, -powered_mass_point->ground_friction_velocity, &desired_velocity);
				desired_normal_component = dot_product3d(&desired_velocity, &mass_point->ground_plane.n);
				point_from_line3d((real_point3d *)&desired_velocity, &mass_point->ground_plane.n, -desired_normal_component, (real_point3d *)&velocity_parallel);
				add_vectors3d(&mass_point->velocity_relative_to_ground, &velocity_parallel, &mass_point->velocity_relative_to_ground);
				point_from_line3d((real_point3d *)&mass_point->ground_friction.friction, &velocity_parallel, powered_friction_scale, (real_point3d *)&mass_point->ground_friction.friction);
			}
			friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->ground_friction, &mass_point->forward, &mass_point->up);
		}

		if (mass_point->water_depth > 0.0f)
		{
			real water_fraction = mass_point->water_depth < physics->water_depth ? mass_point->water_depth / physics->water_depth : 1.0f;

			if (mass_point_definition->density > 0.0f && physics->water_depth > 0.0f)
			{
				mass_point->water_pressure_magnitude = water_fraction * physics->water_density / mass_point_definition->density * mass_point_definition->mass * gravity;
				set_real_vector3d(&mass_point->water_pressure, 0.0f, 0.0f, mass_point->water_pressure_magnitude);
			}
			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_water_friction_bit) && powered_mass_point->water_friction_velocity != 0.0f)
			{
				real_vector3d velocity;

				point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->forward, (-powered_mass_point->water_friction_velocity), (real_point3d *)&velocity);
				scale_vector3d(&velocity, (-physics->water_friction * mass_point_definition->mass), &mass_point->water_friction.friction);
			}
			else
			{
				scale_vector3d(&mass_point->velocity, (-physics->water_friction * mass_point_definition->mass), &mass_point->water_friction.friction);
			}
			friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->water_friction, &mass_point->forward, &mass_point->up);

			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_water_lift_bit) && powered_mass_point->water_lift_ratio != 0.0f)
			{
				real speed = fabs(dot_product3d(&mass_point->velocity, &mass_point->forward));
				real lift = water_fraction * powered_mass_point->water_lift_ratio * physics->mass * speed;

				point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->up, lift, (real_point3d *)&mass_point->powered_force);
			}
		}

		if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_air_friction_bit) && powered_mass_point->air_friction_velocity != 0.0f)
		{
			real_vector3d velocity;

			point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->forward, (-powered_mass_point->air_friction_velocity), (real_point3d *)&velocity);
			scale_vector3d(&velocity, (-physics->air_friction * mass_point_definition->mass), &mass_point->air_friction.friction);
		}
		else
		{
			scale_vector3d(&mass_point->velocity, (-physics->air_friction * mass_point_definition->mass), &mass_point->air_friction.friction);
		}
		friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->air_friction, &mass_point->forward, &mass_point->up);
		if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_air_lift_bit) && powered_mass_point->air_lift_ratio != 0.0f)
		{
			real speed = fabs(dot_product3d(&mass_point->velocity, &mass_point->forward));
			real lift = powered_mass_point->air_lift_ratio * physics->mass * speed;

			point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->up, lift, (real_point3d *)&mass_point->powered_force);
		}

		SET_FLAG(mass_point->flags, _point_at_rest_bit, magnitude_squared3d(&mass_point->velocity) < (1.0f / 30.0f) * (1.0f / 30.0f));
		SET_FLAG(mass_point->flags, _point_on_ground_bit, mass_point->ground_depth > 0.0f);
		SET_FLAG(mass_point->flags, _point_in_water_bit, mass_point->water_depth > 0.0f);
		if (powered_mass_point_definition)
		{
			if (TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_thrust_bit))
			{
				real thrust = powered_mass_point->thrust_fraction * physics->mass;

				point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->forward, thrust, (real_point3d *)&mass_point->powered_force);
			}
			if (TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_antigrav_bit))
			{
				real_point3d point = mass_point->position;
				real_vector3d vector;
				struct collision_result collision;

				scale_vector3d(global_down3d, mass_point_definition->radius + powered_mass_point_definition->antigrav_height, &vector);
				if (collision_test_vector(_collision_test_for_vehicles_flags, &point, &vector, instance->object_index, &collision))
				{
					real ground_distance = (mass_point_definition->radius + powered_mass_point_definition->antigrav_height) * collision.t - mass_point_definition->radius;
					real orientation_fraction = pin_fraction(mass_point->up.k, powered_mass_point_definition->antigrav_normal_k0, powered_mass_point_definition->antigrav_normal_k1);
					real height_fraction = ground_distance > 0.0f ? 1.0f - ground_distance / powered_mass_point_definition->antigrav_height : 1.0f;
					real normal_component = dot_product3d(&mass_point->velocity, &collision.plane.n);
					real magnitude = powered_mass_point->antigrav_fraction * powered_mass_point_definition->antigrav_strength * orientation_fraction * physics->mass * (global_gravity * height_fraction * height_fraction - powered_mass_point_definition->antigrav_damp_fraction * normal_component);

					point_from_line3d((real_point3d *)&mass_point->powered_force, &collision.plane.n, magnitude, (real_point3d *)&mass_point->powered_force);
					SET_FLAG(mass_point->flags, _point_antigraving_bit, TRUE);
				}
			}
		}

		add_vectors3d(&mass_point->force, &mass_point->normal_force, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->ground_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->water_pressure, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->water_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->air_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->powered_force, &mass_point->force);
		cross_product3d(&mass_point->radius, &mass_point->force, &mass_point->torque);
		add_vectors3d(total_force, &mass_point->force, total_force);
		add_vectors3d(total_torque, &mass_point->torque, total_torque);
	}
}

void physics_update_new(struct physics_instance const *instance, struct powered_mass_point_datum const *powered_mass_points, struct mass_point_datum const *mass_points, real_vector3d const *total_force, real_vector3d const *total_torque)
{
	struct vehicle_datum *object = vehicle_get(instance->object_index);
	real_vector3d linear_acceleration, linear_velocity, angular_acceleration, angular_velocity;
	real_vector3d forward, up;
	real_point3d position;

	match_assert(THIS_FILE, 641, instance->physics->mass>0.0f);
	scale_vector3d(total_force, 1.0f / instance->physics->mass, &linear_acceleration);
	match_assert_valid_real_vector3d(THIS_FILE, 645, &linear_acceleration);
	add_vectors3d(&object->object.translational_velocity, &linear_acceleration, &linear_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 649, &linear_velocity);
	add_vectors3d((real_vector3d *)&object->object.position, &linear_velocity, (real_vector3d *)&position);

	{
		real_matrix3x3 rotation;
		real_matrix3x3 inertial_matrix_inverse;

		matrix3x3_from_forward_and_up(&rotation, &object->object.forward, &object->object.up);
		matrix3x3_multiply(&rotation, TAG_BLOCK_GET_ELEMENT(&instance->physics->inertial_matrix, 1, real_matrix3x3), &inertial_matrix_inverse);
		matrix3x3_multiply(&inertial_matrix_inverse, matrix3x3_transpose(&rotation, &rotation), &inertial_matrix_inverse);
		matrix3x3_transform_vector(&inertial_matrix_inverse, total_torque, &angular_acceleration);
	}
	match_assert_valid_real_vector3d(THIS_FILE, 663, &angular_acceleration);
	add_vectors3d(&object->object.angular_velocity, &angular_acceleration, &angular_velocity);

	{
		real_vector3d axis = angular_velocity;
		real angle = normalize3d(&axis);

		if (angle != 0.0f)
		{
			real_matrix4x3 rotation;

			matrix4x3_rotation_from_axis_and_angle(&rotation, &axis, sine(angle), cosine(angle));
			matrix4x3_transform_vector(&rotation, &object->object.forward, &forward);
			matrix4x3_transform_vector(&rotation, &object->object.up, &up);
			normalize3d(&forward);
			point_from_line3d((real_point3d *)&up, &forward, -dot_product3d(&up, &forward), (real_point3d *)&up);
			normalize3d(&up);
		}
		else
		{
			forward = object->object.forward;
			up = object->object.up;
		}

		match_assert_valid_real_vector3d_axes2(THIS_FILE, 689, &forward, &up);
	}

	object->object.translational_velocity = linear_velocity;
	object->object.angular_velocity = angular_velocity;

	if (debug_physics_disable_penetration_freeze)
	{
		object_set_position(instance->object_index, &position, &forward, &up);
	}
	else
	if (debug_physics_disable_penetration_freeze)
	{
		object_set_position(instance->object_index, &position, &forward, &up);
	}
	else
	{
		real_matrix4x3 world_matrix;
		real_point3d negative_center_of_mass;
		short mass_point_index;

		matrix4x3_from_point_and_vectors(&world_matrix, &position, &forward, &up);
		set_real_point3d(&negative_center_of_mass, -instance->physics->center_of_mass.x, -instance->physics->center_of_mass.y, -instance->physics->center_of_mass.z);
		matrix4x3_transform_point(&world_matrix, &negative_center_of_mass, &negative_center_of_mass);
		world_matrix.position = negative_center_of_mass;

		for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
		{
			struct mass_point_definition const *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&instance->physics->mass_points, mass_point_index, struct mass_point_definition);
			struct mass_point_datum const *mass_point = &mass_points[mass_point_index];
			real_point3d new_position;
			real_vector3d vector;
			struct collision_result collision;

			matrix4x3_transform_point(&world_matrix, &mass_point_definition->position, &new_position);
			vector_from_points3d(&mass_point->position, &new_position, &vector);
			if (collision_test_vector(_collision_test_for_vehicles_flags, &mass_point->position, &vector, instance->object_index, &collision))
			{
				break;
			}
		}

		if (mass_point_index >= instance->physics->mass_points.count)
		{
			object_set_position(instance->object_index, &position, &forward, &up);
		}
	}

	{
		short mass_points_at_rest_count = 0;
		short mass_points_on_ground_count = 0;
		short mass_points_on_volatile_surface_count = 0;
		short mass_points_in_water_count = 0;
		short mass_point_index;

		for (mass_point_index = 0; mass_point_index < instance->physics->mass_points.count; mass_point_index++)
		{
			struct mass_point_datum const *mass_point = &mass_points[mass_point_index];

			mass_points_at_rest_count += TEST_FLAG(mass_point->flags, _point_at_rest_bit);
			mass_points_on_ground_count += TEST_FLAG(mass_point->flags, _point_on_ground_bit);
			mass_points_on_volatile_surface_count += TEST_FLAG(mass_point->flags, _point_on_volatile_surface_bit);
			mass_points_in_water_count += TEST_FLAG(mass_point->flags, _point_in_water_bit);
		}

		SET_FLAG(object->object.flags, _object_at_rest_bit, mass_points_at_rest_count == instance->physics->mass_points.count && mass_points_on_ground_count >= 3 && !mass_points_on_volatile_surface_count &&
			magnitude_squared3d(&linear_velocity) <= SECONDS_PER_TICK * SECONDS_PER_TICK &&
			magnitude_squared3d(&angular_velocity) <= (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK) * (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK) &&
			magnitude_squared3d(&linear_acceleration) <= (0.5f * SECONDS_PER_TICK * SECONDS_PER_TICK) * (0.5f * SECONDS_PER_TICK * SECONDS_PER_TICK) &&
			magnitude_squared3d(&angular_acceleration) <= (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK * SECONDS_PER_TICK) * (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK * SECONDS_PER_TICK));
		SET_FLAG(object->object.flags, _object_on_ground_bit, mass_points_on_ground_count > 0);
		SET_FLAG(object->object.flags, _object_on_media_bit, mass_points_in_water_count > 0);
		SET_FLAG(object->object.flags, _object_partially_under_media_bit, mass_points_in_water_count > 0);
		SET_FLAG(object->object.flags, _object_wholly_under_media_bit, mass_points_in_water_count == instance->physics->mass_points.count);
	}
}

static void physics_update_old(long object_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points, real_vector3d const *magic_force, real_vector3d const *magic_torque)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	struct physics_definition *physics = physics_definition_get(definition->object.physics.index);
	real gravity = global_gravity * physics->gravity_scale;
	short mass_points_at_rest_count = 0;
	short mass_points_on_ground_count = 0;
	short mass_points_on_volatile_surface_count = 0;
	short mass_points_in_water_count = 0;
	real_matrix4x3 world_matrix;
	real_vector3d total_force, total_torque, translational_acceleration, angular_acceleration;
	short mass_point_index;

	matrix4x3_from_point_and_vectors(&world_matrix, &object->object.position, &object->object.forward, &object->object.up);
	set_real_vector3d(&total_force, 0.0f, 0.0f, -physics->mass * gravity);
	set_real_vector3d(&total_torque, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&translational_acceleration, 0.0f, 0.0f, 0.0f);
	set_real_vector3d(&angular_acceleration, 0.0f, 0.0f, 0.0f);
	if (powered_mass_points)
	{
		short powered_mass_point_index;

		for (powered_mass_point_index = 0; powered_mass_point_index < physics->powered_mass_points.count; powered_mass_point_index++)
		{
			struct powered_mass_point_datum *powered_mass_point = &powered_mass_points[powered_mass_point_index];

			matrix4x3_rotation_from_quaternion(&powered_mass_point->rotation_matrix, &powered_mass_point->rotation);
			matrix4x3_transpose(&powered_mass_point->rotation_matrix);
		}
	}
	csmemset(mass_points, 0, sizeof(struct mass_point_datum) * physics->mass_points.count);
	if (magic_force)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 889, magic_force);
		add_vectors3d(&total_force, magic_force, &total_force);
	}
	if (magic_torque)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 895, magic_torque);
		add_vectors3d(&total_torque, magic_torque, &total_torque);
	}

	for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
	{
		struct mass_point_definition const *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, struct mass_point_definition);
		struct mass_point_datum *mass_point = &mass_points[mass_point_index];
		struct powered_mass_point_definition const *powered_mass_point_definition = mass_point_definition->powered_mass_point_index != NONE && powered_mass_points ? TAG_BLOCK_GET_ELEMENT(&physics->powered_mass_points, mass_point_definition->powered_mass_point_index, struct powered_mass_point_definition) : NULL;
		struct powered_mass_point_datum const *powered_mass_point = powered_mass_point_definition ? &powered_mass_points[mass_point_definition->powered_mass_point_index] : NULL;
		real_point3d offset_from_center_of_mass;

		mass_point->flags = 0;
		vector_from_points3d(&physics->center_of_mass, &mass_point_definition->position, (real_vector3d *)&offset_from_center_of_mass);
		matrix4x3_transform_point(&world_matrix, &offset_from_center_of_mass, &mass_point->position);
		if (powered_mass_point)
		{
			real_matrix4x3 powered_world_matrix;

			matrix4x3_multiply(&world_matrix, &powered_mass_point->rotation_matrix, &powered_world_matrix);
			matrix4x3_transform_normal(&powered_world_matrix, &mass_point_definition->forward, &mass_point->forward);
			matrix4x3_transform_normal(&powered_world_matrix, &mass_point_definition->up, &mass_point->up);
		}
		else
		{
			matrix4x3_transform_normal(&world_matrix, &mass_point_definition->forward, &mass_point->forward);
			matrix4x3_transform_normal(&world_matrix, &mass_point_definition->up, &mass_point->up);
		}
		scenario_location_from_point(&mass_point->location, &mass_point->position);
		vector_from_points3d(&object->object.position, &mass_point->position, &mass_point->radius);
		cross_product3d(&object->object.angular_velocity, &mass_point->radius, &mass_point->velocity);
		add_vectors3d(&mass_point->velocity, &object->object.translational_velocity, &mass_point->velocity);
		compute_ground_plane(object_index, mass_point, mass_point_definition);
		mass_point->water_depth = scenario_location_water_depth(&mass_point->location, &mass_point->position);

		if (mass_point->ground_depth > 0.0f && physics->ground_depth > 0.0f)
		{
			real normal_speed = dot_product3d(&mass_point->velocity, &mass_point->ground_plane.n);
			real ground_friction_magnitude;

			mass_point->normal_force_magnitude = (global_gravity * mass_point->ground_depth / physics->ground_depth - normal_speed * physics->ground_damp_fraction) * physics->mass;
			scale_vector3d(&mass_point->ground_plane.n, mass_point->normal_force_magnitude, &mass_point->normal_force);
			ground_friction_magnitude = -physics->ground_friction * mass_point_definition->mass;
			point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->ground_plane.n, -normal_speed, (real_point3d *)&mass_point->velocity_relative_to_ground);
			scale_vector3d(&mass_point->velocity_relative_to_ground, ground_friction_magnitude, &mass_point->ground_friction.friction);

			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_ground_friction_bit) && powered_mass_point->ground_friction_velocity != 0.0f)
			{
				real ground_normal_fraction = pin_fraction(mass_point->ground_plane.n.k, physics->ground_normal_k0, physics->ground_normal_k1);
				real up_projection = dot_product3d(&mass_point->up, &mass_point->ground_plane.n);
				real pinned_up_fraction = PIN(up_projection, 0.0f, 1.0f);
				real powered_friction_scale = ground_normal_fraction * ground_normal_fraction * pinned_up_fraction * pinned_up_fraction * ground_friction_magnitude;
				real_vector3d desired_velocity, velocity_parallel;
				real desired_normal_component;

				scale_vector3d(&mass_point->forward, -powered_mass_point->ground_friction_velocity, &desired_velocity);
				desired_normal_component = dot_product3d(&desired_velocity, &mass_point->ground_plane.n);
				point_from_line3d((real_point3d *)&desired_velocity, &mass_point->ground_plane.n, -desired_normal_component, (real_point3d *)&velocity_parallel);
				add_vectors3d(&mass_point->velocity_relative_to_ground, &velocity_parallel, &mass_point->velocity_relative_to_ground);
				point_from_line3d((real_point3d *)&mass_point->ground_friction.friction, &velocity_parallel, powered_friction_scale, (real_point3d *)&mass_point->ground_friction.friction);
			}
			if (mass_point->ground_material_type != _material_type_ice)
			{
				friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->ground_friction, &mass_point->forward, &mass_point->up);
			}
			else
			{
				friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale * 0.125f, mass_point_definition->friction_perpendicular_scale * 0.125f, &mass_point->ground_friction, &mass_point->forward, &mass_point->up);
			}
		}

		if (mass_point->water_depth > 0.0f)
		{
			real water_fraction = mass_point->water_depth < physics->water_depth ? mass_point->water_depth / physics->water_depth : 1.0f;

			if (mass_point_definition->density > 0.0f && physics->water_depth > 0.0f)
			{
				mass_point->water_pressure_magnitude = water_fraction * physics->water_density / mass_point_definition->density * mass_point_definition->mass * gravity;
				set_real_vector3d(&mass_point->water_pressure, 0.0f, 0.0f, mass_point->water_pressure_magnitude);
			}
			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_water_friction_bit) && powered_mass_point->water_friction_velocity != 0.0f)
			{
				real_vector3d velocity;

				point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->forward, -powered_mass_point->water_friction_velocity, (real_point3d *)&velocity);
				scale_vector3d(&velocity, -physics->water_friction * mass_point_definition->mass, &mass_point->water_friction.friction);
			}
			else
			{
				scale_vector3d(&mass_point->velocity, -physics->water_friction * mass_point_definition->mass, &mass_point->water_friction.friction);
			}
			friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->water_friction, &mass_point->forward, &mass_point->up);

			if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_water_lift_bit) && powered_mass_point->water_lift_ratio != 0.0f)
			{
				real speed = fabs(dot_product3d(&mass_point->velocity, &mass_point->forward));
				real lift = water_fraction * powered_mass_point->water_lift_ratio * physics->mass * speed;

				point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->up, lift, (real_point3d *)&mass_point->powered_force);
			}
		}

		if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_air_friction_bit) && powered_mass_point->air_friction_velocity != 0.0f)
		{
			real_vector3d velocity;

			point_from_line3d((real_point3d *)&mass_point->velocity, &mass_point->forward, -powered_mass_point->air_friction_velocity, (real_point3d *)&velocity);
			scale_vector3d(&velocity, -physics->air_friction * mass_point_definition->mass, &mass_point->air_friction.friction);
		}
		else
		{
			scale_vector3d(&mass_point->velocity, -physics->air_friction * mass_point_definition->mass, &mass_point->air_friction.friction);
		}
		friction_evaluate(mass_point_definition->friction_type, mass_point_definition->friction_parallel_scale, mass_point_definition->friction_perpendicular_scale, &mass_point->air_friction, &mass_point->forward, &mass_point->up);
		if (powered_mass_point_definition && TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_air_lift_bit) && powered_mass_point->air_lift_ratio != 0.0f)
		{
			real speed = fabs(dot_product3d(&mass_point->velocity, &mass_point->forward));
			real lift = powered_mass_point->air_lift_ratio * physics->mass * speed;

			point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->up, lift, (real_point3d *)&mass_point->powered_force);
		}

		SET_FLAG(mass_point->flags, _point_at_rest_bit, dot_product3d(&mass_point->velocity, &mass_point->velocity) < SECONDS_PER_TICK * SECONDS_PER_TICK);
		SET_FLAG(mass_point->flags, _point_on_ground_bit, mass_point->ground_depth > 0.0f);
		SET_FLAG(mass_point->flags, _point_in_water_bit, mass_point->water_depth > 0.0f);
		mass_points_at_rest_count += TEST_FLAG(mass_point->flags, _point_at_rest_bit);
		mass_points_on_ground_count += TEST_FLAG(mass_point->flags, _point_on_ground_bit);
		mass_points_on_volatile_surface_count += TEST_FLAG(mass_point->flags, _point_on_volatile_surface_bit);
		mass_points_in_water_count += TEST_FLAG(mass_point->flags, _point_in_water_bit);
		if (powered_mass_point_definition)
		{
			if (TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_thrust_bit))
			{
				real thrust = powered_mass_point->thrust_fraction * physics->mass;

				point_from_line3d((real_point3d *)&mass_point->powered_force, &mass_point->forward, thrust, (real_point3d *)&mass_point->powered_force);
			}
			if (TEST_FLAG(powered_mass_point_definition->flags, _powered_mass_point_antigrav_bit))
			{
				real_point3d point = mass_point->position;
				real_vector3d vector;
				struct collision_result collision;

				scale_vector3d(global_down3d, mass_point_definition->radius + powered_mass_point_definition->antigrav_height, &vector);
				if (collision_test_vector(_collision_test_for_vehicles_flags, &point, &vector, object_index, &collision))
				{
					real ground_distance = (mass_point_definition->radius + powered_mass_point_definition->antigrav_height) * collision.t - mass_point_definition->radius;
					real orientation_fraction = pin_fraction(mass_point->up.k, powered_mass_point_definition->antigrav_normal_k0, powered_mass_point_definition->antigrav_normal_k1);
					real height_fraction = ground_distance > 0.0f ? 1.0f - ground_distance / powered_mass_point_definition->antigrav_height : 1.0f;
					real normal_component = dot_product3d(&mass_point->velocity, &collision.plane.n);
					real magnitude = powered_mass_point->antigrav_fraction * powered_mass_point_definition->antigrav_strength * orientation_fraction * physics->mass * (global_gravity * height_fraction * height_fraction - powered_mass_point_definition->antigrav_damp_fraction * normal_component);

					point_from_line3d((real_point3d *)&mass_point->powered_force, &collision.plane.n, magnitude, (real_point3d *)&mass_point->powered_force);
				}
			}
		}

		add_vectors3d(&mass_point->force, &mass_point->normal_force, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->ground_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->water_pressure, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->water_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->air_friction.friction, &mass_point->force);
		add_vectors3d(&mass_point->force, &mass_point->powered_force, &mass_point->force);
		cross_product3d(&mass_point->radius, &mass_point->force, &mass_point->torque);
		add_vectors3d(&total_force, &mass_point->force, &total_force);
		add_vectors3d(&total_torque, &mass_point->torque, &total_torque);
	}

	if (physics->mass != 0.0f)
	{
		scale_vector3d(&total_force, 1.0f / physics->mass, &translational_acceleration);
	}
	{
		real_vector3d torque_axle = total_torque;

		if (normalize3d(&torque_axle) != 0.0f)
		{
			real moment = 0.0f;

			short mass_point_index;

			for (mass_point_index = 0; mass_point_index < physics->mass_points.count; mass_point_index++)
			{
				struct mass_point_definition const *mass_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->mass_points, mass_point_index, struct mass_point_definition);
				struct mass_point_datum *mass_point = &mass_points[mass_point_index];
				real_vector3d perpendicular;

				point_from_line3d((real_point3d *)&mass_point->radius, &torque_axle, -dot_product3d(&mass_point->radius, &torque_axle), (real_point3d *)&perpendicular);
				moment += physics->moment * mass_point_definition->mass * (0.4f * mass_point_definition->radius * mass_point_definition->radius + magnitude_squared3d(&perpendicular));
			}
			if (moment != 0.0f)
			{
				scale_vector3d(&total_torque, 1.0f / moment, &angular_acceleration);
			}
		}
	}

	match_assert_valid_real_vector3d(THIS_FILE, 1173, &translational_acceleration);
	add_vectors3d(&object->object.translational_velocity, &translational_acceleration, &object->object.translational_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 1177, &angular_acceleration);
	add_vectors3d(&object->object.angular_velocity, &angular_acceleration, &object->object.angular_velocity);
	{
		real_point3d new_position;
		struct location new_location;

		add_vectors3d((real_vector3d *)&object->object.position, &object->object.translational_velocity, (real_vector3d *)&new_position);
		scenario_location_from_line(&new_location, &object->object.location, &object->object.position, &new_position);
		object_translate(object_index, &new_position, &new_location);
	}
	{
		real_vector3d axis = object->object.angular_velocity;
		real angle = normalize3d(&axis);

		if (angle != 0.0f)
		{
			real sine_angle = sine(angle);
			real cosine_angle = cosine(angle);

			rotate_vector_about_axis(&object->object.forward, &axis, sine_angle, cosine_angle);
			rotate_vector_about_axis(&object->object.up, &axis, sine_angle, cosine_angle);
			normalize3d(&object->object.forward);
			point_from_line3d((real_point3d *)&object->object.up, &object->object.forward, -dot_product3d(&object->object.up, &object->object.forward), (real_point3d *)&object->object.up);
			normalize3d(&object->object.up);
		}
	}

	{
		real const translational_velocity_threshold_squared = SECONDS_PER_TICK * SECONDS_PER_TICK;
		real const angular_velocity_threshold = (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK) * (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK);
		real const translational_acceleration_threshold = (0.5f * SECONDS_PER_TICK * SECONDS_PER_TICK) * (0.5f * SECONDS_PER_TICK * SECONDS_PER_TICK);
		real const angular_acceleration_squared_threshold = (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK * SECONDS_PER_TICK) * (DEGREES_TO_RADIANS(90.0f) * SECONDS_PER_TICK * SECONDS_PER_TICK);
		real translational_velocity_squared = magnitude_squared3d(&object->object.translational_velocity);
		real angular_velocity_squared = magnitude_squared3d(&object->object.angular_velocity);
		real translational_acceleration_squared = magnitude_squared3d(&translational_acceleration);
		real angular_acceleration_squared = magnitude_squared3d(&angular_acceleration);

		SET_FLAG(object->object.flags, _object_at_rest_bit, mass_points_at_rest_count == physics->mass_points.count && mass_points_on_ground_count >= 3 && !mass_points_on_volatile_surface_count &&
			translational_velocity_squared <= translational_velocity_threshold_squared && angular_velocity_squared <= angular_velocity_threshold &&
			translational_acceleration_squared <= translational_acceleration_threshold && angular_acceleration_squared <= angular_acceleration_squared_threshold);
	}
	SET_FLAG(object->object.flags, _object_on_ground_bit, mass_points_on_ground_count > 0);
	SET_FLAG(object->object.flags, _object_on_media_bit, mass_points_in_water_count > 0);
	SET_FLAG(object->object.flags, _object_partially_under_media_bit, mass_points_in_water_count > 0);
	SET_FLAG(object->object.flags, _object_wholly_under_media_bit, mass_points_in_water_count == physics->mass_points.count);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1229, &object->object.forward, &object->object.up);
}

void physics_update(long object_index, struct powered_mass_point_datum *powered_mass_points, struct mass_point_datum *mass_points, real_vector3d const *magic_force, real_vector3d const *magic_torque)
{
	struct object_datum *object = object_get(object_index);
	struct object_definition *definition = object_definition_get(object->definition_index);
	struct physics_definition *physics = physics_definition_get(definition->object.physics.index);

	if (physics->radius > 0.0f)
	{
		physics_update_old(object_index, powered_mass_points, mass_points, magic_force, magic_torque);
	}
	else
	{
		struct physics_instance instance;
		real_vector3d total_force, total_torque;

		physics_instance_new(&instance, object_index);
		if (powered_mass_points)
		{
			short powered_mass_point_index;

			for (powered_mass_point_index = 0; powered_mass_point_index < physics->powered_mass_points.count; powered_mass_point_index++)
			{
				struct powered_mass_point_datum *powered_mass_point = &powered_mass_points[powered_mass_point_index];

				matrix4x3_rotation_from_quaternion(&powered_mass_point->rotation_matrix, &powered_mass_point->rotation);
				matrix4x3_transpose(&powered_mass_point->rotation_matrix);
			}
		}
		physics_compute_new(&instance, powered_mass_points, mass_points, &total_force, &total_torque);

		if (magic_force)
		{
			match_assert_valid_real_vector3d(THIS_FILE, 254, magic_force);
			add_vectors3d(&total_force, magic_force, &total_force);
		}
		if (magic_torque)
		{
			match_assert_valid_real_vector3d(THIS_FILE, 260, magic_torque);
			add_vectors3d(&total_torque, magic_torque, &total_torque);
		}
		physics_update_new(&instance, powered_mass_points, mass_points, &total_force, &total_torque);
	}
}
