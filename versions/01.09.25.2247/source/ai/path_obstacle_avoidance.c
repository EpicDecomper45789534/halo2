/*
PATH_OBSTACLE_AVOIDANCE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "input/input.h"
#include "main/console.h"
#include "render/render_debug.h"
#include "ai/path.h"
#include "ai/path_obstacles.h"
#include "ai/path_structure_bsp.h"
#include "ai/path_obstacle_avoidance.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\path_obstacle_avoidance.c"

/* ---------- structures */

struct path_test_pill2d_result
{
	real distance;
	long surface_index;
	long edge_index;
	short disc_index;
	short obstacle_index;
};

/* ---------- prototypes */

static void error_heap(struct obstacle_path const *path, short priority);
static boolean heap_verify(struct obstacle_path *path, char const *name);
static void heap_up(struct obstacle_path *path, short heap_index);
static void heap_down(struct obstacle_path *path, short heap_index);
static boolean heap_insert(struct obstacle_path *path, short step_index);
static short heap_remove(struct obstacle_path *path);
static short path_add_step(struct obstacle_path *path, real_point2d const *point, long surface_index, short obstacle_index, boolean obstacle_direction_index, real previous_distance, short previous_step_index);
static void path_new(struct obstacle_path *path, struct obstacles const *obstacles, struct structure_bsp const *structure, boolean ignore_broken_surfaces, real radius, real_point2d const *start, long start_surface_index, real_point2d const *goal, long goal_surface_index, boolean finishing, boolean ignore_optional);
static boolean path_test_pill2d(struct structure_bsp const *structure, boolean ignore_broken_surfaces, struct obstacles const *obstacles, short ignore_disc_index, real_point2d const *point, long surface_index, real_vector2d const *direction, real radius, real distance, boolean ignore_structure, boolean shorten, boolean ignore_optional, struct path_test_pill2d_result *result);
static void path_add_steps(struct obstacle_path *path, short step_index, short seed_disc_index);
static boolean path_iterate(struct obstacle_path *path);
static boolean path_find(struct obstacle_path *path, boolean ignore_broken_surfaces, struct obstacles const *obstacles, real radius, real_point2d const *start, long start_surface_index, real_point2d const *goal, long goal_surface_index, boolean finishing, boolean ignore_optional);

/* ---------- globals */

boolean debug_obstacle_path = FALSE;
boolean debug_obstacle_path_on_failure = FALSE;
real debug_obstacle_path_radius;
boolean debug_ignore_broken_surfaces;
boolean debug_obstacle_path_finishing;
real_point3d debug_obstacle_path_start_point;
long debug_obstacle_path_start_surface_index;
real_point3d debug_obstacle_path_goal_point;
long debug_obstacle_path_goal_surface_index;

static struct obstacles debug_obstacles;
static struct obstacle_path debug_path;

/* ---------- public code */

__inline long obstacle_from_disc(
	struct obstacles const *obstacles,
	short disc_index)
{
	return disc_index != NONE ? obstacles_get_disc(obstacles, disc_index)->obstacle_index : NONE;
}

__inline struct step *path_get_step(
	struct obstacle_path *path,
	short step_index)
{
	match_assert(THIS_FILE, 40, step_index>=0 && step_index<path->step_count && path->step_count<=MAXIMUM_OBSTACLE_AVOIDANCE_STEPS);

	return &path->steps[step_index];
}

__inline short path_get_step_index(
	struct obstacle_path *path,
	short heap_index)
{
	match_assert(THIS_FILE, 49, heap_index>=0 && heap_index<path->heap_count && path->heap_count<=MAXIMUM_OBSTACLE_AVOIDANCE_STEPS);

	return path->heap[heap_index];
}

__inline short heap_parent_index(
	short heap_index)
{
	match_assert(THIS_FILE, 57, heap_index>0);

	return (heap_index - 1) >> 1;
}

__inline short heap_left_index(
	short heap_index)
{
	return 2 * heap_index + 1;
}

__inline short heap_right_index(
	short heap_index)
{
	return 2 * heap_index + 2;
}

__inline real heap_cost(
	struct obstacle_path *path,
	short heap_index)
{
	return path_get_step(path, path_get_step_index(path, heap_index))->total_distance;
}

#ifdef DEBUG

static void error_heap(
	struct obstacle_path const *path,
	short priority)
{
	short i;

	for (i = 0; i < path->heap_count; i++)
	{
		short step_index = path_get_step_index((struct obstacle_path *)path, i);
		real total_distance = path_get_step((struct obstacle_path *)path, step_index)->total_distance;

		error(priority, "%3d. %.12g (%x)", i, total_distance, *(unsigned long *)&total_distance);
	}
}

#endif

static boolean heap_verify(
	struct obstacle_path *path,
	char const *name)
{
#ifdef DEBUG
	short i;

	for (i = 1; i < path->heap_count; i++)
	{
		short parent_index = heap_parent_index(i);

		if (heap_cost(path, parent_index) > heap_cost(path, i))
		{
			error(2, "heap_verify failed (%s)", name);
			error(2, "please give this debug.txt to chucky");
			error_heap(path, 3);

			return FALSE;
		}
	}
#endif

	return TRUE;
}

static void heap_up(
	struct obstacle_path *path,
	short heap_index)
{
	while (heap_index > 0)
	{
		short parent_index = heap_parent_index(heap_index);
		short temporary_index;

		if (!(heap_cost(path, parent_index) > heap_cost(path, heap_index)))
		{
			break;
		}

		temporary_index = path->heap[parent_index];
		path->heap[parent_index] = path->heap[heap_index];
		path->heap[heap_index] = temporary_index;

		heap_index = parent_index;
	}
}

static void heap_down(
	struct obstacle_path *path,
	short heap_index)
{
	if (heap_index < path->heap_count)
	{
		for (;;)
		{
			short smallest_index = heap_index;
			short left_index = heap_left_index(heap_index);
			short right_index = heap_right_index(heap_index);
			short temporary_index;

			if (left_index < path->heap_count && heap_cost(path, smallest_index) > heap_cost(path, left_index))
			{
				smallest_index = left_index;
			}

			if (right_index < path->heap_count && heap_cost(path, smallest_index) > heap_cost(path, right_index))
			{
				smallest_index = right_index;
			}

			if (smallest_index == heap_index)
			{
				break;
			}

			temporary_index = path->heap[smallest_index];
			path->heap[smallest_index] = path->heap[heap_index];
			path->heap[heap_index] = temporary_index;

			heap_index = smallest_index;
		}
	}
}

static boolean heap_insert(
	struct obstacle_path *path,
	short step_index)
{
	heap_verify(path, "heap_insert input");

	if (path->heap_count < MAXIMUM_OBSTACLE_AVOIDANCE_STEPS)
	{
		short heap_index = path->heap_count++;

		path_get_step(path, step_index);
		path->heap[heap_index] = step_index;
		heap_up(path, heap_index);

		heap_verify(path, "heap_insert output");

		return TRUE;
	}

	return FALSE;
}

static short heap_remove(
	struct obstacle_path *path)
{
	heap_verify(path, "heap_remove input");

	if (path->heap_count > 0)
	{
		short step_index;

		step_index = path->heap[0];
		path->heap_count--;
		path->heap[0] = path->heap[path->heap_count];
		heap_down(path, 0);

		heap_verify(path, "heap_remove output");

		return step_index;
	}

	return NONE;
}

void render_debug_path(
	struct obstacle_path const *path)
{
	if (path->step_count > 0)
	{
		struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&path->structure->collision_bsp, 0, struct collision_bsp);
		unsigned long flags[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_OBSTACLE_AVOIDANCE_STEPS)];
		short step_index;

		{
			real_point3d p0;
			real_point3d p1;

			collision_surface_project_point2d(bsp, path->steps[0].surface_index, _z, TRUE, &path->steps[0].point, &p0);
			collision_surface_project_point2d(bsp, path->goal_surface_index, _z, TRUE, &path->goal, &p1);

			render_debug_point(TRUE, &p0, 0.125f, path->goal_step_index != NONE ? global_real_argb_white : global_real_argb_yellow);
			render_debug_point(TRUE, &p1, 0.125f, path->goal_step_index != NONE ? global_real_argb_white : global_real_argb_yellow);
		}

		step_index = path->goal_step_index;
		csmemset(flags, 0, BIT_VECTOR_SIZE_IN_BYTES(path->step_count));
		while (step_index != NONE)
		{
			struct step const *step = path_get_step((struct obstacle_path *)path, step_index);

			BIT_VECTOR_SET_FLAG(flags, step_index, TRUE);
			step_index = step->previous_step_index;
		}

		for (step_index = 0; step_index < path->step_count; step_index++)
		{
			struct step const *step = path_get_step((struct obstacle_path *)path, step_index);

			if (step->previous_step_index != NONE)
			{
				struct step const *previous_step = path_get_step((struct obstacle_path *)path, step->previous_step_index);

				real_point3d p0;
				real_point3d p1;

				collision_surface_project_point2d(bsp, previous_step->surface_index, _z, TRUE, &previous_step->point, &p0);
				collision_surface_project_point2d(bsp, step->surface_index, _z, TRUE, &step->point, &p1);

				render_debug_line(TRUE, &p0, &p1, BIT_VECTOR_TEST_FLAG(flags, step_index) ? global_real_argb_white : step->obstacle_direction_index ? global_real_argb_green : global_real_argb_red);
			}
		}
	}
}

static short path_add_step(
	struct obstacle_path *path,
	real_point2d const *point,
	long surface_index,
	short obstacle_index,
	boolean obstacle_direction_index,
	real previous_distance,
	short previous_step_index)
{
	short step_index = NONE;

	if (path->step_count < MAXIMUM_OBSTACLE_AVOIDANCE_STEPS)
	{
		boolean blocked_by_goal = FALSE;
		boolean valid = TRUE;
		real_vector2d desired_direction;
		struct step *step;
		short i;

		vector_from_points2d(point, &path->goal, &desired_direction);

		i = previous_step_index;
		while (i != NONE)
		{
			step = path_get_step(path, i);

			if (step->obstacle_index == obstacle_index)
			{
				if (step->obstacle_direction_index != obstacle_direction_index)
				{
					valid = FALSE;
					break;
				}

				i = step->previous_step_index;
			}
			else
			{
				if (obstacle_index == path->goal_obstacle_index && path->goal_obstacle_index != NONE)
				{
					short other_step_index = step->obstructed_goal_step_indices[!obstacle_direction_index];

					blocked_by_goal = TRUE;

					if (other_step_index != NONE)
					{
						struct step const *other_step = path_get_step(path, other_step_index);
						struct step const *previous_step = path_get_step(path, previous_step_index);

						if (dot_product2d(&desired_direction, &other_step->direction) > 0.0f &&
							cross_product2d(&other_step->direction, &previous_step->direction) * cross_product2d(&other_step->direction, &desired_direction) < 0.0f)
						{
							valid = FALSE;
							break;
						}
					}

					if (step->obstructed_goal_step_indices[obstacle_direction_index] == previous_step_index ||
						step->obstructed_goal_step_indices[obstacle_direction_index] == NONE)
					{
						step->obstructed_goal_step_indices[obstacle_direction_index] = path->step_count;
					}
				}

				break;
			}
		}

		if (valid)
		{
			step_index = path->step_count++;
			step = path_get_step(path, step_index);
			step->point = *point;
			step->surface_index = surface_index;
			step->direction = desired_direction;
			step->distance = normalize2d(&step->direction);
			step->obstacle_index = obstacle_index;
			step->obstacle_direction_index = obstacle_direction_index;
			step->previous_step_index = previous_step_index;
			step->total_distance = step->distance + previous_distance;
			csmemset(step->obstructed_goal_step_indices, NONE, sizeof(step->obstructed_goal_step_indices));

			if (blocked_by_goal && step->distance < path->best_goal_blocked_distance)
			{
				path->best_goal_blocked_distance = step->distance;
				path->best_goal_blocked_step_index = step_index;
			}

			if (!heap_insert(path, step_index))
			{
				match_halt(THIS_FILE, 420);
			}
		}
	}

	return step_index;
}

static void path_new(
	struct obstacle_path *path,
	struct obstacles const *obstacles,
	struct structure_bsp const *structure,
	boolean ignore_broken_surfaces,
	real radius,
	real_point2d const *start,
	long start_surface_index,
	real_point2d const *goal,
	long goal_surface_index,
	boolean finishing,
	boolean ignore_optional)
{
	match_assert_valid_real(THIS_FILE, 440, radius);
	match_assert_valid_real_point2d(THIS_FILE, 441, start);
	match_assert_valid_real_point2d(THIS_FILE, 442, goal);

	path->radius = radius;
	path->structure = structure;
	path->obstacles = obstacles;
	path->ignore_broken_surfaces = ignore_broken_surfaces;
	path->goal_found_exactly = FALSE;
	path->goal = *goal;
	path->goal_surface_index = goal_surface_index;
	path->goal_obstacle_index = obstacle_from_disc(obstacles, obstacles_test_circle(obstacles, NONE, goal, radius));
	path->finishing = finishing;
	path->goal_step_index = NONE;
	path->best_goal_blocked_distance = REAL_MAX;
	path->best_goal_blocked_step_index = NONE;
	path->ignore_optional = ignore_optional;
	path->step_count = 0;
	path->heap_count = 0;

	path_add_step(path, start, start_surface_index, NONE, FALSE, 0.0f, NONE);
}

static boolean path_test_pill2d(
	struct structure_bsp const *structure,
	boolean ignore_broken_surfaces,
	struct obstacles const *obstacles,
	short ignore_disc_index,
	real_point2d const *point,
	long surface_index,
	real_vector2d const *direction,
	real radius,
	real distance,
	boolean ignore_structure,
	boolean shorten,
	boolean ignore_optional,
	struct path_test_pill2d_result *result)
{
	struct structure_test_ray2d_result ray_result;
	boolean hit;

	result->distance = distance;
	result->surface_index = NONE;
	result->edge_index = NONE;
	result->disc_index = NONE;
	result->obstacle_index = NONE;

	if (shorten)
	{
		result->distance = distance - radius;
	}

	if (!ignore_structure)
	{
		struct structure_test_ray2d_result left_result;
		struct structure_test_ray2d_result right_result;
		real_vector2d perpendicular;
		real_point2d left_point;
		real_point2d right_point;

		if (structure_test_ray2d(structure, ignore_broken_surfaces, point, surface_index, direction, result->distance, &ray_result) &&
			result->distance > ray_result.distance)
		{
			result->distance = ray_result.distance;
			result->edge_index = ray_result.edge_index;
		}

		perpendicular2d(direction, &perpendicular);

		point_from_line2d(point, &perpendicular, radius, &left_point);
		structure_test_ray2d(structure, ignore_broken_surfaces, point, surface_index, &perpendicular, radius, &left_result);
		if (structure_test_ray2d(structure, ignore_broken_surfaces, &left_point, left_result.surface_index, direction, result->distance, &left_result) &&
			result->distance > left_result.distance)
		{
			result->distance = left_result.distance;
			result->edge_index = left_result.edge_index;
		}

		point_from_line2d(point, &perpendicular, -radius, &right_point);
		structure_test_ray2d(structure, ignore_broken_surfaces, point, surface_index, &perpendicular, radius, &right_result);
		if (structure_test_ray2d(structure, ignore_broken_surfaces, &right_point, right_result.surface_index, direction, result->distance, &right_result) &&
			result->distance > right_result.distance)
		{
			result->distance = right_result.distance;
			result->edge_index = right_result.edge_index;
		}
	}

	{
		struct obstacles_test_pill_result obstacle_result;

		if (obstacles_test_pill(obstacles, ignore_disc_index, point, direction, radius, result->distance, ignore_optional, &obstacle_result) &&
			result->distance > obstacle_result.distance)
		{
			result->distance = obstacle_result.distance;
			result->edge_index = NONE;
			result->disc_index = obstacle_result.disc_index;
			result->obstacle_index = obstacle_result.obstacle_index;
		}
	}

	if (result->edge_index == NONE && result->disc_index == NONE)
	{
		hit = FALSE;
		result->distance = distance;
	}
	else
	{
		hit = TRUE;
	}

	structure_test_ray2d(structure, ignore_broken_surfaces, point, surface_index, direction, result->distance, &ray_result);
	result->surface_index = ray_result.surface_index;

	return hit;
}

static void path_add_steps(
	struct obstacle_path *path,
	short step_index,
	short seed_disc_index)
{
	short stack[MAXIMUM_DISC_COUNT];
	unsigned long disc_flags[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_DISC_COUNT)];
	short stack_top;
	struct step const *step = path_get_step(path, step_index);

	match_assert(THIS_FILE, 594, path->obstacles->disc_count>=0 && path->obstacles->disc_count<=MAXIMUM_DISC_COUNT);
	csmemset(disc_flags, 0, BIT_VECTOR_SIZE_IN_BYTES(path->obstacles->disc_count));
	match_assert(THIS_FILE, 597, seed_disc_index>=0 && seed_disc_index<path->obstacles->disc_count);
	BIT_VECTOR_SET_FLAG(disc_flags, seed_disc_index, TRUE);
	stack[0] = seed_disc_index;
	stack_top = 1;

	while (stack_top > 0)
	{
		short disc_index = stack[--stack_top];
		short obstacle_index = obstacle_from_disc(path->obstacles, disc_index);
		real_vector2d tangents[2];
		real tangent_distance;
		short i;

		obstacles_disc_tangents(path->obstacles, disc_index, &step->point, path->radius, &tangents[0], &tangents[1], &tangent_distance);
		if (tangent_distance < path->radius)
		{
			tangent_distance = path->radius;
		}

		for (i = 0; i < 2; i++)
		{
			struct path_test_pill2d_result result;

			path_test_pill2d(path->structure, path->ignore_broken_surfaces, path->obstacles, disc_index, &step->point, step->surface_index, &tangents[i], path->radius, path->radius * 2.0f + tangent_distance, FALSE, FALSE, path->ignore_optional, &result);

			if (result.disc_index != NONE)
			{
				match_assert(THIS_FILE, 625, result.disc_index>=0 && result.disc_index<path->obstacles->disc_count);

				if (!BIT_VECTOR_TEST_FLAG(disc_flags, result.disc_index))
				{
					BIT_VECTOR_SET_FLAG(disc_flags, result.disc_index, TRUE);
					match_assert(THIS_FILE, 631, stack_top<MAXIMUM_DISC_COUNT);
					stack[stack_top++] = result.disc_index;
				}
			}

			if (result.distance > tangent_distance && result.obstacle_index != obstacle_index)
			{
				real distance = (result.distance + tangent_distance) * 0.5f;
				struct structure_test_ray2d_result ray_result;
				real_point2d point;

				structure_test_ray2d(path->structure, path->ignore_broken_surfaces, &step->point, step->surface_index, &tangents[i], distance, &ray_result);
				point_from_line2d(&step->point, &tangents[i], distance, &point);

				path_add_step(path, &point, ray_result.surface_index, obstacle_index, (boolean)i, step->total_distance - step->distance + distance, step_index);
			}
		}
	}
}

static boolean path_iterate(
	struct obstacle_path *path)
{
	short step_index = heap_remove(path);

	if (step_index != NONE)
	{
		struct step const *step = path_get_step(path, step_index);
		struct path_test_pill2d_result result;

		path_test_pill2d(path->structure, path->ignore_broken_surfaces, path->obstacles, NONE, &step->point, step->surface_index, &step->direction, path->radius, step->distance, step->previous_step_index == NONE, TRUE, path->ignore_optional, &result);

		if (result.edge_index == NONE)
		{
			if (result.disc_index == NONE)
			{
				if (result.surface_index == path->goal_surface_index ||
					structure_surfaces_are_equivalent(path->structure, &path->goal, path->goal_surface_index, result.surface_index))
				{
					real_point2d point;

					point_from_line2d(&step->point, &step->direction, result.distance, &point);
					path->goal_step_index = path_add_step(path, &point, result.surface_index, NONE, FALSE, step->total_distance - step->distance + result.distance, step_index);
				}
			}
			else
			{
				if (result.obstacle_index == path->goal_obstacle_index && step->distance < path->best_goal_blocked_distance)
				{
					path->best_goal_blocked_distance = step->distance;
					path->best_goal_blocked_step_index = step_index;
				}

				path_add_steps(path, step_index, result.disc_index);
			}
		}
	}

	return path->goal_step_index == NONE && path->heap_count > 0;
}

static boolean path_find(
	struct obstacle_path *path,
	boolean ignore_broken_surfaces,
	struct obstacles const *obstacles,
	real radius,
	real_point2d const *start,
	long start_surface_index,
	real_point2d const *goal,
	long goal_surface_index,
	boolean finishing,
	boolean ignore_optional)
{
	path_new(path, obstacles, global_structure_bsp_get(), ignore_broken_surfaces, radius, start, start_surface_index, goal, goal_surface_index, finishing, ignore_optional);

	while (path_iterate(path))
	{
	}

	if (path->goal_step_index != NONE)
	{
		path->goal_found_exactly = TRUE;
	}
	else if (path->best_goal_blocked_step_index != NONE)
	{
		path->goal_step_index = path->best_goal_blocked_step_index;
	}

	return path->goal_step_index != NONE;
}

boolean path_avoid_obstacles(
	struct path_state *state,
	short input_step_count,
	struct path_step const *input_steps,
	short *avoided_step_count,
	struct path_step *avoided_steps,
	boolean *steps_finish_path)
{
	struct obstacles local_obstacles;
	struct obstacle_path local_path;
	struct collision_bsp const *bsp = global_collision_bsp_get();
	real radius = MAX(state->input.pathfinding_radius, 0.2f);
	struct path_debug_storage *debug = state->debug;
	boolean success = TRUE;
	real_point3d previous_point;
	long previous_surface_index;
	short input_step_index;

	if (debug && !debug->debug_use_stored_obstacles)
	{
		debug->stored_obstacle_step_count = 0;
		match_assert(THIS_FILE, 761, input_step_count <= MAXIMUM_SMOOTHED_PATH_STEPS);
	}

	for (input_step_index = 0; input_step_index < input_step_count; input_step_index++)
	{
		struct obstacles *obstacles = &local_obstacles;
		struct obstacle_path *obstacle_path = &local_path;
		boolean last_step = input_step_index == input_step_count - 1;
		boolean finishing = last_step && *steps_finish_path;
		real_point3d const *start;
		long start_surface_index;
		real_point3d const *goal;
		long goal_surface_index;
		real_vector3d movement_direction;
		boolean need_obstacles = TRUE;
		boolean path_found;

		if (input_step_index > 0)
		{
			start = &previous_point;
			start_surface_index = previous_surface_index;
		}
		else
		{
			start = &state->input.start_point;
			start_surface_index = state->input.start_surface_index;
		}

		goal = &input_steps[input_step_index].point;
		goal_surface_index = input_steps[input_step_index].surface_index;

		vector_from_points3d(start, goal, &movement_direction);
		normalize3d(&movement_direction);

		debug = state->debug;
		if (debug)
		{
			obstacles = &debug->path_obstacles[input_step_index];
			obstacle_path = &debug->path_obstacle_paths[input_step_index];

			if (debug->debug_use_stored_obstacles && input_step_index < debug->stored_obstacle_step_count)
			{
				need_obstacles = FALSE;
			}
		}

		if (need_obstacles)
		{
			obstacles_new(obstacles);
			obstacles_get_discs_in_sphere(obstacles, start, 4.0f, &movement_direction, state->input.ignore_source_object_index, state->input.ignore_target_object_index);
			if (state->input.attractor_valid)
			{
				obstacles_add_disc(obstacles, state->input.attractor_object_index, FLAG(_disc_optional_bit), &state->input.attractor_point, state->input.attractor_radius);
			}
			obstacles_recompute(obstacles, radius);

			debug = state->debug;
			if (debug && !debug->debug_use_stored_obstacles)
			{
				debug->stored_obstacle_step_count++;
			}
		}

		path_found = path_find(obstacle_path, state->input.ignore_broken_surfaces, obstacles, radius, (real_point2d const *)start, start_surface_index, (real_point2d const *)goal, goal_surface_index, finishing, FALSE);
		if (!path_found && obstacles->disc_optional_count > 0)
		{
			path_found = path_find(obstacle_path, state->input.ignore_broken_surfaces, obstacles, radius, (real_point2d const *)start, start_surface_index, (real_point2d const *)goal, goal_surface_index, finishing, TRUE);
		}

		if (path_found)
		{
			struct path_step raw_steps[MAXIMUM_OBSTACLE_AVOIDANCE_STEPS];
			boolean overflow = FALSE;
			short raw_step_count = 0;
			short obstacle_step_index;
			short count;
			short i;

			if (obstacle_path->goal_found_exactly)
			{
				previous_point = *goal;
				previous_surface_index = goal_surface_index;
			}
			else
			{
				struct step const *step = path_get_step(obstacle_path, obstacle_path->goal_step_index);

				previous_surface_index = step->surface_index;
				collision_surface_project_point2d(bsp, step->surface_index, _z, TRUE, &step->point, &previous_point);
			}

			obstacle_step_index = obstacle_path->goal_step_index;
			while (obstacle_step_index != 0)
			{
				struct path_step *raw_step = &raw_steps[raw_step_count++];
				struct step const *step = path_get_step(obstacle_path, obstacle_step_index);

				raw_step->surface_index = step->surface_index;
				collision_surface_project_point2d(bsp, step->surface_index, _z, TRUE, &step->point, &raw_step->point);

				obstacle_step_index = step->previous_step_index;
				match_assert(THIS_FILE, 875, (obstacle_step_index >= 0) && (obstacle_step_index < obstacle_path->step_count));

				if (raw_step_count >= MAXIMUM_OBSTACLE_AVOIDANCE_STEPS)
				{
					overflow = TRUE;
					break;
				}
			}

			count = *avoided_step_count;
			for (i = raw_step_count - 1; i >= 0; i--)
			{
				if (count >= MAXIMUM_SMOOTHED_PATH_STEPS)
				{
					overflow = TRUE;
					break;
				}

				avoided_steps[count++] = raw_steps[i];
			}
			*avoided_step_count = count;

			if (overflow)
			{
				*steps_finish_path = FALSE;
				break;
			}
		}
		else
		{
#ifdef DEBUG
			if (debug_obstacle_path_on_failure)
			{
				error(2, "obstacle path failure!");

				debug_obstacle_path_on_failure = FALSE;
				debug_obstacle_path = TRUE;
				debug_obstacle_path_start_point = *start;
				debug_obstacle_path_start_surface_index = start_surface_index;
				debug_obstacle_path_goal_point = *goal;
				debug_obstacle_path_goal_surface_index = goal_surface_index;
				debug_obstacle_path_radius = radius;
				debug_obstacle_path_finishing = finishing;
				debug_ignore_broken_surfaces = state->input.ignore_broken_surfaces;
				debug_obstacles = *obstacles;
				debug_path = *obstacle_path;
			}
#endif

			success = FALSE;
			break;
		}
	}

	return success;
}

void render_debug_obstacle_path(
	void)
{
	if (debug_obstacle_path)
	{
		if (!console_is_active())
		{
			if (input_key_is_down(0x22))
			{
				debug_obstacle_path_on_failure = TRUE;
				debug_obstacle_path = FALSE;
			}
			if (input_key_is_down(0x31))
			{
				debug_obstacle_path_on_failure = FALSE;
				debug_obstacle_path = FALSE;
			}
			if (input_key_is_down(0x3f))
			{
				path_new(&debug_path, &debug_obstacles, global_structure_bsp_get(), debug_ignore_broken_surfaces, debug_obstacle_path_radius,
					(real_point2d const *)&debug_obstacle_path_start_point, debug_obstacle_path_start_surface_index,
					(real_point2d const *)&debug_obstacle_path_goal_point, debug_obstacle_path_goal_surface_index,
					debug_obstacle_path_finishing, FALSE);
			}
			if (input_key_is_down(0x26))
			{
				path_iterate(&debug_path);
			}
		}

		render_debug_obstacles(&debug_obstacles, debug_obstacle_path_radius);
		render_debug_path(&debug_path);
	}
}
