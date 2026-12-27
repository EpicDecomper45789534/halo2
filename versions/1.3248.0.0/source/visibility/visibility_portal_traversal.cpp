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

#include "math/geometry.h" /* Its declarations restore the register load order in the portal stack. */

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

void build_working_portal_stack_merge_working_portals(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack);
void build_working_portal_stack_build_region(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, s_visibility_region *region);
bool build_working_portal_stack_add_working_portal_to_region(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, s_visibility_region *region, long working_portal_index, long cluster_index);
void render_debug_working_portal_stack(visibility_projection const *projection, working_portal_stack_s const *working_portal_stack);
void render_debug_visibility_region(s_visibility_region const *region);
bool compare_region_cluster_indices(long cluster_a_index, long cluster_b_index, s_visibility_region const *region);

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

void build_working_portal_stack_merge_working_portals(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack)
{
	long cluster_index;
	long merged_count = 0;
	structure_bsp const *structure = global_structure_bsp_get();

	match_assert(THIS_FILE, 423, cluster_working_portals);
	match_assert(THIS_FILE, 424, working_portal_stack);

	for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
	{
		long working_portal_index = cluster_working_portals->get_first((short)cluster_index);

		while (working_portal_index != NONE)
		{
			working_portal_s *working_portal = working_portal_stack->portal_stack.get(working_portal_index);
			long other_working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)working_portal_index);

			while (other_working_portal_index != NONE)
			{
				working_portal_s *other_working_portal = working_portal_stack->portal_stack.get(other_working_portal_index);
				real summed_area;
				real merged_area;
				real_rectangle2d merged_bounds = other_working_portal->hull.bounds;

				real_rectangle2d_enclose_rectangle(&merged_bounds, &working_portal->hull.bounds);
				merged_area = real_rectangle2d_area(&merged_bounds);
				summed_area = real_rectangle2d_area(&working_portal->hull.bounds) + real_rectangle2d_area(&other_working_portal->hull.bounds);

				if (merged_area < summed_area * k_visibility_merge_fudge_factor)
				{
					working_portal->killed_by_index = other_working_portal_index;
					other_working_portal->nearest_z = MIN(working_portal->nearest_z, other_working_portal->nearest_z);
					other_working_portal->hull.bounds = merged_bounds;
					merged_count++;
					break;
				}

				other_working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)other_working_portal_index);
			}

			working_portal_index = cluster_working_portals->get_next((short)cluster_index, (short)working_portal_index);
		}
	}
}

void build_working_portal_stack_build_region(cluster_working_portals_s *cluster_working_portals, working_portal_stack_s *working_portal_stack, long *const clusters_to_region_clusters, visibility_projection const *projections, long projection_index, s_visibility_region *region)
{
	long working_portal_index;
	long working_portal_count;

	match_assert(THIS_FILE, 577, cluster_working_portals);
	match_assert(THIS_FILE, 578, working_portal_stack);
	match_assert(THIS_FILE, 579, projections);
	match_assert(THIS_FILE, 580, region);

	for (working_portal_index = 0, working_portal_count = working_portal_stack->portal_stack.count(); working_portal_index < working_portal_count; working_portal_index++)
	{
		long cluster_index = working_portal_stack->portal_stack.get(working_portal_index)->cluster_index;
		long first_working_portal_index = cluster_working_portals->get_first((short)cluster_index);

		if (working_portal_index == first_working_portal_index)
		{
			if (!build_working_portal_stack_add_working_portal_to_region(cluster_working_portals, working_portal_stack, clusters_to_region_clusters, projections, projection_index, region, working_portal_index, cluster_index))
			{
				break;
			}
		}
		else if (projection_index == 0)
		{
			match_assert(THIS_FILE, 615, clusters_to_region_clusters[cluster_index]==NONE);
		}
	}
}

void render_debug_working_portal_stack(visibility_projection const *projection, working_portal_stack_s const *working_portal_stack)
{
	real scale = 2.0f * projection->near_distance;
	structure_bsp const *structure = global_structure_bsp_get();

	for (long working_portal_index = 0, working_portal_count = working_portal_stack->portal_stack.count(); working_portal_index < working_portal_count; working_portal_index++)
	{
		working_portal_s const *working_portal = working_portal_stack->portal_stack.get(working_portal_index);
		bool render_this_portal = true;

		if (visibility_debug_portals_cluster_index != NONE)
		{
			if (working_portal->portal_index != NONE)
			{
				cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 856, structure)->cluster_portals, working_portal->portal_index, cluster_portal const);

				if (portal->cluster_indices[0] != visibility_debug_portals_cluster_index && portal->cluster_indices[1] != visibility_debug_portals_cluster_index)
				{
					render_this_portal = false;
				}
			}
			else if (working_portal->cluster_index != visibility_debug_portals_cluster_index)
			{
				render_this_portal = false;
			}
		}

		if (render_this_portal)
		{
			long point_index;
			real_point3d points[MAXIMUM_POINTS_PER_PORTAL_HULL];
			real_argb_color const *col = global_real_argb_white;

			if (working_portal->portal_index != NONE)
			{
				cluster_portal const *portal = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 881, structure)->cluster_portals, working_portal->portal_index, cluster_portal const);
				match_assert(THIS_FILE, 883, portal);

				if (TEST_FLAG(portal->flags, _cluster_portal_one_way_bit) || TEST_FLAG(portal->flags, _cluster_portal_one_way_reversed_bit))
				{
					col = global_real_argb_yellow;
				}

				if (TEST_FLAG(portal->flags, _cluster_portal_door_bit))
				{
					col = portal_activation_portal_is_active(working_portal->portal_index) ? global_real_argb_green : global_real_argb_red;
				}

				if (TEST_FLAG(portal->flags, _cluster_portal_ai_deafening_bit))
				{
					col = global_real_argb_blue;
				}

				{
					real_point3d *ppoints = (real_point3d *)tag_block_get_address(&portal->vertices);
					real_vector3d dir;
					real_vector3d c_b;
					real_vector3d a_b;
					real_point3d point;

					vector_from_points3d(&ppoints[1], &ppoints[2], &c_b);
					vector_from_points3d(&ppoints[1], ppoints, &a_b);
					normalize3d(&c_b);
					normalize3d(&a_b);
					cross_product3d(&c_b, &a_b, &dir);
					normalize3d(&dir);
					point_from_line3d(ppoints, &dir, 1.0f, &point);

					render_debug_line(true, ppoints, &point, global_real_argb_magenta);
				}
			}

			for (point_index = 0; point_index < working_portal->hull.point_count; point_index++)
			{
				real_point2d const *p = &working_portal->hull.points[point_index];
				real_point3d *q = &points[point_index];

				set_real_point3d(q, scale * p->x, scale * p->y, -scale);
				matrix4x3_transform_point(&projection->basis_to_world, q, q);
			}

			render_debug_polygon_edges(points, working_portal->hull.point_count, col);
		}
	}
}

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

void visibility_build_region_from_pvs(visibility_projection const *projection, long initial_cluster_reference, s_visibility_region *region)
{
	match_assert(THIS_FILE, 1064, projection);

	region->projections[0] = *projection;
	region->projection_count = 1;
	region->cluster_count = 0;
	region->volume_count = 0;

	if (initial_cluster_reference != NONE)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		unsigned long pvs_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
		long pvs_size_bytes = BIT_VECTOR_SIZE_IN_LONGS(structure->clusters.count) * sizeof(unsigned long);

		match_assert(THIS_FILE, 1078, pvs_size_bytes<=sizeof(pvs_bitvector));
		structure_bsp_compute_cluster_active_pvs(structure, (short)initial_cluster_reference, pvs_bitvector, (short)pvs_size_bytes);

		{
			bool region_clusters_overflowed_flag = false;
			bool region_volumes_overflowed_flag = false;
			long cluster_index;

			for (cluster_index = 0; cluster_index < structure->clusters.count; cluster_index++)
			{
				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1090, pvs_bitvector), cluster_index))
				{
					if (region->cluster_count < MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION)
					{
						visibility_cluster *cluster = &region->clusters[region->cluster_count];

						region->cluster_remap_table[region->cluster_count] = region->cluster_count;
						cluster->cluster_index = (short)cluster_index;
						cluster->volume_counts[0] = 0;
						cluster->first_volume_indices[0] = NONE;
						region->cluster_count++;

						if (region->volume_count < MAXIMUM_VOLUMES_PER_VISIBILITY_REGION)
						{
							short volume_index = region->volume_count++;
							visibility_volume *volume = &region->volumes[volume_index];
							bool visibility_volume_build_success = visibility_volume_build(projection, 0, &projection->volume.frustum_bounds, volume);

							match_assert(THIS_FILE, 1113, visibility_volume_build_success);

							cluster->volume_counts[0] += 1;
							if (cluster->first_volume_indices[0] == NONE)
							{
								cluster->first_volume_indices[0] = volume_index;
							}
						}
						else
						{
							region_volumes_overflowed_flag = true;
						}
					}
					else
					{
						region_clusters_overflowed_flag = true;
					}
				}
			}

			if (region_clusters_overflowed_flag)
			{
				error(_error_silent, "overflowed region clusters during visibility from pvs");
			}

			if (region_volumes_overflowed_flag)
			{
				error(_error_silent, "overflowed region volumes during visibility from pvs");
			}
		}

		qsort_4byte(region->cluster_remap_table, region->cluster_count, (sort_4byte_compare_function)compare_region_cluster_indices, region);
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

short cluster_working_portals_s::get_next(short cluster_index, short working_portal_index)
{
	short found_working_portal_index;

	match_assert(THIS_FILE, 1390, first_working_portal_indices_flags.test(cluster_index));

	for (found_working_portal_index = first_working_portal_indices[cluster_index]; found_working_portal_index != NONE; found_working_portal_index = next_working_portal_indices[found_working_portal_index])
	{
		if (found_working_portal_index == working_portal_index)
		{
			break;
		}
	}

	match_assert(THIS_FILE, 1404, found_working_portal_index!=NONE);

	return next_working_portal_indices[working_portal_index];
}
