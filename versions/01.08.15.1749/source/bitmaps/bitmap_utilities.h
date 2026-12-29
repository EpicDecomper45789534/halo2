#ifndef __BITMAP_UTILITIES_H__
#define __BITMAP_UTILITIES_H__

/* ---------- headers */

#include "cseries/cseries.h"

#include "math/color_math.h"

/* ---------- constants */

enum
{
	_color_interpolate_in_hsv_space_bit = 0,
	_color_interpolate_along_longer_hue_path_bit
};

/* ---------- types */

typedef union hsv_color
{
	unsigned short n[3];
	struct
	{
		unsigned short hue;
		unsigned short saturation;
		unsigned short value;
	};
} hsv_color;

/* ---------- prototypes */

struct bitmap_data;

void bitmap_fill(struct bitmap_data *bitmap, pixel32 color);
void bitmap_alpha_to_rgb(struct bitmap_data *bitmap);
struct bitmap_data *bitmap_clone(struct bitmap_data const *source_bitmap);
struct bitmap_data *bitmap_shrink(struct bitmap_data const *source_bitmap, short scale, short alpha_bias, boolean ignore_zero_alpha);
void bitmap_fade(struct bitmap_data *bitmap, unsigned long fade_color, real fade_amount);
void bitmap_smooth(struct bitmap_data *bitmap, real filter_size);
void bitmap_sharpen(struct bitmap_data *bitmap, real sharpen_amount);
void bitmap_alpha_bleed(struct bitmap_data *bitmap, short passes);
void bitmap_height_map(struct bitmap_data *bitmap, real bump_height);
void bitmap_vector_map(struct bitmap_data *bitmap);
void bitmap_compress_to_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short destination_mipmap_index, unsigned long const *transparent_color);
void bitmap_uncompress_from_mipmap(struct bitmap_data const *source_bitmap, struct bitmap_data *destination_bitmap, short source_mipmap_index);

real real_rgb_color_brightness(real_rgb_color const *color);
hsv_color *rgb_color_to_hsv_color(rgb_color const *rgb, hsv_color *hsv);
rgb_color *hsv_color_to_rgb_color(hsv_color const *hsv, rgb_color *rgb);
real_hsv_color *real_rgb_color_to_real_hsv_color(real_rgb_color const *rgb, real_hsv_color *hsv);
real_rgb_color *real_hsv_color_to_real_rgb_color(real_hsv_color const *hsv, real_rgb_color *rgb);
real_argb_color *argb_color_to_real_argb_color(argb_color const *color, real_argb_color *real_color);
real_rgb_color *rgb_color_to_real_rgb_color(rgb_color const *color, real_rgb_color *real_color);
real_argb_color *pixel32_to_real_argb_color(pixel32 pixel, real_argb_color *color);
pixel32 __cdecl real_a_rgb_color_to_pixel32(real alpha, real_rgb_color const *color);
real_rgb_color *pixel32_to_real_rgb_color(pixel32 pixel, real_rgb_color *color);
real_rgb_color *rgb_colors_interpolate(real_rgb_color *rgb_result, unsigned long flags,
	real_rgb_color const *rgb_lower_bound, real_rgb_color const *rgb_upper_bound, real fraction);
real_rgb_color *rgb_colors_interpolate_and_scale(real_rgb_color *rgb_result, unsigned long flags,
	real_argb_color const *lower_bound, real_argb_color const *upper_bound, real_rgb_color const *rgb_scale, real fraction);

#endif
