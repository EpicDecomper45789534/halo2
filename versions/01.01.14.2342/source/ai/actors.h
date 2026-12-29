#ifndef __ACTORS_H__
#define __ACTORS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "math/color_math.h"
#include "memory/data.h"
#include "scenario/scenario.h"
#include "ai/actions.h"
#include "ai/actor_combat.h"
#include "ai/actor_looking.h"
#include "ai/actor_moving.h"

/* ---------- constants */

enum
{
	_actor_combat_status_definite = 3
};

/* actor_input_data.vehicle_driver_type */
enum
{
	_actor_vehicle_driver_none = 0,
	_actor_vehicle_driver_unknown,
	_actor_vehicle_driver_nondirectional_flying,
	_actor_vehicle_driver_nondirectional_ground,
	_actor_vehicle_driver_directional_flying,
	_actor_vehicle_driver_directional_ground
};

enum
{
	_actor_mode_braindead = 0,
	_actor_mode_asleep,
	_actor_mode_alert,
	_actor_mode_combat,
	NUMBER_OF_ACTOR_MODES
};

enum
{
	_actor_combat_status_certain = 4
};

enum
{
	MAXIMUM_NUMBER_OF_UNITS_PER_SWARM = 16,
	MAXIMUM_NUMBER_OF_ACTIVE_SWARMS = 32,
	MAXIMUM_NUMBER_OF_SWARM_COMPONENTS = 256
};

/* ---------- types */

struct actor_meta_data
{
	short type;
	boolean swarm;
	boolean frozen;
	boolean active;
	boolean encounterless;
	boolean force_active;
	boolean erase_next_tick;
	long last_active_time;
	short encounterless_active_timer;
	boolean dormant_desire;
	boolean dormant;
	short become_dormant_timer;
	long unit_index;
	boolean unique_leader;
	short swarm_unit_count;
	short swarm_original_unit_count;
	long swarm_unit_index;
	long swarm_cache_index;
	long next_actor_index;
	long disconnected_encounter_index;
	long encounter_index;
	short disconnected_squad_index;
	short squad_index;
	short platoon_index;
	short team_index;
	boolean stored_prevehicle_encounter;
	long prevehicle_encounter_index;
	short prevehicle_squad_index;
	short service_timer;
	boolean timeslice;
	short highest_prop_timer;
	long first_prop_index;
	long interesting_orphan_index;
	long definition_index;
	long variant_definition_index;
};

struct actor_state_data
{
	short initial_state;
	short default_state;
	long last_default_state_time;
	char noncombat_sequence_id;
	short mode;
	short action;
	short combat_status;
	boolean action_changed;
	short artificial_combat_status;
	short suspicion_combat_status;
	long suspicion_timer;
	long combat_mode_timer;
	long in_combat_timer;
	long certain_combat_timer;
	long uncertain_combat_timer;
	boolean had_visible_enemy;
	boolean been_in_combat;
	boolean command_list_immediate;
	short command_list_index;
	short command_list_delay_timer;
	long last_command_list_time;
	boolean searching;
	boolean flying;
	union action_state_data action_data;
};

struct actor_position_data
{
	real_point3d head_position;
	real_point3d body_position;
	real_vector3d body_facing;
	struct location body_location;
	real_vector3d velocity;
};

struct actor_input_data
{
	struct actor_position_data position;
	long vehicle_index;
	boolean in_midair;
	boolean underwater;
	short vehicle_driver_type;
	boolean vehicle_passenger;
	boolean vehicle_gunner;
	boolean vehicle_gunner_bombardment;
	long pathfinding_surface_index;
	real_point3d pathfinding_point;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
	real_vector3d looking_left_vector;
	real_vector3d looking_up_vector;
	long delayed_attached_projectile_index;
	boolean melee_attacker_attached;
	boolean burning_to_death;
	real body_vitality;
	real shield_vitality;
	real recent_body_damage;
	real recent_shield_damage;
};

struct actor_external_orders
{
	boolean stand_down;
	boolean defending;
	boolean playfighting;
	boolean disable_charging;
	boolean pursuit_is_coordinator;
	long pursuit_group_prop_index;
	short desired_target_type;
	long desired_target_ai_index;
	long conversation_index;
	long conversation_attention_unit_index;
	short postcombat_type;
	long postcombat_prop_index;
};

struct actor_situation
{
	char known_enemies;
	char visible_reachable_enemies;
	char specific_threats[9];
	char cumulative_threats[9];
	char area_friends;
	char area_fighting_friends;
	char area_fire_support_friends;
	char area_friends_by_type[16];
	char area_fighting_friends_by_type[16];
	char visible_friends;
	char visible_fighting_friends;
	char visible_friends_by_type[16];
	char visible_fighting_friends_by_type[16];
	char close_friends;
	char close_fighting_friends;
	char close_friends_by_type[16];
	char close_fighting_friends_by_type[16];
};

struct actor_target_data
{
	short target_type;
	short artificial_target_knowledge;
	long target_last_visible_time;
	long target_prop_index;
	boolean any_target_ever;
	long since_any_target_visible_timer;
	boolean target_really_alive;
};

struct actor_danger_projectile
{
	short time_until_explosion;
};

struct actor_danger_vehicle
{
	word pad;
};

struct actor_danger_suicide
{
	short time_until_death;
};

struct actor_danger_zone
{
	short danger_type;
	short hostility;
	short acknowledgement_timer;
	boolean currently_perceived;
	boolean noticed_danger;
	boolean allow_dive_evasion;
	boolean communicated;
	boolean attached_to_us;
	long object_index;
	long owner_unit_index;
	real danger_radius;
	real_point3d initial_position;
	real_vector3d initial_velocity;
	real_point3d position;
	real_vector3d velocity;
	real_point3d predict_danger_position;
	real current_distance_from_actor;
	real bounding_sphere_radius;
	real_point3d bounding_sphere_center;
	union
	{
		struct actor_danger_projectile projectile;
		struct actor_danger_vehicle vehicle;
		struct actor_danger_suicide suicide;
	};
};

struct actor_stimulus_data
{
	boolean was_damaged;
	boolean vehicle_eviction;
	short surprise_level;
	boolean was_surprised;
	long surprise_prop_index;
	boolean surprise_has_vector;
	real_vector3d surprise_vector;
	short panic_type;
	long panic_prop_index;
	short berserk_type;
	short combat_transition;
	boolean combat_transition_guard_at_point;
	real_point3d combat_transition_guard_point;
	long combat_transition_guard_point_surface_index;
	real combat_transition_guard_point_distance;
	boolean combat_transition_has_vector;
	real_vector3d combat_transition_vector;
	long combat_transition_guard_timer;
	long combat_transition_prop_index;
	long combat_transition_prop_look_timer;
	boolean combat_transition_prop_look_while_moving;
	short suspicion_combat_status;
	long suspicion_timer;
};

struct actor_emotion_data
{
	real instantaneous_danger;
	real perceived_danger;
	boolean defensive_crouch;
	short defensive_crouch_timer;
	boolean crouch_blocking_player_line_of_fire;
	boolean crouch_blocking_line_of_fire;
	boolean crouch_friends_in_line_of_fire;
	boolean moving_into_player_line_of_fire;
	short moving_into_fire_timer;
	boolean crouch_switching_active;
	boolean crouch_switching_current_value;
	short crouch_switching_change_timer;
	short crouch_switching_stay_timer;
	short evasion_delay_timer;
	long last_defensive_cover_seeking_time;
	long last_active_cover_seeking_time;
	boolean currently_defending;
	boolean forced_to_charge;
	boolean ignorant_of_broken_surfaces;
	boolean sighted_friendly_player;
	boolean berserk;
	boolean played_berserk_sound;
	long last_melee_check_time;
	long last_melee_attack_time;
	long last_vehicle_check_time;
	long last_vehicle_charge_time;
	boolean last_vehicle_exit_forced;
	long vehicle_ignore_index;
	long vehicle_ignore_time;
	long last_flee_failed_time;
	long flee_with_friends_disable_time;
	long corpse_ignore_time;
	long unopposable_friend_ignore_time;
	short unopposable_retreat_timer;
	long unopposable_retreat_prop_index;
	long unopposable_retreat_start_time;
	real original_body_vitality;
};

struct actor_discarded_firing_position
{
	boolean temporary;
	boolean pad;
	short index;
};

struct actor_firing_position_data
{
	short current_position_index;
	boolean current_position_found_outside_range;
	boolean moved_away_from_firing_position;
	boolean pursuit_fired_at_orphan;
	boolean pursuit_communicated_lost_contact;
	long pursuit_prop_index;
	short pursuit_positions_count;
	short next_discarded_firing_positions_entry;
	struct actor_discarded_firing_position discarded_firing_positions[4];
	boolean last_discarded_firing_position_valid;
	boolean last_discarded_firing_position_temporary;
	real_point3d last_discarded_firing_position;
};

struct actor_orders
{
	struct actor_look_orders look;
	struct actor_move_orders move;
	struct actor_combat_orders combat;
};

struct actor_control_data
{
	struct actor_path_control_data path;
	boolean moving;
	boolean moving_forced_by_aiming;
	boolean movement_complete;
	boolean movement_thwarted;
	boolean crouching;
	short moving_facing_direction;
	real_point3d moving_towards_point;
	real_vector3d moving_towards_vector;
	real_vector3d moving_forced_aim_direction;
	boolean jumping_targeted;
	real_vector2d jump_alignment_vector;
	real jump_target_horizontal_vel;
	real jump_target_vertical_vel;
	short secondary_look_type;
	short secondary_look_priority;
	short secondary_look_timer;
	struct direction_specification secondary_look_direction;
	boolean idle_major_active;
	boolean idle_major_is_aiming;
	boolean idle_major_direction_is_interesting;
	boolean idle_minor_active;
	long idle_facing_timer;
	long idle_major_timer;
	long idle_minor_timer;
	struct direction_specification idle_major_direction;
	struct direction_specification idle_minor_direction;
	boolean aiming_away_from_primary;
	boolean free_facing_vector;
	boolean optional_facing_vector;
	boolean desire_stationary_facing;
	boolean fixed_stationary_facing;
	boolean face_exactly;
	real face_exactly_oversteer_angle;
	real_vector3d fixed_stationary_facing_vector;
	real_vector3d desired_facing_vector;
	real_vector3d desired_aiming_vector;
	real_vector3d desired_looking_vector;
	byte vector_avoidance_clear_times[8][2];
	short vector_avoidance_current_direction;
	real_vector3d vector_avoidance_rotation;
	real vector_avoidance_rotation_emergency;
	real vector_avoidance_rotation_emergency_instantaneous;
	short vector_avoidance_sharp_turn_timer;
	short fire_state;
	short fire_state_timer;
	short burst_disable_timer;
	short trigger_delay_timer;
	short blocked_communication_timer;
	short special_fire_delay;
	short special_fire_deny_attempts;
	boolean firing_at_new_target;
	boolean firing_while_moving;
	boolean overcharging_weapon;
	boolean fire_burst_secondary;
	boolean next_burst_secondary;
	real weapon_maximum_range;
	short current_fire_target_type;
	union
	{
		real_point3d current_fire_target_manual_point;
		long current_fire_target_prop_index;
	};
	long current_fire_target_timer;
	boolean current_fire_target_visible;
	boolean current_fire_target_underwater;
	boolean current_fire_target_superballistic;
	boolean current_fire_target_bombardment;
	boolean current_fire_target_outside_active_area;
	short current_fire_target_line_of_sight;
	boolean aiming_at_fire_target;
	real_point3d current_fire_target_position;
	real current_fire_target_range;
	real_vector3d current_fire_target_aim_vector;
	real current_fire_target_distance;
	real_point3d burst_initial_position;
	real_point3d burst_origin;
	real_vector3d burst_relative_position;
	real_vector3d burst_adjustment;
	real_point3d burst_target;
	boolean burst_aim_by_vector;
	real_vector3d burst_aim_vector;
	real burst_error;
	real burst_damage_modifier;
	boolean grenade_trying_to_throw;
	boolean grenade_current_lob;
	long grenade_last_check_time;
	real_point3d grenade_current_target;
	long grenade_current_prop_index;
	long grenade_current_ignore_object_index;
	real_vector3d grenade_current_aim_vector;
	real grenade_current_aim_speed;
	boolean idle_vocalization_combat;
	short idle_vocalization_timer;
};

struct actor_output_data
{
	dword control_flags;
	short persistent_control_ticks;
	dword persistent_control_flags;
	short movement_type;
	real_vector3d throttle;
	struct actor_animation_orders animation;
	short aiming_speed;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
	real analog_primary_trigger;
};

struct actor_datum
{
	short identifier;
	struct actor_meta_data meta;
	struct actor_state_data state;
	struct actor_input_data input;
	struct actor_external_orders external_orders;
	struct actor_situation situation;
	struct actor_target_data target;
	struct actor_danger_zone danger_zone;
	struct actor_stimulus_data stimuli;
	struct actor_emotion_data emotions;
	struct actor_firing_position_data firing_positions;
	struct actor_orders orders;
	struct actor_control_data control;
	struct actor_output_data output;
};

struct swarm_datum
{
	short identifier;
	short unit_count;
	long actor_index;
	short swarm_intermittent_action_timer;
	real_point3d swarm_center;
	long unit_indices[MAXIMUM_NUMBER_OF_UNITS_PER_SWARM];
	long component_indices[MAXIMUM_NUMBER_OF_UNITS_PER_SWARM];
};

struct swarm_wander_control
{
	boolean pause_ticks;
	boolean move_ticks;
	real_vector3d vector;
	real angle;
};

struct swarm_component_datum
{
	short identifier;
	short flags;
	real_point3d position;
	long surface_index;
	long combat_target_prop_index;
	boolean attached_to_unit_ticks;
	boolean ground_ticks;
	boolean attack_delay_ticks;
	boolean pad;
	union
	{
		struct swarm_wander_control wander;
		struct obey_individual_simple_control obey;
	};
};

struct actor_iterator
{
	struct data_iterator encounter_iterator;
	boolean iterated_encounterless_list;
	boolean active_only;
	long index;
	long next_index;
};

/* ---------- forward declarations */


struct actor_starting_location_definition;
struct ai_information_packet;

/* ---------- prototypes */

void actors_initialize(void);
void actors_dispose(void);
void actors_initialize_for_new_map(void);
void actors_dispose_from_old_map(void);
void actor_set_team(long actor_index, short team_index);
real_argb_color const *actor_activation_debug_color(long actor_index);
#ifdef DEBUG
void actor_verify_activation(long actor_index);
#else
__inline void actor_verify_activation(long actor_index) {}
#endif
void actor_detach_from_unit(long actor_index);
void actor_swarm_detach_from_unit(long actor_index, long unit_index);
void actor_swarm_cache_delete(long actor_index);
boolean actor_is_noncombat(long actor_index);
boolean actor_in_combat(long actor_index);
boolean actor_is_fighting(long actor_index);
boolean actor_attacking_target(long actor_index, real_vector3d *attack_vector);
boolean actor_is_leaping(long actor_index);
long actor_get_weapon(long actor_index);
boolean actor_has_ranged_weapon(long actor_index);
long actor_target_unit_index(long actor_index);
void actor_derive_target_information(long actor_index, long param1);
void actor_switch_props(long actor_index, long prop_index, long replacement_prop_index);
void actor_flush_position_indices(long actor_index);
void actor_flush_structure_indices(long actor_index);
boolean actor_has_unlimited_grenades(long actor_index);
void actor_handle_damage(long actor_index, long shooter_unit_index, real fraction, real_vector3d const *damage_velocity);
void actors_freeze(void);
void actors_move_randomly(void);
void actor_change_encounter(long actor_index, long encounter_index, short squad_index);
void actor_find_pathfinding_location(long actor_index);
real actor_destination_tolerance(long actor_index);
void actor_input_sample_position(long actor_index, long unit_index, struct actor_position_data *position);
void actors_handle_spatial_effect(long object_index, short effect_type, real_point3d const *position, short sound_volume, short count);
void actor_handle_communication(long actor_index, long prop_index, struct ai_information_packet *information);
void actor_unit_control_crouch(long actor_index, boolean crouch);
void actor_unit_control_jump(long actor_index);
void actor_unit_control_primary_trigger(long actor_index, boolean trigger, real analog_value);
void actor_unit_control_secondary_trigger(long actor_index, boolean trigger);
void actor_unit_control_throw_grenade(long actor_index);
void actor_unit_control_exact_facing(long actor_index, boolean exact_facing);
void actor_unit_control_stop_animation_impulse(long actor_index);
long actor_new(long character_definition_index);
void actor_customize_unit(long actor_variant_definition_index, long unit_index);
void actor_set_dormant(long actor_index, boolean dormant);
void actor_delete_props(long actor_index);
void actor_delete(long actor_index, boolean died);
long actor_swarm_cache_new(long actor_index);
boolean actor_get_running_blind_vector(long actor_index, real_vector3d *run_vector);
void actor_kill(long actor_index, boolean silent, boolean delayed);
void actor_died(long actor_index);
void actor_swarm_unit_died(long actor_index, long unit_index);
void actor_braindead(long actor_index, boolean braindead);
void actor_handle_unit_effect(long actor_index, long prop_index, short effect_type);
boolean actor_set_active(long actor_index, boolean active);
boolean actor_swarm_attach_unit(long actor_index, long unit_index);
void actor_erase(long actor_index, boolean delete_immediately);
void actors_handle_unit_effect(long owner_unit_index, short effect_type, short volume);
void actor_attach_unit(long actor_index, long unit_index);
long actor_create_for_unit(boolean swarm, long unit_index, long actor_variant_definition_index, long encounter_index, short squad_index, boolean allow_addition_to_other_squads, long disallow_actor_index, boolean initially_braindead, short initial_state, short default_state, short initial_command_list_index, short noncombat_sequence_id);
long actor_place(long actor_variant_definition_index, long encounter_index, long squad_index, struct actor_starting_location_definition *starting_location, boolean use_major_upgrade, short team_index);
short actors_spawn_from_unit(long unit_index, long character_definition_index, short count, real velocity);
void actors_update(void);

/* ---------- macros */

#define actor_get(index) (DATUM_GET(actor_data, index, struct actor_datum))
#define swarm_get(index) (DATUM_GET(swarm_data, index, struct swarm_datum))
#define swarm_component_get(index) (DATUM_GET(swarm_component_data, index, struct swarm_component_datum))

/* ---------- globals */

extern struct data_array *actor_data;
extern struct data_array *swarm_data;
extern struct data_array *swarm_component_data;

#endif // __ACTORS_H__
