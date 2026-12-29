#ifndef __PROJECTILE_DEFINITIONS_H__
#define __PROJECTILE_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define PROJECTILE_DEFINITION_TAG 'proj'

/* _projectile_definition.flags */
enum
{
	_projectile_oriented_along_velocity_bit = 0,
	_projectile_aim_ballistic_bit,
	_projectile_detonation_max_time_if_attached_bit,
	_projectile_super_combining_explosion_bit,
	_projectile_combine_initial_velocity_with_parent_velocity_bit,
	_projectile_random_detonation_time_when_attached_bit,
	_projectile_minimum_unattached_detonation_time,
	NUMBER_OF_PROJECTILE_DEFINITION_FLAGS
};

/* _projectile_definition.detonation_timer_mode */
enum
{
	_detonation_timer_normal = 0,
	_detonation_timer_once_bounced,
	_detonation_timer_when_at_rest,
	NUMBER_OF_DETONATION_TIMER_MODES
};

/* _projectile_definition.function_modes */
enum
{
	_projectile_function_none = 0,
	_projectile_function_range_remaining,
	_projectile_function_time_remaining,
	_projectile_function_tracer,
	NUMBER_OF_PROJECTILE_FUNCTION_MODES
};

/* projectile_material_response_definition.default_response and .possible_response */
enum
{
	_projectile_response_disappear = 0,
	_projectile_response_detonate,
	_projectile_response_reflect,
	_projectile_response_penetrate,
	_projectile_response_attach,
	NUMBER_OF_PROJECTILE_MATERIAL_RESPONSES
};

/* projectile_material_response_definition.possible_response_flags */
enum
{
	_projectile_possible_response_only_against_units_bit = 0,
	NUMBER_OF_PROJECTILE_POSSIBLE_RESPONSE_FLAGS
};

/* projectile_material_response_definition.scale_effects_by */
enum
{
	_projectile_material_response_scale_effects_by_damage = 0,
	_projectile_material_response_scale_effects_by_angle,
	NUMBER_OF_PROJECTILE_MATERIAL_RESPONSE_SCALE_MODES
};

/* ---------- types */

struct _projectile_definition
{
	unsigned long flags;
	short detonation_timer_mode;
	short impact_noise;
	short function_modes[4];
	struct tag_reference super_detonation_effect;
	real danger_perception_radius;
	real collision_radius;
	real arming_time;
	real danger_radius;
	struct tag_reference detonation_effect;
	real detonation_minimum_time;
	real detonation_maximum_time;
	real detonation_minimum_velocity;
	real detonation_maximum_range;
	real air_gravity_scale;
	real air_minimum_damage_distance;
	real air_maximum_damage_distance;
	real water_gravity_scale;
	real water_minimum_damage_distance;
	real water_maximum_damage_distance;
	real initial_velocity;
	real final_velocity;
	real guided_angular_velocity;
	short detonation_noise;
	word unused1;
	struct tag_reference detonation_timer_started;
	struct tag_reference flyby_sound;
	struct tag_reference detonation_damage;
	struct tag_reference impact_damage;
	long unused2[3];
	struct tag_block material_responses;          /* projectile_material_response_definition */
};

struct projectile_material_response_definition
{
	word flags;
	short default_response;
	struct tag_reference default_effect;
	long unused0[4];
	short possible_response;
	word possible_response_flags;
	real possible_response_skip_fraction;
	real possible_response_minimum_angle;
	real possible_response_maximum_angle;
	real possible_response_minimum_velocity;
	real possible_response_maximum_velocity;
	struct tag_reference possible_response_effect;
	long unused1[4];
	short scale_effects_by;
	word pad;
	real angle_noise;
	real velocity_noise;
	struct tag_reference detonation_effect;
	long unused2[6];
	real penetration_initial_friction;
	real penetration_maximum_distance;
	real reflection_parallel_friction;
	real reflection_perpendicular_friction;
};

struct projectile_definition
{
	struct _object_definition object;
	struct _projectile_definition projectile;
};

/* ---------- globals */

extern struct projectile_material_response_definition default_projectile_material_response;

/* ---------- macros */

#define projectile_definition_get(index) ((struct projectile_definition *)tag_get(PROJECTILE_DEFINITION_TAG, index))

#endif
