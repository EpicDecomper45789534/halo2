#ifndef __UNIT_CONTROL_H__
#define __UNIT_CONTROL_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_unit_control_crouch_modifier_bit = 0,
	_unit_control_jump_bit,
	_unit_control_user_animation1_bit,
	_unit_control_user_animation2_bit,
	_unit_control_integrated_light_bit,
	_unit_control_exact_facing_bit,
	_unit_control_action_bit,
	_unit_control_use_equipment_bit,
	_unit_control_look_dont_turn_bit,
	_unit_control_force_alert_bit,
	_unit_control_weapon_reload_bit,
	_unit_control_weapon_primary_trigger_bit,
	_unit_control_weapon_secondary_trigger_bit,
	_unit_control_throw_grenade_bit,
	_unit_control_swap_weapons_bit,
	NUMBER_OF_UNIT_CONTROL_FLAGS,

	UNIT_CONTROL_DRIVER_MASK = 0x003F,
	UNIT_CONTROL_GUNNER_MASK = 0x7C00
};

enum
{
	_unit_aiming_speed_alert = 0,
	_unit_aiming_speed_casual,
	NUMBER_OF_UNIT_AIMING_SPEEDS
};

enum
{
	_unit_animation_state_asleep = 0,
	_unit_animation_state_alert,
	_unit_animation_state_suspicious,
	_unit_animation_state_in_combat,
	_unit_animation_state_wary,
	_unit_animation_state_flee,
	_unit_animation_state_flaming,
	NUMBER_OF_UNIT_ANIMATION_STATES
};

/* ---------- types */

struct unit_control_data
{
	char animation_state;
	char aiming_speed;
	word control_flags;
	short weapon_index;
	short grenade_index;
	short zoom_level;
	word pad;
	real_vector3d throttle;
	real primary_trigger;
	real_vector3d facing_vector;
	real_vector3d aiming_vector;
	real_vector3d looking_vector;
};

#endif // __UNIT_CONTROL_H__
