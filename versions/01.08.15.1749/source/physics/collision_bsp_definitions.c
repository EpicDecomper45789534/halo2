/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/collision_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- globals */

TAG_BLOCK_WITH_FIELDS(bsp3d_nodes_block, "bsp3d node", bsp3d_nodes_block_fields, MAXIMUM_NODES_PER_BSP3D, sizeof(struct bsp3d_node), NULL, NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*" },
	{ _field_long_integer, "back child*" },
	{ _field_long_integer, "front child*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_WITH_FIELDS(planes_block, "plane", planes_block_fields, MAXIMUM_PLANES_PER_BSP3D, sizeof(real_plane3d), NULL, NULL, NULL, NULL)
{
	{ _field_real_plane3d, "plane*" },
	FIELD_TERMINATOR
};

TAG_FLAGS(collision_leaf_flags, NUMBER_OF_COLLISION_LEAF_FLAGS)
{
	"contains double-sided surfaces"
};

TAG_BLOCK_WITH_FIELDS(leaves_block, "leaf", leaves_block_fields, MAXIMUM_LEAVES_PER_BSP3D, sizeof(struct collision_leaf), NULL, NULL, NULL, NULL)
{
	{ _field_word_flags, "flags*", &collision_leaf_flags },
	{ _field_short_integer, "bsp2d reference count*" },
	{ _field_long_integer, "first bsp2d reference*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_WITH_FIELDS(bsp2d_nodes_block, "bsp2d node", bsp2d_nodes_block_fields, MAXIMUM_NODES_PER_BSP2D, sizeof(struct bsp2d_node), NULL, NULL, NULL, NULL)
{
	{ _field_real_plane2d, "plane*" },
	{ _field_long_integer, "left child*" },
	{ _field_long_integer, "right child*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_WITH_FIELDS(bsp2d_references_block, "bsp2d reference", bsp2d_references_block_fields, MAXIMUM_BSP2D_REFERENCES_PER_COLLISION_BSP, sizeof(struct bsp2d_reference), NULL, NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*", &planes_block },
	{ _field_long_integer, "bsp2d node*", &bsp2d_nodes_block },
	FIELD_TERMINATOR
};

TAG_FLAGS(collision_surface_flags, NUMBER_OF_COLLISION_SURFACE_FLAGS)
{
	"two sided",
	"invisible",
	"climbable",
	"breakable"
};

TAG_BLOCK_WITH_FIELDS(surfaces_block, "surface", surfaces_block_fields, MAXIMUM_SURFACES_PER_COLLISION_BSP, sizeof(struct collision_surface), NULL, NULL, NULL, NULL)
{
	{ _field_long_integer, "plane*" },
	{ _field_long_integer, "first edge*" },
	{ _field_byte_flags, "flags*", &collision_surface_flags },
	{ _field_char_integer, "breakable surface*" },
	{ _field_short_integer, "material*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_WITH_FIELDS(edges_block, "edge", edges_block_fields, MAXIMUM_EDGES_PER_COLLISION_BSP, sizeof(struct collision_edge), NULL, NULL, NULL, NULL)
{
	{ _field_long_integer, "start vertex*" },
	{ _field_long_integer, "end vertex*" },
	{ _field_long_integer, "forward edge*" },
	{ _field_long_integer, "reverse edge*" },
	{ _field_long_integer, "left surface*" },
	{ _field_long_integer, "right surface*" },
	FIELD_TERMINATOR
};

TAG_BLOCK_WITH_FIELDS(vertices_block, "vertex", vertices_block_fields, MAXIMUM_VERTICES_PER_COLLISION_BSP, sizeof(struct collision_vertex), NULL, NULL, NULL, NULL)
{
	{ _field_real_point3d, "point*" },
	{ _field_long_integer, "first edge*" },
	FIELD_TERMINATOR
};

struct tag_field global_collision_bsp_fields[] =
{
	{ _field_block, "bsp3d nodes*", &bsp3d_nodes_block },
	{ _field_block, "planes*", &planes_block },
	{ _field_block, "leaves*", &leaves_block },
	{ _field_block, "bsp2d references*", &bsp2d_references_block },
	{ _field_block, "bsp2d nodes*", &bsp2d_nodes_block },
	{ _field_block, "surfaces*", &surfaces_block },
	{ _field_block, "edges*", &edges_block },
	{ _field_block, "vertices*", &vertices_block },
	FIELD_TERMINATOR
};
