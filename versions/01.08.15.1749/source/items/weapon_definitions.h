#ifndef __WEAPON_DEFINITIONS_H__
#define __WEAPON_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/aim_assist.h"
#include "math/real_math_types.h"
#include "items/item_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define WEAPON_DEFINITION_TAG 'weap'

/* weapon_trigger_definition.flags */
enum
{
	_weapon_trigger_analog_rate_of_fire_bit = 9
};

/* _weapon_definition.flags */
enum
{
	_weapon_doesnt_count_toward_maximum_bit = 4,
	_weapon_aim_assists_only_when_zoomed_bit = 5,
	_weapon_does_not_depower_active_camo_bit = 13,
	_weapon_enables_unit_integrated_night_vision_bit = 14
};

/* ---------- types */

struct weapon_ammunition_object
{
	short rounds;
	short pad;
	long unused[2];
	struct tag_reference object;
};

struct weapon_magazine_definition
{
	unsigned long flags;
	short rounds_recharged_per_second;
	short rounds_total_initial;
	short rounds_total_maximum;
	short rounds_loaded_maximum;
	byte unknown_C[8];
	real reload_time;
	short rounds_reloaded;
	short pad;
	real chamber_time;
	byte unknown_20[24];
	struct tag_reference reloading_effect;
	struct tag_reference chambering_effect;
	byte unknown_58[12];
	struct tag_block ammunition_objects;                  /* weapon_ammunition_object */
};

struct trigger_firing_effect
{
	short shots_lower_bound;
	short shots_upper_bound;
	byte unknown_4[32];
	struct tag_reference effects[3];
	struct tag_reference damage_effects[3];
};

struct weapon_trigger_definition
{
	unsigned long flags;
	real initial_rate_of_fire;
	real final_rate_of_fire;
	real rate_of_fire_acceleration_time;
	real rate_of_fire_deceleration_time;
	real blurred_rate_of_fire;
	byte unknown_18[8];
	short magazine_index;
	short rounds_per_shot;
	short minimum_rounds_loaded_per_shot;
	short rounds_between_tracers;
	byte unknown_28[6];
	short firing_noise;
	byte unknown_30[24];
	real charging_time;
	real charged_time;
	short overcharged_action;
	word pad_52;
	real charged_illumination;
	real spew_time;
	struct tag_reference charging_effect;
	short projectile_distribution_function;
	short projectiles_per_shot;
	real projectile_distribution_angle;
	byte unknown_74[4];
	real projectile_error_inner_cone_angle;
	real projectile_error_angle_lower_bound;
	real projectile_error_angle_upper_bound;
	real_point3d first_person_weapon_offset;
	byte unknown_90[4];
	struct tag_reference projectile;
	real ejection_port_recovery_time;
	real illumination_recovery_time;
	byte unknown_AC[12];
	real heat_generated_per_round;
	real age_generated_per_round;
	byte unknown_C0[4];
	real overloading_time;
	byte unknown_C8[40];
	real runtime_illumination_recovery_time;
	real runtime_ejection_port_recovery_time;
	real runtime_rate_of_fire_acceleration_time;
	real runtime_rate_of_fire_deceleration_time;
	real runtime_error_acceleration_time;
	real runtime_error_deceleration_time;
	struct tag_block firing_effects;                      /* trigger_firing_effect */
};

struct weapon_interface_definition
{
	struct tag_reference first_person_model;
	struct tag_reference first_person_animations;
	long unused;
	struct tag_reference hud_interface;
};

struct _weapon_definition
{
	unsigned long flags;
	char label[32];
	short secondary_trigger_mode;
	short maximum_alternate_shots_loaded;
	short function_modes[4];
	real ready_time;
	struct tag_reference ready_effect;
	real heat_recovery_threshold;
	real heat_overheated_threshold;
	real heat_detonation_threshold;
	real overheated_explosion_fraction;
	real heat_loss_per_second;
	real heat_illumination;
	byte unknown_5C[16];
	struct tag_reference overheated_effect;
	struct tag_reference detonation_effect;
	struct tag_reference melee_attack_damage;
	struct tag_reference melee_attack_response;
	byte unknown_AC[8];
	struct tag_reference ai_firing_parameters;
	byte unknown_C4[14];
	short zoom_level_count;
	real zoom_magnification_minimum;
	real zoom_magnification_maximum;
	struct aim_assist_parameters aim_assist_parameters;
	short movement_penalty_mode;
	word pad_F6;
	real forward_movement_penalty;
	real sideways_movement_penalty;
	byte unknown_100[4];
	real ai_minimum_target_range;
	real ai_idle_look_time_modifier;
	byte unknown_10C[44];
	real age_heat_recovery_penalty;
	real age_rate_of_fire_penalty;
	real age_misfire_start;
	real age_misfire_chance;
	byte unknown_148[12];
	struct weapon_interface_definition interface_definition;
	struct tag_reference pickup_sound;
	struct tag_reference zoom_in_sound;
	struct tag_reference zoom_out_sound;
	byte unknown_1B8[12];
	real active_camo_ding;
	real active_camo_regrowth_rate;
	byte unknown_1CC[14];
	short weapon_type;
	struct tag_block predicted_resources;
	struct tag_block magazines;                           /* weapon_magazine_definition */
	struct tag_block triggers;                            /* weapon_trigger_definition */
};

struct weapon_definition
{
	struct _object_definition object;
	struct _item_definition item;
	struct _weapon_definition weapon;
};

/* ---------- prototypes */

real weapon_definition_get_damage_potential(long weapon_definition_index, real *rounds_per_second);

/* ---------- macros */

#define weapon_definition_get(index) ((struct weapon_definition *)tag_get(WEAPON_DEFINITION_TAG, index))

#endif
