#ifndef __LENS_FLARE_DEFINITIONS_H__
#define __LENS_FLARE_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* lens_flare_definition.flags */
enum
{
	_lens_flare_is_sun_bit = 0
};

/* lens_flare_reflection.flags */
enum
{
	_lens_flare_reflection_align_rotation_with_screen_center_bit = 0,
	_lens_flare_reflection_radius_scaled_by_distance_bit,
	_lens_flare_reflection_radius_scaled_by_occlusion_bit,
	_lens_flare_reflection_occluded_by_solid_objects_bit
};

/* ---------- types */

struct lens_flare_reflection
{
	word flags;
	word pad0;
	short bitmap_index;
	byte unknown_6[0x16];
	real position;
	real rotation_offset;
	long unused0;
	real radius_lower_bound;
	real radius_upper_bound;
	long unused1;
	real brightness_lower_bound;
	real brightness_upper_bound;
	short brightness_scaled_by;
	word pad1;
	real_argb_color tint_color;
	real_argb_color animation_color_lower_bound;
	real_argb_color animation_color_upper_bound;
	word animation_interpolation_flags;
	short animation_function;
	real animation_period;
	real animation_phase;
	long unused2;
};

struct lens_flare_definition
{
	real falloff_angle;
	real cutoff_angle;
	real runtime_cosine_falloff_angle;
	real runtime_cosine_cutoff_angle;
	real occlusion_radius;
	short occlusion_offset_direction;
	word occlusion_pad;
	real near_fade_distance;
	real far_fade_distance;
	struct tag_reference bitmap;
	word flags;
	byte unknown_32[0x4E];
	short corona_rotation_function;
	word pad0;
	real corona_rotation_function_scale;
	byte unknown_88[0x18];
	real horizontal_scale;
	real vertical_scale;
	byte unknown_a8[0x1C];
	struct tag_block reflections;                        /* lens_flare_reflection */
	byte unknown_d0[0x20];
};

#endif
