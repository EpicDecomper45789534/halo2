#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "rasterizer_dx11_constants.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shadowbuffer.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_primitive.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_shadowbuffer.cpp"

enum
{
	VSH_CONSTANTS__SHADOWBUFFER_START_INDEX = 40
};

/* ---------- structures */

/* The vertex shader constants of the shadow buffer, in register order. */
struct s_shadowbuffer_vertex_shader_constants
{
	real_vector4d light_depth;
	real_vector4d light_direction;
	real_vector4d target_size;
	real_vector4d depth_offset;
	real_plane3d near_plane;
	real_plane3d far_plane;
	real_vector4d gel_projection_u;
	real_vector4d gel_projection_v;
	real_vector4d viewport_transform;
};

/* ---------- globals */

static s_shadowbuffer_vertex_shader_constants shadowbuffer_constants;

/* ---------- public code */

void multiply_vectors(real_vector4d const *a, real_vector4d const *b, real_vector4d *result)
{
	result->i = a->i * b->i;
	result->j = a->j * b->j;
	result->k = a->k * b->k;
	result->l = a->l * b->l;
}

void rasterizer_shadow_buffer_set_cinematic_shadow_projection(real_rectangle3d const *projected_bounds, real_rectangle2d const *frame_bounds)
{
	real_rectangle2d bounds;

	bounds.x0 = 1.0f - (projected_bounds->x0 - frame_bounds->x0) / (frame_bounds->x1 - frame_bounds->x0);
	bounds.x1 = 1.0f - (projected_bounds->x1 - frame_bounds->x0) / (frame_bounds->x1 - frame_bounds->x0);
	bounds.y0 = (projected_bounds->y0 - frame_bounds->y0) / (frame_bounds->y1 - frame_bounds->y0);
	bounds.y1 = (projected_bounds->y1 - frame_bounds->y0) / (frame_bounds->y1 - frame_bounds->y0);

	global_render_light_set_flag(_global_render_light_shadow_3_tap_bit, true);
	global_render_light_set_flag(_global_render_light_is_cinematic_shadow_bit, true);
	global_render_light_set_flag(_global_render_light_is_self_shadowing_bit, true);

	real scale_x = 1.0f / (bounds.x1 - bounds.x0);
	real scale_y = 1.0f / (bounds.y1 - bounds.y0);
	real shadow_buffer_offset_bias = rasterizer_debug_options.shadow_buffer_blur;

	shadowbuffer_constants.depth_offset.i = (0.5f + shadow_buffer_offset_bias) / g_shadow_buffer_resolution;
	shadowbuffer_constants.depth_offset.j = (0.5f - shadow_buffer_offset_bias) / g_shadow_buffer_resolution;
	shadowbuffer_constants.depth_offset.l = 0.0f;

	set_real_vector4d(&shadowbuffer_constants.target_size, (real)g_shadow_buffer_resolution, (real)g_shadow_buffer_resolution, 16777215.0f, 1.0f);
	set_real_vector4d(&shadowbuffer_constants.viewport_transform, scale_x, scale_y, -bounds.x0 * scale_x, -bounds.y0 * scale_y);
	g_vertex_shader_constants.set(VSH_CONSTANTS__SHADOWBUFFER_START_INDEX, &shadowbuffer_constants, sizeof(shadowbuffer_constants) / sizeof(real_vector4d));
}

void rasterizer_shadowbuffer_generation_begin(void)
{
	global_rasterizer_state.shadow_generation_depth_bias = rasterizer_debug_options.shadow_buffer_z_offset / 16777215.0f;
	global_rasterizer_state.shadow_generation_slope_scale_depth_bias = rasterizer_debug_options.shadow_buffer_z_slope;
}

void rasterizer_shadowbuffer_generation_end(void)
{
	global_rasterizer_state.shadow_generation_depth_bias = 0.0f;
	global_rasterizer_state.shadow_generation_slope_scale_depth_bias = 0.0f;
}

void rasterizer_shadowbuffer_application_begin(void)
{
}

void rasterizer_shadowbuffer_application_end(void)
{
}
