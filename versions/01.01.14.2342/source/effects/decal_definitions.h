#ifndef __DECAL_DEFINITIONS_H__
#define __DECAL_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DECAL_DEFINITION_TAG 'deca'

/* ---------- types */

struct decal_definition
{
	unsigned short flags;
	short type;
	short layer;
	unsigned short pad1;
	struct tag_reference next_decal_in_chain;
	real radius_lower_bounds;
	real radius_upper_bounds;
	long unused1[3];
	real intensity_lower_bounds;
	real intensity_upper_bounds;
	real_rgb_color color_lower_bounds;
	real_rgb_color color_upper_bounds;
	long unused2[3];
	short animation_loop_frame_index;
	short animation_speed;
	long unused3[7];
	real lifetime_lower_bounds;
	real lifetime_upper_bounds;
	real decay_time_lower_bounds;
	real decay_time_upper_bounds;
	long unused5[3];
	byte shader[0x68];
	real runtime_maximum_sprite_extent;
	unsigned short runtime_incremental_counter;
	unsigned short pad2;
	long unused6[2];
};

#endif
