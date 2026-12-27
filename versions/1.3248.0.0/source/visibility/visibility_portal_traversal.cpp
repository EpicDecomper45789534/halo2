#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_portal_activation.h"
#include "visibility/visibility_portal_traversal.h"
#include "visibility/visibility_projections_and_volumes.h"

#ifndef TAG_BUILD
#include "math/geometry.h" /* Its declarations restore the register load order in the portal stack. */
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\visibility\\visibility_portal_traversal.cpp"

enum
{
	MAXIMUM_POINTS_PER_PORTAL_HULL = 64,
	MAXIMUM_WORKING_PORTALS = 1024,
	AVERAGE_POINTS_PER_PORTAL_HULL = 20,
	MAXIMUM_WORKING_PORTAL_STACK_POINTS = MAXIMUM_WORKING_PORTALS * AVERAGE_POINTS_PER_PORTAL_HULL
};

enum
{
	_portal_facing_none = 0,
	_portal_facing_below,
	_portal_facing_above,
	_portal_facing_degenerate,
	NUMBER_OF_PORTAL_FACINGS
};

static real const k_visibility_merge_fudge_factor = 1.5f;

/* ---------- types */

struct portal_hull_s
{
	real_rectangle2d bounds;
	short point_count;
	real_point2d *points;
};

struct transformed_portal_s
{
	unsigned long flags;
	byte facing;
	short cluster_indices[2];
	real nearest_z;
	portal_hull_s hull;
};

struct working_portal_s
{
	long projection_index;
	short parent_working_portal_index;
	short portal_index;
	short cluster_index;
	short created_volume_index;
	portal_hull_s hull;
	real nearest_z;
	long killed_by_index;
	c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> traversed_portal_flags;
};

struct working_portal_stack_s
{
	c_static_stack<working_portal_s, MAXIMUM_WORKING_PORTALS> portal_stack;
	c_static_stack_allocator<real_point2d, MAXIMUM_WORKING_PORTAL_STACK_POINTS> point_stack;
};

template<typename t_index, long k_count>
struct static_index_queue_s
{
	long read;
	long write;
	t_index indices[k_count];

	static_index_queue_s() :
		read(0),
		write(0)
	{
	}

	bool valid()
	{
		return read >= 0 && read < k_count && write >= 0 && write < k_count;
	}

	bool empty()
	{
		match_assert(THIS_FILE, 111, valid());

		return read == write;
	}

	bool full()
	{
		match_assert(THIS_FILE, 112, valid());

		return (write + 1) % k_count == read;
	}

	long increment(long &index)
	{
		long result = index;

		index = index + 1;
		if (index == k_count)
		{
			index = 0;
		}

		return result;
	}

	void enqueue(t_index index)
	{
		match_assert(THIS_FILE, 114, !full());

		indices[increment(write)] = index;
	}

	t_index dequeue()
	{
		match_assert(THIS_FILE, 115, !empty());

		return indices[increment(read)];
	}
};

struct transformed_portal_cache_s
{
	structure_bsp const *structure;
	struct collision_bsp const *collision_bsp;
	visibility_projection const *projection;
	real_plane3d clip_plane;
	c_static_flags<MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> transformed_portal_flags;
	c_static_array<transformed_portal_s, MAXIMUM_CLUSTER_PORTALS_PER_STRUCTURE> transformed_portals;
	c_static_stack_allocator<real_point2d, MAXIMUM_WORKING_PORTAL_STACK_POINTS> point_stack;

	transformed_portal_cache_s(structure_bsp const *s, visibility_projection const *projection);
	transformed_portal_s *transform_portal(long portal_index);
	long compute_portal_facing(cluster_portal const *portal, long clipped_point_count, bool *projection_origin_in_portal_flag);
	bool projection_origin_in_portal(cluster_portal const *portal);
};

struct cluster_working_portals_s
{
	c_static_flags<MAXIMUM_CLUSTERS_PER_STRUCTURE> first_working_portal_indices_flags;
	c_static_array<short, MAXIMUM_CLUSTERS_PER_STRUCTURE> first_working_portal_indices;
	c_static_array<short, MAXIMUM_WORKING_PORTALS> next_working_portal_indices;

	cluster_working_portals_s(structure_bsp const *structure);
	void insert(short cluster_index, short working_portal_index);
	short get_first(short cluster_index);
	short get_next(short cluster_index, short working_portal_index);
};

/* ---------- prototypes */

void render_debug_visibility_region(s_visibility_region const *region);

/* ---------- globals */

long visibility_debug_portals_cluster_index = NONE;
bool visibility_perform_final_checks = true;
bool visibility_merge_working_portals = true;

long visibility_debug_light_cluster_intersections_mode;
bool visibility_debug_light_cluster_intersections;
bool visibility_debug_region_projections;
bool visibility_debug_working_portals;
bool visibility_debug_region_volumes;
bool visibility_debug_volume_intersections;
bool visibility_debug_region_volumes_by_cluster_index;
long visibility_debug_region_volumes_cluster_index;
bool visibility_debug_portals;
bool visibility_debug_subcluster_lighting;
bool visibility_debug_subcluster_cycle;
bool visibility_debug_subcluster_lighting_text_list;
bool visibility_dont_use_precomputed_lights;

static profile_section profile_section_visibility_build_portals_build_region = { "visibility_build_portals_build_region", NONE, true };
static profile_section profile_section_visibility_build_portals_merge = { "visibility_build_portals_merge", NONE, true };
static profile_section profile_section_visibility_build_portals_traverse = { "visibility_build_portals_traverse", NONE, true };
static profile_section profile_section_visibility_build_region_from_projections = { "visibility_build_region_from_projections", NONE, true };

/* ---------- code */

void render_debug_visibility_region(s_visibility_region const *region)
{
	if (visibility_debug_region_projections)
	{
		for (long projection_index = 0; projection_index < region->projection_count; projection_index++)
		{
			visibility_projection const *projection = &region->projections[projection_index];
			long const slice_count = 15;
			long slice_index;

			for (slice_index = 0; slice_index < slice_count; slice_index++)
			{
				real t = (real)slice_index / (real)(slice_count - 1);
				real z_distance = ((projection->far_distance - projection->near_distance) * t) + projection->near_distance;
				real_point3d slice_points[NUMBEROF(projection->convex_hull_points)];
				long point_index;

				for (point_index = 0; point_index < projection->convex_hull_point_count; point_index++)
				{
					real_point3d basis_space_point;

					basis_space_point.x = projection->convex_hull_points[point_index].x * z_distance;
					basis_space_point.y = projection->convex_hull_points[point_index].y * z_distance;
					basis_space_point.z = -z_distance;

					matrix4x3_transform_point(&projection->basis_to_world, &basis_space_point, &slice_points[point_index]);
				}

				render_debug_polygon_edges(slice_points, (short)projection->convex_hull_point_count, global_real_argb_cyan);
			}
		}
	}

	if (visibility_debug_region_volumes)
	{
		for (long volume_index = 0; volume_index < region->volume_count; volume_index++)
		{
			visibility_volume const *volume = &region->volumes[volume_index];
			bool draw = true;

			if (draw)
			{
				render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_bottom_left], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_bottom_right], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_top_right], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_top_left], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
				render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_tip], global_real_argb_lightblue);
			}
		}
	}
}

/* ---------- cluster_working_portals_s */

cluster_working_portals_s::cluster_working_portals_s(structure_bsp const *structure) :
	first_working_portal_indices_flags(structure->clusters.count, 0)
{
}

void cluster_working_portals_s::insert(short cluster_index, short working_portal_index)
{
	if (!first_working_portal_indices_flags.test(cluster_index))
	{
		next_working_portal_indices[working_portal_index] = NONE;
		first_working_portal_indices[cluster_index] = working_portal_index;
		first_working_portal_indices_flags.set(cluster_index, true);
	}
	else
	{
		next_working_portal_indices[working_portal_index] = first_working_portal_indices[cluster_index];
		first_working_portal_indices[cluster_index] = working_portal_index;
	}
}

short cluster_working_portals_s::get_first(short cluster_index)
{
	return first_working_portal_indices_flags.test(cluster_index) ? first_working_portal_indices[cluster_index] : NONE;
}
