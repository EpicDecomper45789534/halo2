#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
__declspec(noinline) real normalize3d(real_vector3d *v);
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "physics/havok_utilities.h"
#include "physics/havok_vehicle_physics.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/impacts.h"
#include "physics/physics_constants.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

#include <string.h>
#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_vehicle_physics.cpp"

/* ---------- prototypes */

bool havok_vehicle_physics_compute(s_havok_vehicle_physics_instance *instance, real_vector3d *total_force, real_vector3d *total_torque);
static long havok_vehicle_physics_update_contact_description(s_havok_vehicle_physics_instance *instance, c_impact::s_contact_description const *contact_description, real_vector3d const *effect_direction, real grinding_magnitude, bool breaking);
void havok_vehicle_physics_remove_impacts_for_friction_point_index(s_havok_vehicle_physics_instance const *instance, long friction_point_index, bool sound_only_impacts);

/* ---------- globals */

static real const k_magic_linear_stop_acceleration_limit = 270.0f;
static real const k_magic_angular_stop_acceleration_limit = 18.0f;

/* ---------- code */

void havok_vehicle_physics_update(long vehicle_index, s_havok_vehicle_physics_instance *instance, real stopping_force_fraction, real_vector3d const *magic_force, real_vector3d const *magic_torque)
{
	real dt = game_tick_length();
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);
	real_vector3d total_force;
	real_vector3d total_torque;

	if (!havok_vehicle_physics_compute(instance, &total_force, &total_torque))
	{
		stopping_force_fraction = 0.0f;
	}

	if (magic_force != NULL)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 71, magic_force);
		add_vectors3d(&total_force, magic_force, &total_force);
	}

	if (magic_torque != NULL)
	{
		match_assert_valid_real_vector3d(THIS_FILE, 77, magic_torque);
		add_vectors3d(&total_torque, magic_torque, &total_torque);
	}

	{
		real_vector3d linear_acceleration;
		real_vector3d linear_velocity;
		real_vector3d angular_acceleration;
		real_vector3d angular_velocity;

		object_get_velocities(vehicle_index, &linear_velocity, &angular_velocity);

		match_assert(THIS_FILE, 92, instance->mass>0.0f);

		scale_vector3d(&total_force, 1.0f / instance->mass, &linear_acceleration);

		{
			real_matrix3x3 rotation;
			real_matrix3x3 inertial_matrix_inverse;

			havok_component->get_rigid_body_inverse_inertia_tensor(0, &inertial_matrix_inverse);
			rotation = instance->world_matrix.matrix3x3;
			matrix3x3_multiply(&rotation, &inertial_matrix_inverse, &inertial_matrix_inverse);
			matrix3x3_multiply(&inertial_matrix_inverse, matrix3x3_transpose(&rotation, &rotation), &inertial_matrix_inverse);
			matrix3x3_transform_vector(&inertial_matrix_inverse, &total_torque, &angular_acceleration);
		}

		match_assert_valid_real_vector3d(THIS_FILE, 109, &linear_acceleration);
		point_from_line3d((real_point3d *)&linear_velocity, &linear_acceleration, dt, (real_point3d *)&linear_velocity);

		match_assert_valid_real_vector3d(THIS_FILE, 113, &angular_acceleration);
		point_from_line3d((real_point3d *)&angular_velocity, &angular_acceleration, dt, (real_point3d *)&angular_velocity);

		if (stopping_force_fraction > 0.0f)
		{
			real_vector3d magic_linear_stop_acceleration;
			real_vector3d magic_angular_stop_acceleration;

			scale_vector3d(&linear_velocity, -stopping_force_fraction / dt, &magic_linear_stop_acceleration);
			magic_linear_stop_acceleration.k = 0.0f;
			limit3d(&magic_linear_stop_acceleration, k_magic_linear_stop_acceleration_limit);

			scale_vector3d(&angular_velocity, -stopping_force_fraction / dt, &magic_angular_stop_acceleration);
			limit3d(&magic_angular_stop_acceleration, k_magic_angular_stop_acceleration_limit);

			point_from_line3d((real_point3d *)&linear_velocity, &magic_linear_stop_acceleration, dt, (real_point3d *)&linear_velocity);
			point_from_line3d((real_point3d *)&angular_velocity, &magic_angular_stop_acceleration, dt, (real_point3d *)&angular_velocity);
		}

		object_set_velocities(vehicle_index, &linear_velocity, &angular_velocity);
	}

	vehicle->vehicle.slipping_wheels_bit_vector = 0;

	for (long friction_point_index = 0; friction_point_index < instance->physics->friction_points.count && friction_point_index < 0x10000; friction_point_index++)
	{
		s_friction_vehicle_physics_point_datum const *friction_point = &instance->friction_points[friction_point_index];

		SET_BIT(vehicle->vehicle.slipping_wheels_bit_vector, friction_point_index, friction_point->sliding || !friction_point->on_ground);
	}
}

bool havok_vehicle_physics_instance_new(s_havok_vehicle_physics_instance *instance, long vehicle_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	match_assert(THIS_FILE, 158, vehicle);
	vehicle_definition const *vehicle_definition = (::vehicle_definition const *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	match_assert(THIS_FILE, 160, vehicle_definition);
	s_havok_vehicle_physics_definition const *physics = &vehicle_definition->vehicle.physics;
	bool result = false;

	match_assert(THIS_FILE, 164, instance!=NULL);

	if (vehicle->object.havok_component_index != NONE)
	{
		match_assert(THIS_FILE, 168, physics);

		c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);
		long const rigid_body_index = 0;

		if (!TEST_BIT(physics->flags, _havok_vehicle_physics_definition_invalid_bit) && havok_component->get_rigid_body_count() > 0)
		{
			real_vector3d translational_velocity;
			real_rectangle3d aabb;

			object_get_velocities(vehicle_index, &translational_velocity, NULL);
			havok_component->get_rigid_body_inertia_tensor(rigid_body_index, &instance->inertia_tensor);
			havok_component->get_rigid_body_world_center_of_mass(rigid_body_index, &instance->world_center_of_mass);

			instance->vehicle_index = vehicle_index;
			instance->physics = physics;
			instance->mass = havok_component->get_rigid_body_mass(rigid_body_index);
			instance->wheel_total_frictional_torque = 0.0f;

			object_get_world_matrix(vehicle_index, &instance->world_matrix);
			matrix4x3_inverse_transform_vector(&instance->world_matrix, &translational_velocity, &instance->local_velocity_direction);
			normalize3d(&instance->local_velocity_direction);

			instance->steering = 0.0f;
			instance->throttle = vehicle->unit.throttle;

			memset(instance->anti_gravity_points, 0, sizeof(s_anti_gravity_vehicle_physics_point_datum) * physics->anti_gravity_points.count);
			memset(instance->friction_points, 0, sizeof(s_friction_vehicle_physics_point_datum) * physics->friction_points.count);

			{
				object_region_information *region_information;
				long region_count;

				object_get_region_information(vehicle_index, &region_count, NULL, NULL, &region_information);

				match_assert(THIS_FILE, 205, IN_RANGE(physics->friction_points.count, 0, k_maximum_anti_gravity_points_per_vehicle_physics_definition));

				for (long anti_gravity_point_index = 0; anti_gravity_point_index < physics->anti_gravity_points.count; anti_gravity_point_index++)
				{
					s_anti_gravity_point_definition const *anti_gravity_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->anti_gravity_points, anti_gravity_point_index, s_anti_gravity_point_definition const);
					object_marker marker;
					short count = NONE;

					count = object_get_markers_by_string_id(vehicle_index, anti_gravity_point_definition->marker_name, &marker, 1);

					match_vassert(THIS_FILE, 216, count == 1, "if count were anything but one _havok_vehicle_physics_definition_invalid_bit would be true");

					instance->anti_gravity_points[anti_gravity_point_index].rotation_matrix = instance->world_matrix;
					instance->anti_gravity_points[anti_gravity_point_index].position = marker.matrix.position;
					instance->anti_gravity_points[anti_gravity_point_index].local_offset = marker.node_matrix.position;
					instance->anti_gravity_points[anti_gravity_point_index].valid = marker.node_index == 0;
				}

				match_assert(THIS_FILE, 224, IN_RANGE(physics->friction_points.count, 0, k_maximum_friction_points_per_vehicle_physics_definition));

				for (long friction_point_index = 0; friction_point_index < physics->friction_points.count; friction_point_index++)
				{
					s_friction_point_definition const *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&physics->friction_points, friction_point_index, s_friction_point_definition const);
					object_marker marker;
					short count = object_get_markers_by_string_id(vehicle_index, friction_point_definition->marker_name, &marker, 1);

					count = object_get_markers_by_string_id(vehicle_index, friction_point_definition->marker_name, &marker, 1);

					match_vassert(THIS_FILE, 234, count == 1, "if count were anything but one _havok_vehicle_physics_definition_invalid_bit would be true");

					instance->friction_points[friction_point_index].rotation_matrix = instance->world_matrix;
					instance->friction_points[friction_point_index].position = marker.matrix.position;
					instance->friction_points[friction_point_index].emergency_braking = friction_point_definition->flags.test(_friction_point_attached_to_e_brake_bit) && vehicle->vehicle.flags.test(_vehicle_control_e_brake_bit);

					if (friction_point_definition->flags.test(_friction_point_can_be_destroyed_bit) && friction_point_definition->destroyed_runtime_region_index != NONE)
					{
						match_assert(THIS_FILE, 243, IN_RANGE(friction_point_definition->destroyed_runtime_region_index, 0, region_count-1));

						if (region_information[friction_point_definition->destroyed_runtime_region_index].region_state >= friction_point_definition->model_state_friction_point_destroyed)
						{
							instance->friction_points[friction_point_index].disabled = true;
						}
					}
				}
			}

			havok_component->move_simple_shape_phantom(&instance->world_matrix);

			if (havok_vehicle_physics_get_phantom_aabb(physics, &aabb))
			{
				havok_component->move_aabb_phantom(&instance->world_matrix, &aabb);
			}

			result = true;

			match_assert(THIS_FILE, 263, result == true);
		}
	}

	return result;
}

static long havok_vehicle_physics_update_contact_description(s_havok_vehicle_physics_instance *instance, c_impact::s_contact_description const *contact_description, real_vector3d const *effect_direction, real grinding_magnitude, bool breaking)
{
	object_datum *object = object_get(instance->vehicle_index);
	c_havok_component *havok_component = havok_component_get(object->object.havok_component_index);
	long impact_datum_index = NONE;

	match_assert(THIS_FILE, 704, contact_description!=NULL);
	match_assert(THIS_FILE, 705, effect_direction!=NULL);

	impact_datum_index = havok_component->find_impact_which_includes_contact(contact_description, false);

	if (impact_datum_index == NONE)
	{
		c_impact::e_states const state = c_impact::_state_contact;
		real const score = c_impact::calculate_score(&contact_description->world_space_position, state);

		match_assert(THIS_FILE, 713, contact_description->vehicle_friction_point_index!=NONE);

		havok_vehicle_physics_remove_impacts_for_friction_point_index(instance, contact_description->vehicle_friction_point_index, contact_description->vehicle_friction_point_sound_only);

		if (havok_component->make_space_for_new_impact(score, NONE))
		{
			c_impact *impact;

			impact_datum_index = impact_new(contact_description, state);
			impact = impact_get(impact_datum_index);
			havok_component->add_impact(impact_datum_index);
			impact->add_reference(impact_datum_index);

			match_assert(THIS_FILE, 724, impact->get_reference_count()==1);
		}
	}

	if (impact_datum_index != NONE)
	{
		c_impact *impact = impact_get(impact_datum_index);

		if (!contact_description->vehicle_friction_point_sound_only)
		{
			impact->update_vehicle_impact(impact_datum_index, contact_description, effect_direction, grinding_magnitude, breaking);
		}
	}

	return impact_datum_index;
}

void havok_vehicle_physics_remove_impacts_for_friction_point_index(s_havok_vehicle_physics_instance const *instance, long friction_point_index, bool sound_only_impacts)
{
	vehicle_datum *vehicle = vehicle_get(instance->vehicle_index);
	c_havok_component *havok_component = havok_component_get(vehicle->object.havok_component_index);

	if (!sound_only_impacts)
	{
		for (long impact_index = 0; impact_index < havok_component->get_impact_count(); impact_index++)
		{
			long impact_datum_index = havok_component->get_impact_datum_index(impact_index);
			c_impact *impact = impact_get(impact_datum_index);

			if (impact->get_reference_count() > 0 && impact->get_vehicle_friction_point_index() == friction_point_index)
			{
				impact->remove_reference(impact_datum_index);
			}
		}
	}
}

void havok_vehicle_physics_render_debug(s_havok_vehicle_physics_instance *instance)
{
	match_assert(THIS_FILE, 883, instance != NULL);

	vehicle_datum *vehicle = vehicle_get(instance->vehicle_index);
	match_assert(THIS_FILE, 886, vehicle);
	vehicle_definition const *vehicle_definition = (::vehicle_definition const *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

	if (vehicle->object.havok_component_index != NONE)
	{
		match_assert(THIS_FILE, 891, vehicle_definition);

		s_havok_vehicle_physics_definition const *physics = &vehicle_definition->vehicle.physics;
		match_assert(THIS_FILE, 894, physics);
		s_havok_sphere_test spheres[k_maximum_friction_points_per_vehicle_physics_definition];

		match_assert(THIS_FILE, 898, physics->friction_points.count<=k_maximum_friction_points_per_vehicle_physics_definition);

		if (physics->friction_points.count > 0)
		{
			havok_calculate_features_in_simple_shape_phantom(vehicle->object.havok_component_index, physics->ground_maximum_slope1, spheres, physics->friction_points.count);
		}

		for (long friction_point_index = 0; friction_point_index < instance->physics->friction_points.count; friction_point_index++)
		{
			s_friction_vehicle_physics_point_datum const *friction_point = &instance->friction_points[friction_point_index];

			if (!friction_point->disabled)
			{
				s_friction_point_definition const *friction_point_definition = TAG_BLOCK_GET_ELEMENT(&instance->physics->friction_points, friction_point_index, s_friction_point_definition const);

				bool const slipping = TEST_BIT(vehicle->vehicle.slipping_wheels_bit_vector, friction_point_index);

				render_debug_sphere(true, &friction_point->position, friction_point_definition->radius, slipping ? global_real_argb_red : global_real_argb_blue);

				if (spheres[friction_point_index].hit)
				{
					render_debug_vector(true, &spheres[friction_point_index].collision_point, &spheres[friction_point_index].collision_normal, 0.35f, global_real_argb_red);
					render_debug_circle(true, &spheres[friction_point_index].collision_point, &spheres[friction_point_index].collision_normal, 0.3f, global_real_argb_darkgreen);
				}
			}
		}

		for (long anti_gravity_point_index = 0; anti_gravity_point_index < instance->physics->anti_gravity_points.count; anti_gravity_point_index++)
		{
			collision_result collision;
			s_anti_gravity_vehicle_physics_point_datum const *anti_gravity_point = &instance->anti_gravity_points[anti_gravity_point_index];
			s_anti_gravity_point_definition const *anti_gravity_point_definition = TAG_BLOCK_GET_ELEMENT(&instance->physics->anti_gravity_points, anti_gravity_point_index, s_anti_gravity_point_definition const);
			real_vector3d vector = *global_down3d;

			scale_vector3d(&vector, (anti_gravity_point_definition->radius + anti_gravity_point_definition->antigrav_height) * -1.0f, &vector);

			bool const collides = collision_test_vector(_collision_test_for_vehicles_flags, &anti_gravity_point->position, &vector, instance->vehicle_index, NONE, &collision);

			render_debug_vector(true, &anti_gravity_point->position, &vector, 1.0f, collides ? global_real_argb_yellow : global_real_argb_blue);
		}
	}
}
