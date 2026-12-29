#ifndef __DAMAGE_EFFECT_DEFINITIONS_H__
#define __DAMAGE_EFFECT_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DAMAGE_EFFECT_DEFINITION_TAG 'jpt!'

/* damage_definition.flags */
enum
{
	_damage_does_not_hurt_owner_bit = 0,
	_damage_can_cause_headshots_bit,
	_damage_pings_resistant_units_bit,
	_damage_does_not_hurt_friends_bit,
	_damage_does_not_ping_units_bit,
	_damage_detonates_explosives_bit,
	_damage_only_hurts_shields_bit,
	_damage_causes_flaming_death_bit,
	_damage_draw_indicators_down_bit,
	_damage_skips_shields_bit,
	_damage_does_not_hurt_infection_forms_bit,
	_damage_can_cause_multiplayer_headshots_bit,
	_damage_infection_form_pop_bit,
	NUMBER_OF_DAMAGE_DEFINITION_FLAGS
};

enum
{
	_damage_side_effect_none = 0,
	_damage_side_effect_harmless,
	_damage_side_effect_lethal_to_the_unsuspecting,
	_damage_side_effect_emp,
	NUMBER_OF_DAMAGE_SIDE_EFFECTS
};

enum
{
	_damage_category_none = 0,
	_damage_category_falling,
	_damage_category_bullet,
	_damage_category_grenade,
	_damage_category_highexplosive,
	_damage_category_sniper,
	_damage_category_melee,
	_damage_category_flame,
	_damage_category_mountedweapon,
	_damage_category_vehicle,
	_damage_category_plasma,
	_damage_category_needle,
	NUMBER_OF_DAMAGE_CATEGORIES
};

enum
{
	NUMBER_OF_DAMAGE_MATERIAL_MODIFIERS = 40
};

/* ---------- macros */

#define damage_effect_definition_get(index) ((struct damage_effect_definition *)tag_get(DAMAGE_EFFECT_DEFINITION_TAG, index))

/* ---------- types */

struct damage_definition
{
	short side_effect;
	short category;
	unsigned long flags;
	real area_of_effect_core_radius;
	real damage_minimum;
	real damage_lower_bound;
	real damage_upper_bound;
	real vehicle_passthrough_penalty;
	real active_camouflage_damage;
	real stun;
	real maximum_stun;
	real stun_time;
	unsigned long stun_unused[1];
	real instantaneous_acceleration;
	real instantaneous_acceleration_zero_scale_factor;
	unsigned long instantaneous_acceleration_unused[1];
	real material_modifiers[NUMBER_OF_DAMAGE_MATERIAL_MODIFIERS];
};

struct screen_flash_definition
{
	short type;
	short priority;
	unsigned long unused1[3];
	real duration;
	short fade_function;
	word pad;
	unsigned long unused2[2];
	real max_intensity;
	real zero_scale_factor;
	real_argb_color screen_flash_color;
};

struct vibrate_frequency_definition
{
	real frequency;
	real duration;
	short fade_function;
	word pad;
	unsigned long unused[2];
};

struct vibrate_definition
{
	struct vibrate_frequency_definition vibrate_frequencies[2];
	real zero_scale_factor;
	unsigned long unused[4];
};

struct camera_impulse_definition
{
	real temporary_duration;
	short temporary_transition;
	word pad;
	real temporary_rotation;
	real temporary_translation;
	real temporary_jitter_lower_bound;
	real temporary_jitter_upper_bound;
	real temporary_zero_scale_factor;
	unsigned long temporary_unused[1];
	real permanent_angle;
	real permanent_zero_scale_factor;
	unsigned long permanent_unused[3];
};

struct camera_shake_definition
{
	real duration;
	short falloff_transition_function;
	word pad0;
	real random_translation_magnitude;
	real random_rotation_magnitude;
	long unused_motion_scales[3];
	short periodic_function;
	word pad1;
	real periodic_period;
	real periodic_weight;
	real zero_scale_factor;
	long unused[7];
};

struct damage_breaking_effect_definition
{
	real forward_velocity;
	real forward_radius;
	real forward_exponent;
	long forward_unused[3];
	real outward_velocity;
	real outward_radius;
	real outward_exponent;
	long outward_unused[3];
};

struct damage_effect_definition
{
	real falloff_radius;
	real cutoff_radius;
	real cutoff_scale;
	unsigned long flags;
	unsigned long area_of_effect_unused[5];
	struct screen_flash_definition screen_flash;
	struct vibrate_definition vibrate;
	struct camera_impulse_definition camera_impulse;
	struct camera_shake_definition camera_shake;
	struct tag_reference sound;
	unsigned long unused1[28];
	struct damage_breaking_effect_definition breaking_effect;
	struct damage_definition damage;
};

#endif
