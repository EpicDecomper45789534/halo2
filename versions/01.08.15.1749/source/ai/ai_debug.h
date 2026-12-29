#ifndef __AI_DEBUG_H__
#define __AI_DEBUG_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "ai/actor_firing_position.h"
#include "ai/ai_profile.h"
#include "ai/path.h"
#include "game/game_time.h"
#include "main/main.h"

/* ---------- constants */

enum
{
	MAXIMUM_LINEOFFIRE_PILLS = 16,
	MAXIMUM_LINEOFSIGHT_POINTS = 16384,
	MAXIMUM_LINEOFSIGHT_RAYS = 8192,
	MAXIMUM_BALLISTIC_PILLS = 16,
	MAXIMUM_BALLISTIC_POINTS = 64,
	MAXIMUM_DEBUG_FIRING_POSITIONS = 512,
	MAXIMUM_IDLE_LOOK_PROPS = 32,
	MAXIMUM_PATH_DEBUG_STORAGE = 32
};

/* ---------- macros */

#ifdef DEBUG
#define AI_BEHAVIOR(behavior) (game_connection() == _game_connection_local && ai_debug.behavior)
#else
#define AI_BEHAVIOR(behavior) FALSE
#endif

/* ---------- types */

struct ai_debug_firing_position
{
	boolean pursuit_position;
	boolean evaluated;
	struct firing_position last_evaluation;
};

struct actor_debug_avoidance_object
{
	long unknown_0;
	real_point3d base;
	real width;
	real height;
};

struct actor_debug_avoidance_data
{
	byte unknown_0[0xC];
	real_point3d origin;
	byte unknown_18[0x24];
	short avoidance_object_count;
	short unknown_3e;
	struct actor_debug_avoidance_object avoidance_objects[1024];
};

struct actor_debug_info
{
	long last_render_id;
	long last_path_refresh_time;
	short firing_decision;
	real shooting_rof;
	real_point3d burst_last_known_position;
	real_point3d burst_tracked_position;
	real_vector3d burst_lead_vector;
	long fire_alignment_time;
	boolean fire_alignment_aligned;
	boolean fire_alignment_ignored;
	real_vector3d fire_alignment_weapon_vector;
	real_vector3d fire_alignment_aim_vector;
	real fire_alignment_threshold;
	real fire_alignment_dot_product;
	long aim_last_time;
	boolean aim_last_by_vector;
	real_point3d aim_last_origin;
	real_vector3d aim_last_vector;
	real_point3d aim_last_target;
	boolean aim_last_rotated;
	real_vector3d aim_last_rotated_vector;
	real_vector3d aim_last_rotated_original_vector;
	boolean audibility_valid;
	short audibility_result;
	real audibility_perception_distance;
	real audibility_straight_distance;
	real audibility_propagation_distance;
	real audibility_final_distance;
	boolean active_cover_valid;
	short active_cover_decision;
	short active_cover_target_visible_ticks;
	real active_cover_shield_vitality;
	long vehicle_avoidance_time;
	real_point3d vehicle_avoidance_point;
	real_point3d vehicle_center;
	real vehicle_radius;
	real_point3d vehicle_intended_entry_point;
	real vehicle_intersect_t;
	boolean vehicle_modified;
	real_point3d vehicle_modified_point;
	long last_melee_time;
	real_point3d melee_origin;
	real_vector3d melee_facing_vector;
	real_point3d melee_target_position;
	real_vector3d melee_vector_to_target;
	boolean melee_attack;
	boolean melee_point_blank;
	real_point3d melee_estimated_target_position;
	real melee_minimum_range;
	real melee_maximum_range;
	long grenade_eval_time;
	short grenade_decision;
	short grenade_encounter_timeout_ticks;
	short grenade_enemy_count;
	short grenade_required_enemy_count;
	real grenade_current_damage;
	real grenade_random_value;
	real grenade_random_chance;
	long danger_avoidance_time;
	short danger_decision;
	boolean danger_abandoned_path;
	real danger_far_distance;
	real danger_far_radius;
	real danger_zone_distance;
	real danger_zone_radius;
	real danger_intersect_time;
	long dive_decision_time;
	short dive_decision;
	long charge_last_time;
	short charge_decision;
	real charge_accept_radius;
	boolean charge_leaping;
	long vector_avoidance_time;
	struct actor_debug_avoidance_data avoidance_data;
	byte unknown_61e0[8];
	short sense_ray_result[9];
	real sense_ray_t[9];
	real_point3d sense_ray_origin[9];
	real_vector3d sense_ray_direction[9];
	short avoid_ray_result[8][2];
	real avoid_ray_t[8][2];
	real_point3d avoid_ray_origin[8][2];
	real_vector3d avoid_ray_direction[8][2];
	real avoidance_weights[8];
	long unknown_64f8;
	real best_avoidance_weight;
	short best_avoidance_direction;
	real movement_direction_approximation;
	real movement_avoidance_weight_approximation;
	real avoidance_weight_difference;
	real forward_projection;
	real direction_cosangle;
	real rotation_angle;
	real maximum_obstruction;
	real turn_rotation_angle;
	real_vector3d forward;
	real_vector3d movement_direction;
	short avoidance_decision;
	real_vector3d avoidance_rotation;
	real emergency_amount;
	boolean sharp_turn;
	boolean turn_valid;
	real turn_weight;
	real turn_speed;
	real_vector3d turn_direction;
	real turn_avoidance_weight_approximation;
	long vision_last_time;
	real vision_last_maximum_distance;
	real vision_last_perception_factor;
	short unknown_6578;
	short unknown_657a;
};

struct ai_debug_globals
{
	boolean enter_debugger;
	boolean select_this_actor;
	boolean fix_defending_guard_firing_positions;
	boolean fix_actor_variants;
	boolean fast_los;
	boolean evaluate_all_positions;
	boolean ignore_player;
	boolean invisible_player;
	boolean flee_always;
	boolean force_all_active;
	boolean disable_wounded_sounds;
	boolean blind;
	boolean deaf;
	boolean force_vocalizations;
	boolean force_crouch;
	boolean path_disable_obstacle_avoidance;
	boolean path_disable_smoothing;
	boolean oversteer_disable;
	char selected_encounter_name[32];
	long selected_encounter_index;
	long selected_actor_index;
	boolean path_enable;
	boolean path_start_freeze;
	boolean path_end_freeze;
	boolean path_flood;
	real path_maximum_radius;
	boolean path_attractor;
	real path_attractor_radius;
	real path_attractor_weight;
	real path_accept_radius;
	dword communication_suppress_flags[2];
	dword communication_ignore_flags[2];
	dword vocalization_focus_flags[7];
	byte unknown_80[4];
	boolean communication_focus_enable;
	boolean communication_random_disabled;
	boolean communication_timeout_disabled;
	boolean communication_unit_repeat_disabled;
	boolean ballistic_lineoffire_freeze;
	boolean print_major_upgrade;
	boolean print_pursuit_checks;
	boolean print_rules;
	boolean print_rule_values;
	boolean print_respawn;
	boolean print_evaluation_statistics;
	boolean print_communication;
	boolean print_communication_player;
	boolean print_vocalizations;
	boolean print_placement;
	boolean print_speech;
	boolean print_speech_timers;
	boolean print_allegiance;
	boolean print_lost_speech;
	boolean print_migration;
	boolean print_automatic_migration;
	boolean print_scripting;
	boolean print_surprise;
	boolean print_command_lists;
	boolean print_damage_modifiers;
	boolean print_secondary_looking;
	boolean print_oversteer;
	boolean print_conversations;
	boolean print_killing_sprees;
	boolean print_acknowledgement;
	boolean print_unfinished_paths;
	boolean print_bsp_transition;
	boolean print_uncovering;
	boolean render;
	boolean render_all_actors;
	boolean render_inactive_actors;
	boolean render_lineoffire_crouching;
	boolean render_lineoffire;
	boolean render_lineofsight;
	boolean render_ballistic_lineoffire;
	boolean render_encounter_activeregion;
	boolean render_vision_cones;
	boolean render_current_state;
	boolean render_detailed_state;
	boolean render_props;
	boolean render_props_web;
	boolean render_props_no_friends;
	boolean render_props_target_weight;
	boolean render_props_unreachable;
	boolean render_props_unopposable;
	boolean render_idle_look;
	boolean render_targets;
	boolean render_targets_last_visible;
	boolean render_states;
	boolean render_support_surfaces;
	boolean render_recent_damage;
	boolean render_threats;
	boolean render_emotions;
	boolean render_audibility;
	boolean render_aiming_vectors;
	boolean render_secondary_looking;
	boolean render_vitality;
	boolean render_active_cover_seeking;
	boolean render_evaluations;
	boolean render_pursuit;
	boolean render_shooting;
	boolean render_trigger;
	boolean render_projectile_aiming;
	boolean render_aiming_validity;
	boolean render_speech;
	boolean render_teams;
	boolean render_player_ratings;
	boolean render_spatial_effects;
	boolean render_firing_positions;
	boolean render_gun_positions;
	boolean render_burst_geometry;
	boolean render_vehicle_avoidance;
	boolean render_vehicles_enterable;
	boolean render_melee_check;
	boolean render_dialogue_variants;
	boolean render_grenades;
	boolean render_danger_zones;
	boolean render_charge_decisions;
	boolean render_control;
	boolean render_activation;
	boolean render_paths;
	boolean render_paths_selected_only;
	boolean render_paths_failed;
	boolean render_paths_current;
	boolean render_paths_raw;
	boolean render_paths_smoothed;
	boolean render_paths_avoided;
	short render_paths_avoidance_segment;
	boolean render_paths_avoidance_obstacles;
	boolean render_paths_avoidance_search;
	boolean render_paths_destination;
	boolean render_paths_nodes;
	boolean render_paths_nodes_all;
	boolean render_paths_nodes_polygons;
	boolean render_paths_nodes_costs;
	boolean render_paths_nodes_closest;
	boolean render_player_aiming_blocked;
	boolean render_vector_avoidance;
	boolean render_vector_avoidance_rays;
	boolean render_vector_avoidance_sense_t;
	boolean render_vector_avoidance_avoid_t;
	boolean render_vector_avoidance_clear_time;
	boolean render_vector_avoidance_weights;
	boolean render_vector_avoidance_objects;
	boolean render_vector_avoidance_intermediate;
	boolean render_postcombat;
	byte unknown_f4[4];
	long current_render_id;
	short render_spray;
	boolean lineoffire_valid;
	boolean lineoffire_success;
	real_point3d lineoffire_origin;
	real_vector3d lineoffire_vector;
	long lineoffire_numpills;
	boolean lineoffire_pillhit[MAXIMUM_LINEOFFIRE_PILLS];
	real_point3d lineoffire_pillbase[MAXIMUM_LINEOFFIRE_PILLS];
	real_vector3d lineoffire_pilldirectedheight[MAXIMUM_LINEOFFIRE_PILLS];
	real lineoffire_pillwidth[MAXIMUM_LINEOFFIRE_PILLS];
	boolean lineofsight_overflow;
	long lineofsight_numpoints;
	real_point3d lineofsight_points[MAXIMUM_LINEOFSIGHT_POINTS];
	short lineofsight_pointcounts[MAXIMUM_LINEOFSIGHT_POINTS];
	short lineofsight_pointclusters[MAXIMUM_LINEOFSIGHT_POINTS];
	long lineofsight_numrays;
	short lineofsight_rays[MAXIMUM_LINEOFSIGHT_RAYS][3];
	boolean ballistic_valid;
	boolean ballistic_success;
	real_point3d ballistic_origin;
	real_vector3d ballistic_initial_velocity;
	long ballistic_numpills;
	real_point3d ballistic_pillbase[MAXIMUM_BALLISTIC_PILLS];
	real_vector3d ballistic_pilldirectedheight[MAXIMUM_BALLISTIC_PILLS];
	real ballistic_pillwidth[MAXIMUM_BALLISTIC_PILLS];
	long ballistic_numpoints;
	real_point3d ballistic_points[MAXIMUM_BALLISTIC_POINTS];
	boolean path_start_valid;
	real_point3d path_start_point;
	long path_start_surface_index;
	long path_start_unit_index;
	boolean path_destination_valid;
	struct path_destination path_destination;
	boolean path_state_valid;
	struct path_state path_state;
	byte unknown_path_state[0xC];
	struct path_result path;
	struct path_debug_storage path_debug;
	boolean firing_position_context_valid;
	struct firing_position_evaluation_context firing_position_context;
	struct ai_debug_firing_position firing_positions[MAXIMUM_DEBUG_FIRING_POSITIONS];
	long aiming_validity_actor_index;
	boolean aiming_validity_looking_stored;
	boolean aiming_validity_aiming_stored;
	real_vector3d aiming_validity_looking_stored_vector;
	real_vector3d aiming_validity_aiming_stored_vector;
	boolean idle_look_valid;
	long prop_idle_actor_index;
	short prop_idle_look_count;
	long prop_idle_look_indices[MAXIMUM_IDLE_LOOK_PROPS];
	real prop_idle_look_distances[MAXIMUM_IDLE_LOOK_PROPS];
	struct ai_meter meters[MAXIMUM_NUMBER_OF_AI_METERS];
	boolean speak_active;
	boolean speak_list;
	boolean speak_list_skip_unused;
	long speaking_unit_index;
	short speak_delay_timer;
	short vocalization_type;
};

/* ---------- prototypes */

#ifdef DEBUG
void ai_debug_initialize(void);
#else
__inline void ai_debug_initialize(void) {}
#endif
#ifdef DEBUG
void ai_debug_dispose(void);
#else
__inline void ai_debug_dispose(void) {}
#endif
#ifdef DEBUG
void ai_debug_dispose_from_old_map(void);
#else
__inline void ai_debug_dispose_from_old_map(void) {}
#endif
void ai_debug_clear_storage(void);
short ai_debug_change_render_spray(void);
#ifdef DEBUG
void ai_debug_actor_deleted(long actor_index);
#else
__inline void ai_debug_actor_deleted(long actor_index) {}
#endif
struct path_debug_storage *ai_debug_get_last_path(long actor_index);
struct path_debug_storage *ai_debug_get_path_storage(long actor_index);
void ai_debug_select_encounter(long encounter_index);
void ai_debug_sound_point_set(void);
void ai_debug_lineoffire_new(real_point3d const *origin, real_vector3d const *vector);
void ai_debug_lineoffire_addpill(real_point3d const *base, real_vector3d const *directedheight, real width, boolean hit);
void ai_debug_lineoffire_success(boolean success);
boolean ai_debug_highlight_cluster(short index, real_argb_color const **highlight_color);
void ai_debug_lineofsight_reset(void);
char *ai_debug_describe_actor(long actor_index, long unit_index, boolean include_squad, char *buffer, long bufsize);
void ai_debug_vocalize(char const *speech_priority_name, char const *vocalization_type_name);
void ai_debug_speak(char const *vocalization_type_name);
void ai_debug_speak_list(char const *name);
void ai_debug_idle_look_clear(long actor_index);
void ai_debug_idle_look_addprop(long prop_index, real distance);
#ifdef DEBUG
void ai_debug_update(void);
#else
__inline void ai_debug_update(void) {}
#endif
void ai_debug_change_selected_encounter(boolean search_forwards);
void ai_debug_teleport_to(long encounter_index);
void ai_debug_select_actor(long encounter_index, long actor_index);
void ai_debug_lineofsight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index);
void ai_debug_change_selected_actor(boolean search_forwards);
void ai_debug_render(void);
void ai_debug_communication_suppress(long name_count, char const **names);
void ai_debug_communication_ignore(long name_count, char const **names);
void ai_debug_communication_focus(long name_count, char const **names);

/* ---------- macros */

#ifndef DEBUG
#define ai_debug_get_path_storage(actor_index) NULL
#endif

/* ---------- globals */

extern struct ai_debug_globals ai_debug;
extern struct actor_debug_info *actor_debug_array;

#ifdef DEBUG
void ai_debug_initialize_for_new_map(void);
#else
__inline void ai_debug_initialize_for_new_map(void) {}
#endif

char *ai_debug_describe_actor(long actor_index, long object_index, boolean verbose, char *buffer, long buffer_size);
#endif // __AI_DEBUG_H__
