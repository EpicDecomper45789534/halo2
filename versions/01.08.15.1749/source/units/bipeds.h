#ifndef __BIPEDS_H__
#define __BIPEDS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_scenario_definitions.h"
#include "units/units.h"
#include "units/unit_definitions.h"

/* ---------- constants */

/* _biped_datum.flags */
enum
{
	_biped_airborne_bit = 0,
	_biped_slipping_bit,
	_biped_absolute_movement_bit,
	_biped_no_collision_bit,
	_biped_movement_passes_through_bipeds_bit,
	_biped_limp_body_physics_active_bit,
	NUMBER_OF_BIPED_FLAGS
};

/* _biped_definition.flags */
enum
{
	_biped_definition_turns_without_animation_bit = 0,
	_biped_definition_uses_player_physics_bit,
	_biped_definition_flying_bit,
	_biped_definition_physics_pill_centered_at_origin_bit,
	_biped_definition_spherical_bit,
	_biped_definition_passes_through_other_bipeds_bit,
	_biped_definition_can_climb_any_surface_bit,
	_biped_definition_immune_to_falling_damage_bit,
	_biped_definition_rotate_while_airborne_bit,
	_biped_definition_limp_body_physics_bit,
	_biped_definition_has_no_dying_airborne_bit,
	_biped_definition_random_speed_increase_bit,
	_biped_definition_uses_old_ntsc_player_physics_bit,
	NUMBER_OF_BIPED_DEFINITION_FLAGS
};

#define BIPED_DEFINITION_TAG 'bipd'

/* _biped_datum.state */
enum
{
	_biped_state_idle = 0,
	_biped_state_moving,
	_biped_state_unknown
};

enum
{
	_biped_function_none = 0,
	_biped_function_flying_speed
};

enum
{
	_biped_landing_soft = 0,
	_biped_landing_hard
};

/* ---------- types */

struct biped_contact_point
{
	long unused[8];
	char marker_name[32];
};

struct _biped_definition
{
	real moving_turning_speed;
	unsigned long flags;
	real stationary_turning_threshold;
	real turning_unused[4];
	short function_modes[4];
	struct tag_reference melee_damage;
	real flying_bank_amount;
	real flying_bank_apply_time;
	real flying_bank_decay_time;
	real flying_pitch_amount;
	real flying_velocity;
	real flying_sidestep_velocity;
	real flying_acceleration;
	real flying_deceleration;
	real flying_angular_velocity;
	real flying_angular_acceleration;
	real flying_crouch_velocity_modifier;
	real flying_unused[2];
	real maximum_slope_angle;
	real downhill_falloff_angle;
	real downhill_cutoff_angle;
	real downhill_velocity_scale;
	real uphill_falloff_angle;
	real uphill_cutoff_angle;
	real uphill_velocity_scale;
	real velocity_unused[6];
	struct tag_reference material_effects;
	real more_unused[6];
	real jump_velocity;
	real jumping_unused[7];
	real maximum_soft_landing_time;
	real maximum_hard_landing_time;
	real minimum_soft_landing_velocity;
	real minimum_hard_landing_velocity;
	real maximum_hard_landing_velocity;
	real death_hard_landing_velocity;
	real landing_unused[5];
	real standing_camera_height;
	real crouching_camera_height;
	real crouch_transition_time;
	real camera_unused[6];
	real collision_height_standing;
	real collision_height_crouching;
	real collision_radius;
	real collision_unused[10];
	real autoaim_width;
	real unused[27];
	real runtime_cosine_stationary_turning_threshold;
	real runtime_crouch_transition_velocity;
	real runtime_minimum_normal_k;
	real runtime_downhill_k0;
	real runtime_downhill_k1;
	real runtime_uphill_k0;
	real runtime_uphill_k1;
	short runtime_pelvis_node_index;
	short runtime_head_node_index;
	struct tag_block contact_points;
};

struct biped_definition
{
	struct _object_definition object;
	struct _unit_definition unit;
	struct _biped_definition biped;
};

struct _biped_datum
{
	unsigned long flags;
	char landing_recovery_counter;
	char landing_recovery_time;
	char state;
	char elevator_ticks;
	long elevator_object_index;
	long support_surface_index;
	long pathfinding_surface_index;
	real_point3d pathfinding_point;
	long last_pathfinding_attempt_time;
	long last_pathfinding_surface_index;
	long impact_target_object_index;
	long last_falling_communication_time;
	long bump_object_index;
	char bump_ticks;
	char airborne_ticks;
	char slipping_ticks;
	char stop_ticks;
	char jump_recovery_timer;
	char player_melee_ticks;
	char player_melee_attack_tick;
	short landing;
	real crouch;
	real bank;
	real_plane3d ground_plane;
	byte limp_body_current_relaxation_iterations;
	byte limp_body_max_relaxation_iterations;
};

struct scenario_biped_datum
{
	struct scenario_object_datum object;
	struct scenario_object_permutation permutation;
	struct scenario_unit_datum unit;
	long unused[8];
};

struct biped_datum
{
	long definition_index;
	struct _object_datum object;
	struct _unit_datum unit;
	struct _biped_datum biped;
};

/* ---------- macros */

#define biped_get(index) ((struct biped_datum *)object_get_and_verify_type(index, _object_mask_biped))
#define biped_try_and_get(index) ((struct biped_datum *)object_try_and_get_and_verify_type(index, _object_mask_biped))

#define biped_definition_get(index) ((struct biped_definition *)tag_get(BIPED_DEFINITION_TAG, index))

/* ---------- prototypes */

void bipeds_initialize(void);
void bipeds_initialize_for_new_map(void);
void bipeds_dispose_from_old_map(void);
void bipeds_dispose(void);
void biped_place(long biped_index, struct scenario_biped_datum *scenario_biped);
void biped_delete(long biped_index);
void biped_reset(long biped_index);
void biped_disconnect_from_structure_bsp(long biped_index);
void biped_stop_melee_attack(long biped_index);
void biped_start_limp_body_physics(long biped_index);
void biped_stop_limp_body_physics(long biped_index);
void biped_adjust_placement(long biped_index, struct object_placement_data *data);
void biped_export_function_values(long biped_index);
void biped_get_sight_position(long biped_index, short estimate_mode, real_point3d const *estimated_body_position, real_vector3d *desired_facing, real_vector3d const *desired_gun_offset, real_point3d *sight_position);
void biped_get_autoaim_pill(long biped_index, real_point3d *base, real_vector3d *height, real *width);
boolean biped_fix_position(long biped_index, long line_of_sight_object_index, real_point3d const *new_position, real_point3d *final_position, real maximum_radius_fudge_factor, boolean fix_below_new_position, boolean dont_teleport, boolean use_radius_as_multiplier);
void biped_render_debug(long biped_index);
void biped_exit_seat_end(long biped_index, long old_vehicle_index);
void biped_build_flying_axes(real_vector3d const *forward_vector, real_vector3d *left_vector, real_vector3d *up_vector);
boolean biped_new(long biped_index);
void biped_preprocess_node_orientations(long biped_index, real_orientation *node_orientations);
void biped_accelerate(long biped_index, real_vector3d *acceleration);
boolean biped_update(long biped_index);
boolean biped_flying_through_air(long biped_index);
long biped_approximate_surface_index(long biped_index, real_point3d *surface_point);
long biped_find_pathfinding_surface_index(long biped_index, real_point3d *pathfinding_point);
void biped_get_physics_pill(long biped_index, real_point3d *base, real *height, real *width);

#endif // __BIPEDS_H__
