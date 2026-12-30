/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmap_group.h"
#include "cache/xbox_texture_cache.h"
#include "game/players.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_motion_sensor.c"

enum
{
	_rasterizer_vertex_register_texcoord = 4,
	_rasterizer_vertex_register_color = 9,
	_rasterizer_vertex_shader_screen2 = 4,
	_rasterizer_vertex_type_screen = 8,
	_rasterizer_target_motion_sensor = 4,
	VSH_CONSTANTS__SCREENPROJ_OFFSET = -68,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5
};

/* ---------- macros */

/* the texture coordinate of the sweep, which grows from the center */
#define SCALE_TCOORD(t) (theta * ((t) - 0.5f) + 0.5f)

/* ---------- globals */

static boolean rasterizer_motion_sensor_begin_said_to_draw;

/* ---------- public code */

void _rasterizer_hud_motion_sensor_blip_begin(
	void)
{
	struct bitmap_data *blip_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);
	struct bitmap_data *goo_map_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);

	match_assert(THIS_FILE, 27, global_d3d_device);

	rasterizer_motion_sensor_begin_said_to_draw = FALSE;

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		_texture_cache_bitmap_get_hardware_format(blip_texture, FALSE, TRUE) &&
		_texture_cache_bitmap_get_hardware_format(goo_map_texture, FALSE, TRUE))
	{
		rasterizer_motion_sensor_begin_said_to_draw = TRUE;

		rasterizer_set_target(_rasterizer_target_motion_sensor, 0, 0, 1, FALSE);
		rasterizer_set_texture_bitmap_data(0, blip_texture);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);

		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
		SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
		SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_ONE);
		SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader_permutation(_rasterizer_vertex_shader_screen2, _rasterizer_vertex_type_screen, 0);

		{
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 1.0f, 1.0f, 0.0f, 1.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);
	}

	return;
}

void _rasterizer_hud_motion_sensor_blip_draw(
	real_point2d const *blip_position,
	real fade,
	real radius,
	real_rgb_color const *blip_color,
	boolean custom)
{
	struct bitmap_data *blip_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_blip), 0);
	struct bitmap_data *goo_map_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_iface_map1), 0);

	match_assert(THIS_FILE, 109, global_d3d_device);

	rasterizer_set_texture_bitmap_data(0, custom ? goo_map_texture : blip_texture);

	if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		real blip_radius = 4.0f * (1.0f / 64.0f) * radius;
		real_point2d blip_draw_position;

		blip_draw_position.x = -blip_position->x / 32.0f;
		blip_draw_position.y = -blip_position->y / 32.0f;

		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, _rasterizer_vertex_register_color, blip_color->red*fade, blip_color->green*fade, blip_color->blue*fade, 1.0f);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, blip_draw_position.x - blip_radius, blip_draw_position.y + blip_radius);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, blip_draw_position.x + blip_radius, blip_draw_position.y + blip_radius);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, blip_draw_position.x + blip_radius, blip_draw_position.y - blip_radius);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1);
		IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, blip_draw_position.x - blip_radius, blip_draw_position.y - blip_radius);
		IDirect3DDevice8_End(global_d3d_device);
	}

	return;
}

void _rasterizer_hud_motion_sensor_blip_end(
	real_point2d const *center_point,
	real theta)
{
	boolean success = TRUE;
	struct bitmap_data *sweep_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep), 0);
	struct bitmap_data *sweep_mask_texture = bitmap_group_try_and_get_bitmap(interface_get_tag_index(_interface_bitmap_motion_sweep_mask), 0);

	match_assert(THIS_FILE, 156, global_d3d_device);

	if (rasterizer_debug_options.draw_hud_motion_sensor &&
		rasterizer_motion_sensor_begin_said_to_draw &&
		_texture_cache_bitmap_get_hardware_format(sweep_texture, FALSE, TRUE) &&
		_texture_cache_bitmap_get_hardware_format(sweep_mask_texture, FALSE, TRUE))
	{
		rasterizer_set_texture_bitmap_data(0, sweep_texture);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		SetTextureStageStateSmart(0, D3DTSS_BORDERCOLOR, D3DCOLOR_ARGB(70, 0, 0, 0));
		SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);

		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
		SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
		SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
		SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader_permutation(_rasterizer_vertex_shader_screen2, _rasterizer_vertex_type_screen, 0);

		{
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ 1.0f, 0.0f, 0.0f, 0.0f },
				{ 0.0f, 1.0f, 0.0f, 0.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 1.0f, 1.0f, 0.0f, 1.0f }
			};

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_V0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real const scale = 1.0f / 64.0f;
			real const scale2 = 1.0f / 32.0f;

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData4f(global_d3d_device, _rasterizer_vertex_register_color, 0.4588f, 0.7294f, 1.0f, 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, SCALE_TCOORD(1.0f), SCALE_TCOORD(0.0f)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, scale - (1+scale2), scale + (1+scale2)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, SCALE_TCOORD(0.0f), SCALE_TCOORD(0.0f)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, scale + (1+scale2), scale + (1+scale2)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, SCALE_TCOORD(0.0f), SCALE_TCOORD(1.0f)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, scale + (1+scale2), scale - (1+scale2)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, SCALE_TCOORD(1.0f), SCALE_TCOORD(1.0f)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, scale - (1+scale2), scale - (1+scale2)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_texture_bitmap_data(0, sweep_mask_texture);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
		SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real const scale = 1.0f / 64.0f;
			real const scale2 = 1.0f / 32.0f;

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData4f(global_d3d_device, _rasterizer_vertex_register_color, 0.4f, 0.8f, 0.4f, 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, 1.0f, 0.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, scale - (1+scale2), scale + (1+scale2)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, 0.0f, 0.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, scale + (1+scale2), scale + (1+scale2)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, 0.0f, 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, scale + (1+scale2), scale - (1+scale2)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, _rasterizer_vertex_register_texcoord, 1.0f, 1.0f));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, scale - (1+scale2), scale - (1+scale2)));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);
		rasterizer_set_target_as_texture(0, _rasterizer_target_motion_sensor, 0);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
		SetTextureStageStateSmart(0, D3DTSS_BORDERCOLOR, 0);

		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);
		SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
		SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader_permutation(_rasterizer_vertex_shader_screen2, _rasterizer_vertex_type_screen, 0);

		{
			short viewport_width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 1.0f, 1.0f, 0.0f, 1.0f }
			};

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			real radius = local_player_count() > 1 ? 32.0f : 42.0f;

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, center_point->x - radius, center_point->y - radius));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, center_point->x + radius, center_point->y - radius));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, center_point->x + radius, center_point->y + radius));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, 0, center_point->x - radius, center_point->y + radius));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
		}
	}
	else if (rasterizer_debug_options.draw_hud_motion_sensor && rasterizer_motion_sensor_begin_said_to_draw)
	{
		rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);
	}

	return;

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_hud_motion_sensor_blip_end failed");
	}
}
