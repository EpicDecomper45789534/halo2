/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_widgets.c"

enum
{
	_rasterizer_vertex_register_texcoord = 4,
	_rasterizer_vertex_register_tint_factor = 10,
	_rasterizer_vertex_shader_widget = 56,
	_rasterizer_vertex_type_widget = 6,
	VSH_CONSTANTS__SCREENPROJ_OFFSET = -68,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

/* ---------- macros */

#ifdef DEBUG
#define RASTERIZER_DEBUG_ZBIAS (*(DWORD *)&rasterizer_debug_options.zbias)
#else
#define RASTERIZER_DEBUG_ZBIAS 8
#endif

/* ---------- prototypes */

static boolean rasterizer_widget_project_billboard(real_point3d const *point, real radius, real_point3d *projected_center, real_vector2d *projected_axes);

/* ---------- public code */

void _rasterizer_widget_submit(
	long object_index,
	long widget_index,
	real_point3d const *centroid,
	void (*render_proc)(long, long))
{
	static boolean warned = FALSE;

	if (render_proc)
	{
		struct transparent_geometry_group *group = rasterizer_transparent_geometry_new_group();

		match_assert(THIS_FILE, 88, centroid);

		if (group)
		{
			real_vector3d forward;
			real_plane3d plane = { 0.0f, 0.0f, 0.0f, 0.0f };

			vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);

			group->geometry_flags = 0;
			group->object_index = 0;
			group->source_object_index = 0;
			group->shader = NULL;
			group->shader_permutation_index = 0;
			group->effect.type = 0;
			group->vertex_buffers = NULL;
			group->lightmap = NULL;
			group->dynamic_triangle_buffer_index = NONE;
			group->triangle_buffer = (struct triangle_buffer const *)render_proc;
			group->first_triangle_index = object_index;
			group->triangle_count = widget_index;
			group->dynamic_vertex_buffer_index = NONE;
			group->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &forward);
			group->centroid = *centroid;
			group->plane = plane;
			group->active_camouflage_transparent_source_object_index = 0;
			group->cortana_hack = FALSE;
			group->node_matrices = NULL;
			group->node_matrix_count = 0;
			group->lighting = NULL;
			group->animation = NULL;
			group->model_base_map_scale.j = 1.0f;
			group->model_base_map_scale.i = 1.0f;
			group->prev_group_presorted_index = NONE;
			group->next_group_presorted_index = NONE;
		}
		else if (!warned)
		{
			error(_error_silent, "### ERROR too many transparent geometry groups");
			warned = TRUE;
		}
	}

	return;
}

void _rasterizer_widget_begin(
	short type,
	word flags)
{
	match_assert(THIS_FILE, 154, global_d3d_device);

	switch (type)
	{
	case _rasterizer_widget_type_occlusion_test:
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, rasterizer_debug_options.lens_flare_occlusion_debug ? D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE : 0);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, rasterizer_debug_options.lens_flare_occlusion_debug);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, RASTERIZER_DEBUG_ZBIAS);
			rasterizer_set_vertex_shader_permutation(_rasterizer_vertex_shader_widget, _rasterizer_vertex_type_widget, 0);

			{
				short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
				short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
				real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
				{
					{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
					{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f },
					{ 0.0f, 0.0f, 1.0f, 0.0f },
					{ 0.0f, 0.0f, 0.0f, 1.0f },
					{ 0.0f, 0.0f, 0.0f, 1.0f }
				};

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE);
			rasterizer_set_pixel_shader(&pixel_shader);
			break;

	case _rasterizer_widget_type_sprite:
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_bit) ? D3DZB_TRUE : D3DZB_FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_write_bit) ? TRUE : FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
			rasterizer_widget_set_tint_factor(1.0f);
			rasterizer_set_vertex_shader_permutation(_rasterizer_vertex_shader_widget, _rasterizer_vertex_type_widget, 0);

			{
				short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
				short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
				real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
				{
					{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
					{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f },
					{ 0.0f, 0.0f, 1.0f, 0.0f },
					{ 0.0f, 0.0f, 0.0f, 1.0f },
					{ 0.0f, 0.0f, 0.0f, 1.0f }
				};

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(3, 0);
			pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_T0, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_V0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);
			break;

	default:
		match_vassert(THIS_FILE, 266, FALSE, "### ERROR unsupported widget type");
	}

	return;
}

boolean _rasterizer_widget_set_texture(
	short stage_index,
	long bitmap_group_index,
	short sequence_index)
{
	boolean missing;

	match_assert(THIS_FILE, 285, global_d3d_device);

	if (bitmap_group_index != NONE)
	{
		missing = rasterizer_set_texture_non_blocking(stage_index, 0, 1, bitmap_group_index, sequence_index);
	}
	else
	{
		missing = rasterizer_set_texture_direct_non_blocking(stage_index, global_rasterizer_data->glow.index, sequence_index);
	}

	if (!missing)
	{
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	}

	return missing;
}

void _rasterizer_widget_set_tint_factor(
	real tint_factor)
{
	match_assert(THIS_FILE, 318, global_d3d_device);

	IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_tint_factor, tint_factor, 0.0f);

	return;
}

void _rasterizer_widget_set_zbuffer_enable(
	boolean zbuffer_enable)
{
	match_assert(THIS_FILE, 334, global_d3d_device);

	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, zbuffer_enable);

	return;
}

void _rasterizer_widget_draw_sprite2d(
	real_point2d const *point,
	real radius,
	real_vector2d const *scale,
	real_vector2d const *texture_size,
	real rotation,
	pixel32 color)
{
	match_assert(THIS_FILE, 356, point);
	match_assert(THIS_FILE, 357, global_d3d_device);

	if (radius > 0.0f)
	{
		real dx;
		real dy;
		real sx;
		real sy;
		short u1;
		short v1;

		if (rotation != 0.0f)
		{
			real cos_theta = (real)cos(rotation);
			real sin_theta = (real)sin(rotation);

			match_assert(THIS_FILE, 369, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

			dx = cos_theta - sin_theta;
			dy = sin_theta + cos_theta;
		}
		else
		{
			dx = dy = 1.0f;
		}

		if (scale)
		{
			sx = scale->i;
			sy = scale->j;
		}
		else
		{
			sx = sy = 1.0f;
		}

		u1 = texture_size ? (short)texture_size->i : 1;
		v1 = texture_size ? (short)texture_size->j : 1;

		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
		IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, color);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, point->x - dx*sx, point->y - dy*sy);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, u1, 0);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, point->x + dy*sx, point->y - dx*sy);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, u1, v1);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, point->x + dx*sx, point->y + dy*sy);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, v1);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, point->x - dy*sx, point->y + dx*sy);
		IDirect3DDevice8_End(global_d3d_device);
	}

	return;
}

void _rasterizer_widget_draw_sprite3d(
	real_point3d const *point,
	real radius,
	real_vector2d const *scale,
	real rotation,
	pixel32 color)
{
	match_assert(THIS_FILE, 425, point);
	match_assert(THIS_FILE, 426, global_d3d_device);

	if (radius > 0.0f)
	{
		real_point3d center;
		real_vector2d axes;

		if (rasterizer_widget_project_billboard(point, radius, &center, &axes))
		{
			real dx;
			real dy;
			real sx;
			real sy;

			if (rotation != 0.0f)
			{
				real cos_theta = (real)cos((_pi / 180.0f) * rotation);
				real sin_theta = (real)sin((_pi / 180.0f) * rotation);

				match_assert(THIS_FILE, 437, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

				dx = cos_theta * axes.i - sin_theta * axes.j;
				dy = sin_theta * axes.i + cos_theta * axes.j;
			}
			else
			{
				dx = axes.i;
				dy = axes.j;
			}

			if (scale)
			{
				sx = scale->i;
				sy = scale->j;
			}
			else
			{
				sx = sy = 1.0f;
			}

			IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
			IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, color);
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0);
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0, center.x - dx*sx, center.y - dy*sy, center.z, 1.0f);
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0);
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0, center.x + dy*sx, center.y - dx*sy, center.z, 1.0f);
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1);
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0, center.x + dx*sx, center.y + dy*sy, center.z, 1.0f);
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1);
			IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0, center.x - dy*sx, center.y + dx*sy, center.z, 1.0f);
			IDirect3DDevice8_End(global_d3d_device);
		}
	}

	return;
}

void _rasterizer_widget_end(
	void)
{
	return;
}

long _rasterizer_widget_submit_occlusion_test(
	real_point3d const *point,
	real radius,
	long index)
{
	boolean success = TRUE;
	long occlusion_pixels;

	if (rasterizer_debug_options.lens_flare_occlusion_enabled)
	{
		real_point3d center;
		real_vector2d axes;

		if (rasterizer_widget_project_billboard(point, radius, &center, &axes))
		{
			rectangle2d bounds;

			axes.i = MAX(1.0f, axes.i);
			axes.j = MAX(1.0f, axes.j);
			bounds.x0 = (short)fast_ftol((real)floor(PIN(center.x - axes.i, -32767.0f, 32767.0f)));
			bounds.y0 = (short)fast_ftol((real)floor(PIN(center.y - axes.j, -32767.0f, 32767.0f)));
			bounds.x1 = (short)fast_ftol((real)floor(PIN(center.x + axes.i, -32767.0f, 32767.0f)));
			bounds.y1 = (short)fast_ftol((real)floor(PIN(center.y + axes.j, -32767.0f, 32767.0f)));
			occlusion_pixels = MAX(0, (bounds.x1 - bounds.x0) * (bounds.y1 - bounds.y0));

			if (occlusion_pixels > 0)
			{
				IDirect3DDevice8_BeginVisibilityTest(global_d3d_device);
				IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
				IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0, (real)bounds.x0, (real)bounds.y0, center.z, 1.0f);
				IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0, (real)bounds.x1, (real)bounds.y0, center.z, 1.0f);
				IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0, (real)bounds.x1, (real)bounds.y1, center.z, 1.0f);
				IDirect3DDevice8_SetVertexData4f(global_d3d_device, 0, (real)bounds.x0, (real)bounds.y1, center.z, 1.0f);
				IDirect3DDevice8_End(global_d3d_device);
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_EndVisibilityTest(global_d3d_device, index));
			}
		}
		else
		{
			occlusion_pixels = 0;
		}
	}
	else
	{
		occlusion_pixels = 1;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_submit_occlusion_test failed");
	}

	return occlusion_pixels;
}

long _rasterizer_widget_get_occlusion_test_result(
	long index)
{
	boolean success = TRUE;
	UINT occlusion_test_result = NONE;

	if (rasterizer_debug_options.lens_flare_occlusion_enabled)
	{
		ULONGLONG timestamp;
		HRESULT hr = IDirect3DDevice8_GetVisibilityTestResult(global_d3d_device, index, &occlusion_test_result, &timestamp);

		if (hr == D3DERR_TESTINCOMPLETE)
		{
			rasterizer_spin_begin(26);
			while (hr == D3DERR_TESTINCOMPLETE)
			{
				hr = IDirect3DDevice8_GetVisibilityTestResult(global_d3d_device, index, &occlusion_test_result, &timestamp);
			}
			rasterizer_spin_end();
		}

#ifdef DEBUG
		success = success && SUCCEEDED(hr);
		if (!success)
		{
			rasterizer_error(hr, "hr");
		}
#endif

		match_assert(THIS_FILE, 574, (occlusion_test_result&0x80000000)==0);
	}
	else
	{
		occlusion_test_result = 1;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_get_occlusion_test_result failed");
	}

	return occlusion_test_result;
}

/* ---------- private code */

static boolean rasterizer_widget_project_billboard(
	real_point3d const *point,
	real radius,
	real_point3d *projected_center,
	real_vector2d *projected_axes)
{
	boolean result = FALSE;

	if (radius > 0.0f)
	{
		real dx;
		real z;
		real x;
		real y;
		real dy;
		real w;
		short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;

		{
			real_point3d p_view;

			matrix4x3_transform_point(&global_window_parameters.frustum.world_to_view, point, &p_view);
			x = global_window_parameters.frustum.projection_matrix[0][0] * p_view.x + global_window_parameters.frustum.projection_matrix[1][0] * p_view.y + global_window_parameters.frustum.projection_matrix[2][0] * p_view.z + global_window_parameters.frustum.projection_matrix[3][0];
			y = global_window_parameters.frustum.projection_matrix[0][1] * p_view.x + global_window_parameters.frustum.projection_matrix[1][1] * p_view.y + global_window_parameters.frustum.projection_matrix[2][1] * p_view.z + global_window_parameters.frustum.projection_matrix[3][1];
			z = global_window_parameters.frustum.projection_matrix[0][2] * p_view.x + global_window_parameters.frustum.projection_matrix[1][2] * p_view.y + global_window_parameters.frustum.projection_matrix[2][2] * p_view.z + global_window_parameters.frustum.projection_matrix[3][2];
			w = global_window_parameters.frustum.projection_matrix[0][3] * p_view.x + global_window_parameters.frustum.projection_matrix[1][3] * p_view.y + global_window_parameters.frustum.projection_matrix[2][3] * p_view.z + global_window_parameters.frustum.projection_matrix[3][3];

			dx = global_window_parameters.frustum.projection_matrix[0][0] * radius;
			dy = global_window_parameters.frustum.projection_matrix[1][1] * radius;
		}

		if (z > 0.0f)
		{
			real one_over_w = 1.0f / w;

			projected_center->x = ((x * one_over_w + 1.0f) * viewport_width - 1.0f) * 0.5f;
			projected_center->y = ((1.0f - y * one_over_w) * viewport_height - 1.0f) * 0.5f;
			projected_center->z = MIN(1.0f, z * one_over_w);
			projected_axes->i = 0.5f * dx * one_over_w * viewport_width;
			projected_axes->j = 0.5f * dy * one_over_w * viewport_height;
			result = TRUE;
		}
	}

	return result;
}
