#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define BSP3D_PLANE_EPSILON (1.0f / 4096.0f)

/* ---------- prototypes */

long bsp3d_clip_polygon_to_leaves_recursive(bsp3d const *bsp, long node_index, long on_node_designator, real_point3d const *vertices, short vertex_count, real epsilon, void (*handler)(real_point3d const *, short, long, long, void *), void *user_data);

/* ---------- public code */

long bsp3d_clip_polygon_to_leaves(
	bsp3d const *bsp,
	long root_node_index,
	real_point3d const *vertices,
	short vertex_count,
	real epsilon,
	void (*handler)(real_point3d const *, short, long, long, void *),
	void *user_data)
{
	return bsp3d_clip_polygon_to_leaves_recursive(bsp, root_node_index, NONE, vertices, vertex_count, epsilon, handler, user_data);
}

byte bsp3d_plane_test_point(
	real_plane3d const *plane,
	real_point3d const *point,
	real *d_reference)
{
	real d = plane3d_distance_to_point(plane, point);

	if (d_reference)
	{
		*d_reference = d;
	}

	if (d < -BSP3D_PLANE_EPSILON)
	{
		return _bsp3d_plane_test_back;
	}

	if (d > BSP3D_PLANE_EPSILON)
	{
		return _bsp3d_plane_test_front;
	}

	return _bsp3d_plane_test_on;
}

/* ---------- private code */
