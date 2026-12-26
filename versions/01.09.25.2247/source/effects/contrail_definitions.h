#ifndef __CONTRAIL_DEFINITIONS_H__
#define __CONTRAIL_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define CONTRAIL_DEFINITION_TAG 'cont'

/* ---------- types */

struct contrail_definition
{
	unsigned short flags;
	unsigned short scale_flags;
	real point_generation_rate;
	real point_velocity_lower_bound;
	real point_velocity_upper_bound;
	real point_velocity_cone_angle;
	real point_inherited_velocity_fraction;
	short render_type;
	unsigned short pad;
	real texture_repeats_u;
	real texture_repeats_v;
	real texture_animation_u;
	real texture_animation_v;
	real frames_per_second;
	struct tag_reference bitmap;
	short first_sequence_index;
	short sequence_count;
	long unused1[16];
	byte shader[0xB4];
	struct tag_block states;
};

struct contrail_point_state
{
	real duration_lower_bound;
	real duration_upper_bound;
	real transition_duration_lower_bound;
	real transition_duration_upper_bound;
	struct tag_reference physics;
	long unused0[8];
	real width;
	real_argb_color color_lower_bound;
	real_argb_color color_upper_bound;
	unsigned long scale_flags;
};

#endif
