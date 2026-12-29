/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/path_structure_bsp.h"
#include "math/real_math.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\path_structure_bsp.c"

/* ---------- code */

boolean structure_test_ray2d(
	struct structure_bsp const *structure,
	boolean ignore_broken_surfaces,
	real_point2d const *point,
	long surface_index,
	real_vector2d const *direction,
	real distance,
	struct structure_test_ray2d_result *result)
{
	struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	unsigned long const *breakable_surface_flags = (unsigned long const *)breakable_surface_flags_get();
	byte const *pathfinding_surfaces = (byte const *)structure->pathfinding_surfaces.address;
	struct collision_surface_test_line2d_result surface_result;

	collision_surface_test_line2d(bsp, surface_index, _z, TRUE, point, direction, &surface_result);

	while (TRUE)
	{
		long next_surface_index = NONE;

		if (distance < surface_result.enter_t)
		{
			byte flags = pathfinding_surfaces[surface_result.enter_surface_index];

			if (flags)
			{
				boolean extant = TRUE;

				if (!ignore_broken_surfaces && TEST_FLAG(flags, _pathfinding_surface_breakable_bit))
				{
					struct collision_surface const *collision_surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_result.enter_surface_index, struct collision_surface);

					match_assert(THIS_FILE, 105, TEST_FLAG(collision_surface->flags, _collision_surface_breakable_bit));
					extant = BIT_VECTOR_TEST_FLAG(breakable_surface_flags, collision_surface->breakable_surface_index);
				}

				if (extant)
				{
					next_surface_index = surface_result.enter_surface_index;
				}
			}
		}

		if (next_surface_index == NONE && distance > surface_result.exit_t)
		{
			byte flags = pathfinding_surfaces[surface_result.exit_surface_index];

			if (flags)
			{
				boolean extant = TRUE;

				if (!ignore_broken_surfaces && TEST_FLAG(flags, _pathfinding_surface_breakable_bit))
				{
					struct collision_surface const *collision_surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_result.exit_surface_index, struct collision_surface);

					match_assert(THIS_FILE, 126, TEST_FLAG(collision_surface->flags, _collision_surface_breakable_bit));
					extant = BIT_VECTOR_TEST_FLAG(breakable_surface_flags, collision_surface->breakable_surface_index);
				}

				if (extant)
				{
					next_surface_index = surface_result.exit_surface_index;
				}
			}
		}

		if (next_surface_index == NONE)
		{
			break;
		}

		surface_index = next_surface_index;
		collision_surface_test_line2d(bsp, surface_index, _z, TRUE, point, direction, &surface_result);
	}

	if (distance < surface_result.enter_t)
	{
		result->distance = surface_result.enter_t;
		result->surface_index = surface_index;
		result->edge_index = surface_result.enter_edge_index;
		return TRUE;
	}

	if (distance > surface_result.exit_t)
	{
		result->distance = surface_result.exit_t;
		result->surface_index = surface_index;
		result->edge_index = surface_result.exit_edge_index;
		return TRUE;
	}

	result->distance = distance;
	result->surface_index = surface_index;
	result->edge_index = NONE;
	return FALSE;
}

boolean structure_surfaces_are_equivalent(
	struct structure_bsp const *structure,
	real_point2d const *destination_point,
	long destination_surface_index,
	long test_surface_index)
{
	struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	boolean result = FALSE;

	if (destination_surface_index != NONE && test_surface_index != NONE)
	{
		real_point3d destination_surface_point;
		real_point3d test_surface_point;

		collision_surface_project_point2d(bsp, destination_surface_index, _z, TRUE, destination_point, &destination_surface_point);
		collision_surface_project_point2d(bsp, test_surface_index, _z, TRUE, destination_point, &test_surface_point);

		result = fabs(destination_surface_point.z - test_surface_point.z) < 0.05f;
	}

	return result;
}

int clip_empty_interval_by_solid_interval(
	real *empty_t0,
	real *empty_t1,
	real solid_t0,
	real solid_t1)
{
	real t0;
	real t1;

	t0 = MAX(*empty_t0, solid_t1);
	t1 = MIN(solid_t0, *empty_t1);

	if (*empty_t1 - t0 > t1 - *empty_t0)
	{
		*empty_t0 = t0;
	}
	else
	{
		*empty_t1 = t1;
	}

	return *empty_t0 > *empty_t1;
}

boolean structure_test_line2d(
	struct structure_bsp const *structure,
	boolean ignore_broken_surfaces,
	real_point2d const *p0,
	long p0_surface_index,
	real_point2d const *p1,
	long p1_surface_index,
	struct path_collision_result *result)
{
	struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	byte const *pathfinding_surfaces = (byte const *)structure->pathfinding_surfaces.address;
	unsigned long const *breakable_surface_flags = (unsigned long const *)breakable_surface_flags_get();
	long surface_index = p0_surface_index;
	boolean p0_in_wrong_surface = FALSE;
	real_vector2d p0p1;

	match_assert(THIS_FILE, 217, result);

	vector_from_points2d(p0, p1, &p0p1);

	while (TRUE)
	{
		struct collision_surface const *collision_surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, struct collision_surface);
		long edge_index = collision_surface->first_edge_index;
		real_point3d point_in_surface = *global_origin3d;
		short vertex_count = 0;
		boolean p1_outside = FALSE;
		boolean p1_surface_adjacent = FALSE;

		do
		{
			struct collision_edge const *edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, struct collision_edge);
			boolean side = surface_index == edge->surface_indices[1];
			struct collision_vertex const *vertex0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[!side], struct collision_vertex);
			struct collision_vertex const *vertex1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, edge->vertex_indices[side], struct collision_vertex);
			real_vector2d e0e1;
			real_vector2d p1e0;
			real_vector2d p0e0;
			real_vector2d p0e1;

			vector_from_points2d((real_point2d const *)&vertex0->point, (real_point2d const *)&vertex1->point, &e0e1);
			vector_from_points2d((real_point2d const *)&vertex0->point, p1, &p1e0);
			vector_from_points2d(p0, (real_point2d const *)&vertex0->point, &p0e0);
			vector_from_points2d(p0, (real_point2d const *)&vertex1->point, &p0e1);

			if (edge->surface_indices[!side] == p1_surface_index)
			{
				p1_surface_adjacent = TRUE;
			}

			add_vectors3d((real_vector3d const *)&point_in_surface, (real_vector3d const *)&vertex0->point, (real_vector3d *)&point_in_surface);
			vertex_count++;

			if (cross_product2d(&e0e1, &p1e0) > 0.0f)
			{
				p1_outside = TRUE;

				if (cross_product2d(&p0p1, &p0e0) > 0.0f && cross_product2d(&p0e1, &p0p1) > 0.0f)
				{
					long next_surface_index = edge->surface_indices[!side];
					byte flags = pathfinding_surfaces[next_surface_index];
					boolean traversable = TEST_FLAG(flags, _pathfinding_surface_walkable_bit);

					if (!ignore_broken_surfaces && traversable && TEST_FLAG(flags, _pathfinding_surface_breakable_bit))
					{
						struct collision_surface const *collision_surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, next_surface_index, struct collision_surface);

						match_assert(THIS_FILE, 274, TEST_FLAG(collision_surface->flags, _collision_surface_breakable_bit));
						traversable = BIT_VECTOR_TEST_FLAG(breakable_surface_flags, collision_surface->breakable_surface_index);
					}

					if (traversable)
					{
						surface_index = next_surface_index;
					}
					else
					{
						real t;
						real_point2d p2d;

						t = (cross_product2d(&e0e1, &p0e0) - magnitude2d(&e0e1) * (1.0f / 128.0f)) / cross_product2d(&e0e1, &p0p1);
						point_from_line2d(p0, &p0p1, t, &p2d);
						collision_surface_project_point2d(bsp, surface_index, _z, TRUE, &p2d, &result->point);
						result->surface_index = surface_index;
						result->edge_index = edge_index;
						result->collision = TRUE;
						result->t = t;
						return TRUE;
					}

					goto next_surface;
				}
			}

			edge_index = edge->edge_indices[side];
		}
		while (edge_index != collision_surface->first_edge_index);

		if (p1_outside)
		{
			match_assert(THIS_FILE, 316, surface_index>=0 && surface_index<structure->pathfinding_surfaces.count);

			point_in_surface.x *= 1.0f / vertex_count;
			point_in_surface.y *= 1.0f / vertex_count;

			if (!p0_in_wrong_surface && pathfinding_surfaces[surface_index])
			{
				struct path_collision_result p0_result;

				if (!structure_test_line2d(structure, ignore_broken_surfaces, (real_point2d const *)&point_in_surface, surface_index, p0, NONE, &p0_result))
				{
					p0_in_wrong_surface = TRUE;
					surface_index = p0_result.surface_index;
					goto next_surface;
				}
			}

			collision_surface_project_point2d(bsp, p0_surface_index, _z, TRUE, p0, &result->point);
			result->surface_index = NONE;
			result->edge_index = NONE;
			result->collision = TRUE;
			result->t = 0.0f;

			return TRUE;
		}

		if (surface_index == p1_surface_index || p1_surface_adjacent || p1_surface_index == NONE)
		{
			collision_surface_project_point2d(bsp, surface_index, _z, TRUE, p1, &result->point);
			result->surface_index = surface_index;
			result->edge_index = NONE;
			result->collision = FALSE;
			result->t = 1.0f;
			return FALSE;
		}

		collision_surface_project_point2d(bsp, p0_surface_index, _z, TRUE, p0, &result->point);
		result->surface_index = NONE;
		result->edge_index = NONE;
		result->collision = TRUE;
		result->t = 0.0f;

		return TRUE;

	next_surface:
		;
	}
}

long structure_surface_index_from_point(
	struct structure_bsp const *structure,
	boolean ignore_broken_surfaces,
	real_point2d const *from_point,
	long from_surface_index,
	real_point2d *point)
{
	if (from_surface_index != NONE)
	{
		struct path_collision_result result;

		structure_test_line2d(structure, ignore_broken_surfaces, from_point, from_surface_index, point, NONE, &result);
		point->x = result.point.x;
		point->y = result.point.y;

		return result.surface_index != NONE ? result.surface_index : from_surface_index;
	}

	return NONE;
}

boolean structure_test_pill2d(
	struct structure_bsp const *structure,
	boolean ignore_broken_surfaces,
	real_point2d const *start_point,
	long start_surface_index,
	real_point2d const *end_point,
	long end_surface_index,
	real radius,
	unsigned long flags,
	struct path_collision_result *result)
{
	boolean collision = FALSE;
	real_vector2d parallel;
	real_vector2d perpendicular;

	vector_from_points2d(start_point, end_point, &parallel);
	set_real_vector2d(&perpendicular, -parallel.j, parallel.i);

	if (normalize2d(&perpendicular) > 0.0f)
	{
		real_point2d p0;
		real_point2d p1;
		real_point2d q0;
		real_point2d q1;
		long p0_surface_index;
		long p1_surface_index;
		long q0_surface_index;
		long q1_surface_index;
		struct path_collision_result result0;
		struct path_collision_result result1;
		struct path_collision_result temporary;
		struct path_collision_result const *closest_result;

		point_from_line2d(start_point, &perpendicular, radius, &p0);
		p0_surface_index = structure_surface_index_from_point(structure, ignore_broken_surfaces, start_point, start_surface_index, &p0);
		point_from_line2d(end_point, &perpendicular, radius, &p1);
		p1_surface_index = structure_surface_index_from_point(structure, ignore_broken_surfaces, end_point, end_surface_index, &p1);
		point_from_line2d(start_point, &perpendicular, -radius, &q0);
		q0_surface_index = structure_surface_index_from_point(structure, ignore_broken_surfaces, start_point, start_surface_index, &q0);
		point_from_line2d(end_point, &perpendicular, -radius, &q1);
		q1_surface_index = structure_surface_index_from_point(structure, ignore_broken_surfaces, end_point, end_surface_index, &q1);

		if (p0_surface_index == NONE)
		{
			result0.collision = FALSE;
		}
		else if (structure_test_line2d(structure, ignore_broken_surfaces, &p0, p0_surface_index, &p1, p1_surface_index, &result0) &&
			result0.surface_index != NONE &&
			!TEST_FLAG(flags, 0))
		{
			if (!structure_test_line2d(structure, ignore_broken_surfaces, (real_point2d const *)&result0.point, result0.surface_index, end_point, end_surface_index, &temporary))
			{
				result0.collision = FALSE;
			}
		}

		if (q0_surface_index == NONE)
		{
			result1.collision = FALSE;
		}
		else if (structure_test_line2d(structure, ignore_broken_surfaces, &q0, q0_surface_index, &q1, q1_surface_index, &result1) &&
			result1.surface_index != NONE &&
			!TEST_FLAG(flags, 0))
		{
			if (!structure_test_line2d(structure, ignore_broken_surfaces, (real_point2d const *)&result1.point, result1.surface_index, end_point, end_surface_index, &temporary))
			{
				result1.collision = FALSE;
			}
		}

		if (result0.collision && result1.collision)
		{
			if (result0.t < result1.t)
			{
				closest_result = &result0;
			}
			else
			{
				closest_result = &result1;
			}
		}
		else if (result0.collision)
		{
			closest_result = &result0;
		}
		else if (result1.collision)
		{
			closest_result = &result1;
		}
		else
		{
			closest_result = NULL;
		}

		if (closest_result && !(distance_squared2d((real_point2d const *)&closest_result->point, end_point) < radius * radius))
		{
			*result = *closest_result;
			collision = TRUE;
		}
		else
		{
			*result = result0;
			collision = FALSE;
		}
	}

	return collision;
}
