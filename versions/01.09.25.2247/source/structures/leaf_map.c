/* ---------- headers */

#include <math.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render_debug.h"
#include "structures/leaf_map.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\structures\\leaf_map.c"

enum
{
	MAXIMUM_NODE_STACK_COUNT = 256,
	MAXIMUM_VERTICES_PER_LEAF_PORTAL = 64,
	MAXIMUM_LEAVES_PER_LEAF_MAP = 65536,
	MAXIMUM_PORTALS_PER_LEAF_MAP = 524288,
	MAXIMUM_FACES_PER_MAP_LEAF = 256,
	MAXIMUM_PORTALS_PER_MAP_LEAF = 256
};

enum
{
	_intersect_planes3d_empty = 0,
	_intersect_planes3d_line,
	_intersect_planes3d_all
};

/* ---------- macros */

#define index_from_node(node) ((node) & LONG_MAX)

/* ---------- types */

struct leaf_face_polygon
{
	short vertex_count;
	real_point2d vertices[MAXIMUM_VERTICES_PER_LEAF_PORTAL];
};

/* ---------- prototypes */

static short intersect_planes3d(real_plane3d const *reference_plane, real_plane3d const *plane, real_plane2d *result);
static void leaf_map_build_portals_from_leaf(struct leaf_map *map, long ancestor_node_index, long leaf_index, long node_index, short levels_up);
static void leaf_map_build_leaf_face_for_leaf_on_node(struct leaf_map *map, long leaf_index, long node_designator);
static void leaf_map_build_portals(struct leaf_map *map, long node_index);
static void leaf_map_build_leaf_faces_for_leaf(struct leaf_map *map, long leaf_index);
static void leaf_map_build_leaf_faces(struct leaf_map *map, long node_index);
static real_point3d *leaf_face_get_vertex3d(struct leaf_map const *map, struct map_leaf_face const *face, short vertex_index, real_point3d *result);
static void leaf_map_family_mark(struct leaf_map const *map, unsigned long *marked_leaves, long leaf_index);

/* ---------- globals */

static struct
{
	long node_stack[MAXIMUM_NODE_STACK_COUNT];
	short node_stack_count;
	char const *error_message;
} leaf_map_globals;

static struct leaf_face_polygon initial_leaf_face_polygon =
{
	4,
	{
		{ -1536.0f, -1536.0f },
		{ 1536.0f, -1536.0f },
		{ 1536.0f, 1536.0f },
		{ -1536.0f, 1536.0f }
	}
};

TAG_BLOCK(map_leaf_face_vertex_block, MAXIMUM_VERTICES_PER_LEAF_PORTAL, sizeof(real_point2d), NULL, NULL, NULL, NULL)
{
	{ _field_real_point2d, "vertex*" },
	FIELD_TERMINATOR
};

TAG_BLOCK(map_leaf_face_block, MAXIMUM_FACES_PER_MAP_LEAF, sizeof(struct map_leaf_face), NULL, NULL, NULL, NULL)
{
	{ _field_long_integer, "node index*" },
	{ _field_block, "vertices*", &map_leaf_face_vertex_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(map_leaf_portal_index_block, MAXIMUM_PORTALS_PER_MAP_LEAF, sizeof(long), NULL, NULL, NULL, NULL)
{
	{ _field_long_integer, "portal index*" },
	FIELD_TERMINATOR
};

static struct tag_field global_map_leaf_block_fields[] =
{
	{ _field_block, "faces*", &map_leaf_face_block },
	{ _field_block, "portal indices*", &map_leaf_portal_index_block },
	FIELD_TERMINATOR
};

struct tag_block_definition global_map_leaf_block =
{
	"global_map_leaf_block",
	0,
	MAXIMUM_LEAVES_PER_LEAF_MAP,
	sizeof(struct map_leaf),
	NULL,
	global_map_leaf_block_fields
};

TAG_BLOCK(leaf_portal_vertex_block, MAXIMUM_VERTICES_PER_LEAF_PORTAL, sizeof(real_point3d), NULL, NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	FIELD_TERMINATOR
};

static struct tag_field global_leaf_portal_block_fields[] =
{
	{ _field_long_integer, "plane index*" },
	{ _field_long_integer, "back leaf index*" },
	{ _field_long_integer, "front leaf index*" },
	{ _field_block, "vertices*", &leaf_portal_vertex_block },
	FIELD_TERMINATOR
};

struct tag_block_definition global_leaf_portal_block =
{
	"global_leaf_portal_block",
	0,
	MAXIMUM_PORTALS_PER_LEAF_MAP,
	sizeof(struct map_portal),
	NULL,
	global_leaf_portal_block_fields
};

/* ---------- code */

static void node_stack_push(
	long node_designator)
{
	match_assert(THIS_FILE, 42, leaf_map_globals.node_stack_count<MAXIMUM_NODE_STACK_COUNT);

	leaf_map_globals.node_stack[leaf_map_globals.node_stack_count] = node_designator;
	leaf_map_globals.node_stack_count++;

	return;
}

static long node_stack_pop(
	void)
{
	match_assert(THIS_FILE, 51, leaf_map_globals.node_stack_count>0);

	return leaf_map_globals.node_stack[--leaf_map_globals.node_stack_count];
}

static long node_stack_read(
	short levels_up)
{
	match_assert(THIS_FILE, 59, levels_up>=0 && levels_up<leaf_map_globals.node_stack_count);

	return leaf_map_globals.node_stack[leaf_map_globals.node_stack_count - levels_up - 1];
}

void leaf_map_delete(
	struct leaf_map *map)
{
	tag_block_resize(&map->leaves, 0);
	tag_block_resize(&map->portals, 0);

	return;
}

static boolean find_like_crossing(
	struct leaf_map const *map,
	long plane_index,
	boolean *side)
{
	short levels_up;
	boolean found = FALSE;

	for (levels_up = 0; levels_up < leaf_map_globals.node_stack_count; levels_up++)
	{
		long node_designator = node_stack_read(levels_up);

		if (TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, node_designator & LONG_MAX, struct bsp3d_node)->plane_index == plane_index)
		{
			*side = (node_designator & LONG_MIN) != 0;
			found = TRUE;
			break;
		}
	}

	return found;
}

static short map_leaf_find_face_on_node(
	struct leaf_map const *map,
	struct map_leaf const *leaf,
	long node_index)
{
	short face_index;

	for (face_index = 0; face_index < leaf->faces.count; face_index++)
	{
		if (TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, struct map_leaf_face)->node_index == node_index)
		{
			return face_index;
		}
	}

	return NONE;
}

void leaf_map_close_portal(
	struct leaf_map *map,
	long portal_index)
{
	struct map_portal const *portal = TAG_BLOCK_GET_ELEMENT(&map->portals, portal_index, struct map_portal);
	long side;

	for (side = 0; side < 2; side++)
	{
		struct map_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, portal->leaf_indices[side] & LONG_MAX, struct map_leaf);
		short portal_designator_index;

		for (portal_designator_index = 0; portal_designator_index < leaf->portal_designators.count; portal_designator_index++)
		{
			long *portal_designator = TAG_BLOCK_GET_ELEMENT(&leaf->portal_designators, portal_designator_index, long);

			if ((*portal_designator & LONG_MAX) == portal_index)
			{
				*portal_designator |= LONG_MIN;
				break;
			}
		}

		match_assert(THIS_FILE, 673, portal_designator_index!=leaf->portal_designators.count);
	}

	return;
}

boolean leaf_map_leaf_is_closed(
	struct leaf_map const *map,
	long leaf_index)
{
	struct map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & LONG_MAX, struct map_leaf);
	short portal_designator_index;

	for (portal_designator_index = 0; portal_designator_index < leaf->portal_designators.count; portal_designator_index++)
	{
		if (!(*TAG_BLOCK_GET_ELEMENT(&leaf->portal_designators, portal_designator_index, long) & LONG_MIN))
		{
			return FALSE;
		}
	}

	return (boolean)leaf->portal_designators.count;
}

static void leaf_map_family_mark(
	struct leaf_map const *map,
	unsigned long *marked_leaves,
	long leaf_index)
{
	struct map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & LONG_MAX, struct map_leaf);
	short designator_index;

	for (designator_index = 0; designator_index < leaf->portal_designators.count; designator_index++)
	{
		struct map_portal const *portal = TAG_BLOCK_GET_ELEMENT(&map->portals,
			*TAG_BLOCK_GET_ELEMENT(&leaf->portal_designators, designator_index, long) & LONG_MAX, struct map_portal);
		long other_leaf_index = portal->leaf_indices[0] == leaf_index ? portal->leaf_indices[1] : portal->leaf_indices[0];

		if (!BIT_VECTOR_TEST_FLAG(marked_leaves, other_leaf_index))
		{
			BIT_VECTOR_SET_FLAG(marked_leaves, other_leaf_index, TRUE);
			leaf_map_family_mark(map, marked_leaves, other_leaf_index);
		}
	}

	return;
}

void render_debug_leaf_portal(
	struct leaf_map const *leaf_map,
	long portal_index)
{
	struct map_portal const *portal = TAG_BLOCK_GET_ELEMENT(&leaf_map->portals, portal_index & LONG_MAX, struct map_portal);
	/* open and closed */
	real_argb_color colors[2] =
	{
		{ 0.1f, 0.0f, 1.0f, 0.0f },
		{ 0.1f, 1.0f, 0.0f, 0.0f }
	};
	boolean closed = (portal_index & LONG_MIN) != 0;
	short vertex_index;

	for (vertex_index = 2; vertex_index < portal->vertices.count; vertex_index++)
	{
		render_debug_triangle(TRUE,
			TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d),
			TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index - 1, real_point3d),
			TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index, real_point3d),
			&colors[closed]);
		render_debug_line(TRUE,
			TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index - 1, real_point3d),
			TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index, real_point3d),
			global_real_argb_red);
	}

	render_debug_line(TRUE,
		TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d),
		TAG_BLOCK_GET_ELEMENT(&portal->vertices, 1, real_point3d),
		global_real_argb_red);
	render_debug_line(TRUE,
		TAG_BLOCK_GET_ELEMENT(&portal->vertices, 0, real_point3d),
		TAG_BLOCK_GET_ELEMENT(&portal->vertices, portal->vertices.count - 1, real_point3d),
		global_real_argb_red);

	return;
}

void render_debug_leaf_portals(
	struct leaf_map const *leaf_map,
	long leaf_index)
{
	struct map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&leaf_map->leaves, leaf_index & LONG_MAX, struct map_leaf);
	short designator_index;

	for (designator_index = 0; designator_index < leaf->portal_designators.count; designator_index++)
	{
		long portal_index = *TAG_BLOCK_GET_ELEMENT(&leaf->portal_designators, designator_index, long);

		render_debug_leaf_portal(leaf_map, portal_index);
	}

	return;
}

static void leaf_map_build_portal_from_leaves(
	struct leaf_map *map,
	long node_index,
	long leaf_index0,
	long leaf_index1)
{
	long leaf0_index = leaf_index0 & LONG_MAX;
	struct map_leaf *leaf0 = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf0_index, struct map_leaf);
	long leaf1_index = leaf_index1 & LONG_MAX;
	struct map_leaf *leaf1 = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf1_index, struct map_leaf);
	short face0_index = map_leaf_find_face_on_node(map, leaf0, node_index);
	short face1_index = map_leaf_find_face_on_node(map, leaf1, node_index);

	if (face0_index != NONE && face1_index != NONE)
	{
		struct map_leaf_face const *face0 = TAG_BLOCK_GET_ELEMENT(&leaf0->faces, face0_index, struct map_leaf_face);
		struct map_leaf_face const *face1 = TAG_BLOCK_GET_ELEMENT(&leaf1->faces, face1_index, struct map_leaf_face);
		real_point2d points[MAXIMUM_VERTICES_PER_LEAF_PORTAL];
		short point_count;

		match_assert(THIS_FILE, 478, leaf_index0!=leaf_index1);

		point_count = convex_hull2d_intersect(
			(short)face0->vertices.count, (real_point2d const *)face0->vertices.address,
			(short)face1->vertices.count, (real_point2d const *)face1->vertices.address,
			MAXIMUM_VERTICES_PER_LEAF_PORTAL, points, 1.0f / 2048.0f);

		if (point_count > 0)
		{
			long portal_index = tag_block_add_element(&map->portals);
			short designator0_index = (short)tag_block_add_element(&leaf0->portal_designators);
			short designator1_index = (short)tag_block_add_element(&leaf1->portal_designators);

			match_vassert(THIS_FILE, 487, point_count!=NONE, "too many vertices in portal");

			if (portal_index != NONE && designator0_index != NONE && designator1_index != NONE)
			{
				struct map_portal *portal = TAG_BLOCK_GET_ELEMENT(&map->portals, portal_index, struct map_portal);
				real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&map->bsp->planes,
					TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, node_index, struct bsp3d_node)->plane_index, real_plane3d);
				short projection;
				boolean projection_sign;
				real area;

				portal->plane_index = TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, node_index, struct bsp3d_node)->plane_index;
				projection = projection_from_vector3d(&plane->n);
				projection_sign = projection_sign_from_vector3d(&plane->n, projection);
				portal->leaf_indices[0] = leaf0_index;
				portal->leaf_indices[1] = leaf1_index;
				*TAG_BLOCK_GET_ELEMENT(&leaf0->portal_designators, designator0_index, long) = portal_index;
				*TAG_BLOCK_GET_ELEMENT(&leaf1->portal_designators, designator1_index, long) = portal_index;

				if (tag_block_resize(&portal->vertices, point_count))
				{
					short point_index;

					for (point_index = 0; point_index < point_count; point_index++)
					{
						project_point2d(&points[point_index], plane, projection, projection_sign,
							TAG_BLOCK_GET_ELEMENT(&portal->vertices, point_index, real_point3d));
					}
				}

				area = convex_hull2d_area(point_count, points);

				if (area < 0.0025f || square_root(area) / convex_hull2d_perimeter(point_count, points) < 0.01f)
				{
					leaf_map_close_portal(map, portal_index);
				}
			}
			else if (!leaf_map_globals.error_message)
			{
				leaf_map_globals.error_message = portal_index == NONE ?
					"couldn't allocate leaf map portal" : "couldn't allocate leaf map portal designator.";
			}
		}
		else if (point_count == NONE)
		{
			match_halt(THIS_FILE, 541);
		}
	}

	return;
}

void leaf_map_get_leaf_bounds(
	struct leaf_map const *map,
	long leaf_index,
	real_point3d *bounding_sphere_center,
	real *bounding_sphere_radius)
{
	struct map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & LONG_MAX, struct map_leaf);
	real_rectangle3d bounds = *global_null_rectangle3d;
	real_point3d maximum;

	if (leaf->portal_designators.count)
	{
		short designator_index;

		for (designator_index = 0; designator_index < leaf->portal_designators.count; designator_index++)
		{
			struct map_portal const *portal = TAG_BLOCK_GET_ELEMENT(&map->portals,
				*TAG_BLOCK_GET_ELEMENT(&leaf->portal_designators, designator_index, long) & LONG_MAX, struct map_portal);
			short vertex_index;

			for (vertex_index = 0; vertex_index < portal->vertices.count; vertex_index++)
			{
				real_point3d const *vertex = TAG_BLOCK_GET_ELEMENT(&portal->vertices, vertex_index, real_point3d);

				if (vertex->x < bounds.x0)
				{
					bounds.x0 = vertex->x;
				}

				if (vertex->x > bounds.x1)
				{
					bounds.x1 = vertex->x;
				}

				if (vertex->y < bounds.y0)
				{
					bounds.y0 = vertex->y;
				}

				if (vertex->y > bounds.y1)
				{
					bounds.y1 = vertex->y;
				}

				if (vertex->z < bounds.z0)
				{
					bounds.z0 = vertex->z;
				}

				if (vertex->z > bounds.z1)
				{
					bounds.z1 = vertex->z;
				}
			}
		}
	}
	else if (leaf->faces.count)
	{
		short face_index;

		for (face_index = 0; face_index < leaf->faces.count; face_index++)
		{
			struct map_leaf_face const *face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, struct map_leaf_face);
			real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&map->bsp->planes,
				TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, face->node_index, struct bsp3d_node)->plane_index, real_plane3d);
			short projection = projection_from_vector3d(&plane->n);
			boolean projection_sign = projection_sign_from_vector3d(&plane->n, projection);
			short vertex_index;

			for (vertex_index = 0; vertex_index < face->vertices.count; vertex_index++)
			{
				real_point3d point;

				project_point2d(TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index, real_point2d), plane, projection, projection_sign, &point);

				if (point.x < bounds.x0)
				{
					bounds.x0 = point.x;
				}

				if (point.x > bounds.x1)
				{
					bounds.x1 = point.x;
				}

				if (point.y < bounds.y0)
				{
					bounds.y0 = point.y;
				}

				if (point.y > bounds.y1)
				{
					bounds.y1 = point.y;
				}

				if (point.z < bounds.z0)
				{
					bounds.z0 = point.z;
				}

				if (point.z > bounds.z1)
				{
					bounds.z1 = point.z;
				}
			}
		}
	}

	bounding_sphere_center->x = (bounds.x0 + bounds.x1) * 0.5f;
	bounding_sphere_center->y = (bounds.y0 + bounds.y1) * 0.5f;
	bounding_sphere_center->z = (bounds.z0 + bounds.z1) * 0.5f;
	maximum.x = bounds.x1;
	maximum.y = bounds.y1;
	maximum.z = bounds.z1;
	*bounding_sphere_radius = distance3d(bounding_sphere_center, &maximum);

	return;
}

boolean leaf_map_closure(
	struct leaf_map const *map,
	unsigned long const *marked_leaves,
	unsigned long *result)
{
	long leaf_index;

	if (marked_leaves != result)
	{
		csmemcpy(result, marked_leaves, BIT_VECTOR_SIZE_IN_LONGS(map->leaves.count) * sizeof(unsigned long));
	}

	for (leaf_index = 0; leaf_index < map->leaves.count; leaf_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(result, leaf_index))
		{
			leaf_map_family_mark(map, result, leaf_index);
		}
	}

	return TRUE;
}

boolean leaf_map_leaf_spans_polygon(
	struct leaf_map const *map,
	long leaf_index,
	real_plane3d const *plane,
	short projection,
	boolean projection_sign,
	short point_count,
	real_point2d const *points)
{
	struct map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & LONG_MAX, struct map_leaf);
	short face_index;

	for (face_index = 0; face_index < leaf->faces.count; face_index++)
	{
		struct map_leaf_face const *face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, struct map_leaf_face);
		real_plane3d const *face_plane = TAG_BLOCK_GET_ELEMENT(&map->bsp->planes,
			TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, face->node_index, struct bsp3d_node)->plane_index, real_plane3d);
		short face_projection = projection_from_vector3d(&face_plane->n);
		boolean face_projection_sign = projection_sign_from_vector3d(&face_plane->n, face_projection);
		short vertex_index;

		for (vertex_index = 0; vertex_index < face->vertices.count; vertex_index++)
		{
			real_point3d point0;
			real_point3d point1;
			real distance0;
			real distance1;

			project_point2d(TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index, real_point2d),
				face_plane, face_projection, face_projection_sign, &point0);
			project_point2d(TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index + 1 == face->vertices.count ? 0 : vertex_index + 1, real_point2d),
				face_plane, face_projection, face_projection_sign, &point1);

			distance0 = plane3d_distance_to_point(plane, &point0);
			distance1 = plane3d_distance_to_point(plane, &point1);

			if ((distance0 < -0.03f && distance1 > 0.03f) || (distance0 > 0.03f && distance1 < -0.03f))
			{
				real_vector3d direction;
				real_point3d intersection;
				real_point2d projected_intersection;

				vector_from_points3d(&point0, &point1, &direction);
				point_from_line3d(&point0, &direction, -(distance0 / dot_product3d(&plane->n, &direction)), &intersection);
				project_point3d(&intersection, projection, projection_sign, &projected_intersection);

				if (convex_hull2d_test_point(point_count, points, &projected_intersection, 0.05f))
				{
					return TRUE;
				}
			}
		}
	}

	return FALSE;
}

static real_point3d *leaf_face_get_vertex3d(
	struct leaf_map const *map,
	struct map_leaf_face const *face,
	short vertex_index,
	real_point3d *result)
{
	real_plane3d const *plane = TAG_BLOCK_GET_ELEMENT(&map->bsp->planes,
		TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, face->node_index, struct bsp3d_node)->plane_index, real_plane3d);
	short projection = projection_from_vector3d(&plane->n);
	boolean projection_sign = projection_sign_from_vector3d(&plane->n, projection);

	return project_point2d(TAG_BLOCK_GET_ELEMENT(&face->vertices, vertex_index, real_point2d), plane, projection, projection_sign, result);
}

void render_debug_leaf_faces(
	struct leaf_map const *map,
	long leaf_index)
{
	struct map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & LONG_MAX, struct map_leaf);
	real_argb_color color = { 0.2f, 1.0f, 0.0f, 0.0f };
	short face_index;

	match_assert(THIS_FILE, 940, map->bsp);

	for (face_index = 0; face_index < leaf->faces.count; face_index++)
	{
		struct map_leaf_face const *face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, struct map_leaf_face);
		real_point3d point0;
		real_point3d point1;
		real_point3d previous_point;
		short vertex_index;

		leaf_face_get_vertex3d(map, face, 0, &point0);
		leaf_face_get_vertex3d(map, face, 1, &point1);
		previous_point = point1;
		render_debug_line(TRUE, &point0, &point1, global_real_argb_white);

		for (vertex_index = 2; vertex_index < face->vertices.count; vertex_index++)
		{
			real_point3d point;

			leaf_face_get_vertex3d(map, face, vertex_index, &point);
			render_debug_triangle(TRUE, &point0, &previous_point, &point, &color);
			render_debug_line(TRUE, &previous_point, &point, global_real_argb_white);
			previous_point = point;
		}
	}

	return;
}

static real normalize_three_dee(
	real_vector3d *vector)
{
	real magnitude = magnitude3d(vector);
	real scale = 1.0f / magnitude;

	if (valid_real(scale))
	{
		scale_vector3d(vector, scale, vector);

		if (valid_real_normal3d(vector))
		{
			return magnitude;
		}
	}

	return 0.0f;
}

static short intersect_planes3d(
	real_plane3d const *reference_plane,
	real_plane3d const *plane,
	real_plane2d *result)
{
	short projection = projection_from_vector3d(&reference_plane->n);
	real_plane3d difference;
	real magnitude;

	match_assert(THIS_FILE, 299, reference_plane->n.n[projection]!=0.f);
	match_assert(THIS_FILE, 300, result);

	if (plane->n.n[projection] == 0.0f)
	{
		difference = *plane;
	}
	else
	{
		real scale = plane->n.n[projection] / reference_plane->n.n[projection];

		difference.n.i = plane->n.i - scale * reference_plane->n.i;
		difference.n.j = plane->n.j - scale * reference_plane->n.j;
		difference.n.k = plane->n.k - scale * reference_plane->n.k;
		difference.d = plane->d - scale * reference_plane->d;
	}

	magnitude = normalize_three_dee(&difference.n);

	if (magnitude != 0.0f)
	{
		project_point3d((real_point3d const *)&difference.n, projection,
			projection_sign_from_vector3d(&reference_plane->n, projection), (real_point2d *)&result->n);
		result->d = difference.d / magnitude;

		return _intersect_planes3d_line;
	}

	if (difference.d > 0.0f)
	{
		return _intersect_planes3d_empty;
	}

	return _intersect_planes3d_all;
}

static void leaf_map_build_portals_from_leaf(
	struct leaf_map *map,
	long ancestor_node_index,
	long leaf_index,
	long node_index,
	short levels_up)
{
	struct bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, node_index, struct bsp3d_node);
	long first_traversal_node = ancestor_node_index == NONE ? node_stack_read(levels_up) : NONE;
	boolean crossing_side;
	boolean crossing = find_like_crossing(map, node->plane_index, &crossing_side);
	short side;

	match_assert(THIS_FILE, 415, ancestor_node_index!=NONE || index_from_node(first_traversal_node)==node_index);

	for (side = 0; side < 2; side++)
	{
		boolean on_node;
		long child_designator;

		if (ancestor_node_index == NONE && side != 0 && (first_traversal_node & LONG_MIN))
		{
			on_node = TRUE;
		}
		else
		{
			on_node = FALSE;
		}

		if (ancestor_node_index == NONE)
		{
			if (side == 0 && !(first_traversal_node & LONG_MIN))
			{
				continue;
			}

			if (on_node)
			{
				struct map_leaf const *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & LONG_MAX, struct map_leaf);
				short face_index;

				for (face_index = 0; face_index < leaf->faces.count; face_index++)
				{
					if (TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, struct map_leaf_face)->node_index == node_index)
					{
						break;
					}
				}

				if (face_index == NONE)
				{
					continue;
				}
			}
		}
		else if (crossing && crossing_side == side)
		{
			continue;
		}

		child_designator = node->child_indices[side];

		if (child_designator & LONG_MIN)
		{
			if (child_designator != NONE && (child_designator & LONG_MAX) != leaf_index)
			{
				leaf_map_build_portal_from_leaves(map, on_node ? node_index : ancestor_node_index, leaf_index, child_designator);
			}
		}
		else
		{
			leaf_map_build_portals_from_leaf(map, on_node ? node_index : ancestor_node_index, leaf_index, child_designator, levels_up - 1);
		}
	}

	return;
}

static void leaf_map_build_leaf_face_for_leaf_on_node(
	struct leaf_map *map,
	long leaf_index,
	long node_designator)
{
	long node_index = node_designator & LONG_MAX;
	real_plane3d const *node_plane = TAG_BLOCK_GET_ELEMENT(&map->bsp->planes,
		TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, node_index, struct bsp3d_node)->plane_index, real_plane3d);
	struct leaf_face_polygon result = initial_leaf_face_polygon;
	short levels_up;

	for (levels_up = 0; levels_up < leaf_map_globals.node_stack_count; levels_up++)
	{
		long ancestor_designator;

		if (result.vertex_count == 0)
		{
			return;
		}

		ancestor_designator = node_stack_read(levels_up);

		if (ancestor_designator != node_designator)
		{
			real_plane3d plane = *TAG_BLOCK_GET_ELEMENT(&map->bsp->planes,
				TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, ancestor_designator & LONG_MAX, struct bsp3d_node)->plane_index, real_plane3d);
			real_plane2d line;
			short intersection;

			if (ancestor_designator & LONG_MIN)
			{
				plane3d_negate(&plane, &plane);
			}

			intersection = intersect_planes3d(node_plane, &plane, &line);

			if (intersection == _intersect_planes3d_line)
			{
				result.vertex_count = convex_polygon2d_clip_to_plane(result.vertex_count, result.vertices, &line,
					MAXIMUM_VERTICES_PER_LEAF_PORTAL, result.vertices, NULL, NULL, 1.0f / 4096.0f);

				match_assert(THIS_FILE, 227, result.vertex_count!=NONE);
			}
			else if (intersection == _intersect_planes3d_empty)
			{
				result.vertex_count = 0;
			}
		}
	}

	if (result.vertex_count != 0)
	{
		struct map_leaf *leaf = TAG_BLOCK_GET_ELEMENT(&map->leaves, leaf_index & LONG_MAX, struct map_leaf);
		short face_index = (short)tag_block_add_element(&leaf->faces);

		if (face_index != NONE)
		{
			struct map_leaf_face *face = TAG_BLOCK_GET_ELEMENT(&leaf->faces, face_index, struct map_leaf_face);

			face->node_index = node_index;

			if (tag_block_resize(&face->vertices, result.vertex_count))
			{
				csmemcpy(face->vertices.address, result.vertices, result.vertex_count * sizeof(real_point2d));
			}
			else if (!leaf_map_globals.error_message)
			{
				leaf_map_globals.error_message = "couldn't allocate leaf vertices.";
			}
		}
		else if (!leaf_map_globals.error_message)
		{
			leaf_map_globals.error_message = "couldn't allocate leaf face.";
		}
	}

	return;
}

static void leaf_map_build_portals(
	struct leaf_map *map,
	long node_index)
{
	struct bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, node_index, struct bsp3d_node);
	short side;

	for (side = 0; side < 2; side++)
	{
		long child_designator;

		node_stack_push(side == 0 ? node_index | LONG_MIN : node_index);

		child_designator = node->child_indices[side];

		if (child_designator & LONG_MIN)
		{
			if (child_designator != NONE)
			{
				leaf_map_build_portals_from_leaf(map, NONE, child_designator & LONG_MAX, 0, leaf_map_globals.node_stack_count - 1);
			}
		}
		else
		{
			leaf_map_build_portals(map, child_designator);
		}

		node_stack_pop();
	}

	return;
}

static void leaf_map_build_leaf_faces_for_leaf(
	struct leaf_map *map,
	long leaf_index)
{
	short levels_up;

	for (levels_up = 0; levels_up < leaf_map_globals.node_stack_count; levels_up++)
	{
		leaf_map_build_leaf_face_for_leaf_on_node(map, leaf_index, node_stack_read(levels_up));
	}

	return;
}

static void leaf_map_build_leaf_faces(
	struct leaf_map *map,
	long node_index)
{
	struct bsp3d_node const *node = TAG_BLOCK_GET_ELEMENT(&map->bsp->nodes, node_index, struct bsp3d_node);
	short side;

	for (side = 0; side < 2; side++)
	{
		long child_designator;

		node_stack_push(side == 0 ? node_index | LONG_MIN : node_index);

		child_designator = node->child_indices[side];

		if (child_designator & LONG_MIN)
		{
			if (child_designator != NONE)
			{
				leaf_map_build_leaf_faces_for_leaf(map, child_designator);
			}
		}
		else
		{
			leaf_map_build_leaf_faces(map, child_designator);
		}

		node_stack_pop();
	}

	return;
}

boolean leaf_map_initialize_from_bsp(
	struct leaf_map *leaf_map,
	struct bsp3d const *bsp,
	long leaf_count)
{
	match_assert(THIS_FILE, 86, leaf_map);
	match_assert(THIS_FILE, 87, bsp);
	match_assert(THIS_FILE, 88, leaf_map_globals.node_stack_count==0);

	leaf_map_globals.error_message = NULL;

	profile_function_enter(leaf_map_initialize);

	leaf_map->bsp = bsp;

	if (tag_block_resize(&leaf_map->leaves, leaf_count))
	{
		if (bsp->nodes.count > 0)
		{
			leaf_map_build_leaf_faces(leaf_map, 0);
			leaf_map_build_portals(leaf_map, 0);
		}
	}
	else if (!leaf_map_globals.error_message)
	{
		leaf_map_globals.error_message = "couldn't allocate leaf_map leaves.";
	}

	if (leaf_map_globals.error_message)
	{
		error(_error_delayed, leaf_map_globals.error_message);
	}

	profile_function_exit(leaf_map_initialize);

	return leaf_map_globals.error_message == NULL;
}
