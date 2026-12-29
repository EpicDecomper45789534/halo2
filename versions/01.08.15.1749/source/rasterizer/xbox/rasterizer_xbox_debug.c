/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_debug.c"

enum
{
	VSDE_VERTEX = 0,
	VSDE_COLOR = 9
};

/* ---------- public code */

void rasterizer_debug_drawing_begin(boolean opaque, long unused)
{
	match_assert(THIS_FILE, 19, global_d3d_device);

	if (rasterizer_debug_options.draw_debug_geometry)
	{
		rasterizer_set_vertex_shader_permutation(1, _rasterizer_vertex_type_debug, 0);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, rasterizer_debug_options.zbias);

		csmemset(&pixel_shader, 0, sizeof(struct pixel_shader));
		pixel_shader.definition.PSTextureModes = 0;
		pixel_shader.definition.PSCombinerCount = 1;
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);

		if (opaque)
		{
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
		}
		else
		{
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}

		rasterizer_set_pixel_shader(&pixel_shader);
	}
}

void rasterizer_debug_drawing_end(void)
{
}

void _rasterizer_debug_immediate_begin(void)
{
	match_assert(THIS_FILE, 81, global_d3d_device);

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, rasterizer_debug_options.zbias);

	rasterizer_set_vertex_shader_permutation(1, _rasterizer_vertex_type_debug, 0);

	csmemset(&pixel_shader, 0, sizeof(struct pixel_shader));
	pixel_shader.definition.PSTextureModes = 0;
	pixel_shader.definition.PSCombinerCount = 1;
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);
	rasterizer_set_pixel_shader(&pixel_shader);
}

void _rasterizer_debug_immediate_line(real_point3d const *p0, real_point3d const *p1, real_rgb_color const *color0, real_rgb_color const *color1)
{
	match_assert(THIS_FILE, 116, p0 && p1 && color0);
	match_assert(THIS_FILE, 117, global_d3d_device);

	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_LINELIST);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_COLOR, color0->red, color0->green, color0->blue, 1.0f);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p0->x, p0->y, p0->z, 1.0f);
	if (color1)
	{
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_COLOR, color1->red, color1->green, color1->blue, 1.0f);
	}
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p1->x, p1->y, p1->z, 1.0f);
	IDirect3DDevice8_End(global_d3d_device);
}

void _rasterizer_debug_immediate_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_rgb_color const *color0, real_rgb_color const *color1, real_rgb_color const *color2)
{
	match_assert(THIS_FILE, 139, p0 && p1 && p2 && color0);
	match_assert(THIS_FILE, 140, global_d3d_device);

	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLELIST);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_COLOR, color0->red, color0->green, color0->blue, 1.0f);
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p0->x, p0->y, p0->z, 1.0f);
	if (color1)
	{
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_COLOR, color1->red, color1->green, color1->blue, 1.0f);
	}
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p1->x, p1->y, p1->z, 1.0f);
	if (color2)
	{
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_COLOR, color2->red, color2->green, color2->blue, 1.0f);
	}
	IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, p2->x, p2->y, p2->z, 1.0f);
	IDirect3DDevice8_End(global_d3d_device);
}

void _rasterizer_debug_immediate_end(void)
{
}

void _rasterizer_debug_immediate_begin_screenspace(void)
{
	real screenspace_constants[5][4];
	short width;
	short height;
	real scale_x;
	real scale_y;

	match_assert(THIS_FILE, 167, global_d3d_device);

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

	rasterizer_set_vertex_shader_permutation(35, _rasterizer_vertex_type_dynamic_screen, 0);

	width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
	height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
	scale_x = 1.0f / width;
	scale_y = 1.0f / height;

	screenspace_constants[0][0] = scale_x + scale_x;
	screenspace_constants[0][1] = 0.0f;
	screenspace_constants[0][2] = 0.0f;
	screenspace_constants[0][3] = -1.0f - scale_x;
	screenspace_constants[1][0] = 0.0f;
	screenspace_constants[1][1] = -2.0f * scale_y;
	screenspace_constants[1][2] = 0.0f;
	screenspace_constants[1][3] = scale_y + 1.0f;
	screenspace_constants[2][0] = 0.0f;
	screenspace_constants[2][1] = 0.0f;
	screenspace_constants[2][2] = 0.0f;
	screenspace_constants[2][3] = 0.5f;
	screenspace_constants[3][0] = 0.0f;
	screenspace_constants[3][1] = 0.0f;
	screenspace_constants[3][2] = 0.0f;
	screenspace_constants[3][3] = 1.0f;
	screenspace_constants[4][0] = 1.0f;
	screenspace_constants[4][1] = 1.0f;
	screenspace_constants[4][2] = 0.0f;
	screenspace_constants[4][3] = 1.0f;

	IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -68, screenspace_constants, 5);

	csmemset(&pixel_shader, 0, sizeof(struct pixel_shader));
	pixel_shader.definition.PSTextureModes = 0;
	pixel_shader.definition.PSCombinerCount = 1;
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0);
	rasterizer_set_pixel_shader(&pixel_shader);
}

void _rasterizer_debug_immediate_line_screenspace(point2d const *p0, point2d const *p1, real_rgb_color const *color0, real_rgb_color const *color1)
{
	pixel32 pixel0;
	pixel32 pixel1;

	match_assert(THIS_FILE, 221, p0 && p1 && color0);
	match_assert(THIS_FILE, 222, global_d3d_device);

	pixel0 = real_rgb_color_to_pixel32(color0);
	if (color1)
	{
		pixel1 = real_rgb_color_to_pixel32(color1);
	}

	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_LINESTRIP);
	IDirect3DDevice8_SetVertexDataColor(global_d3d_device, VSDE_COLOR, pixel0);
	IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, p0->x, p0->y);
	if (color1)
	{
		IDirect3DDevice8_SetVertexDataColor(global_d3d_device, VSDE_COLOR, pixel1);
	}
	IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, p1->x, p1->y);
	IDirect3DDevice8_End(global_d3d_device);
}

void _rasterizer_debug_immediate_linestrip_screenspace(point2d const *points, short point_count, real_rgb_color const *color)
{
	boolean success;
	pixel32 pixel;
	short point_index;

	match_assert(THIS_FILE, 249, points && color && point_count>1);
	match_assert(THIS_FILE, 250, global_d3d_device);

	pixel = real_rgb_color_to_pixel32(color);

	IDirect3DDevice8_Begin(global_d3d_device, D3DPT_LINESTRIP);
	IDirect3DDevice8_SetVertexDataColor(global_d3d_device, VSDE_COLOR, pixel);

	success = TRUE;
	for (point_index = 0; point_index < point_count; point_index++)
	{
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, points[point_index].x, points[point_index].y));
	}
	RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
}

void _rasterizer_debug_immediate_end_screenspace(void)
{
}
