#ifndef __POINT_PHYSICS_H__
#define __POINT_PHYSICS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

/* point_physics_update's flags */
enum
{
	_point_physics_ignore_position_bit = 0,
	_point_physics_ignore_position_under_water_bit,
	_point_physics_force_no_collisions_bit
};

/* what point_physics_update returns */
enum
{
	_point_physics_in_air_bit = 0,
	_point_physics_in_water_bit,
	_point_physics_collided_with_structure_bit,
	_point_physics_collided_with_water_bit
};

/* ---------- forward declarations */

struct location;
struct point_physics_definition;

/* ---------- prototypes */

real point_physics_definition_get_mass(struct point_physics_definition const *physics, real radius);
struct point_physics_definition *point_physics_definition_interpolate(struct point_physics_definition const *physics1, struct point_physics_definition const *physics2, real t, struct point_physics_definition *result);

unsigned long point_physics_update(long flags, struct point_physics_definition const *definition, struct location *location, short force_weather_palette_index,
	real_point3d *position, real_vector3d *translational_velocity, real_vector3d const *translational_force, real_vector3d *collision_normal, short *collision_material_type, real radius, real dt);
void point_physics_initialize_for_new_map(void);
void point_physics_dispose_from_old_map(void);

/* ---------- globals */

extern boolean debug_point_physics;

#endif
