#ifndef __COLLISION_BSP_PHYSICS_DEFINITIONS_H__
#define __COLLISION_BSP_PHYSICS_DEFINITIONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "physics/havok_shape_classes.h"
#include "physics/havok_shapes.h"
#include "tag_files/tag_groups.h"

/* ---------- forward declarations */

struct collision_bsp;

/* ---------- classes */

class c_convex_welder_shape :
	public hkShape
{
public:
	virtual hkShapeType getType() const;
	virtual void getAabb(hkTransform const &local_to_world, hkReal tolerance, hkAabb &out) const;
	virtual hkBool castRay(hkShapeRayCastInput const &input, hkShapeRayCastOutput &output) const;

private:
	hkShape const *m_bv_tree_shape;
};
static_assert(sizeof(c_convex_welder_shape) == 0x20);

class c_mopp_bv_tree_shape :
	public hkMoppBvTreeShape
{
};

/* ---------- types */

struct s_collision_bsp_physics_definition
{
	c_collision_geometry_shape collision_geometry_shape;
	c_convex_welder_shape convex_welder_shape;
	c_mopp_bv_tree_shape mopp_bv_tree_shape;
	tag_data mopp_code_data;
};
static_assert(offsetof(s_collision_bsp_physics_definition, convex_welder_shape) == 0x50);
static_assert(offsetof(s_collision_bsp_physics_definition, mopp_bv_tree_shape) == 0x70);
static_assert(sizeof(s_collision_bsp_physics_definition) == 0xA0);

/* ---------- prototypes */

void collision_bsp_physics_fixup(s_collision_bsp_physics_definition *collision_bsp_physics_definition, collision_bsp const *bsp);

#endif // __COLLISION_BSP_PHYSICS_DEFINITIONS_H__
