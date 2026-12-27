#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/materials.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collisions.h"
#include "physics/havok_utilities.h"
#include "physics/havok_vehicle_physics.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "render/render_debug.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_vehicle_physics.cpp"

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
