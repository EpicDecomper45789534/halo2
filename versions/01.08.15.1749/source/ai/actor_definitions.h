#ifndef __ACTOR_DEFINITIONS_H__
#define __ACTOR_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define ACTOR_DEFINITION_TAG 'actr'
#define ACTOR_VARIANT_DEFINITION_TAG 'actv'

/* actor_definition.flags */
enum
{
	_actor_definition_must_crouch_to_fire_bit = 9,
	_actor_definition_start_firing_before_aligned_bit = 13,
	_actor_definition_flying_bit = 21,
	_actor_definition_swarm_actor_bit = 26
};

/* actor_definition.flags2 */
enum
{
	_actor_definition_flags2_must_stand_to_fire_bit = 1,
	_actor_definition_flags2_must_stop_to_fire_bit = 2
};

/* actor_variant_definition.flags */
enum
{
	_actor_variant_definition_can_shoot_while_flying_bit = 0,
	_actor_variant_definition_active_camouflage_bit = 4,
	_actor_variant_definition_super_active_camouflage_bit = 5
};

/* ---------- types */

struct actor_perception_properties
{
	real maximum_vision_distance;
	union
	{
		real central_vision_angle;
		real vision_width;
	};
	union
	{
		real maximum_vision_angle;
		real vision_height;
	};
	dword unused;
	real peripheral_vision_angle;
	union
	{
		real peripheral_distance;
		real vision_width_slope;
	};
	union
	{
		dword unused4;
		real vision_height_slope;
	};
	real_vector3d gun_offset_stand;
	real_vector3d gun_offset_crouch;
	real hearing_distance;
	real notice_projectile_chance;
	real notice_vehicle_chance;
	dword unused2[2];
	real combat_awareness_time;
	real guard_awareness_time;
	real non_combat_awareness_time;
	real runtime_awareness_delta_combat;
	real runtime_awareness_delta_guard;
	real runtime_awareness_delta_non_combat;
	dword unused3[2];
};

struct actor_moving_properties
{
	real cover_dive_chance;
	real cover_emerge_chance;
	real grenade_dive_chance;
	real pathfinding_radius;
	real glass_ignorance_chance;
	real stationary_moving_distance;
	real free_flying_sidestep_distance;
	real begin_movement_angle;
	real runtime_begin_movement_angle_cosine;
};

struct actor_idle_looking
{
	real idle_facing_time_lower_bound;
	real idle_facing_time_upper_bound;
	real idle_aim_time_lower_bound;
	real idle_aim_time_upper_bound;
	real idle_look_time_lower_bound;
	real idle_look_time_upper_bound;
};

struct actor_looking_properties
{
	real_euler_angles2d maximum_aiming_deviation;
	real_euler_angles2d maximum_looking_deviation;
	real noncombat_looking_delta_angles[2];
	real combat_looking_delta_angles[2];
	real_euler_angles2d idle_aiming_deviation;
	real_euler_angles2d idle_looking_deviation;
	real event_look_modifier_lower_bound;
	real event_look_modifier_upper_bound;
	struct actor_idle_looking idle_look_noncombat;
	struct actor_idle_looking idle_look_guard;
	struct actor_idle_looking idle_look_search_combat;
	real unused[2];
	real_euler_angles2d runtime_maximum_aiming_deviation_cosine;
	real_euler_angles2d runtime_maximum_looking_deviation_cosine;
};

struct actor_unopposable_properties
{
	short trigger_unreachable_level;
	short trigger_vehicle_level;
	short trigger_player_level;
	word pad;
	real trigger_time_lower_bound;
	real trigger_time_upper_bound;
	short casualties_trigger;
	short retreating_friends_trigger;
	dword unused_trigger[3];
	real retreat_time_lower_bound;
	real retreat_time_upper_bound;
	dword unused[2];
};

struct actor_panic_properties
{
	real cower_time_lower_bound;
	real cower_time_upper_bound;
	real panic_chance_friend_killed;
	short panic_leader_type;
	word pad;
	real panic_chance_leader_type_killed;
	real panic_damage_threshold;
	real surprise_distance;
	dword unused[7];
};

struct actor_defensive_properties
{
	real hide_time_lower_bound;
	real hide_time_upper_bound;
	real hide_target_not_visible_time;
	real shield_fraction_hide;
	real shield_fraction_emerge_attack;
	real shield_fraction_emerge_pursue;
	dword unused[4];
	short defensive_crouch_type;
	word pad;
	real defensive_threshold_attacking;
	real defensive_threshold_defending;
	real defensive_crouch_min_stand_time;
	real defensive_crouch_min_crouch_time;
	real defending_hide_time_modifier;
	real evasion_danger_threshold_attacking;
	real evasion_danger_threshold_defending;
	real evasion_seek_cover_chance;
	real evasion_delay_timer;
	real cover_max_distance;
	real cover_damage_threshold;
	real stalking_discovery_time;
	real stalking_max_distance;
	real stationary_facing_angle;
	real change_facing_stand_time;
	dword unused3[1];
};

struct actor_pursuit_properties
{
	real uncover_delay_time_lower_bound;
	real uncover_delay_time_upper_bound;
	real target_location_time_lower_bound;
	real target_location_time_upper_bound;
	real pursuit_position_time_lower_bound;
	real pursuit_position_time_upper_bound;
	short coordinated_pursuit_positions;
	short uncoordinated_pursuit_positions;
	dword unused[8];
};

struct actor_berserk_properties
{
	real melee_attack_delay_timer;
	real melee_attack_range;
	real melee_attack_charge_timer;
	real melee_leap_range_lower_bound;
	real melee_leap_range_upper_bound;
	real melee_leap_velocity;
	real melee_leap_chance;
	real melee_leap_ballistic;
	real damage_berserk_amount;
	real damage_berserk_threshold;
	real proximity_berserk_distance;
	real suicide_sensing_distance;
	real grenade_attached_chance;
	dword unused_berserk[3];
};

struct actor_firing_position_properties
{
	real guard_position_time_lower_bound;
	real guard_position_time_upper_bound;
	real combat_position_time_lower_bound;
	real combat_position_time_upper_bound;
	real old_avoidance_radius;
	real friend_avoidance_radius;
	dword unused_firing_position[10];
};

struct actor_communication_properties
{
	real idle_noncombat_time_lower_bound;
	real idle_noncombat_time_upper_bound;
	real idle_combat_time_lower_bound;
	real idle_combat_time_upper_bound;
	dword unused_communication[12];
};

struct actor_definition
{
	dword flags;
	dword flags2;
	dword unused3[3];
	short type;
	word pad;
	struct actor_perception_properties perception;
	struct actor_moving_properties moving;
	struct actor_looking_properties looking;
	struct tag_reference unused_ranged_weapon_reference;
	dword unused_ranged[67];
	struct tag_reference unused_grenade_reference;
	struct actor_unopposable_properties unopposable;
	struct actor_panic_properties panic;
	struct actor_defensive_properties defensive;
	struct actor_pursuit_properties pursuit;
	struct actor_berserk_properties berserk;
	struct actor_firing_position_properties firing_position;
	struct actor_communication_properties communication;
	dword unused[32];
	struct tag_reference unused_major_upgrade_reference;
	dword unused2[12];
};

struct actor_movement_switching_properties
{
	short movement_type;
	word pad;
	real initial_crouch_chance;
	real crouch_time_lower_bound;
	real crouch_time_upper_bound;
	real run_time_lower_bound;
	real run_time_upper_bound;
};

struct actor_burst_geometry
{
	real burst_origin_radius;
	real burst_origin_angle;
	real burst_return_length_lower_bound;
	real burst_return_length_upper_bound;
	real burst_return_angle;
	real burst_duration_lower_bound;
	real burst_duration_upper_bound;
	real burst_separation_lower_bound;
	real burst_separation_upper_bound;
	real burst_maximum_angular_velocity;
	dword unused;
};

struct actor_firing_pattern
{
	real burst_duration_modifier;
	real burst_separation_modifier;
	real rate_of_fire_modifier;
	real error_angle_modifier;
	dword unused[2];
};

struct actor_ranged_combat_properties
{
	struct tag_reference reference;
	real maximum_firing_range;
	real rate_of_fire;
	real projectile_error_angle;
	real first_burst_delay_lower_bound;
	real first_burst_delay_upper_bound;
	real new_target_pattern_time;
	real surprise_delay_time;
	real surprise_wildfire_time;
	real death_wildfire_chance;
	real death_wildfire_time;
	real combat_range_lower_bound;
	real combat_range_upper_bound;
	real_vector3d gun_offset_stand;
	real_vector3d gun_offset_crouch;
	real target_track_fraction;
	real target_lead_fraction;
	real weapon_damage_modifier;
	real damage_per_second;
	struct actor_burst_geometry burst_geometry;
	real special_damage_modifier;
	real special_projectile_error;
	struct actor_firing_pattern new_target_pattern;
	struct actor_firing_pattern moving_pattern;
	struct actor_firing_pattern berserk_pattern;
	real weapon_super_ballistic_range;
	real weapon_bombardment_range;
	real modified_vision_range;
	short special_fire_mode;
	short special_fire_situation;
	real special_fire_chance;
	real special_fire_delay;
	real melee_range;
	real melee_abort_range;
	real berserk_firing_range_lower_bound;
	real berserk_firing_range_upper_bound;
	real berserk_melee_range;
	real berserk_melee_abort_range;
	dword unused3[2];
};

struct actor_grenade_combat_properties
{
	short grenade_type;
	short trajectory_type;
	short stimulus_type;
	short minimum_enemy_count;
	real enemy_radius;
	real grenade_unused;
	real grenade_maximum_velocity;
	real grenade_range_lower_bound;
	real grenade_range_upper_bound;
	real collateral_damage_radius;
	real throw_grenade_chance;
	real throw_grenade_delay;
	real encounter_grenade_timeout;
	dword unused2[5];
};

struct actor_item_properties
{
	struct tag_reference equipment_reference;
	short grenades_lower_bound;
	short grenades_upper_bound;
	real dont_drop_grenades_chance;
	real weapon_loaded_lower_bound;
	real weapon_loaded_upper_bound;
	short weapon_ammo_lower_bound;
	short weapon_ammo_upper_bound;
	dword weapon_unused[3];
	dword unused[4];
};

struct actor_unit_properties
{
	real maximum_body_vitality;
	real maximum_shield_vitality;
	real shield_sapping_radius;
	short forced_shader_permutation_index;
	word pad;
	dword unused[4];
};

struct actor_variant_change_colors
{
	real_rgb_color color_lower_bound;
	real_rgb_color color_upper_bound;
	dword unused[2];
};

struct actor_variant_definition
{
	dword flags;
	struct tag_reference actor_reference;
	struct tag_reference unit_reference;
	struct tag_reference major_upgrade_reference;
	dword unused[6];
	struct actor_movement_switching_properties movement_switching;
	struct actor_ranged_combat_properties ranged_combat;
	struct actor_grenade_combat_properties grenade_combat;
	struct actor_item_properties items;
	struct actor_unit_properties unit;
	dword unused2[3];
	struct tag_block change_colors;
};

/* ---------- macros */

#define actor_definition_get(index) ((struct actor_definition *)tag_get(ACTOR_DEFINITION_TAG, index))
#define actor_variant_definition_get(index) ((struct actor_variant_definition *)tag_get(ACTOR_VARIANT_DEFINITION_TAG, index))

#endif // __ACTOR_DEFINITIONS_H__
