#ifndef __PATH_STRUCTURE_BSP_H__
#define __PATH_STRUCTURE_BSP_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

/* structure_bsp.pathfinding_surfaces */
enum
{
	_pathfinding_surface_walkable_bit = 6,
	_pathfinding_surface_breakable_bit = 7
};

/* ---------- forward declarations */

struct structure_bsp;

/* ---------- types */

struct path_collision_result
{
	boolean collision;
	real_point3d point;
	long surface_index;
	long edge_index;
	real t;
};

struct structure_test_ray2d_result
{
	real distance;
	long surface_index;
	long edge_index;
};

/* ---------- prototypes */

boolean structure_test_ray2d(struct structure_bsp const *structure, boolean ignore_broken_surfaces, real_point2d const *point, long surface_index, real_vector2d const *direction, real distance, struct structure_test_ray2d_result *result);
boolean structure_surfaces_are_equivalent(struct structure_bsp const *structure, real_point2d const *destination_point, long destination_surface_index, long test_surface_index);
int clip_empty_interval_by_solid_interval(real *empty_t0, real *empty_t1, real solid_t0, real solid_t1);
boolean structure_test_line2d(struct structure_bsp const *structure, boolean ignore_broken_surfaces, real_point2d const *p0, long p0_surface_index, real_point2d const *p1, long p1_surface_index, struct path_collision_result *result);
long structure_surface_index_from_point(struct structure_bsp const *structure, boolean ignore_broken_surfaces, real_point2d const *from_point, long from_surface_index, real_point2d *point);
boolean structure_test_pill2d(struct structure_bsp const *structure, boolean ignore_broken_surfaces, real_point2d const *start_point, long start_surface_index, real_point2d const *end_point, long end_surface_index, real radius, unsigned long flags, struct path_collision_result *result);

#endif
