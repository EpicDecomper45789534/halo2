#ifndef __EFFECT_DEFINITIONS_H__
#define __EFFECT_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define EFFECT_DEFINITION_TAG 'effe'

/* ---------- types */

struct effect_definition
{
	unsigned long flags;
	short loop_start_index;
	short loop_stop_index;
	real runtime_danger_radius;
	real unused[7];
	struct tag_block locations;
	struct tag_block events;
};

struct effect_location_definition
{
	char marker_name[32];
};

struct effect_event_definition
{
	unsigned long flags;
	real skip_fraction;
	real delay_lower_bound;
	real delay_upper_bound;
	real duration_lower_bound;
	real duration_upper_bound;
	real unused[5];
	struct tag_block parts;
	struct tag_block particles;
};

struct effect_part_definition
{
	short environment;
	short disposition;
	short location_index;
	unsigned short flags;
	long unused0[3];
	unsigned long runtime_tag_reference_base_class_tag;
	struct tag_reference reference;
	long unused1[6];
	real velocity_lower_bound;
	real velocity_upper_bound;
	real velocity_cone_angle;
	real angular_velocity_lower_bound;
	real angular_velocity_upper_bound;
	real radius_modifier_lower_bound;
	real radius_modifier_upper_bound;
	long unused2[1];
	unsigned long a_scales;
	unsigned long b_scales;
};

struct effect_particles_definition
{
	short environment;
	short disposition;
	short camera_mode;
	unsigned short pad;
	short location_index;
	unsigned short pad2;
	real_euler_angles2d direction;
	real_vector3d offset;
	real_vector3d runtime_direction;
	long unused1[10];
	struct tag_reference particle;
	unsigned long flags;
	short distribution_function;
	short pad3;
	short count_lower_bound;
	short count_upper_bound;
	real distribution_radius_lower_bound;
	real distribution_radius_upper_bound;
	long unused2[3];
	real velocity_lower_bound;
	real velocity_upper_bound;
	real velocity_cone_angle;
	real angular_velocity_lower_bound;
	real angular_velocity_upper_bound;
	long unused3[2];
	real radius_lower_bound;
	real radius_upper_bound;
	long unused4[2];
	real_argb_color tint_lower_bound;
	real_argb_color tint_upper_bound;
	long unused5[4];
	unsigned long a_scales;
	unsigned long b_scales;
};

#endif
