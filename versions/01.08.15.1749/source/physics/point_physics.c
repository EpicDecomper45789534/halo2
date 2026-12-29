/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/physics.h"
#include "physics/point_physics.h"
#include "physics/point_physics_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/wind.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\physics\\point_physics.c"

#define KILOGRAMS_PER_GRAM 0.001f
#define SPHERE_VOLUME_OVER_RADIUS_CUBED 4.1887903f
#define CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED 28316848.0f

#define PHYSICS_TICKS_PER_SECOND 30.0f

enum
{
	MAXIMUM_POINT_PHYSICS_COLLISIONS = 3
};

/* ---------- macros */

#define PER_SECOND(per_tick) ((real)((per_tick) * PHYSICS_TICKS_PER_SECOND))

/* ---------- prototypes */

static void render_debug_point_physics(struct point_physics_definition const *definition, real_point3d const *position, real radius);

/* ---------- globals */

TAG_REFERENCE_DEFINITION(global_point_physics_reference, POINT_PHYSICS_DEFINITION_TAG);

boolean debug_point_physics;

static real global_air_mass_over_radius_cubed;
static real global_water_mass_over_radius_cubed;

/* ---------- code */

void point_physics_initialize_for_new_map(void)
{
	global_air_mass_over_radius_cubed = KILOGRAMS_PER_GRAM * global_air_density * SPHERE_VOLUME_OVER_RADIUS_CUBED * CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED;
	global_water_mass_over_radius_cubed = KILOGRAMS_PER_GRAM * global_water_density * SPHERE_VOLUME_OVER_RADIUS_CUBED * CUBIC_CENTIMETERS_PER_WORLD_UNIT_CUBED;
}

void point_physics_dispose_from_old_map(void)
{
}

real point_physics_definition_get_mass(struct point_physics_definition const *physics, real radius)
{
	return physics->runtime_mass_over_radius_cubed * radius * radius * radius;
}

struct point_physics_definition *point_physics_definition_interpolate(struct point_physics_definition const *physics1, struct point_physics_definition const *physics2, real t, struct point_physics_definition *result)
{
	real om_t = 1.0f - t;

	match_assert(THIS_FILE, 332, physics1);
	match_assert(THIS_FILE, 333, physics2);
	match_assert(THIS_FILE, 334, t>=0.f && t<=1.f);
	match_assert(THIS_FILE, 335, result);

	result->flags = physics1->flags;
	result->density = physics1->density * om_t + physics2->density * t;
	result->runtime_water_buoyancy_scale = physics1->runtime_water_buoyancy_scale * om_t + physics2->runtime_water_buoyancy_scale * t;
	result->runtime_air_buoyancy_scale = physics1->runtime_air_buoyancy_scale * om_t + physics2->runtime_air_buoyancy_scale * t;
	result->runtime_mass_over_radius_cubed = physics1->runtime_mass_over_radius_cubed * om_t + physics2->runtime_mass_over_radius_cubed * t;
	result->air_friction = physics1->air_friction * om_t + physics2->air_friction * t;
	result->water_friction = physics1->water_friction * om_t + physics2->water_friction * t;
	result->contact_friction = physics1->contact_friction * om_t + physics2->contact_friction * t;
	result->elasticity = physics1->elasticity * om_t + physics2->elasticity * t;

	return result;
}

unsigned long point_physics_update(long flags, struct point_physics_definition const *definition, struct location *location, short force_weather_palette_index,
	real_point3d *position, real_vector3d *translational_velocity, real_vector3d const *translational_force, real_vector3d *collision_normal, short *collision_material_type, real radius, real dt)
{
	unsigned long result_flags = 0;

	match_assert_valid_real_point3d(THIS_FILE, 185, position);
	match_assert_valid_real_vector3d(THIS_FILE, 186, translational_velocity);
	match_assert(THIS_FILE, 187, !translational_force || valid_real_vector3d(translational_force));
	match_assert(THIS_FILE, 188, radius>=0.f);

	if (dt != 0.0f)
	{
		real radius2 = radius * radius;
		real radius3 = radius2 * radius;
		real mass = definition->runtime_mass_over_radius_cubed;
		real_vector3d local_velocity;
		unsigned long wind_flags = 0;
		real velocity_fraction_lost;
		real dt_over_mass;
		real buoyancy_scale;
		real friction;
		boolean under_water;

		SET_FLAG(wind_flags, _scenario_current_simple_bit, TEST_FLAG(definition->flags, _point_physics_simple_wind_bit));
		SET_FLAG(wind_flags, _scenario_current_damped_bit, TEST_FLAG(definition->flags, _point_physics_damped_wind_bit));

		if (TEST_FLAG(flags, _point_physics_ignore_position_bit))
		{
			under_water = TEST_FLAG(flags, _point_physics_ignore_position_under_water_bit);
			scenario_get_current_from_weather_palette(position, &local_velocity, wind_flags, force_weather_palette_index);
		}
		else
		{
			under_water = scenario_get_current(location, position, &local_velocity, wind_flags);
		}

		if (under_water)
		{
			mass += global_water_mass_over_radius_cubed;
			buoyancy_scale = definition->runtime_water_buoyancy_scale;
			friction = definition->water_friction * radius2;
			SET_FLAG(result_flags, _point_physics_in_water_bit, TRUE);
		}
		else
		{
			mass += global_air_mass_over_radius_cubed;
			buoyancy_scale = definition->runtime_air_buoyancy_scale;
			friction = definition->air_friction * radius2;
			SET_FLAG(result_flags, _point_physics_in_air_bit, TRUE);
		}

		mass *= radius3;
		dt_over_mass = dt / mass;

		if (TEST_FLAG(definition->flags, _point_physics_no_gravity_bit))
		{
			buoyancy_scale = 0.0f;
		}

		if (translational_force && mass != 0.0f)
		{
			translational_velocity->i += translational_force->i * dt_over_mass;
			translational_velocity->j += translational_force->j * dt_over_mass;
			translational_velocity->k += translational_force->k * dt_over_mass;
		}

		translational_velocity->k += PER_SECOND(PER_SECOND(global_gravity)) * buoyancy_scale * dt;

		velocity_fraction_lost = mass == 0.0f ? (friction == 0.0f ? 0.0f : 1.0f) : PIN(dt_over_mass * friction, 0.0f, 1.0f);

		translational_velocity->i += velocity_fraction_lost * (local_velocity.i - translational_velocity->i);
		translational_velocity->j += velocity_fraction_lost * (local_velocity.j - translational_velocity->j);
		translational_velocity->k += velocity_fraction_lost * (local_velocity.k - translational_velocity->k);

		{
			unsigned long collision_flags = FLAG(_collision_test_front_facing_surfaces_bit);
			short collision_count;

			SET_FLAG(collision_flags, _collision_test_media_bit, TEST_FLAG(definition->flags, _point_physics_water_collisions_bit) && !TEST_FLAG(flags, _point_physics_force_no_collisions_bit));
			SET_FLAG(collision_flags, _collision_test_structure_bit, TEST_FLAG(definition->flags, _point_physics_structure_collisions_bit) && !TEST_FLAG(flags, _point_physics_force_no_collisions_bit));

			global_current_collision_user = _collision_user_point_physics;

			for (collision_count = 0; dt != 0.0f && collision_count < MAXIMUM_POINT_PHYSICS_COLLISIONS; collision_count++)
			{
				struct collision_result collision;
				real_vector3d displacement;

				displacement.i = translational_velocity->i * dt;
				displacement.j = translational_velocity->j * dt;
				displacement.k = translational_velocity->k * dt;

				if (collision_test_vector(collision_flags, position, &displacement, NONE, &collision))
				{
					real push_out_distance = MIN(radius, 0.005f);
					real_vector3d velocity_parallel;
					real_vector3d velocity_perpendicular;

					if (collision.type == _collision_result_media)
					{
						SET_FLAG(result_flags, _point_physics_collided_with_water_bit, TRUE);
					}
					else if (collision.type == _collision_result_structure)
					{
						SET_FLAG(result_flags, _point_physics_collided_with_structure_bit, TRUE);
					}

					if (collision_normal)
					{
						*collision_normal = collision.plane.n;
					}

					if (collision_material_type)
					{
						*collision_material_type = collision.material_type;
					}

					component_vectors_from_normal3d(translational_velocity, &collision.plane.n, &velocity_parallel, &velocity_perpendicular);

					translational_velocity->i = (1.0f - definition->contact_friction) * velocity_perpendicular.i - definition->elasticity * velocity_parallel.i;
					translational_velocity->j = (1.0f - definition->contact_friction) * velocity_perpendicular.j - definition->elasticity * velocity_parallel.j;
					translational_velocity->k = (1.0f - definition->contact_friction) * velocity_perpendicular.k - definition->elasticity * velocity_parallel.k;

					if (collision.location.leaf_index != NONE)
					{
						*location = collision.location;
					}

					position->x = push_out_distance * collision.plane.n.i + collision.point.x;
					position->y = push_out_distance * collision.plane.n.j + collision.point.y;
					position->z = push_out_distance * collision.plane.n.k + collision.point.z;

					dt -= collision.t * dt;
				}
				else
				{
					if (collision.location.leaf_index != NONE)
					{
						*location = collision.location;
					}

					*position = collision.point;
					break;
				}
			}

			global_current_collision_user = _collision_user_unknown;
		}
	}

	if (debug_point_physics)
	{
		render_debug_point_physics(definition, position, radius);
	}

	return result_flags;
}

static void render_debug_point_physics(struct point_physics_definition const *definition, real_point3d const *position, real radius)
{
#ifdef DEBUG
	render_debug_point(TRUE, position, radius, TEST_FLAG(definition->flags, _point_physics_structure_collisions_bit) ? global_real_argb_red : global_real_argb_green);
#endif
}
