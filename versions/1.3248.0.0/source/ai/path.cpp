#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_constants.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_profile.h"
#include "ai/ai_reference_frame.h"
#include "ai/behavior.h"
#include "ai/character_definitions.h"
#include "ai/path.h"
#include "ai/path_flying.h"
#include "ai/path_obstacle_avoidance.h"
#include "ai/path_smoothing.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\path.cpp"

#define PATH_COST_ESTIMATE_GRANULARITY 0.1f

enum
{
	PATH_HASH_TABLE_SIZE_PER_KEY = 8,
	PATH_HASH_KEY_MASK = 511,
	PATH_HASH_TABLE_MASK = 4095,
	k_maximum_path_links_per_sector = 64
};

static real const k_maximum_raw_path_length = 40.0f;

/* ---------- types */

struct path_link
{
	long adjacent_sector_index;
	short adjacent_pathfinding_sector_flags;
	path_step_source source;
	ai_point3d base_point;
	real_vector3d link_vector;
	bool threshold;
	bool non_blocking_threshold;
	bool use_distance_metric;
};

/* ---------- globals */

static profile_section ai_path_approach_point_from_origin_section = { "ai_path_approach_point_from_origin", NONE, true };
static profile_section ai_path_distance_from_origin_section = { "ai_path_distance_from_origin", NONE, true };
static profile_section ai_path_build_raw_path_unkink_section = { "ai_path_build_raw_path_unkink", NONE, true };
static profile_section ai_path_build_raw_path_section = { "ai_path_build_raw_path", NONE, true };
static profile_section ai_general_path_build_path_section = { "ai_general_path_build_path", NONE, true };
static profile_section ai_general_path_find_section = { "ai_general_path_find", NONE, true };

/* ---------- code */

void path_input_set_start(
	path_input *input,
	ai_point3d const *start_point,
	long start_sector_index)
{
	input->start_valid = true;
	input->start_point = *start_point;
	input->start_sector_index = start_sector_index;
}

void path_input_set_attractor(
	path_input *input,
	real_point3d const *attractor_point,
	real radius,
	long object_index,
	real weight,
	bool obstacle_avoid_attractor)
{
	input->attractor_valid = true;
	input->attractor_point = *attractor_point;
	input->attractor_radius = radius;
	input->attractor_object_index = object_index;
	input->attractor_weight = weight;
	input->obstacle_avoid_attractor = obstacle_avoid_attractor;
}

void path_input_set_search_bounds(
	path_input *input,
	real maximum_distance)
{
	input->search_bounded = true;
	input->search_maximum_distance = maximum_distance;
}

void path_error_stage_advance(
	path_error_info *error_info)
{
	error_info->error_stage++;
	if (error_info->error_stage > k_path_error_max_error_stage)
	{
		error_info->error_stage = 0;
	}
}

void path_state_destination(
	path_state *state,
	ai_point3d const *destination_point,
	long destination_sector_index,
	real destination_accept_radius)
{
	state->destination_valid = true;
	state->destination.point = *destination_point;
	state->destination.sector_index = destination_sector_index;
	state->destination.target_radius = destination_accept_radius;
}

short path_node_from_hash_table(
	path_state *state,
	long sector_index)
{
	short hash_table_index = (short)((sector_index & PATH_HASH_KEY_MASK) * PATH_HASH_TABLE_SIZE_PER_KEY);
	short node_index;
	do
	{
		node_index = state->hash_table[hash_table_index];
		hash_table_index = (short)((hash_table_index + 1) & PATH_HASH_TABLE_MASK);
		if (node_index == NONE)
		{
			break;
		}
	} while (state->node_list[node_index].sector_index != sector_index);
	return node_index;
}
