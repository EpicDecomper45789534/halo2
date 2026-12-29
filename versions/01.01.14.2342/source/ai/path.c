/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/path.h"
#include "ai/path_obstacle_avoidance.h"
#include "ai/path_smoothing.h"
#include "ai/path_structure_bsp.h"
#include "cseries/errors.h"
#include "game/game_time.h"
#include "main/main.h"
#include "math/real_math.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\ai\\path.c"

#define PATH_COST_ESTIMATE_GRANULARITY 0.1f

enum
{
	MAXIMUM_PATH_EDGES_PER_SURFACE = 64,
	PATH_HASH_BUCKET_SIZE_BITS = 3
};

/* ---------- macros */

#define path_hash(surface_index) (((surface_index) & (PATH_HASH_TABLE_SIZE / FLAG(PATH_HASH_BUCKET_SIZE_BITS) - 1)) << PATH_HASH_BUCKET_SIZE_BITS)

/* ---------- types */

struct path_edge
{
	long adjacent_surface_index;
	byte adjacent_pathfinding_surface;
	real_point3d base_point;
	real_vector3d edge_vector;
};

/* ---------- prototypes */

static void path_state_reset(struct path_state *state);
boolean path_heap_verify(struct path_state const *state);
static void path_heap_bubble_up(struct path_state *state, short heap_location);
static void path_heap_bubble_down(struct path_state *state, short heap_location);
static short path_heap_pop_cheapest_node(struct path_state *state);
static void path_heap_insert(struct path_state *state, short node_index, short quantized_cost_estimate);
static boolean surface_is_broken(struct structure_bsp const *structure, long surface_index);
static boolean path_state_begin(struct path_state *state);
static real closest_available_point_on_surface(struct structure_bsp const *structure, long surface_index, real_point3d const *point, real_point3d *result);
static short build_path_edges_for_surface(struct structure_bsp const *structure, long surface_index, struct path_edge *edges);
static boolean path_state_traverse(struct path_state *state);

/* ---------- code */

void paths_initialize(
	void)
{
}

void paths_dispose(
	void)
{
}

void paths_initialize_for_new_map(
	void)
{
}

void paths_dispose_from_old_map(
	void)
{
}

void path_input_new(
	struct path_input *input,
	real pathfinding_radius,
	boolean ignore_broken_surfaces,
	long source_object_index)
{
	csmemset(input, 0, sizeof(*input));
	input->pathfinding_radius = pathfinding_radius;
	input->ignore_broken_surfaces = ignore_broken_surfaces;
	input->ignore_source_object_index = source_object_index;
	input->ignore_target_object_index = NONE;
}

void path_input_set_target_object(
	struct path_input *input,
	long target_object_index)
{
	input->ignore_target_object_index = target_object_index;
}

void path_input_set_start(
	struct path_input *input,
	real_point3d const *start_point,
	long start_surface_index)
{
	input->start_valid = TRUE;
	input->start_point = *start_point;
	input->start_surface_index = start_surface_index;
}

void path_input_set_attractor(
	struct path_input *input,
	real_point3d const *attractor_point,
	real radius,
	long object_index,
	real weight)
{
	input->attractor_valid = TRUE;
	input->attractor_point = *attractor_point;
	input->attractor_radius = radius;
	input->attractor_object_index = object_index;
	input->attractor_weight = weight;
}

void path_input_set_search_bounds(
	struct path_input *input,
	real maximum_distance)
{
	input->search_bounded = TRUE;
	input->search_maximum_distance = maximum_distance;
}

void path_state_new(
	struct path_input const *input,
	struct path_state *state,
	struct path_debug_storage *debug)
{
	csmemset(state, 0, sizeof(*state));
	state->structure = global_structure_bsp_get();
	state->input = *input;
	state->debug = debug;
}

void path_state_destination(
	struct path_state *state,
	real_point3d const *destination_point,
	long destination_surface_index,
	real destination_accept_radius)
{
	state->destination_valid = TRUE;
	state->destination.point = *destination_point;
	state->destination.surface_index = destination_surface_index;
	state->destination.target_radius = destination_accept_radius;
}

static void path_state_reset(
	struct path_state *state)
{
	state->node_count = 0;
	state->heap_count = 1;
	csmemset(state->hash_table, NONE, sizeof(state->hash_table));
	state->closest_node_index = NONE;
	state->closest_distance = REAL_MAX;
	state->closest_cost_estimate = REAL_MAX;
}

boolean path_heap_verify(
	struct path_state const *state)
{
	return TRUE;
}

static void path_heap_bubble_up(
	struct path_state *state,
	short heap_location)
{
	short node_index;
	short node_cost;

	match_assert(THIS_FILE, 1258, (heap_location >= 1) && (heap_location <= PATH_NODE_LIST_SIZE));

	node_index = state->heap[heap_location].node_index;
	node_cost = state->heap[heap_location].quantized_cost_estimate;

	match_assert(THIS_FILE, 1263, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
	match_assert(THIS_FILE, 1264, state->node_list[node_index].quantized_cost_estimate == node_cost);


	while (heap_location > 1)
	{
		short parent_location = heap_location >> 1;
		short parent_node_index = state->heap[parent_location].node_index;
		short parent_cost_estimate = state->heap[parent_location].quantized_cost_estimate;

		match_assert(THIS_FILE, 1279, (parent_node_index >= 0) && (parent_node_index < PATH_NODE_LIST_SIZE));
		match_assert(THIS_FILE, 1280, state->node_list[parent_node_index].heap_location == parent_location);
		match_assert(THIS_FILE, 1281, state->node_list[parent_node_index].quantized_cost_estimate == parent_cost_estimate);

		if (node_cost >= parent_cost_estimate)
		{
			break;
		}

		state->heap[heap_location].node_index = parent_node_index;
		state->heap[heap_location].quantized_cost_estimate = parent_cost_estimate;
		state->node_list[parent_node_index].heap_location = heap_location;
		heap_location = parent_location;
	}

	state->heap[heap_location].node_index = node_index;
	state->heap[heap_location].quantized_cost_estimate = node_cost;
	state->node_list[node_index].heap_location = heap_location;
}

static void path_heap_bubble_down(
	struct path_state *state,
	short heap_location)
{
	short node_index;
	short node_cost;

	match_assert(THIS_FILE, 1316, (heap_location >= 1) && (heap_location <= PATH_NODE_LIST_SIZE));

	node_index = state->heap[heap_location].node_index;
	node_cost = state->heap[heap_location].quantized_cost_estimate;

	match_assert(THIS_FILE, 1321, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));
	match_assert(THIS_FILE, 1322, state->node_list[node_index].quantized_cost_estimate == node_cost);


	while (TRUE)
	{
		short best_location = heap_location;
		short best_node_index = node_index;
		short best_cost = node_cost;
		short child_location;
		short child;

		for (child = 0, child_location = 2 * heap_location; child < 2; child++, child_location++)
		{
			short child_node_index;
			short child_cost;

			if (child_location >= state->heap_count)
			{
				break;
			}

			child_node_index = state->heap[child_location].node_index;
			child_cost = state->heap[child_location].quantized_cost_estimate;

			match_assert(THIS_FILE, 1342, (child_node_index >= 0) && (child_node_index < PATH_NODE_LIST_SIZE));
			{
				short child_heap_location = child_location;

				match_assert(THIS_FILE, 1343, state->node_list[child_node_index].heap_location == child_heap_location);
			}
			match_assert(THIS_FILE, 1344, state->node_list[child_node_index].quantized_cost_estimate == child_cost);

			if (child_cost < best_cost)
			{
				best_location = child_location;
				best_node_index = child_node_index;
				best_cost = child_cost;
			}
		}

		if (best_location == heap_location)
		{
			break;
		}

		state->heap[heap_location].node_index = best_node_index;
		state->heap[heap_location].quantized_cost_estimate = best_cost;
		state->node_list[best_node_index].heap_location = heap_location;
		heap_location = best_location;
	}

	state->heap[heap_location].node_index = node_index;
	state->heap[heap_location].quantized_cost_estimate = node_cost;
	state->node_list[node_index].heap_location = heap_location;
}

static short path_heap_pop_cheapest_node(
	struct path_state *state)
{
	short node_index = NONE;

	match_assert(THIS_FILE, 1394, state->heap_count >= 1);

	if (state->heap_count > 1)
	{
		struct path_node *node;

		node_index = state->heap[1].node_index;

		match_assert(THIS_FILE, 1399, (node_index >= 0) && (node_index < PATH_NODE_LIST_SIZE));

		node = &state->node_list[node_index];

		match_assert(THIS_FILE, 1401, state->node_list[node_index].heap_location == 1);
		match_assert(THIS_FILE, 1402, state->node_list[node_index].quantized_cost_estimate == state->heap[1].quantized_cost_estimate);

		node->heap_location = NONE;
		state->heap_count--;

		if (state->heap_count > 1)
		{
			state->heap[1] = state->heap[state->heap_count];
			path_heap_bubble_down(state, 1);
		}
	}

	return node_index;
}

static void path_heap_insert(
	struct path_state *state,
	short node_index,
	short quantized_cost_estimate)
{
	match_assert(THIS_FILE, 1428, state->heap_count >= 1);

	if (state->heap_count < PATH_NODE_LIST_SIZE)
	{
		short heap_location = state->heap_count++;

		state->heap[heap_location].node_index = node_index;
		state->heap[heap_location].quantized_cost_estimate = quantized_cost_estimate;
		path_heap_bubble_up(state, heap_location);
	}
	else
	{
		error(2, "path_heap_insert: overflowed static size heap");
	}
}

static boolean surface_is_broken(
	struct structure_bsp const *structure,
	long surface_index)
{
	struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	struct collision_surface const *surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, struct collision_surface);
	boolean broken = FALSE;

	if (TEST_FLAG(surface->flags, _collision_surface_breakable_bit))
	{
		unsigned long const *breakable_surface_flags = (unsigned long const *)breakable_surface_flags_get();

		broken = !BIT_VECTOR_TEST_FLAG(breakable_surface_flags, surface->breakable_surface_index);
	}

	return broken;
}

#ifdef DEBUG
struct path_node *path_get_node(
	struct path_state *state,
	short node_index)
{
	match_assert(THIS_FILE, 1553, node_index != NONE);
	match_assert(THIS_FILE, 1554, (node_index >= 0) && (node_index < state->node_count));

	return &state->node_list[node_index];
}
#endif

short path_node_from_hash_table(
	struct path_state *state,
	long surface_index)
{
	short hash_index = path_hash(surface_index);
	short node_index;

	do
	{
		node_index = state->hash_table[hash_index];
		hash_index = (hash_index + 1) & (PATH_HASH_TABLE_SIZE - 1);
	}
	while (node_index != NONE && state->node_list[node_index].surface_index != surface_index);

	return node_index;
}

boolean path_3d_available(
	struct structure_bsp *structure_bsp,
	real_point3d const *start_point,
	real avoidance_distance,
	real_point3d const *end_point,
	boolean *finishing_path_reference,
	real_point3d *path_endpoint)
{
	real_point3d endpoint;
	real_vector3d vector;
	boolean available = FALSE;
	boolean finishing = FALSE;
	struct collision_bsp_test_vector_result collision;

	endpoint = *end_point;
	vector_from_points3d(start_point, end_point, &vector);

	if (!collision_bsp_test_vector(FLAG(0), TAG_BLOCK_GET_ELEMENT(&structure_bsp->collision_bsp, 0, struct collision_bsp), 0, NULL, start_point, &vector, REAL_MAX, &collision) ||
		collision.t >= 1.0f ||
		magnitude_squared3d(&vector) * ((1.0f - collision.t) * (1.0f - collision.t)) < 0.1f)
	{
		available = TRUE;
		finishing = available;
	}

	if (finishing_path_reference)
	{
		*finishing_path_reference = finishing;
	}

	if (path_endpoint)
	{
		*path_endpoint = endpoint;
	}

	return available;
}

boolean path_3d_build_path(
	struct structure_bsp *structure_bsp,
	real_point3d const *start_point,
	real avoidance_distance,
	real_point3d const *end_point,
	struct path_result *path)
{
	real_point3d endpoint;
	boolean finishing;

	csmemset(path, 0, sizeof(*path));

	if (path_3d_available(structure_bsp, start_point, avoidance_distance, end_point, &finishing, &endpoint))
	{
		path->steps[0].point = endpoint;
		path->step_count = 1;
		path->steps[0].surface_index = NONE;
		path->step_index = 0;
		path->steps_finish_path = finishing;
		path->endpoint.point = *end_point;
		path->endpoint.surface_index = NONE;
		path->endpoint.target_radius = 0.0f;
		path->valid = TRUE;
	}

	return path->valid;
}

boolean path_state_approach_point(
	struct path_state *state,
	real_point3d const *end_point,
	long end_surface_index,
	boolean *straight_line_reference,
	real_point3d *approach_point_reference)
{
	short node_index = path_node_from_hash_table(state, end_surface_index);
	boolean result = FALSE;

	if (node_index != NONE)
	{
		struct path_node *node = path_get_node(state, node_index);

		while (node->parent_node_index != NONE)
		{
			struct path_node *parent_node = path_get_node(state, node->parent_node_index);
			struct path_collision_result collision;

			if (structure_test_line2d(state->structure, state->input.ignore_broken_surfaces, (real_point2d const *)end_point, end_surface_index, (real_point2d const *)&parent_node->entry_point, parent_node->surface_index, &collision))
			{
				break;
			}

			node_index = node->parent_node_index;
			node = path_get_node(state, node_index);
		}

		match_assert(THIS_FILE, 301, approach_point_reference);
		match_assert(THIS_FILE, 302, straight_line_reference);

		if (node->parent_node_index == NONE)
		{
			*straight_line_reference = TRUE;
			*approach_point_reference = state->input.start_point;
		}
		else
		{
			*straight_line_reference = FALSE;
			*approach_point_reference = node->entry_point;
		}

		result = TRUE;
	}

	return result;
}

boolean path_state_build_path(
	struct path_state *state,
	struct path_result *path)
{
#ifdef DEBUG
	if (state->debug)
	{
		state->debug->path_build_result = _path_build_result_none;
	}
#endif

	path->valid = FALSE;

	if (state->destination_valid)
	{
		short node_index = path_node_from_hash_table(state, state->destination.surface_index);
		struct path_node *node;

		if (node_index != NONE)
		{
			node = path_get_node(state, node_index);
			path->endpoint = state->destination;
			path->endpoint.target_radius = 0.0f;
		}
		else if (state->closest_distance < state->destination.target_radius)
		{
			node_index = state->closest_node_index;
			node = path_get_node(state, node_index);
			path->endpoint.point = state->closest_point;
			path->endpoint.surface_index = node->surface_index;
			path->endpoint.target_radius = state->closest_distance;
		}

		if (node_index != NONE)
		{
			struct path_step raw_steps[MAXIMUM_RAW_PATH_STEPS];
			struct path_step smoothed_steps[MAXIMUM_SMOOTHED_PATH_STEPS];
			struct path_step avoided_steps[MAXIMUM_SMOOTHED_PATH_STEPS];
			short smoothed_step_count = 0;
			short avoided_step_count = 0;
			boolean steps_finish_path = TRUE;
			short child_node_index = NONE;
			struct path_node *child_node = NULL;
			short raw_step_count = MIN(node->depth + 1, MAXIMUM_RAW_PATH_STEPS);
			boolean success;

			do
			{
				node = path_get_node(state, node_index);

				if (node->depth >= MAXIMUM_RAW_PATH_STEPS)
				{
					steps_finish_path = FALSE;
				}
				else
				{
					match_assert(THIS_FILE, 488, (node->depth >= 0) && (node->depth < raw_step_count));

					raw_steps[node->depth].surface_index = node->surface_index;

					if (child_node_index == NONE)
					{
						raw_steps[node->depth].point = path->endpoint.point;
					}
					else
					{
						match_assert(THIS_FILE, 496, node->depth == child_node->depth - 1);

						raw_steps[node->depth].point = child_node->entry_point;
					}
				}

				child_node_index = node_index;
				child_node = node;
				node_index = node->parent_node_index;
			}
			while (node_index != NONE);

			match_assert(THIS_FILE, 507, child_node_index != NONE);
			match_assert(THIS_FILE, 508, child_node->depth == 0);

#ifdef DEBUG
			if (game_connection() == _game_connection_local && ai_debug.path_disable_smoothing)
			{
				smoothed_step_count = MIN(raw_step_count, MAXIMUM_SMOOTHED_PATH_STEPS);
				csmemcpy(smoothed_steps, raw_steps, smoothed_step_count * sizeof(struct path_step));
			}
			else
#endif
			{
				path_smooth(state, raw_step_count, raw_steps, &smoothed_step_count, smoothed_steps, &steps_finish_path);
			}

#ifdef DEBUG
			if (game_connection() == _game_connection_local && ai_debug.path_disable_obstacle_avoidance)
			{
				avoided_step_count = MIN(smoothed_step_count, MAXIMUM_SMOOTHED_PATH_STEPS);
				csmemcpy(avoided_steps, smoothed_steps, avoided_step_count * sizeof(struct path_step));
				success = TRUE;
			}
			else
#endif
			{
				success = path_avoid_obstacles(state, smoothed_step_count, smoothed_steps, &avoided_step_count, avoided_steps, &steps_finish_path);

#ifdef DEBUG
				if (state->debug && !success)
				{
					state->debug->path_build_result = _path_build_result_obstacle_avoidance_failed;
				}
#endif
			}

			if (success)
			{
				path->step_count = (char)avoided_step_count;
				path->steps_finish_path = steps_finish_path;
				path->valid = TRUE;
				path->step_index = 0;
				csmemcpy(path->steps, avoided_steps, avoided_step_count * sizeof(struct path_step));

				if (path->steps_finish_path)
				{
					path->endpoint.point = path->steps[path->step_count - 1].point;
					path->endpoint.surface_index = path->steps[path->step_count - 1].surface_index;
					path->endpoint.target_radius = distance3d(&path->endpoint.point, &state->destination.point);
				}

#ifdef DEBUG
				if (state->debug)
				{
					state->debug->path_build_result = _path_build_result_success;
				}
#endif
			}

#ifdef DEBUG
			if (state->debug)
			{
				state->debug->raw_step_count = raw_step_count;
				csmemcpy(state->debug->raw_steps, raw_steps, raw_step_count * sizeof(struct path_step));
				state->debug->smoothed_step_count = smoothed_step_count;
				csmemcpy(state->debug->smoothed_steps, smoothed_steps, smoothed_step_count * sizeof(struct path_step));
				state->debug->avoided_step_count = avoided_step_count;
				csmemcpy(state->debug->avoided_steps, avoided_steps, avoided_step_count * sizeof(struct path_step));
			}
#endif
		}
#ifdef DEBUG
		else if (state->debug)
		{
			state->debug->path_build_result = state->closest_node_index != NONE ? _path_build_result_not_close_enough_to_destination : _path_build_result_cached_node_missing;
		}
#endif
	}
#ifdef DEBUG
	else if (state->debug)
	{
		state->debug->path_build_result = _path_build_result_no_destination;
	}
#endif

#ifdef DEBUG
	if (state->debug)
	{
		state->debug->result = *path;

		if (state->debug->path_build_result != _path_build_result_success)
		{
			state->debug->failure = TRUE;
		}

		match_assert(THIS_FILE, 613, state->debug->path_build_result != _path_build_result_none);
	}
#endif

	return path->valid;
}

static boolean path_state_begin(
	struct path_state *state)
{
	boolean success = FALSE;

	if (state->input.start_surface_index != NONE && state->input.start_point.z > -1000.0f)
	{
		struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&state->structure->collision_bsp, 0, struct collision_bsp);
		real distance;
		long quantized_cost_estimate;
		short node_index;
		struct path_node *initial_node;

		match_assert(THIS_FILE, 689, (state->input.start_surface_index >= 0) && (state->input.start_surface_index < bsp->surfaces.count));

		if (state->destination_valid)
		{
			distance = distance3d(&state->input.start_point, &state->destination.point);
			quantized_cost_estimate = (long)(distance * 10.0f);
		}
		else
		{
			distance = 0.0f;
			quantized_cost_estimate = 0;
		}

		if (quantized_cost_estimate >= SHORT_MAX)
		{
#ifdef DEBUG
			error(2, "pathfinding: attempted to build path from (%.1f %.1f %.1f) to (%.1f %.1f %.1f) ... distance %.1f > maximum allowed %.1f",
				state->input.start_point.x, state->input.start_point.y, state->input.start_point.z,
				state->destination.point.x, state->destination.point.y, state->destination.point.z,
				distance, SHORT_MAX / 10.0f);
#endif
		}
		else
		{
			match_assert(THIS_FILE, 716, state->node_count == 0);

			node_index = state->node_count++;
			initial_node = &state->node_list[node_index];
			initial_node->parent_node_index = NONE;
			initial_node->parent_node_surface_index = NONE;
			initial_node->surface_index = state->input.start_surface_index;
			initial_node->entry_point = state->input.start_point;
			initial_node->linear_distance_to_entry_point = 0.0f;
			initial_node->path_distance_from_origin = 0.0f;
			initial_node->closest_approach_to_attractor = REAL_MAX;
			initial_node->cumulative_cost = 0.0f;
			initial_node->total_cost_estimate = distance;
			initial_node->quantized_cost_estimate = (short)quantized_cost_estimate;
			initial_node->depth = 0;
#ifdef DEBUG
			initial_node->debug_render_traverse_index = NONE;
#endif

			bsp = TAG_BLOCK_GET_ELEMENT(&state->structure->collision_bsp, 0, struct collision_bsp);

			match_assert(THIS_FILE, 739, (initial_node->surface_index >= 0) && (initial_node->surface_index < bsp->surfaces.count));

			if (state->destination_valid)
			{
				state->closest_distance = distance;
				state->closest_node_index = node_index;
				state->closest_point = state->input.start_point;
				state->closest_cost_estimate = distance;
			}

			state->hash_table[path_hash(initial_node->surface_index)] = node_index;
			path_heap_insert(state, node_index, (short)quantized_cost_estimate);
			success = TRUE;
		}
	}

	return success;
}

static real closest_available_point_on_surface(
	struct structure_bsp const *structure,
	long surface_index,
	real_point3d const *point,
	real_point3d *result)
{
	struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	real_point2d closest_point;

	collision_surface_find_closest_point2d(bsp, surface_index, _z, TRUE, (real_point2d const *)point, &closest_point);
	collision_surface_project_point2d(bsp, surface_index, _z, TRUE, &closest_point, result);

	return distance3d(point, result);
}

static short build_path_edges_for_surface(
	struct structure_bsp const *structure,
	long surface_index,
	struct path_edge *edges)
{
	byte const *pathfinding_surfaces = (byte const *)structure->pathfinding_surfaces.address;
	struct collision_bsp const *bsp = TAG_BLOCK_GET_ELEMENT(&structure->collision_bsp, 0, struct collision_bsp);
	short edge_count = 0;
	struct collision_surface const *surface;
	long edge_index;

	match_assert(THIS_FILE, 1496, (surface_index >= 0) && (surface_index < bsp->surfaces.count));

	surface = TAG_BLOCK_GET_ELEMENT(&bsp->surfaces, surface_index, struct collision_surface);
	edge_index = surface->first_edge_index;

	do
	{
		struct collision_edge const *collision_edge = TAG_BLOCK_GET_ELEMENT(&bsp->edges, edge_index, struct collision_edge);
		boolean side = surface_index == collision_edge->surface_indices[1];
		struct path_edge *edge = &edges[edge_count++];
		struct collision_vertex const *vertex0;
		struct collision_vertex const *vertex1;

		edge->adjacent_surface_index = collision_edge->surface_indices[!side];

		if (edge->adjacent_surface_index != NONE)
		{
			match_assert(THIS_FILE, 1518, (edge->adjacent_surface_index >= 0) && (edge->adjacent_surface_index < bsp->surfaces.count));
		}

		edge->adjacent_pathfinding_surface = pathfinding_surfaces[edge->adjacent_surface_index];
		vertex0 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, collision_edge->vertex_indices[0], struct collision_vertex);
		vertex1 = TAG_BLOCK_GET_ELEMENT(&bsp->vertices, collision_edge->vertex_indices[1], struct collision_vertex);
		edge->base_point = vertex0->point;
		vector_from_points3d(&vertex0->point, &vertex1->point, &edge->edge_vector);

		if (edge_count == MAXIMUM_PATH_EDGES_PER_SURFACE)
		{
			break;
		}

		edge_index = collision_edge->edge_indices[side];
	}
	while (edge_index != surface->first_edge_index);

	return edge_count;
}

void closest_point_to_attractor(
	real_point3d const *p0,
	real_point3d const *p1,
	real_point3d const *attractor_point,
	real_point3d *result)
{
	real_vector3d segment;
	real_vector3d offset;
	real t;

	vector_from_points3d(p0, p1, &segment);
	vector_from_points3d(attractor_point, p0, &offset);
	t = dot_product3d(&offset, &segment) / magnitude_squared3d(&segment);

	if (!(t < 0.0f) && !(t > 1.0f))
	{
		point_from_line3d(p0, &segment, t, result);
	}
	else
	{
		*result = *p1;
	}
}

real path_attractor_weight(
	struct path_state const *state,
	real_point3d const *p0,
	real_point3d const *p1,
	real *distance_reference)
{
	real weight = 0.0f;
	real distance = REAL_MAX;
	real_point3d point;
	real distance_squared;

	closest_point_to_attractor(p0, p1, &state->input.attractor_point, &point);
	distance_squared = distance_squared3d(&state->input.attractor_point, &point);

	if (distance_squared < state->input.attractor_radius * state->input.attractor_radius)
	{
		distance = square_root(distance_squared);
		weight = (1.0f - distance / state->input.attractor_radius) * state->input.attractor_weight;
	}

	match_assert(THIS_FILE, 1631, distance_reference);

	*distance_reference = distance;

	return weight;
}

boolean path_state_estimated_distance(
	struct path_state *state,
	real_point3d const *end_point,
	long end_surface_index,
	real *distance_reference,
	real *closest_approach_to_attractor_reference,
	real_vector3d *estimated_direction_reference)
{
	short node_index = path_node_from_hash_table(state, end_surface_index);
	boolean result;

	match_assert(THIS_FILE, 334, distance_reference);

	if (node_index != NONE)
	{
		struct path_node *node = path_get_node(state, node_index);
		real distance = distance3d(&node->entry_point, end_point) + node->path_distance_from_origin;
		real closest_approach;

		if (state->input.attractor_valid)
		{
			real_point3d point;

			closest_point_to_attractor(&node->entry_point, end_point, &state->input.attractor_point, &point);
			closest_approach = distance3d(&state->input.attractor_point, &point);
			closest_approach = MIN(closest_approach, node->closest_approach_to_attractor);
		}
		else
		{
			closest_approach = 0.0f;
		}

		if (closest_approach_to_attractor_reference)
		{
			*closest_approach_to_attractor_reference = closest_approach;
		}

		*distance_reference = distance;
		result = TRUE;

		if (estimated_direction_reference)
		{
			struct path_node *path_node;
			short current_node_index = node_index;
			short previous_node_index = NONE;
			real total_distance = 0.0f;
			real_point3d const *point;

			while (current_node_index != NONE)
			{
				path_node = path_get_node(state, current_node_index);
				path_node->child_node_index = previous_node_index;
				previous_node_index = current_node_index;
				current_node_index = path_node->parent_node_index;
			}

			current_node_index = previous_node_index;
			while (current_node_index != NONE && total_distance < 0.8f)
			{
				path_node = path_get_node(state, current_node_index);
				total_distance += path_node->linear_distance_to_entry_point;
				current_node_index = path_node->child_node_index;
			}

			point = current_node_index == NONE ? end_point : &path_node->entry_point;

			vector_from_points3d(&state->input.start_point, point, estimated_direction_reference);
			normalize3d(estimated_direction_reference);
		}
	}
	else
	{
		if (closest_approach_to_attractor_reference)
		{
			*closest_approach_to_attractor_reference = REAL_MAX;
		}

		if (estimated_direction_reference)
		{
			*estimated_direction_reference = *global_zero_vector3d;
		}

		*distance_reference = REAL_MAX;
		result = FALSE;
	}

	return result;
}

static boolean path_state_traverse(
	struct path_state *state)
{
	real character_width = MAX(0.2f, state->input.pathfinding_radius);
	boolean success = TRUE;
#ifdef DEBUG
	boolean exceeded_maximum_cost = FALSE;
#endif

	while (TRUE)
	{
		short cheapest_node_index = path_heap_pop_cheapest_node(state);
		struct path_node *cheapest_node;
		struct collision_bsp const *bsp;
		struct path_edge edges[MAXIMUM_PATH_EDGES_PER_SURFACE];
		short edge_count;
		short edge_index;

		if (cheapest_node_index == NONE)
		{
#ifdef DEBUG
			if (state->debug && state->debug->path_traverse_result == _path_traverse_result_none)
			{
				state->debug->path_traverse_result = _path_traverse_result_exhausted_search;
			}
#endif

			break;
		}

		cheapest_node = path_get_node(state, cheapest_node_index);
		bsp = TAG_BLOCK_GET_ELEMENT(&state->structure->collision_bsp, 0, struct collision_bsp);

		match_assert(THIS_FILE, 861, (cheapest_node->surface_index >= 0) && (cheapest_node->surface_index < bsp->surfaces.count));

		if (state->destination_valid)
		{
			if (cheapest_node->surface_index == state->destination.surface_index)
			{
				state->closest_node_index = cheapest_node_index;
				state->closest_distance = 0.0f;
				state->closest_point = state->destination.point;
				break;
			}

			if (cheapest_node->total_cost_estimate > MAX(5.0f, state->closest_distance) * 10.0f + state->closest_cost_estimate)
			{
#ifdef DEBUG
				if (state->debug && state->debug->path_traverse_result == _path_traverse_result_none)
				{
					state->debug->path_traverse_result = _path_traverse_result_never_close_enough;
				}
#endif

				break;
			}
		}

		edge_count = build_path_edges_for_surface(state->structure, cheapest_node->surface_index, edges);

		for (edge_index = 0; edge_index < edge_count; edge_index++)
		{
			struct path_edge *edge = &edges[edge_index];
			boolean traversable = TRUE;
			real_point3d edge_target_point;
			real linear_distance_to_entry_point;
			real path_distance_from_origin;
			real closest_approach_to_attractor;
			real cost;
			real cumulative_cost;
			real total_cost_estimate;
			real heuristic;
			long quantized_cost_estimate;
			short hash_index;
			short node_index = NONE;
			short hash_node_index;
			struct path_node *node;
			struct path_node *new_node;

			if (edge->adjacent_surface_index == cheapest_node->parent_node_surface_index)
			{
				traversable = FALSE;
			}

			if (!TEST_FLAG(edge->adjacent_pathfinding_surface, _pathfinding_surface_walkable_bit))
			{
				traversable = FALSE;
			}

			if (!state->input.ignore_broken_surfaces &&
				TEST_FLAG(edge->adjacent_pathfinding_surface, _pathfinding_surface_breakable_bit) &&
				surface_is_broken(state->structure, edge->adjacent_surface_index))
			{
				continue;
			}

			if (!traversable)
			{
				continue;
			}

			point_from_line3d(&edge->base_point, &edge->edge_vector, 0.5f, &edge_target_point);

			if (state->destination_valid)
			{
				real edge_length_sq = magnitude_squared3d(&edge->edge_vector);

				if (edge_length_sq > 16.0f && edge_length_sq > (2.0f * character_width) * (2.0f * character_width))
				{
					real edge_length = square_root(edge_length_sq);
					real_vector3d offset;
					real t;

					vector_from_points3d(&edge->base_point, &state->destination.point, &offset);
					t = dot_product3d(&offset, &edge->edge_vector) / magnitude_squared3d(&edge->edge_vector);
					t = PIN(t, character_width / edge_length, 1.0f - character_width / edge_length);
					point_from_line3d(&edge->base_point, &edge->edge_vector, t, &edge_target_point);
				}
			}

			linear_distance_to_entry_point = distance3d(&cheapest_node->entry_point, &edge_target_point);
			path_distance_from_origin = linear_distance_to_entry_point + cheapest_node->path_distance_from_origin;

			if (state->input.attractor_valid)
			{
				cost = (path_attractor_weight(state, &cheapest_node->entry_point, &edge_target_point, &closest_approach_to_attractor) + 1.0f) * linear_distance_to_entry_point;
				closest_approach_to_attractor = MIN(cheapest_node->closest_approach_to_attractor, closest_approach_to_attractor);
			}
			else
			{
				cost = linear_distance_to_entry_point;
				closest_approach_to_attractor = 0.0f;
			}

			cumulative_cost = cost + cheapest_node->cumulative_cost;
			total_cost_estimate = cumulative_cost;

			if (state->destination_valid)
			{
				heuristic = distance3d(&edge_target_point, &state->destination.point);
				total_cost_estimate = heuristic + cumulative_cost;
			}

			match_assert(THIS_FILE, 1005, total_cost_estimate - cheapest_node->total_cost_estimate >= -PATH_COST_ESTIMATE_GRANULARITY);

			quantized_cost_estimate = (long)(total_cost_estimate * 10.0f);

			if (quantized_cost_estimate >= SHORT_MAX)
			{
#ifdef DEBUG
				if (!exceeded_maximum_cost)
				{
					error(3, "path_state_traverse: cost %.1f exceeded maximum allowed %.1f, discarding node", total_cost_estimate, SHORT_MAX / 10.0f);
					exceeded_maximum_cost = TRUE;
				}
#endif

				continue;
			}

			if (state->input.search_bounded && path_distance_from_origin > state->input.search_maximum_distance)
			{
				continue;
			}

			for (hash_index = path_hash(edge->adjacent_surface_index); ; hash_index = (hash_index + 1) & (PATH_HASH_TABLE_SIZE - 1))
			{
				hash_node_index = state->hash_table[hash_index];

				if (hash_node_index != NONE)
				{
					node = path_get_node(state, hash_node_index);

					if (node->surface_index == edge->adjacent_surface_index)
					{
						if (quantized_cost_estimate < node->quantized_cost_estimate)
						{
							short heap_location = node->heap_location;

							if (heap_location == NONE)
							{
								error(2, "path_state_traverse: found a 'better' path to a closed node");
							}
							else
							{
								node_index = hash_node_index;

								match_assert(THIS_FILE, 1059, (heap_location >= 1) && (heap_location < state->heap_count));
								match_assert(THIS_FILE, 1060, state->heap[heap_location].node_index == node_index);
								match_assert(THIS_FILE, 1061, state->heap[heap_location].quantized_cost_estimate == node->quantized_cost_estimate);
							}
						}

						break;
					}
				}
				else
				{
					if (state->node_count < PATH_NODE_LIST_SIZE)
					{
						node_index = state->node_count++;
						state->hash_table[hash_index] = node_index;
						state->node_list[node_index].heap_location = NONE;
					}
#ifdef DEBUG
					else if (state->debug && state->debug->path_traverse_result == _path_traverse_result_none)
					{
						state->debug->path_traverse_result = _path_traverse_result_overflowed_nodes;
					}
#endif

					break;
				}
			}

			if (node_index == NONE)
			{
				continue;
			}

			new_node = path_get_node(state, node_index);
			new_node->parent_node_index = cheapest_node_index;
			new_node->parent_node_surface_index = cheapest_node->surface_index;
			new_node->surface_index = edge->adjacent_surface_index;
			new_node->entry_point = edge_target_point;
			new_node->linear_distance_to_entry_point = linear_distance_to_entry_point;
			new_node->closest_approach_to_attractor = closest_approach_to_attractor;
			new_node->path_distance_from_origin = path_distance_from_origin;
			new_node->cumulative_cost = cumulative_cost;
			new_node->total_cost_estimate = total_cost_estimate;
			new_node->quantized_cost_estimate = (short)quantized_cost_estimate;
			new_node->depth = cheapest_node->depth + 1;
#ifdef DEBUG
			new_node->debug_render_traverse_index = NONE;
			new_node->closest_distance = REAL_MAX;
#endif

			bsp = TAG_BLOCK_GET_ELEMENT(&state->structure->collision_bsp, 0, struct collision_bsp);

			match_assert(THIS_FILE, 1126, (new_node->surface_index >= 0) && (new_node->surface_index < bsp->surfaces.count));

			if (new_node->heap_location == NONE)
			{
				path_heap_insert(state, node_index, (short)quantized_cost_estimate);
			}
			else
			{
				match_assert(THIS_FILE, 1137, (new_node->heap_location >= 1) && (new_node->heap_location < state->heap_count));
				match_assert(THIS_FILE, 1138, quantized_cost_estimate <= state->heap[new_node->heap_location].quantized_cost_estimate);

				state->heap[new_node->heap_location].quantized_cost_estimate = (short)quantized_cost_estimate;
				path_heap_bubble_up(state, new_node->heap_location);
			}

			if (state->destination_valid)
			{
				real distance = heuristic;
				real_point3d closest_point = new_node->entry_point;

				if (heuristic < 4.0f)
				{
					distance = closest_available_point_on_surface(state->structure, edge->adjacent_surface_index, &state->destination.point, &closest_point);
				}

#ifdef DEBUG
				new_node->closest_distance = distance;
				new_node->closest_point = closest_point;
#endif

				if (distance < state->closest_distance)
				{
					state->closest_distance = distance;
					state->closest_node_index = node_index;
					state->closest_point = closest_point;
					state->closest_cost_estimate = total_cost_estimate;
				}
			}
		}
	}

	if (state->destination_valid)
	{
		success = state->closest_distance <= state->destination.target_radius;
	}

#ifdef DEBUG
	if (state->debug && success)
	{
		state->debug->path_traverse_result = _path_traverse_result_success;
	}
#endif

	return success;
}

boolean path_state_find(
	struct path_state *state)
{
	boolean success = FALSE;

#ifdef DEBUG
	if (state->destination_valid)
	{
		ai_profile.meters[_ai_meter_path_find].current_count++;
	}
	else
	{
		ai_profile.meters[_ai_meter_path_flood].current_count++;
	}
#endif

	path_state_reset(state);

#ifdef DEBUG
	if (state->debug)
	{
		state->debug->path_traverse_result = _path_traverse_result_none;
	}
#endif

	if (path_state_begin(state))
	{
		success = path_state_traverse(state);
	}
#ifdef DEBUG
	else if (state->debug)
	{
		state->debug->path_traverse_result = _path_traverse_result_initial_not_pathfindable;
	}
#endif

#ifdef DEBUG
	if (state->debug)
	{
		state->debug->path_state = *state;
		state->debug->structure_bsp_index = global_structure_bsp_index_get();

		match_assert(THIS_FILE, 813, state->debug->path_traverse_result != _path_traverse_result_none);

		if (state->debug->path_traverse_result != _path_traverse_result_success)
		{
			state->debug->failure = TRUE;
		}
	}
#endif

	return success;
}
