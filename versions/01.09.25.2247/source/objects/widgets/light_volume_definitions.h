#ifndef __LIGHT_VOLUME_DEFINITIONS_H__
#define __LIGHT_VOLUME_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define LIGHT_VOLUME_DEFINITION_TAG 'mgs2'

/* ---------- types */

struct light_volume_definition
{
	char attachment_marker[32];
	short type;
	word flags;
	long unused1[4];
	real near_fade_distance;
	real far_fade_distance;
	real perpendicular_brightness_scale;
	real parallel_brightness_scale;
	short brightness_scale_source;
	word pad1;
	long fade_unused[5];
	struct tag_reference map;
	short sequence_index;
	short count;
	long map_unused[18];
	short frame_animation_source;
	word pad2;
	long frame_animation_unused[9];
	long unused2[16];
	struct tag_block frames;                      /* light_volume_frame */
	long unused3[8];
};

struct light_volume_frame
{
	long unused1[4];
	real offset_from_marker;
	real offset_exponent;
	real length;
	long length_unused[8];
	real radius_hither;
	real radius_yon;
	real radius_exponent;
	long radius_unused[8];
	real_argb_color color_hither;
	real_argb_color color_yon;
	real color_exponent;
	real brightness_exponent;
	long color_unused[8];
};

#endif
