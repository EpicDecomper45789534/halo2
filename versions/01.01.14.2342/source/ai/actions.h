#ifndef __ACTIONS_H__
#define __ACTIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "math/color_math.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/encounters.h"

/* ---------- constants */

enum
{
	_actor_action_none = 0,
	_actor_action_sleep,
	_actor_action_alert,
	_actor_action_fight,
	_actor_action_flee,
	_actor_action_uncover,
	_actor_action_guard,
	_actor_action_search,
	_actor_action_wait,
	_actor_action_vehicle,
	_actor_action_charge,
	_actor_action_obey,
	_actor_action_converse,
	_actor_action_avoid,
	NUMBER_OF_ACTOR_ACTIONS
};

enum
{
	_action_class_noncombat = 0,
	_action_class_passive,
	_action_class_transitory,
	_action_class_pursuit,
	_action_class_active
};

enum
{
	NUMBER_OF_ACTOR_DEFAULT_STATES = 12
};

enum
{
	_actor_panic_none = 0,
	_actor_panic_damage = 1,
	_actor_panic_surprise = 7,
	_actor_panic_grenade_attached_to_us = 9,
	_actor_panic_delayed_projectile_attached_to_us = 10,
	_actor_panic_melee_attached_to_us = 11,
	_actor_panic_burning_to_death = 12,
	_actor_panic_scripted = 13
};

enum
{
	_actor_berserk_none = 0,
	_actor_berserk_attacking,
	_actor_berserk_proximity,
	_actor_berserk_damage,
	_actor_berserk_attached_projectiles
};

enum
{
	_actor_danger_zone_none = 0,
	_actor_danger_zone_suicide,
	_actor_danger_zone_projectile,
	_actor_danger_zone_vehicle
};

/* ---------- types */

struct sleep_state_data
{
	word pad;
};

struct alert_state_data
{
	short move_position_order;
	short wait_ticks;
	boolean move_position_increasing;
	short target_move_position_index;
	short pending_move_position_index;
	boolean must_play_animation;
	struct move_position_definition target_position_definition;
};

struct fight_state_data
{
	short firing_position_timer;
	word pad;
};

struct guard_state_data
{
	short wait_ticks;
	short look_ticks;
	boolean path_begun;
	boolean post_combat;
	boolean post_combat_vocalized;
	boolean post_combat_shooting;
	boolean cower;
	boolean cower_panicked;
	boolean cower_from_retreat;
	short cower_ticks;
	boolean find_new_guard_position;
	boolean shout_about_dead_friend;
	long shout_dead_friend_prop_index;
	boolean has_guard_direction;
	boolean aim_in_guard_direction;
	real_vector3d guard_direction;
	short guard_location_type;
	union
	{
		short guard_firing_position_index;
		struct
		{
			real_point3d position;
			long surface_index;
			real radius;
		} guard_point;
	};
	long guard_look_prop_index;
	boolean guard_look_until_reached_point;
};

struct flee_state_data
{
	short forced_flee_ticks;
	short flee_stationary_ticks;
	boolean flee_from_last_visible_location;
	boolean allow_occluded_points;
	boolean find_new_flee_position;
	short flee_firing_position_index;
	boolean flee_firing_position_found_randomly;
	short panic_type;
	boolean unable_to_flee;
	boolean done_fleeing;
	boolean communicated_flee;
	long last_communication_time;
	long flee_timer;
	long flee_prop_index;
	boolean has_approach_point;
	real_point3d approach_point;
};

struct uncover_state_data
{
	boolean sneaking;
	boolean uncover_done;
	boolean uncover_exit_failure;
	boolean able_to_search;
	boolean no_target_sight_available;
	struct pursuit_location pursuit_location;
	boolean pursuit_location_inspected;
	long current_position_hold_timer;
	long uncover_desired_time;
	long uncover_remaining_time;
	long uncover_exit_persistent_timer;
};

struct search_state_data
{
	boolean search_done;
	boolean search_failed;
	boolean at_destination;
	boolean sneaking;
	boolean tenacious;
	boolean charging;
	struct pursuit_location pursuit_location;
	long search_desired_time;
	long search_remaining_time;
	long search_failure_timer;
};

struct wait_state_data
{
	boolean wait_done;
	boolean waiting_as_coordinator;
	boolean was_actively_searching;
	boolean desire_move;
	boolean move_failed;
	long entry_time;
	short look_timer;
	short exit_timer;
	short query_timer;
	long coordinator_prop_index;
};

struct vehicle_state_data
{
	long vehicle_index;
	short seat_index;
	boolean impromptu;
	boolean ignore_hint;
	boolean started_entry;
	boolean vehicle_entry_done;
	boolean vehicle_entry_failed;
	short pathfinding_failures;
	short stuck_detection_counter;
	long stuck_detection_time;
	real_point3d stuck_detection_point;
	real attempt_distance;
	real continue_distance;
	boolean currently_within_range;
	boolean currently_correct_facing;
	short fake_entry_potential_timer;
	boolean lock_facing;
	real_point3d destination_point;
	real_vector3d destination_facing;
	long destination_surface_index;
};

struct charge_state_data
{
	long charge_start_time;
	short goal;
	boolean launched_melee_attack;
	boolean finished_melee_attack;
	boolean aborted_melee_attack;
	boolean alignment_incorrect;
	boolean leap_possible_if_at_range;
	boolean launched_leap;
	boolean leap_pending;
	short leap_failure_timer;
	long leap_start_time;
	real_vector2d leap_alignment_vector;
	real leap_horizontal_velocity;
	real leap_vertical_velocity;
	boolean stalking_currently_exposed;
	boolean stalking_catch_target;
	short stalking_discovery_timer;
	boolean advancing;
	boolean unable_to_advance;
	real acceptable_target_range;
	boolean melee_suicide;
	short melee_ticks_until_dangerous;
	real melee_danger_range;
};

struct obey_individual_directmovement_control
{
	short facing;
	real_vector3d vector;
	real_point3d start_position;
};

struct obey_individual_jump_control
{
	short delay_ticks;
	real target_horizontal_vel;
	real target_vertical_vel;
};

struct obey_individual_simple_control
{
	boolean current_command_index;
	boolean loop_counter;
	short pause_timer;
	boolean metadata_flags;
	boolean simple_control_flags;
	union
	{
		struct obey_individual_directmovement_control directmovement;
		struct obey_individual_jump_control jump;
	};
};

struct obey_individual_complex_control
{
	boolean override_crouch;
	short override_movement_type;
	boolean destination_valid;
	boolean destination_keep_moving;
	real_point3d destination_point;
	long destination_surface_index;
	boolean destination_facing;
	real_point3d destination_facing_point;
	boolean destination_radius_valid;
	real destination_radius;
	boolean play_action;
	short action_animation_impulse;
	short action_communication_type;
	boolean shoot_at_target;
	real_point3d shoot_target;
	real shoot_burst_length;
	boolean grenade_throw_depress_trigger;
	boolean grenade_throw_started;
	short grenade_throw_trajectory_type;
	real_point3d grenade_target;
};

struct obey_state_data
{
	short command_list_index;
	boolean initiative;
	boolean allow_looking;
	boolean allow_communication;
	boolean finished;
	struct obey_individual_simple_control simple_control;
	struct obey_individual_complex_control complex_control;
};

struct converse_state_data
{
	long conversation_index;
	boolean failed;
	boolean in_range;
	real run_to_distance;
	long run_to_unit_index;
	long run_to_prop_index;
};

struct avoid_state_data
{
	long pad;
};

union action_state_data
{
	struct sleep_state_data sleep;
	struct alert_state_data alert;
	struct fight_state_data fight;
	struct guard_state_data guard;
	struct flee_state_data flee;
	struct uncover_state_data uncover;
	struct search_state_data search;
	struct wait_state_data wait;
	struct vehicle_state_data vehicle;
	struct charge_state_data charge;
	struct obey_state_data obey;
	struct converse_state_data converse;
	struct avoid_state_data avoid;
};

/* ---------- forward declarations */


struct pursuit_location;
struct scenario;
struct ai_command_definition;

/* ---------- prototypes */

boolean actor_action_perform(long actor_index);
void actor_action_update(long actor_index);
void actor_action_control(long param0);
void actor_action_replace_prop(long actor_index, long prop_index, long replacement_prop_index);
void actor_action_flush_position_indices(long actor_index);
void actor_action_flush_structure_indices(long actor_index);
char const *actor_action_name(short action);
char const *actor_mode_name(short mode);
boolean actor_action_handle_panic_from_surprise(long actor_index);
boolean actor_action_handle_panic_from_damage(long actor_index);
boolean actor_action_handle_panic_from_burning_to_death(long actor_index);
boolean actor_action_handle_panic_from_attached_projectiles(long actor_index);
boolean actor_action_handle_panic_from_attached_melee_attackers(long actor_index);
boolean actor_action_handle_berserking_from_attacking_mode(long param0);
boolean actor_action_handle_berserking_from_proximity(long param0);
boolean actor_action_handle_berserking_from_damage(long param0);
boolean actor_action_deny_transition(long param0);
boolean actor_action_handle_vehicle_exit(long param0);
boolean actor_action_allow_cover_seeking(long unopposable, boolean param1);
boolean actor_action_can_stop_guarding(long guard_investigate_threshold, short cower_investigate_threshold, short param2);
boolean actor_action_can_stop_conversing(long param0);
void actor_action_change(long actor_index, long new_action_type, union action_state_data *new_action_data);
boolean actor_action_test_grenade(long param0);
boolean actor_action_try_to_seek_cover(long param0, boolean param1, boolean param2);
boolean actor_action_try_to_panic(long panic_prop_index, short param1, long param2, boolean param3);
boolean actor_action_try_to_enter_vehicle(long actor_index, long seat_substring_name, char const *seat_desire_type, short precomputed_seat_count, short param4, short *param5);
struct pursuit_location *actor_get_pursuit_location(long actor_index);
real_argb_color const *actor_action_debug_color(long actor_index);
boolean action_obey_command_list_setup(long actor_index, short command_list_index, union action_state_data *action_data);
void action_obey_advance_command_list(long actor_index);
void action_obey_describe_command(struct scenario *scenario, struct ai_command_definition *command, char *buffer, long buffer_size);
short actor_action_class(long param0);
short actor_action_get_default_state(short param0);
boolean actor_action_set_default_state(long param0, short param1);
boolean actor_action_handle_pending_command_list(long actor_index);
boolean actor_action_handle_surprise(long actor_index, short minimum_surprise_level);
boolean actor_action_handle_panic_transition(long minimum_panic_level, short enforced_calm, boolean force_panic_level, short param3);
boolean actor_action_handle_berserking_from_attached_projectiles(long param0);
boolean actor_action_handle_vehicle_entry(long actor_index);
boolean actor_action_handle_active_cover_seeking(long allow_panicking, boolean force_panicking, boolean param2);
boolean actor_action_handle_combat_selection(long actor_index);
boolean actor_action_handle_lost_contact(long param0);
boolean actor_action_handle_done_fleeing(long param0);
boolean actor_action_handle_combat_status(long allow_initiative, boolean force_decision, boolean param2);
boolean actor_action_handle_combat_failure(long param0);
boolean actor_action_handle_exit_pursuit(long param0);
boolean actor_action_try_to_throw_grenade(long actor_index, boolean known_trajectory);
boolean actor_action_consider_grenade(long actor_index);
boolean actor_action_try_to_evade(long actor_index);
boolean actor_action_try_to_dive(long actor_index, short escape_direction, real dive_distance, real_vector2d *alignment_vector, real maximum_ledge_height);
boolean actors_searching_same_position(long actor_index, long friend_actor_index);
long actor_pursuit_find_nearby_actors(long actor_index, boolean pursuit_coordinator);
boolean actor_action_handle_berserk_transition(long berserk_level, short param1);
boolean actor_action_handle_combat_transition(long param0);
boolean actor_action_handle_grenade_throwing(long param0);
boolean actor_action_handle_evasion(long param0);
boolean actor_action_handle_danger_avoidance(long actor_index);
boolean actor_action_handle_initial_action(long actor_index);
boolean action_flee_blind_panic(short panic_type);

boolean action_converse_setup(long actor_index, long conversation_index, union action_state_data *action_data);

#endif // __ACTIONS_H__
