#ifndef __INPUT_ABSTRACTION_H__
#define __INPUT_ABSTRACTION_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_button_jump = 0,
	_button_switch_grenade,
	_button_action_reload,
	_button_switch_weapon,
	_button_melee_attack,
	_button_flashlight,
	_button_throw_grenade,
	_button_fire,
	_button_start,
	_button_back,
	_button_crouch,
	_button_scope_zoom,
	NUMBER_OF_CONTROL_BUTTONS
};

enum
{
	_joystick_preset_standard = 0,
	_joystick_preset_south_paw,
	_joystick_preset_legacy,
	_joystick_preset_legacy_south_paw,
	NUMBER_OF_JOYSTICK_PRESETS
};

/* ---------- types */

struct gamepad_input_preferences
{
	real yaw_rate;
	real pitch_rate;
	byte control_to_gamepad_button_mapping[NUMBER_OF_CONTROL_BUTTONS];
	short joystick_controls;
	boolean invert_look;
	boolean invert_aircraft_control;
};

struct game_input_state
{
	byte button_frames[NUMBER_OF_CONTROL_BUTTONS];
	real forward_movement;
	real strafe;
	real yaw;
	real pitch;
};

/* ---------- prototypes */

void input_abstraction_initialize(void);
void input_abstraction_dispose(void);
void input_abstraction_reset_controller_detection_timer(void);
void input_abstraction_update(void);
void input_abstraction_get_local_player_preferences(short local_player_index, struct gamepad_input_preferences *preferences);
void input_abstraction_update_local_player_preferences(short controller_index, struct gamepad_input_preferences const *preferences);
struct game_input_state const *input_abstraction_get_input_state(short local_player_index);
void input_abstraction_update_device_changes(unsigned long device_change_flags);

#endif
