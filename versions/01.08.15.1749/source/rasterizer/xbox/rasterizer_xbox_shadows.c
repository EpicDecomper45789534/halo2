/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps_inlines.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "render/render.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_shadows.c"

enum
{
	NUMBER_OF_SHADOW_CONVOLUTION_STAGES = 4,

	VSDE_VERTEX = 0,

	_vsh_shadow_convolve = 0,
	_vsh_shadow_environment = 20,
	_vsh_shadow_model = 43,

	VSH_CONSTANTS__SHADOW_OFFSET = -81,
	VSH_CONSTANTS__SHADOW_COUNT = 5,
	VSH_CONSTANTS__TEXANIM_OFFSET = -81,
	VSH_CONSTANTS__TEXANIM_COUNT = 8,
	VSH_CONSTANTS__TEXSCALE_OFFSET = -84,
	VSH_CONSTANTS__TEXSCALE_COUNT = 3,
	VSH_CONSTANTS__SCREENPROJ_OFFSET = -68,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

/* ---------- prototypes */

void rasterizer_shadow_convolve(void);

/* ---------- globals */

static boolean local_shadow_target_cleared= TRUE;
static struct rasterizer_model_begin_parameters const *local_parameters= NULL;
static boolean local_shadow_model_drawn= FALSE;
static boolean local_shadow_drawing= FALSE;
static real_rgb_color local_shadow_color;
static real local_shadow_bounding_radius;
static real_matrix4x3 local_shadow_matrix;

/* ---------- public code */

void rasterizer_shadow_convolve(
	void)
{
	boolean success= TRUE;

	match_assert(THIS_FILE, 31, global_d3d_device);

	if (rasterizer_debug_options.draw_environment_shadows && rasterizer_debug_options.shadow_convolution_enabled)
	{
		short stage_index;

		for (stage_index = 0; stage_index < NUMBER_OF_SHADOW_CONVOLUTION_STAGES; stage_index++)
		{
			rasterizer_set_target_as_texture(stage_index, 2, 0);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_MIPFILTER, D3DTEXF_POINT));
		}

		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_FALSE));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0));

		rasterizer_set_vertex_shader_permutation(_vsh_shadow_convolve, 8, 0);

		{
			real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4] =
			{
				{ 1.0f, 0.0f, 0.0f, -1.0f / 256.0f },
				{ 0.0f, 1.0f, 0.0f, -1.0f / 256.0f },
				{ 1.0f, 0.0f, 0.0f, 1.0f / 256.0f },
				{ 0.0f, 1.0f, 0.0f, 1.0f / 256.0f },
				{ 1.0f, 0.0f, 0.0f, -1.0f / 256.0f },
				{ 0.0f, 1.0f, 0.0f, 1.0f / 256.0f },
				{ 1.0f, 0.0f, 0.0f, 1.0f / 256.0f },
				{ 0.0f, 1.0f, 0.0f, -1.0f / 256.0f }
			};

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = 0x8421;
		pixel_shader.definition.PSCombinerCount = 1;
		pixel_shader.definition.PSAlphaInputs[0] = 0x08A009A0;
		pixel_shader.definition.PSAlphaOutputs[0] = 0x30C00;
		pixel_shader.definition.PSRGBInputs[0] = 0x0AA00BA0;
		pixel_shader.definition.PSRGBOutputs[0] = 0x30C00;
		pixel_shader.definition.PSFinalCombinerInputsABCD = 0x0C20001C;
		rasterizer_set_pixel_shader(&pixel_shader);

		rasterizer_set_target(3, 0, 0, FALSE, FALSE);

		{
			real const scale= 1.0f / 128.0f;
			real const mysterious_horizontal_offset= -1.0f / 64.0f;

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 0));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - 1.0f + mysterious_horizontal_offset, scale + 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 0));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + 1.0f + mysterious_horizontal_offset, scale + 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale + 1.0f + mysterious_horizontal_offset, scale - 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, scale - 1.0f + mysterious_horizontal_offset, scale - 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
		}

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_shadow_convolve failed");
		}
	}
}

void _rasterizer_environment_shadows_begin(
	void)
{
	rasterizer_profile_begin(4);
}

boolean _rasterizer_environment_shadow_begin(
	long object_index,
	real_matrix4x3 const *shadow_matrix,
	real_rgb_color const *shadow_color,
	real object_bounding_radius,
	real *shadow_volume_bounding_radius)
{
	match_assert(THIS_FILE, 147, global_d3d_device);

	if (!global_window_parameters.rasterizer_target && rasterizer_debug_options.draw_environment_shadows)
	{
		match_assert(THIS_FILE, 151, shadow_matrix);
		match_assert(THIS_FILE, 152, shadow_color);
		match_assert(THIS_FILE, 153, shadow_color->red >=0.0f && shadow_color->red <=1.0f);
		match_assert(THIS_FILE, 154, shadow_color->green>=0.0f && shadow_color->green<=1.0f);
		match_assert(THIS_FILE, 155, shadow_color->blue >=0.0f && shadow_color->blue <=1.0f);
		match_assert(THIS_FILE, 156, object_bounding_radius>0.0f);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0x7F);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = 1;
		pixel_shader.definition.PSCombinerCount = 1;
		pixel_shader.definition.PSFinalCombinerInputsABCD = 0x20;
		pixel_shader.definition.PSFinalCombinerInputsEFG = 0x1800;
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real inverse_radius = 1.0f / object_bounding_radius;
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{
					inverse_radius * shadow_matrix->forward.i,
					inverse_radius * shadow_matrix->forward.j,
					inverse_radius * shadow_matrix->forward.k,
					-(dot_product3d(&shadow_matrix->forward, (real_vector3d const *)&shadow_matrix->position) * inverse_radius)
				},
				{
					inverse_radius * shadow_matrix->left.i,
					inverse_radius * shadow_matrix->left.j,
					inverse_radius * shadow_matrix->left.k,
					-(dot_product3d(&shadow_matrix->left, (real_vector3d const *)&shadow_matrix->position) * inverse_radius)
				},
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 0.0f, 0.0f, 0.0f, 0.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
		}

		rasterizer_set_target(2, 0, rasterizer_debug_options.shadow_debug_enabled ? 0x88888888 : 0, TRUE, FALSE);
		rasterizer_set_stencil_mode(0);

		local_shadow_matrix = *shadow_matrix;
		local_shadow_color = *shadow_color;
		local_shadow_bounding_radius = object_bounding_radius;

		if (shadow_volume_bounding_radius)
		{
			*shadow_volume_bounding_radius = object_bounding_radius;
		}

		local_parameters = NULL;
		local_shadow_drawing = FALSE;
		local_shadow_model_drawn = FALSE;
		local_shadow_target_cleared = FALSE;

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_30++;
		}
	}

	return TRUE;
}

void _rasterizer_environment_shadow_model_begin(
	struct rasterizer_model_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 237, global_d3d_device);

	if (!global_window_parameters.rasterizer_target && rasterizer_debug_options.draw_environment_shadows)
	{
		match_assert(THIS_FILE, 241, parameters);

		rasterizer_set_model_skinning(&parameters->skinning);
		local_parameters= parameters;
		local_shadow_model_drawn= TRUE;

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_F4++;
		}
	}
}

void _rasterizer_environment_shadow_model_draw(
	struct shader const *shader,
	short shader_permutation_index,
	struct triangle_buffer const *triangle_buffer,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 270, global_d3d_device);

	if (!global_window_parameters.rasterizer_target && rasterizer_debug_options.draw_environment_shadows)
	{
		match_assert(THIS_FILE, 274, shader);

		if (shader->base.type == _shader_type_model)
		{
			struct shader_model const *shader_model = (struct shader_model const *)shader_get_and_verify_type(shader, _shader_type_model);

			match_assert(THIS_FILE, 280, vertex_buffer);
			match_assert(THIS_FILE, 281, triangle_buffer);
			match_assert(THIS_FILE, 282, local_parameters);

			if (TEST_FLAG(shader_model->model.flags, 1))
			{
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
			}
			else
			{
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
			}

			rasterizer_set_vertex_shader_permutation(_vsh_shadow_model, vertex_buffer->type, 0);

			if (TEST_FLAG(shader_model->model.flags, 2))
			{
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSTEXTUREMODES, 0);
			}
			else
			{
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_PSTEXTUREMODES, 1);
				rasterizer_set_texture(0, 0, 1, shader_model->model.base_map.index, shader_permutation_index);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			}

			{
				real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
				{
					{ shader_model->model.detail_map_scale, shader_model->model.detail_map_scale*shader_model->model.detail_map_v_scale, 1.0f, 1.0f },
					{ 1.0f, 0.0f, 0.0f, 0.0f },
					{ 0.0f, 1.0f, 0.0f, 0.0f }
				};

				shader_texture_animation_evaluate(&shader_model->model.animation, &local_parameters->animation,
					local_parameters->base_map_scale.i*shader_model->model.map_scale.i, local_parameters->base_map_scale.j*shader_model->model.map_scale.j,
					0.0f, 0.0f, 0.0f, global_frame_parameters.game_time_sec,
					(real_vector4d *)vsh_constants__texscale[1], (real_vector4d *)vsh_constants__texscale[2]);

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT);
			}

			rasterizer_draw_static_triangles_static_vertices(triangle_buffer, 0, triangle_buffer->count, vertex_buffer);

			if (rasterizer_debug_options.statistics_mode==2)
			{
				rasterizer_frame_statistics.unknown_100++;
				rasterizer_frame_statistics.unknown_FC += triangle_buffer->count;
				rasterizer_frame_statistics.unknown_F8 += rasterizer_frame_statistics_count_static_vertices(triangle_buffer, vertex_buffer);
			}
		}
	}
}

void _rasterizer_environment_shadow_model_end(
	void)
{
	local_parameters= NULL;
}

void _rasterizer_environment_shadow_draw(
	struct shader const *shader,
	short shader_permutation_index,
	long dynamic_triangle_buffer_index,
	long first_triangle_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer)
{
	match_assert(THIS_FILE, 398, global_d3d_device);

	if (!global_window_parameters.rasterizer_target && rasterizer_debug_options.draw_environment_shadows)
	{
		if (!local_shadow_drawing)
		{
			if (rasterizer_debug_options.shadow_convolution_enabled)
			{
				rasterizer_shadow_convolve();
			}

			rasterizer_set_target_as_texture(0, rasterizer_debug_options.shadow_convolution_enabled ? 3 : 2, 0);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

			rasterizer_set_texture_direct(1, global_rasterizer_data->linear_corner_fade.index, 0);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

			rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_ZERO);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCCOLOR);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_EQUAL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = 0x21;
			pixel_shader.definition.PSCombinerCount = 4;
			pixel_shader.definition.PSConstant0[0] = real_rgb_color_to_pixel32(&local_shadow_color);
			pixel_shader.definition.PSConstant1[0] = 0xFFFFFF;
			pixel_shader.definition.PSRGBInputs[0] = 0x14200000;
			pixel_shader.definition.PSRGBOutputs[0] = 0xC0;
			pixel_shader.definition.PSRGBInputs[1] = 0x290C0821;
			pixel_shader.definition.PSRGBOutputs[1] = 0xCD;
			pixel_shader.definition.PSRGBInputs[2] = 0x2C200C2D;
			pixel_shader.definition.PSRGBOutputs[2] = 0xC00;
			pixel_shader.definition.PSRGBInputs[3] = 0x2C020000;
			pixel_shader.definition.PSRGBOutputs[3] = 0x20D0;
			pixel_shader.definition.PSFinalCombinerInputsABCD = 0x2C;
			pixel_shader.definition.PSFinalCombinerInputsEFG = 0xD00;

			if (rasterizer_debug_options.shadow_debug_enabled)
			{
				pixel_shader.definition.PSFinalCombinerInputsABCD = 0xC;
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			}

			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_set_vertex_shader_permutation(_vsh_shadow_environment, vertex_buffer->type, shader_get_vertex_shader_permutation(shader));

			{
				real inverse_radius = 1.0f / local_shadow_bounding_radius;
				real inverse_depth = 1.0f / (local_shadow_bounding_radius * 4.0f);
				real inverse_fade_depth = 1.0f / (local_shadow_bounding_radius * 0.5f);
				real vsh_constants__shadow[VSH_CONSTANTS__SHADOW_COUNT][4] =
				{
					{
						local_shadow_matrix.forward.i * inverse_radius * 0.5f,
						local_shadow_matrix.forward.j * inverse_radius * 0.5f,
						local_shadow_matrix.forward.k * inverse_radius * 0.5f,
						(1.0f - dot_product3d(&local_shadow_matrix.forward, (real_vector3d const *)&local_shadow_matrix.position) * inverse_radius) * 0.5f
					},
					{
						local_shadow_matrix.left.i * inverse_radius * -0.5f,
						local_shadow_matrix.left.j * inverse_radius * -0.5f,
						local_shadow_matrix.left.k * inverse_radius * -0.5f,
						(dot_product3d(&local_shadow_matrix.left, (real_vector3d const *)&local_shadow_matrix.position) * inverse_radius + 1.0f) * 0.5f
					},
					{
						local_shadow_matrix.up.i * inverse_depth,
						local_shadow_matrix.up.j * inverse_depth,
						local_shadow_matrix.up.k * inverse_depth,
						-(dot_product3d(&local_shadow_matrix.up, (real_vector3d const *)&local_shadow_matrix.position) * inverse_depth)
					},
					{
						-(local_shadow_matrix.up.i * inverse_fade_depth),
						-(local_shadow_matrix.up.j * inverse_fade_depth),
						-(local_shadow_matrix.up.k * inverse_fade_depth),
						dot_product3d(&local_shadow_matrix.up, (real_vector3d const *)&local_shadow_matrix.position) * inverse_fade_depth
					},
					{ local_shadow_matrix.up.i, local_shadow_matrix.up.j, local_shadow_matrix.up.k, 0.0f }
				};

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SHADOW_OFFSET, vsh_constants__shadow, VSH_CONSTANTS__SHADOW_COUNT);
			}

			if (!local_shadow_target_cleared)
			{
				rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, FALSE, TRUE);
				local_shadow_target_cleared = TRUE;
			}

			local_shadow_drawing = TRUE;
		}

		rasterizer_set_stencil_mode(2);
		rasterizer_draw_dynamic_triangles_static_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_3C++;
			rasterizer_frame_statistics.unknown_38 += triangle_count;
			rasterizer_frame_statistics.unknown_34 += rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, first_triangle_index, triangle_count);
		}
	}
}

void _rasterizer_environment_shadow_end(
	void)
{
	match_assert(THIS_FILE, 555, global_d3d_device);

	if (!global_window_parameters.rasterizer_target && rasterizer_debug_options.draw_environment_shadows)
	{
		if (!local_shadow_model_drawn)
		{
			error(_error_silent, "### WARNING empty shadow has been cast");
		}

		if (!local_shadow_target_cleared)
		{
			rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);
			local_shadow_target_cleared= TRUE;
		}
	}
}

void _rasterizer_environment_shadows_end(
	void)
{
	rasterizer_profile_end(4);
}
