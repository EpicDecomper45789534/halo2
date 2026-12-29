#ifndef __CONNECTED_GEOMETRY_H__
#define __CONNECTED_GEOMETRY_H__

/* ---------- headers */

#include "math/real_math.h"
#include "memory/array.h"

/* ---------- types */

struct connected_edge
{
	struct dynamic_array triangle_indices;
	long vertex_indices[2];
	unsigned char user_data[8];
};

struct connected_triangle
{
	long edge_designators[3];
	long group_index;
	unsigned char user_data[8];
};

struct connected_geometry
{
	struct dynamic_array vertices;
	struct dynamic_array edges;
	struct dynamic_array triangles;
};

typedef boolean (*connected_geometry_group_proc)(void *data, struct connected_geometry *geometry, struct connected_triangle *triangle, long group_index);

struct intermediate_geometry;

/* ---------- prototypes */

void connected_geometry_new(struct connected_geometry *geometry);
void connected_geometry_delete(struct connected_geometry *geometry);
void connected_geometry_group_recursive(struct connected_geometry *geometry, connected_geometry_group_proc proc, void *data, long group_index, long triangle_index);
long connected_geometry_add_triangle(struct connected_geometry *geometry, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, boolean check_for_duplicates);
void connected_geometry_add_intermediate_triangle(struct connected_geometry *geometry, struct intermediate_geometry *intermediate_geometry, long triangle_index, boolean check_for_duplicates);
long connected_geometry_group_coplanar(struct connected_geometry *geometry);

#endif
