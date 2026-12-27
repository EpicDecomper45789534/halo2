#include "mcc/vista.h"

/* ---------- headers */

#include "architect/h2alang/h2alang.h"
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "structures/structure_runtime_decals.h"
#include "structures/structures.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\structures\\structures.cpp"

enum
{
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3,
	MAXIMUM_STRUCTURE_TEST_VECTOR_COUNT = 3,
	k_prt_collision_warning_interval = 5000
};

#define STRUCTURE_TEST_VECTOR_STEP 0.02f

/* ---------- prototypes */

short structure_clusters_in_sphere_recursive(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices);
bool structure_render_surface_from_object_collision(collision_result const *collision, long render_model_index, geometry_lightmap_lookup *geometry);

/* ---------- globals */

bool debug_fog_planes;

static struct
{
	bool initialized;
	bool cluster_marker_initialized;
	long cluster_marker;
	long cluster_magic_numbers[MAXIMUM_CLUSTERS_PER_STRUCTURE];
	bool instanced_geometry_marker_initialized;
	long instanced_geometry_marker;
	long instanced_geometry_magic_numbers[k_maximum_instance_geometry_instances_per_structure_bsp];
} structure_globals;

bool debug_structure_sampling;

/* ---------- code */

short structure_clusters_in_sphere(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices, short *out_actual_cluster_count)
{
	short intersected_count = 0;

	match_assert(THIS_FILE, 194, position);
	match_assert(THIS_FILE, 195, radius>=0.f);
	match_assert(THIS_FILE, 196, maximum_count>0);
	match_assert(THIS_FILE, 197, intersected_indices);

	if (cluster_index != NONE)
	{
		if (radius > 0.0f)
		{
			structure_cluster_marker_begin();
			intersected_count = structure_clusters_in_sphere_recursive(cluster_index, position, radius, maximum_count, intersected_indices);
			structure_cluster_marker_end();
		}
		else
		{
			intersected_count = 1;

			if (maximum_count > 0)
			{
				intersected_indices[0] = cluster_index;
			}
		}
	}

	if (out_actual_cluster_count)
	{
		*out_actual_cluster_count = intersected_count;
	}

	intersected_count = MIN(intersected_count, maximum_count);

	return intersected_count;
}

void structure_cluster_marker_begin(void)
{
	match_assert(THIS_FILE, 339, !structure_globals.cluster_marker_initialized);

	structure_globals.cluster_marker++;
	structure_globals.cluster_marker_initialized = true;
}

bool structure_cluster_unmarked(short cluster_index)
{
	match_assert(THIS_FILE, 350, structure_globals.cluster_marker_initialized);
	match_assert(THIS_FILE, 351, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (structure_globals.cluster_magic_numbers[cluster_index] != structure_globals.cluster_marker)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool structure_cluster_mark(short cluster_index)
{
	match_assert(THIS_FILE, 366, structure_globals.cluster_marker_initialized);
	match_assert(THIS_FILE, 367, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (structure_globals.cluster_magic_numbers[cluster_index] != structure_globals.cluster_marker)
	{
		structure_globals.cluster_magic_numbers[cluster_index] = structure_globals.cluster_marker;
		return true;
	}
	else
	{
		return false;
	}
}

void structure_cluster_marker_end(void)
{
	match_assert(THIS_FILE, 384, structure_globals.cluster_marker_initialized);

	structure_globals.cluster_marker_initialized = false;
}

void structure_instanced_geometry_marker_begin(void)
{
	match_assert(THIS_FILE, 394, !structure_globals.instanced_geometry_marker_initialized);

	structure_globals.instanced_geometry_marker++;
	structure_globals.instanced_geometry_marker_initialized = true;
}

bool structure_instanced_geometry_unmarked(short instanced_geometry_index)
{
	match_assert(THIS_FILE, 405, structure_globals.instanced_geometry_marker_initialized);
	match_assert(THIS_FILE, 406, instanced_geometry_index>=0 && instanced_geometry_index<k_maximum_instance_geometry_instances_per_structure_bsp);

	if (structure_globals.instanced_geometry_magic_numbers[instanced_geometry_index] != structure_globals.instanced_geometry_marker)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool structure_instanced_geometry_mark(short instanced_geometry_index)
{
	match_assert(THIS_FILE, 421, structure_globals.instanced_geometry_marker_initialized);
	match_assert(THIS_FILE, 422, instanced_geometry_index>=0 && instanced_geometry_index<k_maximum_instance_geometry_instances_per_structure_bsp);

	if (structure_globals.instanced_geometry_magic_numbers[instanced_geometry_index] != structure_globals.instanced_geometry_marker)
	{
		structure_globals.instanced_geometry_magic_numbers[instanced_geometry_index] = structure_globals.instanced_geometry_marker;
		return true;
	}
	else
	{
		return false;
	}
}

void structure_instanced_geometry_marker_end(void)
{
	match_assert(THIS_FILE, 439, structure_globals.instanced_geometry_marker_initialized);

	structure_globals.instanced_geometry_marker_initialized = false;
}

bool structure_render_surface_from_point_and_leaf(collision_result const *collision, geometry_lightmap_lookup *geometry, bool blocking);

bool structure_test_vector(real_point3d const *p, real_vector3d const *v, real_point3d *collision_point, long ignore_object_index, bool blocking, bool ignore_non_prt_objects, geometry_lightmap_lookup *geometry)
{
	unsigned long structure_test_flags = _collision_test_structure_geometry_flags | FLAG(_collision_test_ignore_invisible_surfaces_bit);
	collision_result collision;
	bool done;
	bool success = false;
	long pass_count;

	match_assert(THIS_FILE, 894, p);
	match_assert(THIS_FILE, 895, v);
	match_assert(THIS_FILE, 896, geometry);

	*collision_point = *p;

	if (!ignore_non_prt_objects)
	{
		structure_test_flags |= FLAG(_collision_test_objects_bit) | FLAG(_collision_test_objects_scenery_bit) | FLAG(_collision_test_objects_machines_bit);
	}
	else
	{
		structure_test_flags |= FLAG(_collision_test_objects_bit) | FLAG(_collision_test_ignore_non_prt_objects_bit);
	}

	if (!rasterizer_lightmaps_available())
	{
		return false;
	}

	geometry->cluster_index = NONE;
	geometry->instance_index = NONE;
	geometry->object_index = NONE;
	pass_count = 0;

	do
	{
		done = true;

		collision_log_begin_user(THIS_FILE, 918, _collision_user_structure_lighting);

		if (collision_test_vector(structure_test_flags, collision_point, v, ignore_object_index, NONE, &collision))
		{
			bool use_prt = false;
			bool use_structure = true;

			if (collision.object_index != NONE)
			{
				bool lightmapped_scenery;
				object_datum *object = object_get(collision.object_index);
				long object_type = object->object.object_identifier.get_type();

				lightmapped_scenery = object_type == _object_type_scenery && scenery_lightmapping_policy(collision.object_index) != _scenery_lightmapping_policy_dynamic;

				use_prt = !lightmapped_scenery && object_is_prt_and_lightmapped(collision.object_index, &geometry->render_model_index, &geometry->collision_model_index);
				use_structure = false;

				if (!use_prt && !lightmapped_scenery)
				{
					structure_test_flags = _collision_test_structure_geometry_flags | FLAG(_collision_test_ignore_invisible_surfaces_bit);
					use_structure = collision_test_vector(structure_test_flags, collision_point, v, NONE, NONE, &collision);
				}
			}

			if (use_prt)
			{
				success = structure_render_surface_from_object_collision(&collision, geometry->render_model_index, geometry);
			}
			else if (use_structure)
			{
				success = structure_render_surface_from_point_and_leaf(&collision, geometry, blocking);
			}

			if (!success && TEST_FLAG(collision.flags, _collision_surface_two_sided_bit))
			{
				if (++pass_count < MAXIMUM_STRUCTURE_TEST_VECTOR_COUNT)
				{
					point_from_line3d(collision_point, v, STRUCTURE_TEST_VECTOR_STEP, collision_point);
					done = false;
				}
			}
		}

		collision_log_end_user(THIS_FILE, 965);
	}
	while (!done);

	return success;
}

bool structure_get_geometry(collision_result const *collision, geometry_lightmap_lookup *geometry)
{
	bool success = false;
	collision_result temp_collision;
	bool use_prt;
	bool use_structure;

	match_assert(THIS_FILE, 982, collision);
	match_assert(THIS_FILE, 983, geometry);

	if (!rasterizer_lightmaps_available())
	{
		return false;
	}

	geometry->cluster_index = NONE;
	geometry->instance_index = NONE;
	geometry->object_index = NONE;

	use_prt = false;
	use_structure = collision->type == _collision_result_structure || collision->type == _collision_result_instanced_geometry;

	if (collision->object_index != NONE)
	{
		bool lightmapped_scenery;
		object_datum *object = object_get(collision->object_index);
		long type = object->object.object_identifier.get_type();

		lightmapped_scenery = type == _object_type_scenery && scenery_lightmapping_policy(collision->object_index) != _scenery_lightmapping_policy_dynamic;

		use_prt = !lightmapped_scenery && object_is_prt_and_lightmapped(collision->object_index, &geometry->render_model_index, &geometry->collision_model_index);
		use_structure = false;

		if (!use_prt && !lightmapped_scenery)
		{
			unsigned long flags = _collision_test_structure_geometry_flags | FLAG(_collision_test_ignore_invisible_surfaces_bit);

			use_structure = collision_test_vector(flags, &collision->point, global_down3d, NONE, NONE, &temp_collision);
			collision = &temp_collision;
		}
	}

	if (use_prt)
	{
		success = structure_render_surface_from_object_collision(collision, geometry->render_model_index, geometry);
	}
	else if (use_structure)
	{
		success = structure_render_surface_from_point_and_leaf(collision, geometry, true);
	}

	return success;
}
