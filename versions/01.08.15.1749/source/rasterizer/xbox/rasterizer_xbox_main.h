#ifndef __RASTERIZER_XBOX_MAIN_H__
#define __RASTERIZER_XBOX_MAIN_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"

#include <xtl.h>

/* ---------- prototypes */

struct bitmap_data;
struct pixel_shader;
struct render_skinning;

boolean rasterizer_preinitialize__fill_you_up_with_the_devils_cock(void);
void rasterizer_set_stencil_mode(short stencil_mode);
void rasterizer_set_frustum_z(real z_near, real z_far);
void rasterizer_set_target(short target, short mipmap_index, pixel32 clear_color, boolean clear, boolean zbuffer);
void rasterizer_set_framebuffer_blend_function(short framebuffer_blend_function);
void rasterizer_set_model_skinning(struct render_skinning const *skinning);
point2d *rasterizer_set_texture(short stage, short type, short usage, long bitmap_group_index, short bitmap_index);
void rasterizer_set_pixel_shader(struct pixel_shader const *pixel_shader);
void rasterizer_spin_begin(short stall_type);
void rasterizer_spin_end(void);
boolean rasterizer_set_texture_non_blocking(short stage, short type, short usage, long bitmap_group_index, short bitmap_index);
boolean rasterizer_set_texture_direct_non_blocking(short stage, long bitmap_group_index, short bitmap_index);
boolean rasterizer_set_texture_bitmap_data(short stage, struct bitmap_data *bitmap);
void rasterizer_set_target_as_texture(short stage, short target, short max_mipmap);
boolean rasterizer_set_texture_direct(short stage, long bitmap_group_index, short bitmap_index);
void rasterizer_secondary_render_target_debug(rectangle2d const *bounds);
void rasterizer_set_model_lighting(struct render_lighting const *lighting);
boolean rasterizer_environment_fog_screen_model_begin(struct rasterizer_model_begin_parameters const *parameters);
void rasterizer_environment_fog_screen_model_end(void);

/* ---------- globals */

extern IDirect3DDevice8 *global_d3d_device;

#endif
