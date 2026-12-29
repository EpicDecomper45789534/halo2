/*
CONNECTED_GEOMETRY.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/connected_geometry.h"
#include "tool/error_geometry.h"
#include "tool/intermediate_geometry.h"

#include <stdio.h>

/* ---------- macros */

#define GET_DESIGNATED_VERTEX(geometry, edge_designator) \
	(DYNAMIC_ARRAY_GET_ELEMENT(&(geometry)->vertices, (DYNAMIC_ARRAY_GET_ELEMENT(&(geometry)->edges, (edge_designator) & LONG_MAX, struct connected_edge))->vertex_indices[((edge_designator) & LONG_MIN) != 0], real_point3d))

/* ---------- prototypes */

static long connected_geometry_find_or_add_vertex(struct dynamic_array *vertices, real_point3d const *point);
static long connected_geometry_find_or_add_edge(struct connected_geometry *geometry, long triangle_index, long vertex_index0, long vertex_index1);

/* ---------- public code */

__inline boolean vertex_coordinate_equal(real b, real a)
{
	return fabs(a - b) < _valid_real_epsilon;
}

void connected_geometry_new(struct connected_geometry *geometry)
{
	dynamic_array_new(&geometry->vertices, sizeof(real_point3d));
	dynamic_array_new(&geometry->edges, sizeof(struct connected_edge));
	dynamic_array_new(&geometry->triangles, sizeof(struct connected_triangle));
}

void connected_geometry_delete(struct connected_geometry *geometry)
{
	long edge_index;

	for (edge_index = 0; edge_index < geometry->edges.count; edge_index++)
	{
		struct connected_edge *edge = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->edges, edge_index, struct connected_edge);

		dynamic_array_delete(&edge->triangle_indices);
	}

	dynamic_array_delete(&geometry->vertices);
	dynamic_array_delete(&geometry->edges);
	dynamic_array_delete(&geometry->triangles);
}

void connected_geometry_group_recursive(
	struct connected_geometry *geometry,
	connected_geometry_group_proc proc,
	void *data,
	long group_index,
	long triangle_index)
{
	struct connected_triangle *triangle = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->triangles, triangle_index, struct connected_triangle);

	if (triangle->group_index == NONE && (!proc || proc(data, geometry, triangle, group_index)))
	{
		short i;

		triangle->group_index = group_index;

		for (i = 0; i < 3; i++)
		{
			long edge_designator = triangle->edge_designators[i];

			if (edge_designator != NONE)
			{
				struct connected_edge *edge = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->edges, edge_designator & LONG_MAX, struct connected_edge);
				short j;

				for (j = 0; j < edge->triangle_indices.count; j++)
				{
					connected_geometry_group_recursive(geometry, proc, data, group_index,
						*DYNAMIC_ARRAY_GET_ELEMENT(&edge->triangle_indices, j, long));
				}
			}
		}
	}
}

static long connected_geometry_find_or_add_vertex(struct dynamic_array *vertices, real_point3d const *point)
{
	long vertex_index;

	for (vertex_index = 0; vertex_index < vertices->count; vertex_index++)
	{
		if (vertex_coordinate_equal(DYNAMIC_ARRAY_GET_ELEMENT(vertices, vertex_index, real_point3d)->x, point->x)
			&& vertex_coordinate_equal(DYNAMIC_ARRAY_GET_ELEMENT(vertices, vertex_index, real_point3d)->y, point->y)
			&& vertex_coordinate_equal(DYNAMIC_ARRAY_GET_ELEMENT(vertices, vertex_index, real_point3d)->z, point->z))
		{
			break;
		}
	}

	if (vertex_index == vertices->count)
	{
		vertex_index = dynamic_array_add_element(vertices);
		if (vertex_index != NONE)
		{
			*DYNAMIC_ARRAY_GET_ELEMENT(vertices, vertex_index, real_point3d) = *point;
		}
	}

	return vertex_index;
}

static long connected_geometry_find_or_add_edge(
	struct connected_geometry *geometry,
	long triangle_index,
	long vertex_index0,
	long vertex_index1)
{
	long edge_index;
	boolean reversed;

	for (edge_index = 0; edge_index < geometry->edges.count; edge_index++)
	{
		struct connected_edge *edge = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->edges, edge_index, struct connected_edge);

		if (edge->vertex_indices[0] == vertex_index0 && edge->vertex_indices[1] == vertex_index1)
		{
			reversed = TRUE;
			break;
		}
		if (edge->vertex_indices[0] == vertex_index1 && edge->vertex_indices[1] == vertex_index0)
		{
			reversed = FALSE;
			break;
		}
	}

	if (edge_index == geometry->edges.count)
	{
		edge_index = dynamic_array_add_element(&geometry->edges);
		reversed = TRUE;

		if (edge_index == NONE)
		{
			return NONE;
		}
		else
		{
			struct connected_edge *edge = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->edges, edge_index, struct connected_edge);

			dynamic_array_new(&edge->triangle_indices, sizeof(long));
			edge->vertex_indices[0] = vertex_index0;
			edge->vertex_indices[1] = vertex_index1;
		}
	}

	if (edge_index != NONE)
	{
		struct connected_edge *edge = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->edges, edge_index, struct connected_edge);
		long element_index = dynamic_array_add_element(&edge->triangle_indices);

		if (element_index != NONE)
		{
			*DYNAMIC_ARRAY_GET_ELEMENT(&edge->triangle_indices, element_index, long) = triangle_index;

		}
		else
		{
			return NONE;
		}
	}

	return edge_index == NONE ? NONE : (reversed ? (edge_index | LONG_MIN) : (edge_index & LONG_MAX));
}

static __inline boolean connected_triangles_match(struct connected_triangle const *other, struct connected_triangle const *triangle)
{
	short a;

	for (a = 0; a < 3; a++)
	{
		short b;

		for (b = 0; b < 3; b++)
		{
			if ((other->edge_designators[b] & LONG_MAX) == (triangle->edge_designators[a] & LONG_MAX))
			{
				break;
			}
		}

		if (b == 3)
		{
			return FALSE;
		}
	}

	return TRUE;
}

long connected_geometry_add_triangle(
	struct connected_geometry *geometry,
	real_point3d const *p0,
	real_point3d const *p1,
	real_point3d const *p2,
	boolean check_for_duplicates)
{
	long triangle_index = dynamic_array_add_element(&geometry->triangles);

	if (triangle_index != NONE)
	{
		struct connected_triangle *triangle = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->triangles, triangle_index, struct connected_triangle);
		long vertex_indices[3];
		short i;

		vertex_indices[0] = connected_geometry_find_or_add_vertex(&geometry->vertices, p0);
		vertex_indices[1] = connected_geometry_find_or_add_vertex(&geometry->vertices, p1);
		vertex_indices[2] = connected_geometry_find_or_add_vertex(&geometry->vertices, p2);

		if (vertex_indices[0] == NONE || vertex_indices[1] == NONE || vertex_indices[2] == NONE)
		{
			triangle_index = NONE;
		}

		for (i = 0; i < 3; i++)
		{
			triangle->edge_designators[i] = connected_geometry_find_or_add_edge(geometry, triangle_index, vertex_indices[i], vertex_indices[(i + 1) % 3]);
			if (triangle->edge_designators[i] == NONE)
			{
				triangle_index = NONE;
			}
		}

		triangle->group_index = NONE;
		csmemset(triangle->user_data, 0, sizeof(triangle->user_data));

		if (check_for_duplicates)
		{
			long other_index;

			for (other_index = 0; other_index < geometry->triangles.count - 1; other_index++)
			{
				struct connected_triangle *other = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->triangles, other_index, struct connected_triangle);
				if (connected_triangles_match(other, triangle))
				{
					static boolean warned;

					error_geometry_triangle(p0, p1, p2, global_real_argb_orange);
					if (!warned)
					{
						printf("### WARNING: found duplicate triangle building connected geometry. YOU SHOULD FIX THIS. (see orange in error geometry)\r\n");
						warned = TRUE;
					}

					triangle_index = NONE;
					break;
				}
			}
		}
	}

	return triangle_index;
}

boolean triangle_coplanar(void *data, struct connected_geometry *geometry, struct connected_triangle *triangle, long group_index)
{
	real_plane3d const *plane = data;
	real_point3d const *p0 = GET_DESIGNATED_VERTEX(geometry, triangle->edge_designators[0]);
	real_point3d const *p1 = GET_DESIGNATED_VERTEX(geometry, triangle->edge_designators[1]);
	real_point3d const *p2 = GET_DESIGNATED_VERTEX(geometry, triangle->edge_designators[2]);

	if (fabs(plane3d_distance_to_point(plane, p0)) < 0.01f
		&& fabs(plane3d_distance_to_point(plane, p1)) < 0.01f
		&& fabs(plane3d_distance_to_point(plane, p2)) < 0.01f)
	{
		real_plane3d triangle_plane;

		if (plane3d_from_points(&triangle_plane, p0, p2, p1) && dot_product3d(&plane->n, &triangle_plane.n) > 0.0f)
		{
			return TRUE;
		}
	}

	return FALSE;
}

void connected_geometry_add_intermediate_triangle(
	struct connected_geometry *geometry,
	struct intermediate_geometry *intermediate_geometry,
	long triangle_index,
	boolean check_for_duplicates)
{
	struct intermediate_triangle *triangle = DYNAMIC_ARRAY_GET_ELEMENT(&intermediate_geometry->triangles, triangle_index, struct intermediate_triangle);

	connected_geometry_add_triangle(geometry,
		&(DYNAMIC_ARRAY_GET_ELEMENT(&intermediate_geometry->vertices, triangle->vertex_indices[0], struct intermediate_vertex))->position,
		&(DYNAMIC_ARRAY_GET_ELEMENT(&intermediate_geometry->vertices, triangle->vertex_indices[1], struct intermediate_vertex))->position,
		&(DYNAMIC_ARRAY_GET_ELEMENT(&intermediate_geometry->vertices, triangle->vertex_indices[2], struct intermediate_vertex))->position,
		check_for_duplicates);
}

long connected_geometry_group_coplanar(struct connected_geometry *geometry)
{
	long group_count = 0;
	long triangle_index;

	for (triangle_index = 0; triangle_index < geometry->triangles.count; triangle_index++)
	{
		struct connected_triangle *triangle = DYNAMIC_ARRAY_GET_ELEMENT(&geometry->triangles, triangle_index, struct connected_triangle);
		real_plane3d plane;

		plane3d_from_points(&plane,
			GET_DESIGNATED_VERTEX(geometry, triangle->edge_designators[0]),
			GET_DESIGNATED_VERTEX(geometry, triangle->edge_designators[2]),
			GET_DESIGNATED_VERTEX(geometry, triangle->edge_designators[1]));

		if (triangle->group_index == NONE)
		{
			connected_geometry_group_recursive(geometry, triangle_coplanar, &plane, group_count, triangle_index);
			group_count++;
		}
	}

	return group_count;
}
