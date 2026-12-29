#ifndef __UNITS_H__
#define __UNITS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "models/model_animation_definitions.h"
#include "objects/objects.h"
#include "units/unit_control.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"

/* ---------- constants */

enum
{
	MAXIMUM_WEAPONS_PER_UNIT = 4,
	MAXIMUM_ATTACKERS_PER_UNIT = 4,
	NUMBER_OF_UNIT_USER_ANIMATIONS = 2
};

/* _unit_datum.flags */
enum
{
	_unit_actively_controlled_bit = 0,
	_unit_changed_aiming_angles_bit,
	_unit_desired_weapon_invalid_bit,
	_unit_exact_facing_bit,
	_unit_active_camouflaged_bit,
	_unit_super_camouflaged_bit,
	_unit_controllable_bit,
	_unit_ignore_hard_pings_bit,
	_unit_must_set_up_dialogue_bit,
	_unit_create_built_in_actors_bit,
	_unit_ignored_by_actors_bit,
	_unit_preferred_target_bit,
	_unit_no_falling_damage_bit,
	_unit_feign_death_allowed_bit,
	_unit_aim_without_turning_bit,
	_unit_attached_melee_attack_bit,
	_unit_not_enterable_by_player_bit,
	_unit_spawned_actors_bit,
	_unit_unloading_bit,
	_unit_integrated_light_on_bit,
	_unit_doesnt_drop_items_bit,
	_unit_has_already_been_hacky_hacky_hacked_bit,
	_unit_cannot_blink_bit,
	_unit_impervious_bit,
	_unit_suspended_bit,
	_unit_running_blindly_bit,
	_unit_integrated_night_vision_on_bit,
	_unit_possessed_by_recording_bit,
	_unit_desired_integrated_light_on_bit,
	_unit_desired_integrated_light_off_bit,
	NUMBER_OF_UNIT_FLAGS
};

/* unit_animation.flags */
enum
{
	_unit_animation_postpone_weapon_ik_until_interpolation_ends_bit = 0,
	_unit_animation_showing_acceleration_bit,
	_unit_animation_ignore_translation_bit,
	_unit_animation_fallen_on_front_bit,
	_unit_animation_custom_bit,
	NUMBER_OF_UNIT_ANIMATION_FLAGS
};

enum
{
	_unit_melee_attack_none = 0,
	_unit_melee_attack_starting,
	_unit_melee_attack_dangerous,
	_unit_melee_attack_impact,
	_unit_melee_attack_continuous,
	NUMBER_OF_UNIT_MELEE_ATTACK_STATES
};

/* mode of unit_add_weapon_to_inventory */
enum
{
	_unit_add_weapon_normally = 0,
	_unit_add_weapon_as_current_weapon,
	_unit_add_weapon_as_only_weapon,
	NUMBER_OF_UNIT_ADD_WEAPON_MODES
};

enum
{
	_unit_estimate_none = 0,
	_unit_estimate_head_standing,
	_unit_estimate_head_crouching,
	_unit_estimate_gun_position,
	NUMBER_OF_UNIT_ESTIMATE_POSITION_MODES
};

enum
{
	_scenario_unit_dead_bit = 0,
	_scenario_unit_closed_bit,
	_scenario_unit_not_enterable_by_player_bit
};

/* unit_animation.state */
enum
{
_unit_state_idle = 0,
	_unit_state_gesture,
	_unit_state_turn_left,
	_unit_state_turn_right,
	_unit_state_move_front,
	_unit_state_move_back,
	_unit_state_move_left,
	_unit_state_move_right,
	_unit_state_stunned_move_front,
	_unit_state_stunned_move_back,
	_unit_state_stunned_move_left,
	_unit_state_stunned_move_right,
	_unit_state_slide_front,
	_unit_state_slide_back,
	_unit_state_slide_left,
	_unit_state_slide_right,
	_unit_state_flying_front,
	_unit_state_flying_back,
	_unit_state_flying_left,
	_unit_state_flying_right,
	_unit_state_airborne,
	_unit_state_land_soft,
	_unit_state_land_hard,
	_unit_state_hard_ping,
	_unit_state_dying_airborne,
	_unit_state_dying,
	_unit_state_entering_seat,
	_unit_state_exiting_seat,
	_unit_state_user_animation,
	_unit_state_ai_impulse,
	_unit_state_melee_attack,
	_unit_state_melee_airborne,
	_unit_state_melee_continuous,
	_unit_state_throw_grenade,
	_unit_state_resurrect_front,
	_unit_state_resurrect_back,
	_unit_state_feeding,
	_unit_state_opening,
	_unit_state_closing,
	_unit_state_leap_start,
	_unit_state_leap_airborne,
	_unit_state_leap_melee,
	_unit_state_shield_sapping,
	_unit_state_hovering,
	NUMBER_OF_UNIT_STATES
};

/* unit_animation.action */
enum
{
	_unit_action_none = 0,
	_unit_action_disarm_weapon,
	_unit_action_drop_weapon,
	_unit_action_ready_weapon,
	_unit_action_put_away_weapon,
	_unit_action_primary_reload_weapon,
	_unit_action_secondary_reload_weapon,
	_unit_action_melee,
	_unit_action_throw_grenade,
	_unit_action_overheat,
	NUMBER_OF_UNIT_ACTIONS
};

/* ---------- forward declarations */

struct damage_data;
struct location;
struct scenario_unit_datum;

/* ---------- types */

struct unit_attacker
{
	unsigned long game_time_stamp;
	real damage_inflicted;
	long damage_owner_object_index;
	long damage_owner_player_index;
};

struct unit_animation
{
	word flags;
	short aiming_screen_index;
	short looking_screen_index;
	short last_ping_animation_index;
	char seat_index;
	char weapon_index;
	char weapon_type_index;
	char state;
	char action;
	char overlay_action;
	char desired_state;
	char base_seat_index;
	char emotion_index;
	struct animation_state action_animation;
	struct animation_state overlay_action_animation;
	struct animation_state soft_ping_animation;
	boolean aiming_with_euler_screen;
	boolean looking_with_euler_screen;
	real_rectangle2d aiming_screen_bounds;
	real_rectangle2d looking_screen_bounds;
	long external_animation_graph_index;
	struct animation_state external_animation;
};

struct unit_globals
{
	short next_timer;
	short highest_timer;
	boolean used_time;
	char pad[3];
};

struct unit_animation_update_data
{
	char state_desired;
	boolean crouching;
};

/* What follows the object in bipeds and vehicles. */
struct _unit_datum
{
	long actor_index;
	long swarm_actor_index;
	long swarm_next_unit_index;
	long swarm_prev_unit_index;
	unsigned long flags;
	unsigned long control_flags;
	short timer;
	char shield_sap_timeout;
	char magic_seat_index;
	long persistent_control_timer;
	unsigned long persistent_control_flags;
	long player_index;
	short last_unit_effect_type;
	short override_emotion_animation_index;
	long game_time_at_last_unit_effect;
	real_vector3d desired_facing_vector;
	real_vector3d desired_aiming_vector;
	real_vector3d aiming_vector;
	real_vector3d aiming_velocity;
	real_vector3d desired_looking_vector;
	real_vector3d looking_vector;
	real_vector3d looking_velocity;
	real_vector3d throttle;
	real primary_trigger;
	char aiming_speed;
	char melee_attack_state;
	char melee_continuous_damage_effect_timer;
	byte flaming_death_delay;
	char weapon_drop_delay_ticks;
	char grenade_throw_state;
	short grenade_throw_ticks;
	short grenade_throw_full_power_ticks;
	long grenade_object_index;
	struct unit_animation animation;
	real ambient_illumination;
	real self_illumination;
	real mouth_aperture;
	long last_entrance_attempt;
	short parent_seat_index;
	short current_weapon_index;
	short desired_weapon_index;
	long weapon_object_indices[4];
	long weapon_last_used_at_game_time[4];
	long equipment_object_index;
	char current_grenade_index;
	char desired_grenade_index;
	char grenade_counts[2];
	char current_zoom_level;
	char desired_zoom_level;
	char gunner_inactive_ticks;
	byte aiming_change;
	long driver_object_index;
	long gunner_object_index;
	long last_vehicle_index;
	long game_time_at_last_vehicle_exit;
	short fake_encounter_index;
	short fake_squad_index;
	real seat_power[2];
	real integrated_light_power;
	real integrated_light_battery;
	real integrated_night_vision_power;
	real_point3d seat_last_position;
	real_vector3d seat_last_velocity;
	real_vector3d seat_acceleration;
	real_vector3d seat_desired_acceleration;
	real active_camouflage;
	real active_camouflage_super_amount;
	long dialogue_index;
	struct unit_speech speech;
	short last_damage_category;
	short delayed_damage_timer;
	real delayed_damage_peak;
	long delayed_damage_attacker_object_index;
	long flaming_death_attacker_object_index;
	real run_blindly_angle;
	real run_blindly_angle_delta;
	long time_of_death;
	short feign_death_timer;
	short cause_for_camo_regrowth;
	real body_stun;
	short body_stun_ticks;
	short killing_spree_count;
	long killing_spree_last_time;
	struct unit_attacker attackers[4];
	short user_animation_indices[2];
};

struct unit_datum
{
	long definition_index;
	struct _object_datum object;
	struct _unit_datum unit;
};

struct scenario_unit_datum
{
	real body_vitality;
	unsigned long flags;
	unsigned long unused[2];
};

/* ---------- macros */

#define unit_get(index) ((struct unit_datum *)object_get_and_verify_type(index, _object_mask_unit))
#define unit_try_and_get(index) ((struct unit_datum *)object_try_and_get_and_verify_type(index, _object_mask_unit))

/* ---------- prototypes */

void unit_place(long unit_index, struct scenario_unit_datum *scenario_unit);
boolean unit_new(long unit_index);
void unit_kill(long unit_index);
void unit_kill_silent(long unit_index);
void unit_kill_no_statistics(long unit_index);
void unit_delete(long unit_index);
boolean unit_enter_seat(long unit_index, long vehicle_index, short seat_index);
boolean unit_try_and_exit_seat(long unit_index);
boolean unit_update(long unit_index);
void unit_animation_start_action(long unit_index, short action);
short unit_update_animation(long unit_index, struct unit_animation_update_data *update);
void unit_persistent_control(long unit_index, long persistent_control_timer, unsigned long persistent_control_flags);
void unit_euler_aiming_update(real_matrix4x3 const *orientation, real_vector3d *aiming_vector, real_vector3d const *desired_aiming_vector, real_vector3d *aiming_velocity, real_rectangle2d const *aiming_bounds, real angular_velocity_limit, real angular_acceleration_limit);
boolean unit_has_animation_to_enter_seat(long unit_index, long vehicle_index, short seat_index);
short unit_get_zoom_level(long unit_index);
real unit_get_zoom_magnification(long unit_index, short zoom_level);
void unit_render_debug(long unit_index);
short unit_nearest_seat_index(long unit_index, long vehicle_index);
short unit_find_nearby_seat(long unit_index, long parent_unit_index, short *parent_seat_index);
long unit_seat_get_occupant(long unit_index, short seat_index);
boolean unit_can_enter_seat(long unit_index, long parent_unit_index, short seat_index, long *occupant_unit_index_reference);
boolean unit_set_seat(long unit_index, char const *name);
void unit_record_damage(long unit_index, real damage, short damage_category, boolean died, long owner_player_index, short owner_team_index, long owner_object_index);
void unit_estimate_position(long unit_index, short estimate_mode, real_point3d const *body_position, real_vector3d *desired_facing, real_vector3d *desired_gun_offset, real_point3d *estimated_position);
long unit_get_aiming_unit_index(long unit_index);
void unit_get_aiming_vector(long unit_index, real_vector3d *aiming_vector);
void unit_get_looking_vector(long unit_index, real_vector3d *looking_vector);
void unit_get_facing_vector(long unit_index, real_vector3d *facing_vector);
boolean unit_adjust_first_person_camera(long unit_index, real_vector3d *aiming_vector);
short unit_inventory_next_grenade(long unit_index, short current_index, short delta);
short unit_inventory_next_weapon(long unit_index, short current_index, short delta);
boolean unit_is_busy(long unit_index);
boolean unit_melee_attack_begin(long unit_index, boolean continuous, real_vector2d const *alignment_vector);
boolean unit_unsuspecting(long unit_index, real_point3d const *attacker_position);
long units_debug_get_next_unit(long unit_index);
long units_debug_get_closest_unit(long unit_index);
void unit_debug_ninja_rope(long unit_index);
boolean any_unit_is_dangerous(void);
boolean unit_can_see_point(long unit_index, real_point3d const *point, real theta);
boolean unit_driven_by_ai(long unit_index);
boolean unit_gunned_by_ai(long unit_index);
void unit_detach_from_parent(long object_index);
boolean unit_seat_filled(long parent_object_index, short seat_index);
boolean unit_seat_is_driver(long vehicle_index, short seat_index);
boolean unit_seat_is_gunner(long vehicle_index, short seat_index);
boolean unit_seat_allow_noncombatants(long vehicle_index, short seat_index);
void unit_update_driver_and_gunner(long parent_object_index);
long unit_get_current_equipment(long unit_index);
boolean unit_add_grenade_to_inventory(long unit_index, long equipment_index);
short unit_add_grenade_type_to_inventory(long unit_index, short grenade_type, short grenade_count);
boolean unit_add_equipment_to_inventory(long unit_index, long equipment_index, short mode);
boolean unit_drop_current_weapon(long unit_index, boolean force);
void unit_drop_current_equipment(long unit_index);
void unit_delete_current_equipment(long unit_index);
void unit_delete_all_weapons(long unit_index);
boolean unit_add_weapon_to_inventory(long unit_index, long weapon_index, short mode);
boolean unit_has_weapon_definition_index(long unit_index, long weapon_definition_index);
boolean unit_start_user_animation(long unit_index, long animation_graph_index, char const *animation_name, boolean interpolate);
boolean unit_can_use_weapon(long unit_index, long weapon_index);
short unit_get_grenade_count(long unit_index, short grenade_type);
short unit_get_current_grenade_type(long unit_index);
void unit_prepare_to_change_seats(long unit_index);
void unit_handle_deleted_object(long unit_index, long deleted_object_index);
void unit_handle_region_destroyed(long unit_index, short region_index, unsigned long region_damage_flags);
void unit_cause_player_melee_damage(long unit_index);
void unit_set_mouth_aperture(long unit_index, real aperture);
short unit_inventory_get_must_be_readied_weapon(long unit_index);
boolean unit_has_weapon_with_flag(long unit_index, long flag);
void unit_start_running_blindly(long unit_index);
void unit_stop_running_blindly(long unit_index);
void unit_get_camera_position(long unit_index, real_point3d *camera_position);
void unit_control(long unit_index, struct unit_control_data *control_data);
boolean unit_controllable(long unit_index);
void unit_set_controllable(long unit_index, boolean controllable);
void unit_set_possessed(long unit_index, boolean possessed);
void unit_set_actively_controlled(long unit_index, boolean actively_controlled);
void unit_get_head_position(long unit_index, real_point3d *head_position);
long unit_inventory_get_weapon(long unit_index, short inventory_index);
void unit_handle_weapon_state_change(long unit_index, short new_weapon_state);
void unit_unzoom(long unit_index);
void unit_create_reflexive_damage(long unit_index, long damage_effect_index);
void unit_adjust_projectile_ray(long unit_index, real_point3d *origin, real_vector3d *forward, real *inherited_velocity, boolean offset_origin, boolean offset_aim);
void units_initialize(void);
void units_initialize_for_new_map(void);
void units_dispose_from_old_map(void);
void units_dispose(void);
void units_update(void);
void unit_export_function_values(long unit_index);
void unit_preprocess_node_orientations(long object_index, real_orientation *node_orientations);
boolean unit_get_seat_entrance_point(long unit_index, long parent_unit_index, short seat_index, real_point3d *entrance_point, real_point3d *seat_point, real_point3d *hint_point);
boolean unit_get_melee_range_and_ticks(long unit_index, boolean airborne, short *start_tick_count, real *start_range, short *end_tick_count, real *end_range);
short unit_get_animation_frames_remaining(long unit_index, short *animation_state);
void unit_postprocess_node_matrices(long object_index, real_matrix4x3 *node_matrices);
short unit_animation_update_navigators(long unit_index);
void unit_impulse(long unit_index, real_point3d const *origin, real_vector3d const *velocity, real mass);
void unit_damage_aftermath(long unit_index, struct damage_data *damage_data, unsigned long being_damaged_flags, real shield_damage, real body_damage, real body_damage_multiplier, short body_part);
short unit_test_spawning(long unit_index);
void unit_destroy(long unit_index);
void unit_died(long unit_index, boolean feigned);
void unit_get_center_of_mass(long unit_index, real_point3d *center_of_mass);
boolean unit_clip_to_aiming_bounds(long unit_index, real_vector3d *vector, boolean use_aiming_screen);
boolean unit_ai_melee_attack_begin(long unit_index, boolean continuous, real_vector2d const *alignment_vector);
boolean unit_leap_begin(long unit_index, real_vector2d const *alignment_vector);
void unit_scripting_enter_vehicle(long unit_index, long parent_unit_index, char const *seat_name);
void unit_scripting_suspended(long unit_index, boolean suspend);
void unit_scripting_can_blink(long unit_index, boolean can_blink);
short vehicle_scripting_find_available_seats(long unit_index, char const *seat_substring_name, short seat_desire_type, short *seat_indices, short seat_max_indices);
short vehicle_scripting_load_magic(long unit_index, char const *seat_substring_name, long object_list_index);
void unit_scripting_open(long unit_index);
void unit_scripting_close(long unit_index);
void unit_exit_seat_end(long unit_index);
short vehicle_scripting_unload(long unit_index, char const *seat_substring_name);
void unit_scripting_doesnt_drop_items(long object_list_index);
boolean unit_scripting_vehicle_test_seat_list(long unit_index, char const *seat_name, long object_list_index);
boolean unit_scripting_vehicle_test_seat(long unit_index, char const *seat_name, long child_index);
void unit_scripting_exit_vehicle(long unit_index);
long unit_scripting_unit_riders(long unit_index);
long unit_scripting_unit_driver(long unit_index);
long unit_scripting_unit_gunner(long unit_index);
void unit_shield_sapping_update(long unit_index);
boolean unit_overcharged(long unit_index);
void units_set_desired_flashlight_state(long object_list_index, boolean state);
void unit_set_desired_flashlight_state(long unit_index, boolean state);
boolean unit_get_current_flashlight_state(long unit_index);
short unit_get_weapon_count(long unit_index);
boolean unit_approve_weapon_pickup(long unit_index, long new_weapon_index);
boolean unit_approve_weapon_swap(long unit_index, long new_weapon_index);
void scripting_magic_melee_attack(void);
void scripting_set_magic_base_seat(char const *string);
void unit_scripting_set_seat(long unit_index, char const *string);
void unit_drop_item(long unit_index, long item_index);
void unit_cause_melee_damage(long unit_index, long target_object_index, short target_node_index, short target_region_index, short target_material_index, real_vector3d const *target_object_normal);
void unit_impact_melee_damage(long unit_index, long impact_object_index, short impact_node_index, short impact_region_index, short impact_material_index, real_point3d const *impact_point, real_vector3d const *impact_normal, struct location const *impact_location);
void unit_set_enterable_by_player(long unit_index, boolean enterable_by_player);
void unit_set_emotion(long unit_index, short emotion_index);
void unit_aim_without_turning(long unit_index, boolean aim_without_turning);
short unit_get_custom_animation_time(long unit_index);
boolean unit_custom_animation_at_frame(long unit_index, long animation_graph_index, char const *animation_name, boolean interpolate, short frame_index);
boolean unit_has_weapon(long unit_index, long weapon_index);
void unit_flame_to_death(long unit_index);
boolean unit_flying_through_air(long unit_index);

boolean unit_start_animation_impulse(long unit_index, short impulse, real_vector2d const *alignment_vector);

boolean unit_test_animation_impulse(long unit_index, short impulse);

#endif // __UNITS_H__
