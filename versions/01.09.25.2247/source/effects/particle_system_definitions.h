#ifndef __PARTICLE_SYSTEM_DEFINITIONS_H__
#define __PARTICLE_SYSTEM_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define PARTICLE_SYSTEM_DEFINITION_TAG 'pctl'

/* ---------- types */

struct particle_system_type_particle_state_interpolated_variables
{
	real radius;
};

struct particle_system_type_particle_state_interpolated_randomized_variables
{
	real scale;
	real animation_rate;
	real rotation_rate;
	real_argb_color color;
};

struct particle_system_type_state_interpolated_variables
{
	struct particle_system_type_particle_state_interpolated_randomized_variables particle_state_randomized_multipliers;
	struct particle_system_type_particle_state_interpolated_variables particle_state_multipliers;
	real minimum_particle_count;
	real particle_creation_rate;
};

/* particle_system_type.flags */
enum
{
	_particle_system_type_loop_type_states_bit = 0,
	_particle_system_type_ping_pong_type_states_bit,
	_particle_system_type_loop_particle_states_bit,
	_particle_system_type_ping_pong_particle_states_bit,
	_particle_system_type_dies_in_water_bit,
	_particle_system_type_dies_in_air_bit,
	_particle_system_type_dies_on_ground_bit,
	_particle_system_type_rotational_sprites_animate_sideways_bit,
	_particle_system_type_disabled_bit,
	_particle_system_type_tint_by_effect_color_bit,
	_particle_system_type_initial_count_scales_bit,
	_particle_system_type_minimum_count_scales_bit,
	_particle_system_type_creation_rate_scales_bit,
	_particle_system_type_scale_scales_bit,
	_particle_system_type_animation_rate_scales_bit,
	_particle_system_type_rotation_rate_scales_bit
};

struct particle_system_definition
{
	unsigned long flags;
	long unused[13];
	struct tag_reference system_update_point_physics;
	short system_update_physics;
	unsigned short pad;
	unsigned long system_physics_flags;
	struct tag_block physics_constants;
	struct tag_block types;
};

struct particle_system_type
{
	char name[32];
	unsigned long flags;
	short initial_particle_count;
	unsigned short pad;
	short complex_sprite_render_mode;
	short sprite_render_mode;
	struct particle_system_type_particle_state_interpolated_variables variables;
	long unused[9];
	short initial_particle_creation_physics;
	unsigned short pad2;
	unsigned long physics_flags;
	struct tag_block physics_constants;
	struct tag_block type_states;
	struct tag_block particle_states;
};

struct particle_system_type_state
{
	char name[32];
	real duration_lower_bound;
	real duration_upper_bound;
	real transition_time_lower_bound;
	real transition_time_upper_bound;
	unsigned long flags;
	struct particle_system_type_state_interpolated_variables variables;
	long unused[21];
	short particle_creation_physics;
	short particle_update_physics;
	struct tag_block physics_constants;
};

struct particle_system_type_particle_state
{
	char name[32];
	real duration_lower_bound;
	real duration_upper_bound;
	real transition_time_lower_bound;
	real transition_time_upper_bound;
	struct tag_reference bitmaps;
	short sequence_index;
	unsigned short pad;
	long unused0[1];
	real scale_lower_bound;
	real scale_upper_bound;
	real animation_rate_lower_bound;
	real animation_rate_upper_bound;
	real rotation_rate_lower_bound;
	real rotation_rate_upper_bound;
	real_argb_color color_lower_bound;
	real_argb_color color_upper_bound;
	struct particle_system_type_particle_state_interpolated_variables variables;
	struct tag_reference point_physics;
	long unused1[9];
	byte shader[0xB4];
	struct tag_block physics_constants;
};

#endif
