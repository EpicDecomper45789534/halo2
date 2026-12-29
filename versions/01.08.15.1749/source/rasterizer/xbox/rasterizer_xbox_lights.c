/* ---------- headers */

#include <xtl.h>

#include <math.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_globals.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_lights.c"

enum
{
	VSDE_VERTEX = 0,

	NUMBER_OF_SUN_GLOW_CONVOLUTION_PASSES = 4,
	NUMBER_OF_SUN_GLOW_DRAW_PASSES = 16,

	VSH_CONSTANTS__SCREENPROJ_OFFSET = -68,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5,

	VSH_CONSTANTS__TEXANIM_OFFSET = -81,
	VSH_CONSTANTS__TEXANIM_COUNT = 8
};

/* ---------- prototypes */

static boolean rasterizer_project_billboard(real_point3d const *point, real radius, real_point3d *projected_center, real_vector2d *projected_axes);
static void rasterizer_sun_glow_copy_source(real_rectangle2d const *bounds, short target);
static short rasterizer_sun_glow_convolve(short primary_target, short secondary_target, short pass_count);

/* ---------- public code */

void rasterizer_sun_glow_draw(
	struct rasterizer_lens_flare_submit_parameters const *flare)
{
	match_assert(THIS_FILE, 583, global_d3d_device);

	{
		real_vector3d direction;
		real brightness;

		vector_from_points3d(&global_window_parameters.camera.position, &flare->position, &direction);
		normalize3d(&direction);
		{
			real forward_dot= dot_product3d(&direction, &global_window_parameters.camera.forward);
			real cosine= (real)cos(0.25f*_pi);

			brightness= PIN((forward_dot - cosine)/(1.0f - cosine), 0.0f, 1.0f);
		}

		{
			short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4]=
			{
				{ 2.0f / viewport_width, 0.0f, 0.0f, -1.0f - 1.0f / viewport_width },
				{ 0.0f, -2.0f / viewport_height, 0.0f, 1.0f / viewport_height + 1.0f },
				{ 0.0f, 0.0f, 1.0f, 0.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
		}

		{
			real_point3d position;
			real_point3d center;
			real_vector2d axes;

			direction= uncompress_int32_to_real_vector3d(flare->compressed_direction);
			point_from_line3d(&flare->position, &direction, flare->definition->occlusion_radius, &position);

			if (rasterizer_project_billboard(&position, flare->definition->occlusion_radius, &center, &axes))
			{
				real_rectangle2d bounds;
				real_rectangle2d screen_bounds;

				center.x= (real)floor(center.x + 0.5f);
				center.y= (real)floor(center.y + 0.5f);

				bounds.x0= center.x - 32.0f;
				bounds.y0= center.y - 32.0f;
				bounds.x1= center.x + 32.0f;
				bounds.y1= center.y + 32.0f;

				screen_bounds.x0= global_window_parameters.camera.viewport_bounds.x0 + bounds.x0;
				screen_bounds.x1= global_window_parameters.camera.viewport_bounds.x0 + bounds.x1;
				screen_bounds.y0= global_window_parameters.camera.viewport_bounds.y0 + bounds.y0;
				screen_bounds.y1= global_window_parameters.camera.viewport_bounds.y0 + bounds.y1;

				if (screen_bounds.x0<global_window_parameters.camera.viewport_bounds.x1 &&
					screen_bounds.y0<global_window_parameters.camera.viewport_bounds.y1 &&
					screen_bounds.x1>global_window_parameters.camera.viewport_bounds.x0 &&
					screen_bounds.y1>global_window_parameters.camera.viewport_bounds.y0)
				{
					boolean success;
					short target;
					short pass;

					rasterizer_set_vertex_shader_permutation(0x48, 6, 0);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
					pixel_shader.definition.PSFinalCombinerConstant0= 0;
					pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
					rasterizer_set_pixel_shader(&pixel_shader);

					IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
					IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y0);
					IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y0);
					IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y1);
					IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y1);
					IDirect3DDevice8_End(global_d3d_device);

					rasterizer_set_vertex_shader_permutation(0x48, 6, 0);
					rasterizer_set_texture_direct(0, global_rasterizer_data->glow.index, 0);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
					pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2 | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
					rasterizer_set_pixel_shader(&pixel_shader);

					IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
					IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 0);
					IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y0, center.z, 1.0f);
					IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 0);
					IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y0, center.z, 1.0f);
					IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 1);
					IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y1, center.z, 1.0f);
					IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 1);
					IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y1, center.z, 1.0f);
					IDirect3DDevice8_End(global_d3d_device);

					success= TRUE;

					rasterizer_sun_glow_copy_source(&screen_bounds, _rasterizer_target_sun_glow_primary);
					rasterizer_sun_glow_copy_source(&screen_bounds, _rasterizer_target_sun_glow_secondary);
					target= rasterizer_sun_glow_convolve(_rasterizer_target_sun_glow_primary, _rasterizer_target_sun_glow_secondary, NUMBER_OF_SUN_GLOW_CONVOLUTION_PASSES);

					rasterizer_set_vertex_shader_permutation(0x48, 6, 0);
					rasterizer_set_target_as_texture(0, target, 0);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, 0);
					pixel_shader.definition.PSConstant0[0]= 0xb0b080;
					pixel_shader.definition.PSConstant1[0]= 0xffffff;
					pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1);
					pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
					rasterizer_set_pixel_shader(&pixel_shader);

					for (pass= 0; pass<NUMBER_OF_SUN_GLOW_DRAW_PASSES; pass++)
					{
						real fraction= (real)pass/NUMBER_OF_SUN_GLOW_DRAW_PASSES;
						real r= fraction*80.0f - 4.0f;

						RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, 0.0f, 0.0f, 0.0f, brightness/(real)(pass + 1)));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 0));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x0 - r, bounds.y0 - r));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 0));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x1 + r, bounds.y0 - r));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 1));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x1 + r, bounds.y1 + r));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 1));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, bounds.x0 - r, bounds.y1 + r));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
					}

					if (!success)
					{
						error(_error_silent, "### ERROR rasterizer_sun_glow_draw failed");
					}
				}
			}
		}
	}
}

/* ---------- private code */

static boolean rasterizer_project_billboard(
	real_point3d const *point,
	real radius,
	real_point3d *projected_center,
	real_vector2d *projected_axes)
{
	boolean result= FALSE;

	if (radius>0.0f)
	{
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
		real (*projection)[4]= global_window_parameters.frustum.projection_matrix;
		real_point3d p_view;
		real y;
		real z;
		real dx;
		real dy;

		matrix4x3_transform_point(&global_window_parameters.frustum.world_to_view, point, &p_view);

		y= projection[0][1]*p_view.x + projection[1][1]*p_view.y + projection[2][1]*p_view.z + projection[3][1];
		z= projection[0][2]*p_view.x + projection[1][2]*p_view.y + projection[2][2]*p_view.z + projection[3][2];
		dx= projection[0][0]*radius;
		dy= projection[1][1]*radius;

		if (z>0.0f)
		{
			real inverse_w= 1.0f/(projection[0][3]*p_view.x + projection[1][3]*p_view.y + projection[2][3]*p_view.z + projection[3][3]);

			projected_center->x= (((projection[0][0]*p_view.x + projection[1][0]*p_view.y + projection[2][0]*p_view.z + projection[3][0])*inverse_w + 1.0f)*viewport_width - 1.0f)*0.5f;
			projected_center->y= ((1.0f - inverse_w*y)*viewport_height - 1.0f)*0.5f;
			projected_center->z= (1.0f>inverse_w*z ? inverse_w*z : 1.0f);
			projected_axes->i= viewport_width*inverse_w*dx*0.5f;
			projected_axes->j= viewport_height*inverse_w*dy*0.5f;
			result= TRUE;
		}
	}

	return result;
}

static void rasterizer_sun_glow_copy_source(
	real_rectangle2d const *bounds,
	short target)
{
	match_assert(THIS_FILE, 323, bounds);
	match_assert(THIS_FILE, 324, global_d3d_device);

	rasterizer_set_target_as_texture(0, 0, 0);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
	rasterizer_set_texture_direct(1, global_rasterizer_data->glow.index, 0);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
	IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
	rasterizer_set_vertex_shader_permutation(0x00, 8, 0);

	{
		real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4]=
		{
			{ bounds->x1 - bounds->x0, 0.0f, 0.0f, bounds->x0 },
			{ 0.0f, bounds->y1 - bounds->y0, 0.0f, bounds->y0 },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f },
			{ 1.0f, 0.0f, 0.0f, 0.0f },
			{ 0.0f, 1.0f, 0.0f, 0.0f }
		};

		IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT);
	}

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
	pixel_shader.definition.PSConstant0[0]= 0xc0000000;
	pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1 | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
	pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
	pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
	rasterizer_set_pixel_shader(&pixel_shader);
	rasterizer_set_target(target, 0, 0, 0, FALSE);

	{
		real const scale= 1.0f/64.0f;
		real const mysterious_horizontal_offset= -1.0f/32.0f;

		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 0);
		D3DDevice_SetVertexData2f(VSDE_VERTEX, scale - 1.0f + mysterious_horizontal_offset, scale + 1.0f);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 0);
		D3DDevice_SetVertexData2f(VSDE_VERTEX, scale + 1.0f + mysterious_horizontal_offset, scale + 1.0f);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 1, 1);
		D3DDevice_SetVertexData2f(VSDE_VERTEX, scale + 1.0f + mysterious_horizontal_offset, scale - 1.0f);
		IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 1);
		D3DDevice_SetVertexData2f(VSDE_VERTEX, scale - 1.0f + mysterious_horizontal_offset, scale - 1.0f);
		IDirect3DDevice8_End(global_d3d_device);
	}

	rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);
}

static short rasterizer_sun_glow_convolve(
	short primary_target,
	short secondary_target,
	short pass_count)
{
	match_assert(THIS_FILE, 427, primary_target>=0 && primary_target<NUMBER_OF_RASTERIZER_TARGETS);
	match_assert(THIS_FILE, 428, secondary_target>=0 && secondary_target<NUMBER_OF_RASTERIZER_TARGETS);
	match_assert(THIS_FILE, 429, global_d3d_device);

	if (pass_count>0)
	{
		boolean success;
		short pass;

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ZERO);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
		rasterizer_set_vertex_shader_permutation(0x00, 8, 0);

		{
			real const offset= 1.0f/128.0f;
			real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4]=
			{
				{ 1.0f, 0.0f, 0.0f, -offset },
				{ 0.0f, 1.0f, 0.0f, -offset },
				{ 1.0f, 0.0f, 0.0f, offset },
				{ 0.0f, 1.0f, 0.0f, offset },
				{ 1.0f, 0.0f, 0.0f, -offset },
				{ 0.0f, 1.0f, 0.0f, offset },
				{ 1.0f, 0.0f, 0.0f, offset },
				{ 0.0f, 1.0f, 0.0f, -offset }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT);
		}

		success= TRUE;

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(2, 0);
		pixel_shader.definition.PSConstant0[0]= 0xff000000;
		pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE_HALF, PS_REGISTER_T1, PS_REGISTER_ONE_HALF);
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE_HALF, PS_REGISTER_T3, PS_REGISTER_ONE_HALF);
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		rasterizer_set_pixel_shader(&pixel_shader);

		for (pass= 0; pass<pass_count; pass++)
		{
			short source= (pass&1) ? secondary_target : primary_target;
			short destination= (pass&1) ? primary_target : secondary_target;
			real const scale= 1.0f/64.0f;
			real const mysterious_horizontal_offset= -1.0f/32.0f;
			short stage_index;

			for (stage_index= 0; stage_index<4; stage_index++)
			{
				rasterizer_set_target_as_texture(stage_index, source, 0);
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage_index, D3DTSS_MIPFILTER, D3DTEXF_POINT));
			}

			rasterizer_set_target(destination, 0, 0, 0, FALSE);
			pixel_shader.definition.PSConstant0[0]= (pass>0 ? 0x7f : 0xff)<<24;
			rasterizer_set_pixel_shader(&pixel_shader);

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

		rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);

		if (!success)
		{
			error(_error_silent, "### ERROR rasterizer_sun_glow_convolve failed");
		}
	}

	return (pass_count&1) ? secondary_target : primary_target;
}
