#ifndef __INTERMEDIATE_GEOMETRY_H__
#define __INTERMEDIATE_GEOMETRY_H__

/* ---------- headers */

#include "math/real_math.h"
#include "memory/array.h"

/* ---------- types */

struct intermediate_vertex
{
	long unknown_00;
	long unknown_04;
	real_point3d position;
	unsigned char unknown_14[0x3C];
};

struct intermediate_triangle
{
	long material_index;
	long region_index;
	long vertex_indices[3];
	long node_count;
	long node_indices[6];
	long user_data;
};

struct intermediate_geometry
{
	char name[256];
	unsigned long node_list_checksum;
	struct dynamic_array nodes;
	struct dynamic_array materials;
	struct dynamic_array markers;
	struct dynamic_array regions;
	struct dynamic_array triangles;
	struct dynamic_array vertices;
	long user_data;
};

#endif
