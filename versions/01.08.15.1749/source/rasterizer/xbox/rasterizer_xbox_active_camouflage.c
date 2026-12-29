/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps_inlines.h"
#include "game/game_globals.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_active_camouflage.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_active_camouflage.c"

enum
{
	_rasterizer_vertex_register_position = 0,
	_rasterizer_vertex_register_texcoord = 4,
	_rasterizer_vertex_shader_screen2 = 35,
	_rasterizer_vertex_shader_model_active_camouflage_fallback = 44,
	_rasterizer_vertex_shader_model_active_camouflage = 38
};

/* ---------- macros */

#define LERP(a, b, t) ((1.0f - (t)) * (a) + (t) * (b))

/* ---------- globals */

static boolean local_active_camouflage_visibility_flag;
static boolean local_active_camouflage_debug_cached_flag;
static short local_active_camouflage_debug_cache_count;

/* ---------- public code */

void rasterizer_active_camouflage_set_visibility(
	boolean visibility)
{
	local_active_camouflage_visibility_flag = visibility;
	if (!visibility)
	{
		local_active_camouflage_debug_cache_count = 0;
		local_active_camouflage_debug_cached_flag = FALSE;
	}

	return;
}

void rasterizer_active_camouflage_cache_primary_render_target(
	void)
{
	match_assert(THIS_FILE, 41, global_d3d_device);

	if (rasterizer_debug_options.active_camouflage_enabled && local_active_camouflage_visibility_flag)
	{
		match_assert(THIS_FILE, 46, global_window_parameters.rasterizer_target==_rasterizer_target_render_primary);

		rasterizer_set_target_as_texture(0, _rasterizer_target_render_primary, 0);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);

		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZBIAS, 0);
		rasterizer_set_vertex_shader_permutation(_rasterizer_vertex_shader_screen2, _rasterizer_vertex_type_dynamic_screen, 0);

		{
			real vsh_constants__screenproj[5][4] =
			{
				{ 2.0f / 320, 0.0f, 0.0f, -1.0f - 1.0f / 320 },
				{ 0.0f, -2.0f / 240, 0.0f, 1.0f / 240 + 1.0f },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 1.0f, 1.0f, 0.0f, 1.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -68, vsh_constants__screenproj, 5);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		rasterizer_set_pixel_shader(&pixel_shader);
		rasterizer_set_target(_rasterizer_target_render_secondary, 0, 0, 0, FALSE);
		rasterizer_set_stencil_mode(0);

		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.y1);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_position, 0, 0);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y1);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_position, 320, 0);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_position, 320, 240);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.y0);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_position, 0, 240);
		IDirect3DDevice8_End(global_d3d_device);

		rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);
		rasterizer_set_stencil_mode(2);

		{
			rectangle2d bounds;

			bounds.x0 = 512;
			bounds.x1 = 640;
			bounds.y0 = local_active_camouflage_debug_cache_count * 96 + 96;
			bounds.y1 = local_active_camouflage_debug_cache_count * 96 + 192;
			rasterizer_secondary_render_target_debug(&bounds);
		}

		local_active_camouflage_debug_cache_count++;

		if (!rasterizer_debug_options.active_camouflage_multipass_enabled)
		{
			local_active_camouflage_visibility_flag = FALSE;
			local_active_camouflage_debug_cached_flag = TRUE;
		}
	}

	return;
}

void rasterizer_active_camouflage_draw(
	struct transparent_geometry_group const *group)
{
	match_assert(THIS_FILE, 152, group);
	match_assert(THIS_FILE, 153, group->shader);
	match_assert(THIS_FILE, 154, group->effect.type==_render_model_effect_type_active_camouflage);
	match_assert(THIS_FILE, 155, group->effect.intensity>0.0f);
	match_assert(THIS_FILE, 156, group->effect.intensity<=1.0f);
	match_assert(THIS_FILE, 157, global_d3d_device);

	if (rasterizer_debug_options.active_camouflage_enabled &&
		global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
	{
		struct shader_model const *shader = (struct shader_model const *)shader_get_and_verify_type(group->shader, _shader_type_model);

		match_assert(THIS_FILE, 164, local_active_camouflage_debug_cached_flag);
		match_assert(THIS_FILE, 165, !TEST_FLAG(group->geometry_flags, _rasterizer_geometry_no_queue_bit));

		if (TEST_FLAG(group->geometry_flags, _rasterizer_geometry_first_person_bit))
		{
			rasterizer_set_frustum_z(rasterizer_globals.z_near_first_person, rasterizer_globals.z_far_first_person);
		}

		if (group->effect.intensity==1.0f)
		{
			real_vector4d vsh_constants[3];

			rasterizer_set_texture(0, 0, 1, shader->model.base_map.index, group->shader_permutation_index);
			SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

			SetRenderStateSmart(D3DRS_CULLMODE, TEST_FLAG(shader->model.flags, _shader_model_two_sided_bit) ? D3DCULL_NONE : D3DCULL_CCW);
			SetRenderStateSmart(D3DRS_COLORWRITEENABLE, 0);
			SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ALPHATESTENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ALPHAREF, 127);
			SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZWRITEENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			SetRenderStateSmart(D3DRS_ZBIAS, 0);
			rasterizer_set_vertex_shader_permutation(_rasterizer_vertex_shader_model_active_camouflage_fallback, rasterizer_transparent_geometry_get_primary_vertex_type(group), 0);

			vsh_constants[0].i = shader->model.detail_map_scale;
			vsh_constants[0].j = shader->model.detail_map_scale * shader->model.detail_map_v_scale;
			vsh_constants[0].k = 1.0f;
			vsh_constants[0].l = 1.0f;
			vsh_constants[1].i = 1.0f;
			vsh_constants[1].j = 0.0f;
			vsh_constants[1].k = 0.0f;
			vsh_constants[1].l = 0.0f;
			vsh_constants[2].i = 0.0f;
			vsh_constants[2].j = 1.0f;
			vsh_constants[2].k = 0.0f;
			vsh_constants[2].l = 0.0f;

			shader_texture_animation_evaluate(&shader->model.animation, group->animation,
				group->model_base_map_scale.i * shader->model.map_scale.i,
				group->model_base_map_scale.j * shader->model.map_scale.j,
				0.0f, 0.0f, 0.0f, global_frame_parameters.game_time_sec, &vsh_constants[1], &vsh_constants[2]);

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
		}
		else
		{
			{
				struct rasterizer_model_begin_parameters parameters;

				parameters.geometry_flags = group->geometry_flags & FLAG(_rasterizer_geometry_first_person_bit);
				parameters.skinning.node_matrices = (real_matrix4x3 *)group->node_matrices;
				parameters.skinning.node_matrix_count = group->node_matrix_count;
				parameters.centroid = group->centroid;
				csmemset(&parameters.effect, 0, sizeof(parameters.effect));
				parameters.base_map_scale = group->model_base_map_scale;

				if (group->lighting)
				{
					csmemcpy(&parameters.lighting, group->lighting, sizeof(parameters.lighting));
				}
				else
				{
					csmemset(&parameters.lighting, 0, sizeof(parameters.lighting));
				}

				if (group->animation)
				{
					parameters.animation = *group->animation;
				}
				else
				{
					csmemset(&parameters.animation, 0, sizeof(parameters.animation));
				}

				rasterizer_profile_enable(FALSE);
				rasterizer_models_begin(FALSE);
				rasterizer_model_begin(&parameters, TRUE);
				rasterizer_model_draw(group->shader, group->shader_permutation_index, group->triangle_buffer, group->dynamic_triangle_buffer_index, group->triangle_count, group->vertex_buffers, group->dynamic_vertex_buffer_index);
				rasterizer_model_end();
				rasterizer_models_end();
				rasterizer_profile_enable(TRUE);
			}

			rasterizer_set_texture_direct(0, global_rasterizer_data->active_camouflage_distortion.index, 0);
			SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
			rasterizer_set_target_as_texture(2, _rasterizer_target_render_secondary, 0);
			SetTextureStageStateSmart(2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
			SetTextureStageStateSmart(2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
			SetTextureStageStateSmart(2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			SetTextureStageStateSmart(2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			SetTextureStageStateSmart(2, D3DTSS_MIPFILTER, D3DTEXF_POINT);

			SetRenderStateSmart(D3DRS_CULLMODE, TEST_FLAG(shader->model.flags, _shader_model_two_sided_bit) ? D3DCULL_NONE : D3DCULL_CCW);
			SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZWRITEENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_EQUAL);
			SetRenderStateSmart(D3DRS_ZBIAS, 0);

			if (group->effect.intensity<1.0f)
			{
				SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
				SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			}
			else
			{
				SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
			}

			rasterizer_set_vertex_shader_permutation(_rasterizer_vertex_shader_model_active_camouflage, rasterizer_transparent_geometry_get_primary_vertex_type(group), 0);

			{
				real_vector4d vsh_constants[3];
				real_rgb_color tint_color;

				tint_color.red = LERP(global_rasterizer_data->active_camouflage_tint_color.red, global_rasterizer_data->active_camouflage_hyper_stealth_tint_color.red, group->effect.parameter);
				tint_color.green = LERP(global_rasterizer_data->active_camouflage_tint_color.green, global_rasterizer_data->active_camouflage_hyper_stealth_tint_color.green, group->effect.parameter);
				tint_color.blue = LERP(global_rasterizer_data->active_camouflage_tint_color.blue, global_rasterizer_data->active_camouflage_hyper_stealth_tint_color.blue, group->effect.parameter);

				vsh_constants[0].i = LERP(global_rasterizer_data->active_camouflage_refraction_amount, global_rasterizer_data->active_camouflage_hyper_stealth_refraction_amount, group->effect.parameter) * group->effect.intensity;
				vsh_constants[0].j = LERP(global_rasterizer_data->active_camouflage_distance_falloff, global_rasterizer_data->active_camouflage_hyper_stealth_distance_falloff, group->effect.parameter);
				vsh_constants[0].k = 320.0f;
				vsh_constants[0].l = 240.0f;
				vsh_constants[1].i = 0.0f;
				vsh_constants[1].j = 0.0f;
				vsh_constants[1].k = 0.0f;
				vsh_constants[1].l = 0.0f;
				vsh_constants[2].i = tint_color.red;
				vsh_constants[2].j = tint_color.green;
				vsh_constants[2].k = tint_color.blue;
				vsh_constants[2].l = 0.0f;

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants, 3);
			}

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_ST, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSInputTexture = 0x0;
			pixel_shader.definition.PSDotMapping = 0x11;
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, 0);
			pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0);
			pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[0] = TEST_FLAG(global_rasterizer_data->active_camouflage_flags, 0) ?
				PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0) :
				PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerConstant0 = real_alpha_to_pixel32(group->effect.intensity);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
		}

		if (TEST_FLAG(group->geometry_flags, _rasterizer_geometry_first_person_bit))
		{
			rasterizer_set_frustum_z(0.0f, 0.0f);
		}
	}

	return;
}
