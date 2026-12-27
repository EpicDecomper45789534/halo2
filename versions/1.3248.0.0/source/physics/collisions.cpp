#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "input/input.h" /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "ai/sector.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/crates.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_features.h"
#include "physics/collision_instanced_geometry.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "scenario/scenario_fog.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"

/* ---------- constants */

/* s_object_cluster_payload.object_collision_cull_flags */
enum
{
	_object_collision_cull_hidden_bit = 0,
	_object_collision_cull_cinematic_bit,
	_object_collision_cull_non_pathfindable_bit,
	_object_collision_cull_non_prt_bit,
	_object_collision_cull_dead_bipeds_bit,
	_object_collision_cull_passthrough_bipeds_bit,
	_object_collision_cull_non_aoe_blocking_crates_bit,

	k_object_collision_cull_flags_count
};

/* ---------- prototypes */

bool object_test_point(long object_index, unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index);
bool object_test_point_internal(long object_index, bool early_rejection_success, unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index);
void build_collision_result_from_bsp_result(collision_result *collision, collision_bsp_test_vector_result const *result, real_matrix4x3 const *transform);
unsigned long build_bsp_flags_from_collision_flags(unsigned long flags);
word collision_compute_cull_flags(unsigned long flags);

/* ---------- code */

void build_collision_result_from_bsp_result(
	collision_result *collision,
	collision_bsp_test_vector_result const *result,
	real_matrix4x3 const *transform)
{
	collision->t = result->t;

	if (transform)
	{
		matrix4x3_transform_plane(transform, result->plane, &collision->plane);
		if (result->plane_designator & k_bsp3d_plane_designator_back_flag)
		{
			plane3d_negate(&collision->plane, &collision->plane);
		}
	}
	else if (result->plane_designator & k_bsp3d_plane_designator_back_flag)
	{
		plane3d_negate(result->plane, &collision->plane);
	}
	else
	{
		collision->plane = *result->plane;
	}

	collision->leaf_index = result->leaf_index;
	collision->surface_index = result->surface_index;
	collision->plane_designator = result->plane_designator;
	collision->flags = result->flags;
	collision->breakable_surface_index = result->breakable_surface_index;
	collision->material_index = result->material_index;
}

unsigned long build_bsp_flags_from_collision_flags(
	unsigned long flags)
{
	unsigned long bsp_flags = 0;

	SET_FLAG(bsp_flags, _collision_bsp_test_front_facing_surfaces_bit, TEST_BIT(flags, _collision_test_front_facing_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_back_facing_surfaces_bit, TEST_BIT(flags, _collision_test_back_facing_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_two_sided_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_two_sided_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_invisible_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_invisible_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_ignore_breakable_surfaces_bit, TEST_BIT(flags, _collision_test_ignore_breakable_surfaces_bit));
	SET_FLAG(bsp_flags, _collision_bsp_test_allow_early_out_bit, TEST_BIT(flags, _collision_test_allow_early_out_bit));

	return bsp_flags;
}

bool object_test_point(long object_index, unsigned long flags, real_point3d const *point, long first_ignore_object_index, long second_ignore_object_index)
{
	bool hit = false;

	if (!object_is_hidden(object_index) &&
		object_test_point_internal(object_index, false, flags, point, first_ignore_object_index, second_ignore_object_index))
	{
		hit = true;
	}

	return hit;
}

bool collision_test_sphere(unsigned long flags, real_point3d const *center, real radius, long first_ignore_object_index, long second_ignore_object_index)
{
	collision_bsp_test_sphere_result result;

	if (bsp3d_test_point(global_bsp3d_get(), 0, center) == NONE ||
		collision_bsp_test_sphere(global_collision_bsp_get(), k_maximum_breakable_surfaces_per_structure_bsp, breakable_surface_flags_get(NONE), center, radius, &result))
	{
		return true;
	}

	return false;
}

short collision_move_sphere(
	unsigned long flags,
	real_point3d const *old_position,
	real_vector3d const *old_velocity,
	real radius,
	long first_ignore_object_index,
	long second_ignore_object_index,
	real_point3d *new_position,
	real_vector3d *new_velocity,
	short maximum_collision_count,
	collision_plane *collisions)
{
	return collision_move_pill(flags, old_position, old_velocity, 0.0f, radius, first_ignore_object_index, second_ignore_object_index, new_position, new_velocity, maximum_collision_count, collisions);
}

word collision_compute_cull_flags(unsigned long flags)
{
	word cull_flags = 0;

	SET_BIT(cull_flags, _object_collision_cull_hidden_bit, true);
	SET_BIT(cull_flags, _object_collision_cull_cinematic_bit, TEST_BIT(flags, _collision_test_ignore_cinematic_objects_bit));
	SET_BIT(cull_flags, _object_collision_cull_non_pathfindable_bit, TEST_BIT(flags, _collision_test_ignore_nonpathfindable_objects_bit));
	SET_BIT(cull_flags, _object_collision_cull_non_prt_bit, TEST_BIT(flags, _collision_test_ignore_non_prt_objects_bit));
	SET_BIT(cull_flags, _object_collision_cull_dead_bipeds_bit, TEST_BIT(flags, _collision_test_ignore_dead_bipeds_bit));
	SET_BIT(cull_flags, _object_collision_cull_passthrough_bipeds_bit, TEST_BIT(flags, _collision_test_ignore_passthrough_bipeds_bit));
	SET_BIT(cull_flags, _object_collision_cull_non_aoe_blocking_crates_bit, TEST_BIT(flags, _collision_test_ignore_geometry_that_ignores_aoe_bit));

	return cull_flags;
}
