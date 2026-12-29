/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_text.c"

enum
{
	VSDE_VERTEX = 0
};

/* ---------- public code */

void rasterizer_text_begin(struct rasterizer_dynamic_screen_geometry_parameters const *parameters)
{
	match_assert(THIS_FILE, 13, global_d3d_device);

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		short map_index;

		match_assert(THIS_FILE, 18, parameters);
		match_assert(THIS_FILE, 20, parameters->map[0]);
		match_assert(THIS_FILE, 22, !parameters->map[2] || parameters->map[1]);
		match_assert(THIS_FILE, 24, !parameters->map[1] || !parameters->meter_parameters);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
		rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);

		{
			short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real_vector2d geometry_offset;
			real screenproj_constants[5][4];
			real screenproj2_constants[6][4];

			geometry_offset.i = parameters->offset ? parameters->offset->i * 2.0f / viewport_width : 0.0f;
			geometry_offset.j = parameters->offset ? parameters->offset->j * -2.0f / viewport_height : 0.0f;

			screenproj_constants[0][0] = 2.0f / viewport_width;
			screenproj_constants[0][1] = 0.0f;
			screenproj_constants[0][2] = 0.0f;
			screenproj_constants[0][3] = geometry_offset.i - (1.0f / viewport_width + 1.0f);
			screenproj_constants[1][0] = 0.0f;
			screenproj_constants[1][1] = -2.0f / viewport_height;
			screenproj_constants[1][2] = 0.0f;
			screenproj_constants[1][3] = 1.0f / viewport_height + geometry_offset.j + 1.0f;
			screenproj_constants[2][0] = 0.0f;
			screenproj_constants[2][1] = 0.0f;
			screenproj_constants[2][2] = 0.0f;
			screenproj_constants[2][3] = 0.5f;
			screenproj_constants[3][0] = 0.0f;
			screenproj_constants[3][1] = 0.0f;
			screenproj_constants[3][2] = 0.0f;
			screenproj_constants[3][3] = 1.0f;
			screenproj_constants[4][0] = parameters->map_texture_scale[0].i;
			screenproj_constants[4][1] = parameters->map_texture_scale[0].j;
			screenproj_constants[4][2] = 0.0f;
			screenproj_constants[4][3] = 1.0f;

			screenproj2_constants[0][0] = parameters->map_texture_scale[1].i;
			screenproj2_constants[0][1] = parameters->map_texture_scale[1].j;
			screenproj2_constants[0][2] = parameters->map_texture_scale[2].i;
			screenproj2_constants[0][3] = parameters->map_texture_scale[2].j;
			screenproj2_constants[1][0] = parameters->map_anchor_screen[0] ? 1.0f : 0.0f;
			screenproj2_constants[1][1] = parameters->map_anchor_screen[0] ? 0.0f : 1.0f;
			screenproj2_constants[1][2] = parameters->map_anchor_screen[1] ? 1.0f : 0.0f;
			screenproj2_constants[1][3] = parameters->map_anchor_screen[1] ? 0.0f : 1.0f;
			screenproj2_constants[2][0] = parameters->map_anchor_screen[2] ? 1.0f : 0.0f;
			screenproj2_constants[2][1] = parameters->map_anchor_screen[2] ? 0.0f : 1.0f;
			screenproj2_constants[2][2] = parameters->map_offset[0] ? parameters->map_offset[0]->x : 0.0f;
			screenproj2_constants[2][3] = parameters->map_offset[0] ? parameters->map_offset[0]->y : 0.0f;
			screenproj2_constants[3][0] = parameters->map_offset[1] ? parameters->map_offset[1]->x : 0.0f;
			screenproj2_constants[3][1] = parameters->map_offset[1] ? parameters->map_offset[1]->y : 0.0f;
			screenproj2_constants[3][2] = parameters->map_offset[2] ? parameters->map_offset[2]->x : 0.0f;
			screenproj2_constants[3][3] = parameters->map_offset[2] ? parameters->map_offset[2]->y : 0.0f;
			screenproj2_constants[4][0] = parameters->map_scale[0].i;
			screenproj2_constants[4][1] = parameters->map_scale[0].j;
			screenproj2_constants[4][2] = parameters->map_scale[1].i;
			screenproj2_constants[4][3] = parameters->map_scale[1].j;
			screenproj2_constants[5][0] = parameters->map_scale[2].i;
			screenproj2_constants[5][1] = parameters->map_scale[2].j;
			screenproj2_constants[5][2] = 0.0f;
			screenproj2_constants[5][3] = 0.0f;

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -68, screenproj_constants, 5);
			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -63, screenproj2_constants, 6);
		}

		for (map_index = 0; map_index < 3; map_index++)
		{
			if (!parameters->map[map_index])
			{
				break;
			}

			rasterizer_set_texture_bitmap_data(map_index, parameters->map[map_index]);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSU, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSV, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
		}

		rasterizer_set_vertex_shader_permutation(4, _rasterizer_vertex_type_dynamic_screen, 1);

		if (parameters->map[0])
		{
			real_argb_color tint_colors[3];

			csmemset(&pixel_shader, 0, sizeof(struct pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(parameters->map[0] != NULL, parameters->map[1] != NULL, parameters->map[2] != NULL, PS_TEXTUREMODES_NONE);

			tint_colors[0].rgb = parameters->map_tint[0] ? *parameters->map_tint[0] : *global_real_rgb_white;
			tint_colors[1].rgb = parameters->map_tint[1] ? *parameters->map_tint[1] : *global_real_rgb_white;
			tint_colors[2].rgb = parameters->map_tint[2] ? *parameters->map_tint[2] : *global_real_rgb_white;
			tint_colors[0].alpha = parameters->map_fade[0] ? *parameters->map_fade[0] : 1.0f;
			tint_colors[1].alpha = parameters->map_fade[1] ? *parameters->map_fade[1] : 1.0f;
			tint_colors[2].alpha = parameters->map_fade[2] ? *parameters->map_fade[2] : 1.0f;
			pixel_shader.definition.PSConstant0[0] = real_argb_color_to_pixel32(&tint_colors[0]);
			pixel_shader.definition.PSConstant1[0] = real_argb_color_to_pixel32(&tint_colors[1]);
			pixel_shader.definition.PSConstant0[1] = real_argb_color_to_pixel32(&tint_colors[2]);
			pixel_shader.definition.PSConstant0[4] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[5] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[6] = real_argb_color_to_pixel32(&parameters->plasma_fade);
			pixel_shader.definition.PSConstant0[7] = real_argb_color_to_pixel32(&parameters->plasma_fade);

			pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0, PS_REGISTER_T1, PS_REGISTER_C1);
			pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C1 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_T0, PS_REGISTER_T1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_C0, PS_REGISTER_T0, PS_REGISTER_V0);
			pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_T2, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);

			pixel_shader.definition.PSCombinerCount = 0x11102;
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		}

		rasterizer_set_pixel_shader(&pixel_shader);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_set_vertex_shader_permutation(4, _rasterizer_vertex_type_dynamic_screen, 0);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	}
}

void rasterizer_text_draw_character(struct dynamic_screen_vertex *vertices)
{
	boolean success;
	short vertex_index;

	match_assert(THIS_FILE, 216, global_d3d_device);

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
		success = TRUE;
		for (vertex_index = 0; vertex_index < 4; vertex_index++)
		{
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, vertices[vertex_index].color));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 4, vertices[vertex_index].texcoord.u, vertices[vertex_index].texcoord.v));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, vertices[vertex_index].position.x, vertices[vertex_index].position.y));
		}
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_text_draw_character failed");
		}
	}
}

void rasterizer_text_end(void)
{
}
