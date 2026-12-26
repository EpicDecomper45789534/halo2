/*
BSP2D.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/bsp2d.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- public code */

long bsp2d_test_point(
	struct bsp2d const *bsp,
	real_point2d const *point,
	long child_index)
{
	while (!(child_index & LONG_MIN))
	{
		struct bsp2d_node const *node = TAG_BLOCK_GET_ELEMENT(&bsp->nodes, child_index, struct bsp2d_node);

		child_index = node->child_indices[plane2d_distance_to_point(&node->plane, point) >= 0.0f];
	}

	return (child_index != NONE) ? (child_index & LONG_MAX) : NONE;
}
