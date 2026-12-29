/*
PATH_SMOOTHING.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/breakable_surfaces.h"
#include "ai/path.h"
#include "ai/path_structure_bsp.h"
#include "ai/path_smoothing.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\path_smoothing.c"

/* ---------- prototypes */

static __forceinline boolean surface_is_walkable(struct collision_bsp const *bsp, byte const *pathfinding_surfaces, boolean ignore_broken_surfaces, unsigned long const *breakable_surface_flags, long surface_index);
static void find_tangent_point(real_point2d const *point, real_point2d const *center, real radius, boolean clockwise, real_point2d *tangent_point);
static void find_avoidance_point(real_point2d const *tangent_points, real_point2d const *center, real_point2d const *start_point, real radius, real_point2d *avoidance_point);
static boolean choose_turning_point(real_point2d const *start_point, real_point2d const *clockwise_turning_point, real_point2d const *counterclockwise_turning_point, real_point2d const *unobstructed_path_point, real_point2d const *obstructed_path_point, real_point2d *result);
static boolean find_turning_point(struct structure_bsp const *structure, real_point2d const *p, real radius, long first_edge_index, boolean clockwise, boolean ignore_broken_surfaces, real_point2d *result);

/* ---------- public code */

void path_smooth(
	struct path_state *state,
	short raw_step_count,
	struct path_step const *raw_steps,
	short *smoothed_step_count,
	struct path_step *smoothed_steps,
	boolean *steps_finish_path)
{
	match_assert(THIS_FILE, 33, raw_step_count > 0);
	match_assert(THIS_FILE, 34, raw_steps);
	match_assert(THIS_FILE, 35, smoothed_step_count);
	match_assert(THIS_FILE, 36, smoothed_steps);
	match_assert(THIS_FILE, 37, steps_finish_path);

	if (raw_step_count > 1)
	{
		short step_count = 0;
		boolean finished_raw_path = FALSE;
		real_point2d start_point = *(real_point2d const *)&state->input.start_point;
		long start_surface_index = state->input.start_surface_index;
		short first_step_index = 1;

		for (;;)
		{
			long collision_edge_index;
			boolean collision;
			short collision_step_index;
			short step_index;

			collision_edge_index = NONE;
			collision_step_index = NONE;
			collision = FALSE;

			for (step_index = first_step_index; step_index < raw_step_count; step_index++)
			{
				struct path_step const *raw_step = &raw_steps[step_index];
				struct path_collision_result result;

				if (structure_test_pill2d(state->structure, state->input.ignore_broken_surfaces, &start_point, start_surface_index,
					(real_point2d const *)&raw_step->point, raw_step->surface_index, 0.3f, TRUE, &result))
				{
					if (!collision)
					{
						collision_step_index = step_index;
						collision_edge_index = result.edge_index;
						collision = TRUE;
					}
				}
				else if (collision)
				{
					collision_edge_index = NONE;
					collision_step_index = NONE;
					collision = FALSE;
				}
			}

			if (!collision || collision_edge_index == NONE)
			{
				smoothed_steps[step_count++] = raw_steps[raw_step_count - 1];
				finished_raw_path = TRUE;
				break;
			}

			{
				real_point2d clockwise_turning_point;
				real_point2d counterclockwise_turning_point;
				real_point2d turning_point;
				real_point2d tangent_points[2];
				real_point2d avoidance_point;
				real_point2d old_start_point;
				boolean clockwise_turning_point_valid;
				boolean counterclockwise_turning_point_valid;
				boolean clockwise;
				struct path_step *path_step;

				clockwise_turning_point_valid = find_turning_point(state->structure, &start_point, 0.3f, collision_edge_index, TRUE, state->input.ignore_broken_surfaces, &clockwise_turning_point);
				counterclockwise_turning_point_valid = find_turning_point(state->structure, &start_point, 0.3f, collision_edge_index, FALSE, state->input.ignore_broken_surfaces, &counterclockwise_turning_point);
				if (!counterclockwise_turning_point_valid || !clockwise_turning_point_valid)
				{
					break;
				}

				clockwise = choose_turning_point(&start_point, &clockwise_turning_point, &counterclockwise_turning_point,
					(real_point2d const *)&raw_steps[collision_step_index - 1].point,
					(real_point2d const *)&raw_steps[collision_step_index].point,
					&turning_point);
				find_tangent_point(&start_point, &turning_point, 0.35f, clockwise, &tangent_points[0]);
				find_tangent_point((real_point2d const *)&raw_steps[collision_step_index].point, &turning_point, 0.35f, !clockwise, &tangent_points[1]);
				find_avoidance_point(tangent_points, &turning_point, &start_point, 0.35f, &avoidance_point);

				old_start_point = start_point;
				start_point = avoidance_point;
				start_surface_index = structure_surface_index_from_point(state->structure, state->input.ignore_broken_surfaces, &old_start_point, start_surface_index, &start_point);

				path_step = &smoothed_steps[step_count++];
				collision_surface_project_point2d(TAG_BLOCK_GET_ELEMENT(&state->structure->collision_bsp, 0, struct collision_bsp), start_surface_index, _z, TRUE, &start_point, &path_step->point);
				path_step->surface_index = start_surface_index;
			}

			if (step_count >= MAXIMUM_SMOOTHED_PATH_STEPS)
			{
				break;
			}

			first_step_index = collision_step_index;
		}

		*smoothed_step_count = step_count;
		if (!finished_raw_path)
		{
			*steps_finish_path = FALSE;
		}
	}
	else
	{
		*smoothed_step_count = 1;
		smoothed_steps[0] = raw_steps[0];
	}
}

/* ---------- private code */

static __forceinline boolean surface_is_walkable(
	struct collision_bsp const *bsp,
	byte const *pathfinding_surfaces,
	boolean ignore_broken_surfaces,
	unsigned long const *breakable_surface_flags,
	long surface_index)
{
	byte flags = pathfinding_surfaces[surface_index];
	boolean walkable = TEST_FLAG(flags, _pathfinding_surface_walkable_bit);

	if (!ignore_broken_surfaces && walkable && TEST_FLAG(flags, _pathfinding_surface_breakable_bit))
	{
		struct collision_surface const *collision_surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, struct collision_surface);

		match_assert(THIS_FILE, 482, TEST_FLAG(collision_surface->flags, _collision_surface_breakable_bit));

		walkable = BIT_VECTOR_TEST_FLAG(breakable_surface_flags, collision_surface->breakable_surface_index);
	}

	return walkable;
}

static void find_tangent_point(
	real_point2d const *point,
	real_point2d const *center,
	real radius,
	boolean clockwise,
	real_point2d *tangent_point)
{
	real_vector2d center_to_point;
	real factor;
	real radical;
	real magnitude_squared;

	vector_from_points2d(center, point, &center_to_point);
	magnitude_squared = magnitude_squared2d(&center_to_point);
	factor = radius / magnitude_squared;
	radical = magnitude_squared - radius * radius;

	if (radical > 0.0f)
	{
		real_point2d tangent_points[2];
		real_vector2d tangent_vectors[2];

		radical = square_root(radical);

		set_real_point2d(&tangent_points[0],
			(center_to_point.i * radius + center_to_point.j * radical) * factor + center->x,
			(center_to_point.j * radius - center_to_point.i * radical) * factor + center->y);
		set_real_point2d(&tangent_points[1],
			(center_to_point.i * radius - center_to_point.j * radical) * factor + center->x,
			(center_to_point.j * radius + center_to_point.i * radical) * factor + center->y);

		vector_from_points2d(point, &tangent_points[0], &tangent_vectors[0]);
		vector_from_points2d(point, &tangent_points[1], &tangent_vectors[1]);

		*tangent_point = tangent_points[(cross_product2d(&tangent_vectors[0], &tangent_vectors[1]) > 0.0f) != clockwise];
	}
	else
	{
		real_vector2d radius_vector;

		vector_from_points2d(center, point, &radius_vector);
		if (normalize2d(&radius_vector) == 0.0f)
		{
			radius_vector = *global_left2d;
		}
		point_from_line2d(center, &radius_vector, radius, tangent_point);
	}
}

static void find_avoidance_point(
	real_point2d const *tangent_points,
	real_point2d const *center,
	real_point2d const *start_point,
	real radius,
	real_point2d *avoidance_point)
{
	boolean found = FALSE;
	real_vector2d tangent_vectors[2];
	real factor;

	vector_from_points2d(center, &tangent_points[0], &tangent_vectors[0]);
	vector_from_points2d(center, &tangent_points[1], &tangent_vectors[1]);
	factor = cross_product2d(&tangent_vectors[0], &tangent_vectors[1]);

	if (realcmp(factor, 0.0f) == 0)
	{
		factor = radius * radius / factor;
		set_real_point2d(avoidance_point,
			center->x - (tangent_vectors[0].j - tangent_vectors[1].j) * factor,
			(tangent_vectors[0].i - tangent_vectors[1].i) * factor + center->y);
		found = TRUE;
	}

	if (!found || distance_squared2d(center, avoidance_point) > 4.0f * radius * radius)
	{
		real_vector2d tangent_vector;

		vector_from_points2d(start_point, &tangent_points[0], &tangent_vector);
		if (normalize2d(&tangent_vector) == 0.0f)
		{
			tangent_vector = *global_left2d;
		}
		point_from_line2d(&tangent_points[0], &tangent_vector, radius, avoidance_point);
	}
}

static boolean choose_turning_point(
	real_point2d const *start_point,
	real_point2d const *clockwise_turning_point,
	real_point2d const *counterclockwise_turning_point,
	real_point2d const *unobstructed_path_point,
	real_point2d const *obstructed_path_point,
	real_point2d *result)
{
	real_vector2d clockwise_to_start;
	real_vector2d clockwise_to_unobstructed;
	real_vector2d clockwise_to_obstructed;
	real_vector2d counterclockwise_to_start;
	real_vector2d counterclockwise_to_unobstructed;
	real_vector2d counterclockwise_to_obstructed;
	real clockwise_angle;
	real counterclockwise_angle;

	vector_from_points2d(clockwise_turning_point, start_point, &clockwise_to_start);
	normalize2d(&clockwise_to_start);
	vector_from_points2d(clockwise_turning_point, unobstructed_path_point, &clockwise_to_unobstructed);
	normalize2d(&clockwise_to_unobstructed);
	vector_from_points2d(clockwise_turning_point, obstructed_path_point, &clockwise_to_obstructed);
	normalize2d(&clockwise_to_obstructed);
	vector_from_points2d(counterclockwise_turning_point, start_point, &counterclockwise_to_start);
	normalize2d(&counterclockwise_to_start);
	vector_from_points2d(counterclockwise_turning_point, unobstructed_path_point, &counterclockwise_to_unobstructed);
	normalize2d(&counterclockwise_to_unobstructed);
	vector_from_points2d(counterclockwise_turning_point, obstructed_path_point, &counterclockwise_to_obstructed);
	normalize2d(&counterclockwise_to_obstructed);

	clockwise_angle = signed_angle_between_vectors2d(&clockwise_to_start, &clockwise_to_unobstructed) +
		signed_angle_between_vectors2d(&clockwise_to_unobstructed, &clockwise_to_obstructed);
	counterclockwise_angle = -(signed_angle_between_vectors2d(&counterclockwise_to_start, &counterclockwise_to_unobstructed) +
		signed_angle_between_vectors2d(&counterclockwise_to_unobstructed, &counterclockwise_to_obstructed));

	if (counterclockwise_angle < clockwise_angle)
	{
		*result = *clockwise_turning_point;

		return TRUE;
	}

	*result = *counterclockwise_turning_point;

	return FALSE;
}

static boolean find_turning_point(
	struct structure_bsp const *structure,
	real_point2d const *p,
	real radius,
	long first_edge_index,
	boolean clockwise,
	boolean ignore_broken_surfaces,
	real_point2d *result)
{
	struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	byte const *pathfinding_surfaces = structure->pathfinding_surfaces.address;
	unsigned long const *breakable_surface_flags = (unsigned long const *)breakable_surface_flags_get();
	long edge_index;
	long first_vertex_index = NONE;
	long last_vertex_index = NONE;

	match_assert(THIS_FILE, 511, clockwise==TRUE || clockwise==FALSE);

	edge_index = first_edge_index;

	for (;;)
	{
		struct collision_edge const *collision_edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, struct collision_edge);
		boolean side = surface_is_walkable(bsp, pathfinding_surfaces, ignore_broken_surfaces, breakable_surface_flags, collision_edge->surface_indices[0]);
		struct collision_vertex const *vertex0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, collision_edge->vertex_indices[side], struct collision_vertex);
		struct collision_vertex const *vertex1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, collision_edge->vertex_indices[!side], struct collision_vertex);
		real_vector2d e0e1;
		real_vector2d e0e1_perpendicular;
		real_point2d p_plus_r;
		real_point2d p_minus_r;
		real_vector2d p_plus_re0;
		real_vector2d p_minus_re0;
		boolean next_clockwise = FALSE;
		long next_vertex_index;
		long start_edge_index;

		vector_from_points2d((real_point2d const *)&vertex0->point, (real_point2d const *)&vertex1->point, &e0e1);
		set_real_vector2d(&e0e1_perpendicular, e0e1.j, -e0e1.i);
		normalize2d(&e0e1_perpendicular);

		point_from_line2d(p, &e0e1_perpendicular, radius, &p_plus_r);
		point_from_line2d(p, &e0e1_perpendicular, -radius, &p_minus_r);
		vector_from_points2d(&p_plus_r, (real_point2d const *)&vertex0->point, &p_plus_re0);
		vector_from_points2d(&p_minus_r, (real_point2d const *)&vertex0->point, &p_minus_re0);

		if ((dot_product2d(&p_plus_re0, &e0e1) < 0.0f) == clockwise && cross_product2d(&p_plus_re0, &e0e1) < 0.0f)
		{
			next_clockwise = TRUE;
		}
		if (cross_product2d(&p_minus_re0, &e0e1) < 0.0f)
		{
			next_clockwise = TRUE;
		}
		if (first_vertex_index == NONE)
		{
			next_clockwise = TRUE;
		}

		next_vertex_index = collision_edge->vertex_indices[(next_clockwise != side) == clockwise];

		if (next_vertex_index == last_vertex_index)
		{
			struct collision_vertex const *vertex = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, next_vertex_index, struct collision_vertex);

			*result = *(real_point2d const *)&vertex->point;

			return TRUE;
		}

		if (next_vertex_index == first_vertex_index)
		{
			break;
		}

		if (first_vertex_index == NONE)
		{
			first_vertex_index = next_vertex_index;
		}
		start_edge_index = edge_index;

		for (;;)
		{
			boolean vertex_side = next_vertex_index == collision_edge->vertex_indices[1];

			if (surface_is_walkable(bsp, pathfinding_surfaces, ignore_broken_surfaces, breakable_surface_flags, collision_edge->surface_indices[!vertex_side]) == clockwise)
			{
				break;
			}

			edge_index = collision_edge->edge_indices[!vertex_side];
			collision_edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, struct collision_edge);

			if (edge_index == start_edge_index)
			{
				return FALSE;
			}

			match_assert(THIS_FILE, 631, collision_edge->vertex_indices[0]==next_vertex_index || collision_edge->vertex_indices[1]==next_vertex_index);
		}

		last_vertex_index = next_vertex_index;
	}

	return FALSE;
}
