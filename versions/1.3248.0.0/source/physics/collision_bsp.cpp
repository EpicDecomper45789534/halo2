#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

struct test_sphere_data
{
	collision_bsp const *bsp;
	short breakable_surface_count;
	byte const *breakable_surface_flags;
	real_point3d const *center;
	real radius;
	collision_bsp_test_sphere_result *result;
	long stack_depth;
	long plane_stack[MAXIMUM_BSP3D_DEPTH];
	short projection_axis;
	bool projection_sign;
	bool early_out;
	real_point2d center2d;
};

struct test_vector_data
{
	unsigned long flags;
	collision_bsp const *bsp;
	short breakable_surface_count;
	byte const *breakable_surface_flags;
	real_point3d const *point;
	real_vector3d const *vector;
	collision_bsp_test_vector_result *result;
	long last_leaf_index;
	byte last_contents;
	long last_plane_index;
};

struct test_pill_data
{
	collision_bsp const *bsp;
	real_point3d const *point;
	real_vector3d const *vector;
	real radius;
	collision_bsp_test_pill_result *result;
	long stack_depth;
	long plane_stack[MAXIMUM_BSP3D_DEPTH];
	short projection_axis;
	bool projection_sign;
	real_point2d p2d;
	real_vector2d v2d;
};

/* ---------- prototypes */

void bsp3d_test_sphere_recursive(test_sphere_data *data, long child_index);
bool collision_bsp_test_vector_recursive(test_vector_data *data, long child_index, real t0, real t1);
bool bsp3d_test_pill_recursive(test_pill_data *data, long child_index);

/* ---------- code */

bool collision_bsp_test_sphere(
	collision_bsp const *bsp,
	short breakable_surface_count,
	byte const *breakable_surface_flags,
	real_point3d const *center,
	real radius,
	collision_bsp_test_sphere_result *result)
{
	test_sphere_data data;

	data.bsp = bsp;
	data.breakable_surface_count = breakable_surface_count;
	data.breakable_surface_flags = breakable_surface_flags;
	data.center = center;
	data.radius = radius;
	data.result = result;
	data.stack_depth = 0;
	data.early_out = false;

	result->leaf_count = 0;
	result->surface_count = 0;
	result->edge_count = 0;
	result->vertex_count = 0;

	bsp3d_test_sphere_recursive(&data, 0);

	return result->surface_count > 0 || result->edge_count > 0 || result->vertex_count > 0;
}

bool collision_bsp_find_leaf_for_sphere(
	collision_bsp const *bsp,
	real_point3d const *center,
	real radius,
	long *out_first_leaf_index)
{
	collision_bsp_test_sphere_result result;
	test_sphere_data data;

	data.bsp = bsp;
	data.breakable_surface_count = 0;
	data.breakable_surface_flags = NULL;
	data.center = center;
	data.radius = radius;
	data.result = &result;
	data.stack_depth = 0;
	data.early_out = true;

	result.leaf_count = 0;
	result.surface_count = 0;
	result.edge_count = 0;
	result.vertex_count = 0;

	bsp3d_test_sphere_recursive(&data, 0);

	*out_first_leaf_index = result.leaf_count > 0 ? result.leaf_indices[0] : NONE;

	return result.leaf_count > 0;
}

bool collision_bsp_test_vector(
	unsigned long flags,
	collision_bsp const *bsp,
	short breakable_surface_count,
	byte const *breakable_surface_flags,
	real_point3d const *point,
	real_vector3d const *vector,
	real maximum_t,
	collision_bsp_test_vector_result *result)
{
	bool hit;
	test_vector_data data;
	short collision_function = collision_log_function_from_bsp(bsp);

	collision_log_begin_function(collision_function);

	data.flags = flags;
	data.bsp = bsp;
	data.breakable_surface_count = breakable_surface_count;
	data.breakable_surface_flags = breakable_surface_flags;
	data.point = point;
	data.vector = vector;
	data.result = result;

	result->t = FLOOR(maximum_t, 0.0f);
	result->leaf_count = 0;

	data.last_leaf_index = NONE;
	data.last_contents = 0;
	data.last_plane_index = NONE;

	hit = collision_bsp_test_vector_recursive(&data, 0, 0.0f, PIN(maximum_t, 0.0f, 1.0f));

	collision_log_end_function(collision_function);

	return hit;
}

bool collision_bsp_test_pill(
	collision_bsp const *bsp,
	real_point3d const *point,
	real_vector3d const *vector,
	real radius,
	real maximum_t,
	collision_bsp_test_pill_result *result)
{
	test_pill_data data;

	data.bsp = bsp;
	data.point = point;
	data.vector = vector;
	data.radius = radius;
	data.result = result;
	data.stack_depth = 0;

	result->t = FLOOR(maximum_t, 0.0f);
	result->leaf_count = 0;

	return bsp3d_test_pill_recursive(&data, 0);
}
