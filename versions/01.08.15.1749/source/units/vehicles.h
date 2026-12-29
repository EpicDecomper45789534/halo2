#ifndef __VEHICLES_H__
#define __VEHICLES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_scenario_definitions.h"
#include "physics/physics_variables.h"
#include "units/units.h"
#include "units/unit_definitions.h"

/* ---------- constants */

#define VEHICLE_DEFINITION_TAG 'vehi'

enum
{
	_vehicle_type_human_tank = 0,
	_vehicle_type_human_jeep,
	_vehicle_type_human_boat,
	_vehicle_type_human_plane,
	_vehicle_type_alien_scout,
	_vehicle_type_alien_fighter,
	_vehicle_type_turret,
	NUMBER_OF_VEHICLE_TYPES
};

/* _vehicle_definition.flags */
enum
{
	_vehicle_speed_wakes_physics_bit = 0,
	_vehicle_turn_wakes_physics_bit,
	_vehicle_driver_power_wakes_physics_bit,
	_vehicle_gunner_power_wakes_physics_bit,
	_vehicle_control_opposite_speed_sets_brake_bit,
	_vehicle_slide_wakes_physics_bit,
	_vehicle_kills_riders_at_terminal_velocity_bit,
	_vehicle_causes_collision_damage_bit,
	_vehicle_ai_weapon_cannot_rotate_bit,
	NUMBER_OF_VEHICLE_DEFINITION_FLAGS
};

/* _vehicle_definition.function_modes */
enum
{
	_vehicle_function_none = 0,
	_vehicle_function_speed_absolute,
	_vehicle_function_speed_forward,
	_vehicle_function_speed_backward,
	_vehicle_function_slide_absolute,
	_vehicle_function_slide_left,
	_vehicle_function_slide_right,
	_vehicle_function_speed_slide_maximum,
	_vehicle_function_turn_absolute,
	_vehicle_function_turn_left,
	_vehicle_function_turn_right,
	_vehicle_function_crouch,
	_vehicle_function_jump,
	_vehicle_function_unused,
	_vehicle_function_velocity_air,
	_vehicle_function_velocity_water,
	_vehicle_function_velocity_ground,
	_vehicle_function_velocity_forward,
	_vehicle_function_velocity_left,
	_vehicle_function_velocity_up,
	_vehicle_function_left_tread_position,
	_vehicle_function_right_tread_position,
	_vehicle_function_left_tread_velocity,
	_vehicle_function_right_tread_velocity,
	_vehicle_function_front_left_tire_position,
	_vehicle_function_front_right_tire_position,
	_vehicle_function_back_left_tire_position,
	_vehicle_function_back_right_tire_position,
	_vehicle_function_front_left_tire_velocity,
	_vehicle_function_front_right_tire_velocity,
	_vehicle_function_back_left_tire_velocity,
	_vehicle_function_back_right_tire_velocity,
	_vehicle_function_wingtip_contrail,
	_vehicle_function_hover,
	_vehicle_function_thrust,
	_vehicle_function_engine_hack,
	_vehicle_function_wingtip_contrail_new,
	NUMBER_OF_VEHICLE_FUNCTIONS
};

/* _vehicle_datum.flags */
enum
{
	_vehicle_blurred_bit = 0,
	_vehicle_hovering_bit,
	_vehicle_control_crouch_bit,
	_vehicle_control_jump_bit,
	_vehicle_upending_bit,
	NUMBER_OF_VEHICLE_FLAGS
};

/* _vehicle_datum.upending_type */
enum
{
	_vehicle_not_upending = 0,
	_vehicle_upending_along_back,
	_vehicle_upending_along_forward,
	_vehicle_upending_along_left,
	_vehicle_upending_along_right
};

enum
{
	_vehicle_mask_flying = FLAG(_vehicle_type_human_plane) | FLAG(_vehicle_type_alien_fighter)
};

/* ---------- types */

struct _vehicle_definition
{
	unsigned long flags;
	short type;
	word pad;
	real maximum_forward_speed;
	real maximum_reverse_speed;
	real speed_acceleration;
	real speed_deceleration;
	struct physics_variable_position turn;
	real wheel_circumference;
	real turn_rate;
	real blur_speed;
	short function_modes[4];
	real unused0[3];
	struct physics_variable_speed slide;
	real flipping_angular_velocity_min;
	real flipping_angular_velocity_max;
	real unused1[6];
	real fixed_gun_yaw;
	real fixed_gun_pitch;
	real unused2[6];
	real ai_sideslip_distance;
	real ai_destination_radius;
	real ai_avoidance_distance;
	real ai_pathfinding_radius;
	real ai_charge_repeat_time;
	real ai_strafing_stop_range;
	real ai_oversteer_angle_lower_bound;
	real ai_oversteer_angle_upper_bound;
	real ai_steering_max_angle;
	real ai_steering_max_throttle;
	real ai_movement_max_time;
	real ai_unused;
	struct tag_reference suspension_sound;
	struct tag_reference crash_sound;
	struct tag_reference material_effects;
	struct tag_reference effect;
};

struct vehicle_definition
{
	struct _object_definition object;
	struct _unit_definition unit;
	struct _vehicle_definition vehicle;
};

struct _vehicle_datum
{
	word flags;
	short stop_time;
	byte airborne_ticks;
	byte upending_type;
	byte upending_ticks;
	byte on_ground_ticks;
	real speed;
	real slide;
	real turn;
	real wheel;
	real left_tread;
	real right_tread;
	real hover;
	real thrust;
	byte suspension[8];
	real_point3d hover_position;
	real_vector3d collision_force;
	real_vector3d collision_torque;
	unsigned long stuck_mass_point_flags;
};

struct vehicle_datum
{
	long definition_index;
	struct _object_datum object;
	struct _unit_datum unit;
	struct _vehicle_datum vehicle;
};

struct scenario_vehicle_datum
{
	struct scenario_object_datum object;
	struct scenario_object_permutation permutation;
	struct scenario_unit_datum unit;
	byte multiplayer_team_index;
	byte unused_byte;
	word multiplayer_spawn_flags;
	long unused[7];
};

/* ---------- macros */

#define vehicle_get(index) ((struct vehicle_datum *)object_get_and_verify_type(index, _object_mask_vehicle))
#define vehicle_try_and_get(index) ((struct vehicle_datum *)object_try_and_get_and_verify_type(index, _object_mask_vehicle))

#define vehicle_definition_get(index) ((struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, index))

/* ---------- prototypes */

void vehicles_initialize(void);
void vehicles_initialize_for_new_map(void);
void vehicles_dispose_from_old_map(void);
void vehicles_dispose(void);
void vehicle_place(long vehicle_index, struct scenario_vehicle_datum *scenario_vehicle);
void vehicle_reset(long vehicle_index);
boolean vehicle_new(long vehicle_index);
void vehicle_delete(long vehicle_index);
boolean vehicle_update(long vehicle_index);
void vehicle_preprocess_node_orientations(long vehicle_index, real_orientation *node_orientations);
boolean vehicle_causes_collision_damage(long vehicle_index);
boolean vehicle_build_update(long vehicle_index, void *buffer, short *offset, short size);
boolean vehicle_parse_update(long vehicle_index, void *buffer, short *offset, short size);
void vehicle_accelerate(long vehicle_index, real_vector3d const *acceleration);
void vehicle_hover(long vehicle_index, boolean hover);
void vehicle_render_debug(long vehicle_index);
long vehicle_find_pathfinding_surface_index(long vehicle_index, real_point3d *pathfinding_point);
long vehicle_is_flipped(long vehicle_index);
void vehicle_export_function_values(long vehicle_index);
boolean vehicle_stuck(long vehicle_index, real_vector3d *approximate_direction);

boolean biped_flying_through_air(long biped_index);
boolean vehicle_moving_near_any_player(void);

#endif
