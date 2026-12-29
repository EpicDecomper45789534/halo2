#ifndef __ACTOR_FIRING_POSITION_H__
#define __ACTOR_FIRING_POSITION_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

/* firing_position_evaluation_context.evaluation_mode */
enum
{
	_firing_position_evaluation_fight = 0,
	_firing_position_evaluation_panic,
	_firing_position_evaluation_cover,
	_firing_position_evaluation_uncover,
	_firing_position_evaluation_guard,
	_firing_position_evaluation_pursuit,
	_firing_position_evaluation_avoid
};

/* firing_position_attack_vector.type */
enum
{
	_firing_position_attack_vector_friend = 0,
	_firing_position_attack_vector_player,
	_firing_position_attack_vector_enemy
};

enum
{
	MAXIMUM_FIRING_POSITION_AVOID_POINTS = 32,
	MAXIMUM_FIRING_POSITION_ATTACK_VECTORS = 32,
	NUMBER_OF_FIRING_POSITION_GROUPS = 7
};

/* ---------- forward declarations */

struct path_state;

/* ---------- types */

struct firing_position
{
	struct firing_position_definition *definition;
	short original_index;
	short line_of_sight;
	real path_distance_from_actor;
	real_vector3d path_direction_from_actor;
	real path_distance_to_target;
	real path_closest_approach_to_target;
	real_vector3d path_direction_from_target;
	real linear_distance_squared_to_target;
	boolean valid;
	boolean rejected;
	real pre_evaluation;
	real evaluation;
};

struct panic_evaluation_data
{
	boolean forced_to_flee;
};

struct pursue_evaluation_data
{
	long orphan_prop_index;
	long last_perceived_time;
	boolean tenacious;
};

struct cover_evaluation_data
{
	boolean allow_occluded_points;
};

union evaluation_data
{
	struct panic_evaluation_data panic;
	struct pursue_evaluation_data pursue;
	struct cover_evaluation_data cover;
};

struct firing_position_avoid_point
{
	real radius;
	real_point3d point;
};

struct firing_position_attack_vector
{
	short type;
	real_point3d point;
	real_vector3d vector;
};

struct firing_position_evaluation_context
{
	dword allowed_position_mask;
	short evaluation_mode;
	union evaluation_data evaluation_data;
	boolean allow_rejected_positions;
	boolean allow_outside_range;
	real maximum_allowable_range;
	real maximum_search_range;
	boolean specific_target_enable;
	real_point3d specific_target_point;
	long specific_target_surface_index;
	short specific_target_cluster_index;
	boolean attractor_enable;
	real attractor_weight;
	real attractor_radius;
	boolean find_path_direction_from_actor;
	boolean use_last_visible_target_position;
	boolean find_path_distance_to_target;
	boolean find_path_direction_from_target;
	boolean flying;
	boolean directional_driving;
	boolean directional_driving_cannot_stop;
	dword preferred_groups;
	real preferred_weight;
	long avoid_point_count;
	struct firing_position_avoid_point avoid_point[MAXIMUM_FIRING_POSITION_AVOID_POINTS];
	short attack_vector_count;
	short friend_attack_vector_count;
	short dangerous_enemy_attack_vector_count;
	struct firing_position_attack_vector attack_vectors[MAXIMUM_FIRING_POSITION_ATTACK_VECTORS];
	boolean has_gun_offset_stand;
	real_vector3d gun_offset_stand;
	boolean has_gun_offset_crouch;
	real_vector3d gun_offset_crouch;
	boolean has_target;
	real target_current_distance;
	real_point3d target_point;
	real_point3d target_head_position;
	real_point3d target_line_of_sight_position;
	boolean target_line_of_sight_optional;
	long target_vehicle_index;
	long target_pathfinding_surface_index;
	real_point3d target_pathfinding_point;
	short target_cluster_index;
	long target_prop_index;
	boolean target_has_hint_vector;
	real_vector3d target_hint_vector;
	real target_danger_radius;
	boolean post_evaluation_bounded;
	real post_evaluation_bound;
#ifdef DEBUG
	short encounter_position_count;
	short considered_position_count;
	short valid_position_count;
	short nonrejected_position_count;
	short post_evaluated_position_count;
	short skipped_position_count;
#endif
};

/* ---------- prototypes */

dword actor_get_firing_position_group(long actor_index, short evaluation_mode, short group_selection);
void actor_clear_discarded_firing_positions(long actor_index, boolean clear_temporary_only);
void actor_discard_firing_position(long actor_index, short firing_position_index, boolean temporary);
boolean actor_firing_position_discarded(long actor_index, short firing_position_index);
boolean actor_nearby_firing_positions(long actor_index, real_point3d *point, long surface_index, short group_selection);
short actor_select_firing_position(long actor_index, struct firing_position_evaluation_context *evaluation_context, struct firing_position *best_firing_position, long *current_owner, struct path_state *area_path_state, boolean *area_path_state_valid);
short actor_active_select_firing_position(long actor_index, struct firing_position_evaluation_context *evaluation_context, struct firing_position *best_firing_position, long *current_owner, struct path_state *area_path_state, boolean *area_path_state_valid);
short actor_change_firing_position(long actor_index, short firing_position_index, struct firing_position *firing_position, long previous_owner, struct path_state *path_state, boolean path_state_valid);

#endif // __ACTOR_FIRING_POSITION_H__
