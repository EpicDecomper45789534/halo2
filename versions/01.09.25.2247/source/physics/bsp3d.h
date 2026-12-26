#ifndef __BSP3D_H__
#define __BSP3D_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_BSP3D_DEPTH = 128
};

/* ---------- types */

typedef void (*bsp3d_clip_line_handler)(real_point3d const *p0, real_point3d const *p1, long leaf_index, void *user_data);
typedef void (*bsp3d_clip_polygon_handler)(real_point3d const *vertices, short vertex_count, long leaf_index, long on_node_designator, void *user_data);

/* ---------- prototypes */

long bsp3d_test_point(struct bsp3d const *bsp, long node_index, real_point3d const *point);
long bsp3d_clip_line_to_leaves(struct bsp3d const *bsp, long node_index, real_point3d const *p0, real_point3d const *p1, bsp3d_clip_line_handler handler, void *user_data);
long bsp3d_clip_polygon_to_leaves(struct bsp3d const *bsp, long root_node_index, real_point3d const *vertices, short vertex_count, real epsilon, bsp3d_clip_polygon_handler handler, void *user_data);

/* ---------- inline code */

__inline real_plane3d *bsp3d_get_plane_from_designator(struct bsp3d const *bsp, long plane_designator, real_plane3d *result)
{
	real_plane3d *plane = TAG_BLOCK_GET_ELEMENT(&bsp->planes, plane_designator & LONG_MAX, real_plane3d);

	if (plane_designator & LONG_MIN)
	{
		plane3d_negate(plane, result);
	}
	else
	{
		*result = *plane;
	}

	return result;
}

#endif
