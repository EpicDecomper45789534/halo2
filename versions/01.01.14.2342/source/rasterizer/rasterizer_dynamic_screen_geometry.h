#ifndef __RASTERIZER_DYNAMIC_SCREEN_GEOMETRY_H__
#define __RASTERIZER_DYNAMIC_SCREEN_GEOMETRY_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- types */

struct dynamic_screen_vertex
{
	real_point2d position;
	real_point2d texcoord;
	pixel32 color;
};

struct rasterizer_dynamic_screen_geometry_parameters
{
	struct rasterizer_meter_parameters *meter_parameters;
	real_vector2d *offset;
	boolean map_anchor_screen[3];
	struct bitmap_data *map[3];
	boolean map_wrapped[3];
	real_point2d *map_offset[3];
	real_vector2d map_scale[3];
	real_vector2d map_texture_scale[3];
	real_rgb_color *map_tint[3];
	real_argb_color plasma_fade;
	boolean doing_plasma_effect;
	real *map_fade[3];
	short map0_to_1_blend_function;
	short map1_to_2_blend_function;
	short framebuffer_blend_function;
	boolean point_sampled;
};

/* ---------- prototypes */

void rasterizer_psuedo_dynamic_screen_quad_draw(struct rasterizer_dynamic_screen_geometry_parameters *parameters, struct dynamic_screen_vertex *vertices);

#endif
