/* ---------- headers */

#include <xtl.h>

#include <math.h>

#include "bitmaps/bitmaps_inlines.h"
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_water.c"

enum
{
	MAXIMUM_WATER_RIPPLES = 4,
	MAXIMUM_WATER_MIPMAPS = 4,

	VSH_CONSTANTS__TEXSCALE_OFFSET = -84,
	VSH_CONSTANTS__TEXSCALE_COUNT = 3,

	VSH_CONSTANTS__TEXANIM_OFFSET = -81,
	VSH_CONSTANTS__TEXANIM_COUNT = 8
};

/* ---------- globals */

static boolean local_water_not_visible_for_frame;
static boolean local_water_visible_for_window;

/* ---------- public code */

void rasterizer_water_set_visibility_for_frame(
	boolean visible)
{
	local_water_not_visible_for_frame= !visible;
	local_water_visible_for_window= visible;
}

void rasterizer_water_set_visibility_for_window(
	boolean visible)
{
	local_water_visible_for_window= visible;
}

boolean rasterizer_water_get_visibility_for_window(
	void)
{
	return local_water_visible_for_window;
}

void rasterizer_water_build_bumpmap(
	struct shader const *shader)
{
	match_assert(THIS_FILE, 47, shader);
	match_assert(THIS_FILE, 48, global_d3d_device);

	if (rasterizer_debug_options.draw_water)
	{
		struct shader_transparent_water *water= (struct shader_transparent_water *)shader_get_and_verify_type(shader, 7);
		short mipmap_count= CEILING(water->water.ripple_mipmap_levels, MAXIMUM_WATER_MIPMAPS);
		struct shader_transparent_water_ripple ripples[MAXIMUM_WATER_RIPPLES];
		real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4];
		boolean success;
		short ripple_index;
		short stage;
		short mipmap_index;

		for (ripple_index= 0; ripple_index<MAXIMUM_WATER_RIPPLES; ripple_index++)
		{
			if (ripple_index<water->water.ripples.count)
			{
				ripples[ripple_index]= *TAG_BLOCK_GET_ELEMENT(&water->water.ripples, ripple_index, struct shader_transparent_water_ripple);
			}
			else
			{
				csmemset(&ripples[ripple_index], 0, sizeof(struct shader_transparent_water_ripple));
				ripples[ripple_index].map_repeats= 1;
			}
		}

		if (ripples[0].contibution_factor==0.0f && ripples[1].contibution_factor==0.0f)
		{
			ripples[1].contibution_factor= 1.0f;
		}

		if (ripples[2].contibution_factor==0.0f && ripples[3].contibution_factor==0.0f)
		{
			ripples[3].contibution_factor= 1.0f;
		}

		for (stage= 0; stage<MAXIMUM_WATER_RIPPLES; stage++)
		{
			rasterizer_set_texture(stage, 0, 3, stage<water->water.ripples.count ? water->water.ripple_maps.index : NONE, ripples[stage].map_index);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
		}

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
		rasterizer_set_vertex_shader_permutation(0x26, 8, 0);

		for (ripple_index= 0; ripple_index<MAXIMUM_WATER_RIPPLES; ripple_index++)
		{
			real cosine= (real)cos(ripples[ripple_index].animation_angle);
			real sine= (real)sin(ripples[ripple_index].animation_angle);
			real repeats;
			real distance;

			match_assert(THIS_FILE, 124, ripples[ripple_index].map_repeats>0);

			repeats= ripples[ripple_index].map_repeats;
			distance= global_frame_parameters.game_time_sec*ripples[ripple_index].animation_velocity;

			vsh_constants__texanim[2*ripple_index][0]= repeats;
			vsh_constants__texanim[2*ripple_index][1]= 0.0f;
			vsh_constants__texanim[2*ripple_index][2]= 0.0f;
			vsh_constants__texanim[2*ripple_index][3]= cosine*distance + ripples[ripple_index].map_offset.i;
			vsh_constants__texanim[2*ripple_index+1][0]= 0.0f;
			vsh_constants__texanim[2*ripple_index+1][1]= repeats;
			vsh_constants__texanim[2*ripple_index+1][2]= 0.0f;
			vsh_constants__texanim[2*ripple_index+1][3]= distance*sine + ripples[ripple_index].map_offset.j;
		}

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT);

		success= TRUE;

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY);
		pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1 | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE, PS_REGISTER_ONE_HALF, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		match_assert(THIS_FILE, 159, ripples[0].contibution_factor + ripples[1].contibution_factor>0.0f);
		match_assert(THIS_FILE, 160, ripples[2].contibution_factor + ripples[3].contibution_factor>0.0f);

		pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(ripples[0].contibution_factor/(ripples[0].contibution_factor + ripples[1].contibution_factor));
		pixel_shader.definition.PSConstant0[1]= real_alpha_to_pixel32(ripples[2].contibution_factor/(ripples[2].contibution_factor + ripples[3].contibution_factor));
		pixel_shader.definition.PSConstant0[2]= real_alpha_to_pixel32((ripples[0].contibution_factor + ripples[1].contibution_factor)/
			(ripples[0].contibution_factor + ripples[1].contibution_factor + ripples[2].contibution_factor + ripples[3].contibution_factor));
		rasterizer_set_pixel_shader(&pixel_shader);
		rasterizer_set_stencil_mode(0);

		for (mipmap_index= 0; mipmap_index<mipmap_count; mipmap_index++)
		{
			real offset;
			real double_offset;

			if (water->water.ripple_mipmap_levels>1)
			{
				pixel_shader.definition.PSFinalCombinerConstant0= real_alpha_to_pixel32((real)mipmap_index/(water->water.ripple_mipmap_levels - 1)*water->water.ripple_mipmap_fade_factor) | 0x8080ff;
			}
			else
			{
				pixel_shader.definition.PSFinalCombinerConstant0= 0x7f7fff;
			}

			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_set_target(6, mipmap_index, 0, 0, FALSE);

			offset= 1.0f/(0x80>>mipmap_index);
			double_offset= offset*2.0f;

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 0));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, offset - 1.0f + double_offset, offset + 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 0));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, double_offset + offset + 1.0f, offset + 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, double_offset + offset + 1.0f, offset - 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, offset - 1.0f + double_offset, offset - 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);
		rasterizer_set_stencil_mode(2);

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_water_build_bumpmap failed");
		}
	}
}

void rasterizer_water_draw(
	struct transparent_geometry_group const *group)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 238, group);
	match_assert(THIS_FILE, 239, global_d3d_device);

	if (rasterizer_debug_options.draw_water)
	{
		struct shader_transparent_water const *water= (struct shader_transparent_water const *)shader_get_and_verify_type(group->shader, 7);
		short permutation= shader_get_vertex_shader_permutation(group->shader);
		short vertex_type= rasterizer_transparent_geometry_get_primary_vertex_type(group);
		boolean depth_write;

		if (TEST_FLAG(water->water.flags, 3) && !(group->geometry_flags & 0x12))
		{
			SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_NONE);
			SetRenderStateSmart(D3DRS_COLORWRITEENABLE, 0);
			SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			SetRenderStateSmart(D3DRS_ZWRITEENABLE, TRUE);
			rasterizer_set_vertex_shader_permutation(0x14, vertex_type, permutation);
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
			return;
		}

		depth_write= !TEST_FLAG(group->geometry_flags, 4) && !TEST_FLAG(water->water.flags, 3);

		if (local_water_not_visible_for_frame)
		{
			rasterizer_water_build_bumpmap(group->shader);
			local_water_not_visible_for_frame= FALSE;
		}

		if (TEST_FLAG(water->water.flags, 0))
		{
			rasterizer_set_texture(0, 0, 1, water->water.base_map.index, group->shader_permutation_index);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
			rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
			SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_NONE);
			SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
			SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			SetRenderStateSmart(D3DRS_ZWRITEENABLE, depth_write);
			rasterizer_set_vertex_shader_permutation(0x14, vertex_type, permutation);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_CUBEMAP, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, 0);
			pixel_shader.definition.PSConstant0[0]= real_alpha_to_pixel32(water->water.view_perpendicular_tint_color.alpha);
			pixel_shader.definition.PSConstant1[0]= real_alpha_to_pixel32(water->water.view_parallel_tint_color.alpha);
			pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, PS_REGISTER_T1, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
			pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSAlphaInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSAlphaOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSFinalCombinerInputsABCD= 0;
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
		}

		if (TEST_FLAG(water->water.flags, 1))
		{
			rasterizer_set_texture(0, 0, 1, water->water.base_map.index, group->shader_permutation_index);
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
			SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_NONE);
			SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
			SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ZERO);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
			SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			SetRenderStateSmart(D3DRS_ZWRITEENABLE, depth_write);
			rasterizer_set_vertex_shader_permutation(0x14, vertex_type, permutation);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(TEST_FLAG(water->water.flags, 2) ? PS_REGISTER_FOG | PS_CHANNEL_ALPHA : PS_REGISTER_ZERO, PS_REGISTER_ONE, PS_REGISTER_T0, PS_REGISTER_ZERO);
			rasterizer_set_pixel_shader(&pixel_shader);
			rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
		}

		rasterizer_set_target_as_texture(0, 6, CEILING(water->water.ripple_mipmap_levels, MAXIMUM_WATER_MIPMAPS));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
		rasterizer_set_texture(3, 2, 0, water->water.reflection_map.index, group->shader_permutation_index);
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_NONE);
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, !TEST_FLAG(group->geometry_flags, 4));
		SetRenderStateSmart(D3DRS_SRCBLEND, TEST_FLAG(water->water.flags, 0) ? D3DBLEND_DESTALPHA : D3DBLEND_ONE);
		SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_ONE);
		SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
		SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		SetRenderStateSmart(D3DRS_ZWRITEENABLE, depth_write);
		rasterizer_set_vertex_shader_permutation(0x17, vertex_type, permutation);

		{
			real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4]=
			{
				{
					water->water.ripple_scale,
					water->water.ripple_scale,
					(real)cos(water->water.ripple_animation_angle)*water->water.ripple_animation_velocity*global_frame_parameters.game_time_sec,
					(real)sin(water->water.ripple_animation_angle)*water->water.ripple_animation_velocity*global_frame_parameters.game_time_sec
				},
				{ 0.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f, 0.0f }
			};

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOTPRODUCT, PS_TEXTUREMODES_DOT_RFLCT_SPEC);
		pixel_shader.definition.PSDotMapping= 0x111;
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T3, PS_REGISTER_T3, PS_REGISTER_C0, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);

		if (TEST_FLAG(water->water.flags, 2))
		{
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, 0);
			pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_T3);
			pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_FOG | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		}
		else
		{
			pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, 0);
			pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
			pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_EF_PROD, PS_REGISTER_T3, PS_REGISTER_ZERO);
			pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		}

		if (magnitude3d(&group->plane.n)>0.0f)
		{
			real f= PIN(-dot_product3d(&global_window_parameters.camera.forward, &group->plane.n), 0.0f, 1.0f);
			real u= 1.0f - f;
			real_rgb_color color;

			color.red= u*water->water.view_parallel_tint_color.red + f*water->water.view_perpendicular_tint_color.red;
			color.green= u*water->water.view_parallel_tint_color.green + f*water->water.view_perpendicular_tint_color.green;
			color.blue= u*water->water.view_parallel_tint_color.blue + f*water->water.view_perpendicular_tint_color.blue;
			pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32(&color);
		}
		else
		{
			pixel_shader.definition.PSConstant0[0]= 0xffffff;
		}

		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real mipmap_lod_bias= -water->water.ripple_mipmap_lod_bias;

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPMAPLODBIAS, *(DWORD *)&mipmap_lod_bias));
		}

		rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
		RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPMAPLODBIAS, 0));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_water_draw failed");
	}
}
