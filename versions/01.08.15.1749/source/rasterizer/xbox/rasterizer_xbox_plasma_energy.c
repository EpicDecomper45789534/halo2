/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_plasma_energy.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "shaders/shader_definitions.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_plasma_energy.c"

/* ---------- public code */

void rasterizer_plasma_energy_draw(
	struct transparent_geometry_group const *group)
{
	match_assert(THIS_FILE, 21, global_d3d_device);

	if (rasterizer_debug_options.plasma_energy_enabled)
	{
		struct _shader_transparent_plasma const *plasma = &((struct shader_transparent_plasma const *)shader_get_and_verify_type(group->shader, _shader_type_transparent_plasma))->plasma;
		real intensity = 1.0f;
		real offset = 0.0f;
		real_rgb_color const *tint_color = global_real_rgb_white;
		real_vector4d texture_transforms[6];
		real_vector4d color_constants[3];
		real primary_scale;
		real secondary_scale;
		real primary_time;
		real secondary_time;

		if (group->animation)
		{
			real const *values;

			if (group->animation->colors &&
				plasma->tint_color_source >= 1 && plasma->tint_color_source <= 4)
			{
				tint_color = &group->animation->colors[plasma->tint_color_source - 1];
			}

			values = group->animation->values;
			if (values)
			{
				if (plasma->intensity_source >= 1 && plasma->intensity_source <= 4)
				{
					intensity = (real)pow(values[plasma->intensity_source - 1], plasma->intensity_exponent);
				}
				if (plasma->offset_source >= 1 && plasma->offset_source <= 4)
				{
					offset = (real)pow(values[plasma->offset_source - 1], plasma->offset_exponent) * plasma->offset_amount;
				}
			}
		}

		rasterizer_set_texture(0, 1, 0, plasma->primary_noise_map.index, group->shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSW, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		rasterizer_set_texture(1, 1, 0, plasma->secondary_noise_map.index, group->shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader_permutation(15, rasterizer_transparent_geometry_get_primary_vertex_type(group), 0);

		match_assert(THIS_FILE, 105, plasma->primary_noise_map_animation_period!=0.0f);
		match_assert(THIS_FILE, 106, plasma->secondary_noise_map_animation_period!=0.0f);

		if (offset < 0.0005f)
		{
			offset = 0.0f;
		}

		primary_time = global_frame_parameters.game_time_sec / plasma->primary_noise_map_animation_period;
		texture_transforms[0].j = 0.0f;
		texture_transforms[0].k = offset;
		texture_transforms[1].i = 0.0f;
		texture_transforms[1].k = 0.0f;
		texture_transforms[2].i = 0.0f;
		texture_transforms[2].j = 0.0f;
		texture_transforms[3].j = 0.0f;
		texture_transforms[3].k = 0.0f;
		texture_transforms[4].i = 0.0f;
		texture_transforms[4].k = 0.0f;
		texture_transforms[5].i = 0.0f;
		texture_transforms[5].j = 0.0f;
		color_constants[0].i = 1.0f;
		color_constants[0].j = 1.0f;
		color_constants[0].k = 1.0f;
		color_constants[0].l = 1.0f;
		secondary_time = global_frame_parameters.game_time_sec / plasma->secondary_noise_map_animation_period;
		primary_scale = plasma->primary_noise_map_scale;
		secondary_scale = plasma->secondary_noise_map_scale;
		texture_transforms[0].i = primary_scale;
		texture_transforms[0].l = primary_time * plasma->primary_noise_map_animation_direction.i;
		texture_transforms[1].j = primary_scale;
		texture_transforms[1].l = primary_time * plasma->primary_noise_map_animation_direction.j;
		texture_transforms[2].k = primary_scale;
		texture_transforms[2].l = primary_time * plasma->primary_noise_map_animation_direction.k;
		texture_transforms[3].i = secondary_scale;
		texture_transforms[3].l = secondary_time * plasma->secondary_noise_map_animation_direction.i;
		texture_transforms[4].j = secondary_scale;
		texture_transforms[4].l = secondary_time * plasma->secondary_noise_map_animation_direction.j;
		texture_transforms[5].k = secondary_scale;
		texture_transforms[5].l = secondary_time * plasma->secondary_noise_map_animation_direction.k;
		color_constants[1].i = (plasma->view_perpendicular_color.red - plasma->view_parallel_color.red) * tint_color->red;
		color_constants[1].j = (plasma->view_perpendicular_color.green - plasma->view_parallel_color.green) * tint_color->green;
		color_constants[1].k = (plasma->view_perpendicular_color.blue - plasma->view_parallel_color.blue) * tint_color->blue;
		color_constants[1].l = (plasma->view_perpendicular_color.alpha - plasma->view_parallel_color.alpha) * intensity;
		color_constants[2].i = plasma->view_parallel_color.red * tint_color->red;
		color_constants[2].j = plasma->view_parallel_color.green * tint_color->green;
		color_constants[2].k = plasma->view_parallel_color.blue * tint_color->blue;
		color_constants[2].l = intensity * plasma->view_parallel_color.alpha;

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, texture_transforms, 6);
		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, color_constants, 3);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT3D, PS_TEXTUREMODES_PROJECT3D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_MSB);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_HALFBIAS_NEGATE, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_R0);
		pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_EXPAND_NORMAL);
		pixel_shader.definition.PSAlphaOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_MUX);
		pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V1, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE_HALF);
		pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);

		rasterizer_set_pixel_shader(&pixel_shader);
		rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
	}

	return;
}
