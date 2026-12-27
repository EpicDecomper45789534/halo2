#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/convex_hulls.h"
#include "math/geometry.h"
#include "math/real_math.h"
#include "physics/collision_bsp_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_projections_and_volumes.h"
#include "visibility/visibility_test.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\visibility\\visibility_projections_and_volumes.cpp"

/* A point has to be at least this far in front of the origin to be projected. */
#define MINIMUM_PROJECTION_DISTANCE 0.0000152588f

enum
{
	k_vertices_per_cube_count = 8,
	k_edges_per_cube_count = 12
};

/* ---------- macros */

#define SQUARE(x) ((x) * (x))

#define vertex_on_plane(plane, vertex) \
	_realcmp(plane3d_distance_to_point(plane, vertex), 0.0f, 0.01f)

/* ---------- globals */

static profile_section visibility_project_connected_points_clipped_section = { "visibility_project_connected_points_clipped", NONE, true };

/* ---------- public code */

bool visibility_region_test_sphere(s_visibility_region const *region, long region_cluster_index, real_point3d const *bounding_center, real bounding_radius, bool *fully_contained)
{
	visibility_cluster const *cluster = visibility_region_get_cluster(region, region_cluster_index);
	long projection_index;
	long cluster_volume_index;
	bool intersection = false;

	*fully_contained = false;

	for (projection_index = 0; projection_index < region->projection_count; projection_index++)
	{
		for (cluster_volume_index = 0; cluster_volume_index < cluster->volume_counts[projection_index] && !*fully_contained; cluster_volume_index++)
		{
			visibility_volume const *volume = visibility_region_get_cluster_volume(region, cluster, projection_index, cluster_volume_index);
			long intersection_test = visibility_volume_test_sphere(volume, bounding_center, bounding_radius);

			if (intersection_test != _visibility_none)
			{
				intersection = true;
				if (!*fully_contained)
				{
					*fully_contained = intersection_test == _visibility_complete;
				}
			}
		}
	}

	return intersection;
}

bool visibility_region_test_box(s_visibility_region const *region, long region_cluster_index, real_rectangle3d const *bounding_box, bool test_frustum_against_cube)
{
	visibility_cluster const *cluster = visibility_region_get_cluster(region, region_cluster_index);
	long cluster_volume_index;
	long projection_index;
	bool intersection = false;

	for (projection_index = 0; projection_index < region->projection_count; projection_index++)
	{
		for (cluster_volume_index = 0; cluster_volume_index < cluster->volume_counts[projection_index]; cluster_volume_index++)
		{
			visibility_volume const *volume = visibility_region_get_cluster_volume(region, cluster, projection_index, cluster_volume_index);

			if (visibility_volume_test_box(volume, bounding_box, test_frustum_against_cube) != _visibility_none)
			{
				intersection = true;
				break;
			}
		}
	}

	return intersection;
}

bool visibility_project_box(visibility_projection const *projection, real_rectangle3d const *bound, real_rectangle3d *projected_bounds)
{
	real_point3d worldspace_points[k_vertices_per_cube_count];
	long corner_index;
	bool all_behind = true;

	match_assert(THIS_FILE, 489, projection);
	match_assert(THIS_FILE, 490, bound);
	match_assert(THIS_FILE, 491, projected_bounds);

	*projected_bounds = *global_null_rectangle3d;
	rectangle3d_build_vertices(bound, k_vertices_per_cube_count, worldspace_points);

	for (corner_index = 0; corner_index < k_vertices_per_cube_count; corner_index++)
	{
		real_point3d transformed_point;
		real_point3d projected_point;
		real safe_z;

		matrix4x3_transform_point(&projection->world_to_basis, &worldspace_points[corner_index], &transformed_point);

		if (transformed_point.z < -MINIMUM_PROJECTION_DISTANCE)
		{
			all_behind = false;
		}

		safe_z = MIN(-MINIMUM_PROJECTION_DISTANCE, transformed_point.z);
		projected_point.x = -transformed_point.x / safe_z;
		projected_point.y = -transformed_point.y / safe_z;
		projected_point.z = transformed_point.z;

		real_rectangle3d_enclose_point(projected_bounds, &projected_point);
	}

	return !all_behind;
}

bool visibility_draw_projected_box(visibility_projection const *projection, real_rectangle3d const *projected_bounds, real_argb_color const *color)
{
	real_point3d projected_points[k_vertices_per_cube_count];
	real_point3d worldspace_points[k_vertices_per_cube_count];
	long corner_index;
	long slice_index;
	long const slice_count = 10;

	rectangle3d_build_vertices(projected_bounds, k_vertices_per_cube_count, projected_points);

	for (corner_index = 0; corner_index < k_vertices_per_cube_count; corner_index++)
	{
		real_point3d unprojected_point;
		real safe_z = PIN(projected_points[corner_index].z, -65536.0f, 65536.0f);

		unprojected_point.x = -projected_points[corner_index].x * safe_z;
		unprojected_point.y = -projected_points[corner_index].y * safe_z;
		unprojected_point.z = safe_z;
		matrix4x3_inverse_transform_point(&projection->world_to_basis, &unprojected_point, &worldspace_points[corner_index]);
	}

	for (slice_index = 0; slice_index < slice_count; slice_index++)
	{
		real t = (real)slice_index / (slice_count - 1);
		real_point3d corners[k_vertices_per_quadrilateral_count];

		for (corner_index = 0; corner_index < k_vertices_per_quadrilateral_count; corner_index++)
		{
			real_vector3d vec;

			vector_from_points3d(&worldspace_points[corner_index], &worldspace_points[corner_index + k_vertices_per_quadrilateral_count], &vec);
			point_from_line3d(&worldspace_points[corner_index], &vec, t, &corners[corner_index]);
		}

		render_debug_line(true, &corners[0], &corners[1], color);
		render_debug_line(true, &corners[1], &corners[3], color);
		render_debug_line(true, &corners[3], &corners[2], color);
		render_debug_line(true, &corners[2], &corners[0], color);
	}

	return true;
}
