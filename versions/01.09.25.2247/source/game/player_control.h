#ifndef __PLAYER_CONTROL_H__
#define __PLAYER_CONTROL_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_player_control_action_test_action_bit = 0,
	_player_control_action_test_jump_bit,
	_player_control_action_test_accept_bit,
	_player_control_action_test_back_bit,
	_player_control_action_test_primary_trigger_bit,
	_player_control_action_test_grenade_trigger_bit,
	_player_control_action_test_zoom_bit,
	_player_control_action_test_look_relative_up_bit,
	_player_control_action_test_look_relative_down_bit,
	_player_control_action_test_look_relative_left_bit,
	_player_control_action_test_look_relative_right_bit,
	_player_control_action_test_move_relative_forward_bit,
	_player_control_action_test_move_relative_backward_bit,
	_player_control_action_test_move_relative_left_bit,
	_player_control_action_test_move_relative_right_bit,
	NUMBER_OF_PLAYER_CONTROL_ACTION_TESTS
};

/* ---------- types */

struct unit_camera;

struct unit_camera_info
{
	long unit_index;
	short seat_index;
	struct unit_camera *unit_camera;
	real_point3d unit_origin;
};

struct player_action
{
	unsigned long control_flags;
	real_euler_angles2d desired_facing;
	real_vector2d throttle;
	real primary_trigger;
	short desired_weapon_index;
	short desired_grenade_index;
	short desired_zoom_level;
	short pad;
};

struct player_control
{
	long unit_index;
	unsigned long control_flags;
	unsigned short inhibited_button_bit_vector;
	unsigned short reset_button_when_released_bit_vector;
	real_euler_angles2d desired_angles;
	real_vector2d throttle;
	real primary_trigger;
	short desired_weapon_index;
	short desired_grenade_index;
	short desired_zoom_level;
	boolean use_autolevel;
	char autolevel_ticks;
	long target_object_index;
	real autoaim_level;
	real magnetism_level;
	real look_acceleration_time;
	real pitch_minimum;
	real pitch_maximum;
};

struct player_control_globals
{
	unsigned long action_test_flags;
	unsigned long testing_for_action_flags;
	unsigned long inhibit_button_flags;
	unsigned long control_flags;
	struct player_control players[4];
};

/* ---------- prototypes */

struct player_control *player_control_get(short local_player_index);
void player_control_initialize(void);
void player_control_dispose(void);
void player_control_initialize_for_new_map(void);
void player_control_dispose_from_old_map(void);
boolean scripted_player_control_set_camera_control(boolean enabled);
void player_control_inhibit_buttons(short local_player_index, unsigned short button_flags, boolean reset_when_released);
real evaluate_piecewise_linear_function(short count, real *function, real x);
long player_control_get_aiming_unit_index(short local_player_index);
long player_control_get_target_object_index(short local_player_index);
real player_control_get_field_of_view(short local_player_index);
void player_control_get_unit_camera_info(short local_player_index, struct unit_camera_info *camera_info);
long player_control_get_unit_index(short local_player_index);
long player_control_get_desired_weapon(short local_player_index, long unit_index);
real player_control_get_autoaim_level(short local_player_index);
short unit_get_local_player_index(long unit_index);
void players_unzoom_all(void);
void player_control_unzoom(long unit_index);
short player_control_get_zoom_level(short local_player_index);
void player_control_action_test_reset(void);
boolean player_control_action_test_accept(void);
boolean player_control_action_test_back(void);
boolean player_control_action_test_action(void);
boolean player_control_action_test_jump(void);
boolean player_control_action_test_primary_trigger(void);
boolean player_control_action_test_grenade_trigger(void);
boolean player_control_action_test_zoom(void);
boolean player_control_action_test_move_relative_all_directions(void);
boolean player_control_action_test_look_relative_all_directions(void);
boolean player_control_action_test_look_relative_left(void);
boolean player_control_action_test_look_relative_right(void);
boolean player_control_action_test_look_relative_up(void);
boolean player_control_action_test_look_relative_down(void);
void player_control_set_facing(short local_player_index, real_vector3d const *forward);
void player_control_new_unit(short local_player_index, long unit_index);
real_euler_angles2d *player_control_get_facing_angles(short local_player_index);
real_vector3d *player_control_get_facing_direction(short local_player_index, real_vector3d *forward);
void player_control_set_desired_weapon(long unit_index, short desired_weapon_index);
boolean player_control_update(real seconds_elapsed);
void player_control_permanent_impulse(short local_player_index, real_euler_angles2d const *delta);

extern real player_look_yaw_rate[];
extern real player_look_pitch_rate[];

#endif
