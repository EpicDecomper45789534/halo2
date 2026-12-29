#ifndef __COLLISION_MODEL_DEFINITIONS_H__
#define __COLLISION_MODEL_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "objects/damage_resistances.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define COLLISION_MODEL_DEFINITION_TAG 0x636f6c6c /* 'coll' */

/* ---------- types */

struct collision_model
{
	struct damage_resistance resistance;
	long unused[4];
	real_rectangle3d pathfinding_box;
	struct tag_block pathfinding_spheres;
	struct tag_block nodes;                /* collision_node */
};

struct collision_model_pathfinding_sphere
{
	short node_index;
	word pad;
	long unused[3];
	real_point3d center;
	real radius;
};

struct collision_node
{
	char name[32];
	short region_index;
	short parent_node_index;
	short next_sibling_node_index;
	short first_child_node_index;
	long unused[2];
	word pad;
	short runtime_damage_part;
	struct tag_block bsps;                 /* collision_bsp */
};

/* ---------- inline code */

__inline short collision_model_get_material_type(struct collision_model const *model, short material_index)
{
	return material_index != NONE ? TAG_BLOCK_GET_ELEMENT(&model->resistance.materials, material_index, struct damage_material)->type : NONE;
}

#endif
