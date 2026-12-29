#ifndef __COLLISION_BSP_DEFINITIONS_H__
#define __COLLISION_BSP_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_NODES_PER_BSP3D = 131072,
	MAXIMUM_PLANES_PER_BSP3D = 65536,
	MAXIMUM_LEAVES_PER_BSP3D = 65536,
	MAXIMUM_NODES_PER_BSP2D = 65535,
	MAXIMUM_BSP2D_REFERENCES_PER_COLLISION_BSP = 131072,
	MAXIMUM_SURFACES_PER_COLLISION_BSP = 131072,
	MAXIMUM_EDGES_PER_COLLISION_BSP = 262144,
	MAXIMUM_VERTICES_PER_COLLISION_BSP = 131072,
	MAXIMUM_VERTICES_PER_COLLISION_SURFACE = 8,
	MAXIMUM_EDGES_PER_COLLISION_SURFACE = 8
};

/* collision_leaf.flags */
enum
{
	_collision_leaf_contains_two_sided_bit = 0,
	NUMBER_OF_COLLISION_LEAF_FLAGS
};

/* collision_surface.flags */
enum
{
	_collision_surface_two_sided_bit = 0,
	_collision_surface_invisible_bit,
	_collision_surface_climbable_bit,
	_collision_surface_breakable_bit,
	NUMBER_OF_COLLISION_SURFACE_FLAGS
};

/* ---------- types */

struct bsp3d
{
	struct tag_block nodes;
	struct tag_block planes;
};

/* The highest bit of a child marks a leaf, and NONE is outside of the bsp. */
struct bsp3d_node
{
	long plane_index;
	long child_indices[2];
};

struct bsp2d
{
	struct tag_block nodes;
};

struct bsp2d_node
{
	real_plane2d plane;
	long child_indices[2];
};

struct collision_bsp
{
	struct bsp3d bsp3d;
	struct tag_block leaves;
	struct tag_block bsp2d_references;
	struct bsp2d bsp2d;
	struct tag_block surfaces;
	struct tag_block edges;
	struct tag_block vertices;
};

struct collision_leaf
{
	word flags;
	short bsp2d_reference_count;
	long first_bsp2d_reference_index;
};

struct bsp2d_reference
{
	long plane_designator;
	long root_index;
};

struct collision_surface
{
	long plane_designator;
	long first_edge_index;
	byte flags;
	byte breakable_surface_index;
	short material_index;
};

struct collision_edge
{
	long vertex_indices[2];
	long edge_indices[2];
	long surface_indices[2];
};

struct collision_vertex
{
	real_point3d point;
	long first_edge_index;
};

#endif
