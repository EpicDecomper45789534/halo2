#ifndef __POINT_PHYSICS_DEFINITIONS_H__
#define __POINT_PHYSICS_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

#define POINT_PHYSICS_DEFINITION_TAG 0x70706879 /* 'pphy' */

enum
{
	_point_physics_flamethrower_collision_bit = 0,
	_point_physics_structure_collisions_bit,
	_point_physics_water_collisions_bit,
	_point_physics_simple_wind_bit,
	_point_physics_damped_wind_bit,
	_point_physics_no_gravity_bit,
	NUMBER_OF_POINT_PHYSICS_DEFINITION_FLAGS
};

/* ---------- types */

struct point_physics_definition
{
	unsigned long flags;
	real runtime_mass_over_radius_cubed;
	real runtime_water_buoyancy_scale;
	real runtime_air_buoyancy_scale;
	long unused[4];
	real density;
	real air_friction;
	real water_friction;
	real contact_friction;
	real elasticity;
	long unused2[3];
};

#endif
