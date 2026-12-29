/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cseries/errors.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_screen_effect.c"

enum
{
	VSDE_VERTEX = 0,

	RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH= 640,
	RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT= 480
};

enum
{
	RASTERIZER_MAXIMUM_COMBINER_STAGES = 8,
	k_maximum_texture_stages = 4
};

/* ---------- private code */

static real_vector2d __reciprocal_vector2d(
	real_vector2d const *v)
{
	real_vector2d result;

	match_assert(THIS_FILE, 24, v);
	match_assert(THIS_FILE, 25, v->i!=0.0f && v->j!=0.0f);

	result.i = 1.0f / v->i;
	result.j = 1.0f / v->j;

	return result;
}

static void rasterizer_screen_effect_set_texture_transforms(
	struct rasterizer_screen_effect_parameters const *parameters,
	short pass,
	short pass_count)
{
	match_assert(THIS_FILE, 39, parameters);
	match_assert(THIS_FILE, 40, global_d3d_device);

	{
		struct bitmap_data const *stage0_map;
		struct bitmap_data const *stage1_map;
		struct bitmap_data const *stage2_map;
		struct bitmap_data const *stage3_map;
		real_vector2d stage0_size;
		real_vector2d stage1_size;
		real_vector2d stage2_size;
		real_vector2d stage3_size;
		real_vector2d default_scale;
		real_vector2d stage0_scale;
		real_vector2d stage1_scale;
		real_vector2d stage2_scale;
		real_vector2d stage3_scale;
		struct bitmap_data viewport_bitmap =
		{
			BITMAP_SIGNATURE,
			global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0,
			global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0,
			1,
			_bitmap_type_2d,
			NONE,
			FLAG(_bitmap_linear_bit)
		};

		stage0_map = parameters->convolution_mask && (pass>0 || pass_count == 1 || parameters->convolution_type != _rasterizer_screen_effect_convolution_type_none) ? parameters->convolution_mask : &viewport_bitmap;
		stage1_map = parameters->video_on ? parameters->video_scanline_map : &viewport_bitmap;
		stage2_map = parameters->video_on ? parameters->video_noise_map : &viewport_bitmap;
		stage3_map = &viewport_bitmap;

		stage0_size.i = (real)stage0_map->width;
		stage0_size.j = (real)stage0_map->height;
		stage1_size.i = (real)stage1_map->width;
		stage1_size.j = (real)stage1_map->height;
		stage2_size.i = (real)stage2_map->width;
		stage2_size.j = (real)stage2_map->height;
		stage3_size.i = (real)stage3_map->width;
		stage3_size.j = (real)stage3_map->height;
		default_scale.i = 1.0f;
		default_scale.j = 1.0f;

		stage0_scale = TEST_FLAG(stage0_map->flags, _bitmap_linear_bit) ? default_scale : __reciprocal_vector2d(&stage0_size);
		stage1_scale = TEST_FLAG(stage1_map->flags, _bitmap_linear_bit) ? default_scale : __reciprocal_vector2d(&stage1_size);
		stage2_scale = TEST_FLAG(stage2_map->flags, _bitmap_linear_bit) ? default_scale : __reciprocal_vector2d(&stage2_size);
		stage3_scale = TEST_FLAG(stage3_map->flags, _bitmap_linear_bit) ? default_scale : __reciprocal_vector2d(&stage3_size);

		{
			real vsh_constants__texanim[8][4] =
			{
				{ stage0_scale.i, 0.0f, 0.0f, (1.0f + stage0_size.i - (real)viewport_bitmap.width) * stage0_scale.i * 0.5f },
				{ 0.0f, stage0_scale.j, 0.0f, (1.0f + stage0_size.j - (real)viewport_bitmap.height) * stage0_scale.j * 0.5f },
				{ stage1_scale.i, 0.0f, 0.0f, (1.0f + stage1_size.i - (real)viewport_bitmap.width) * stage1_scale.i * 0.5f },
				{ 0.0f, stage1_scale.j, 0.0f, (1.0f + stage1_size.j - (real)viewport_bitmap.height) * stage1_scale.j * 0.5f },
				{ stage2_scale.i, 0.0f, 0.0f, (1.0f + stage2_size.i - (real)viewport_bitmap.width) * stage2_scale.i * 0.5f },
				{ 0.0f, stage2_scale.j, 0.0f, (1.0f + stage2_size.j - (real)viewport_bitmap.height) * stage2_scale.j * 0.5f },
				{ stage3_scale.i, 0.0f, 0.0f, (1.0f + stage3_size.i - (real)viewport_bitmap.width) * stage3_scale.i * 0.5f },
				{ 0.0f, stage3_scale.j, 0.0f, (1.0f + stage3_size.j - (real)viewport_bitmap.height) * stage3_scale.j * 0.5f }
			};
			point2d mask_center;

			mask_center.x = (global_window_parameters.camera.viewport_bounds.x1 + global_window_parameters.camera.viewport_bounds.x0) / 2 - (global_window_parameters.camera.window_bounds.x1 + global_window_parameters.camera.window_bounds.x0) / 2;
			mask_center.y = (global_window_parameters.camera.viewport_bounds.y1 + global_window_parameters.camera.viewport_bounds.y0) / 2 - (global_window_parameters.camera.window_bounds.y1 + global_window_parameters.camera.window_bounds.y0) / 2;

			if (stage0_map == &viewport_bitmap)
			{
				vsh_constants__texanim[0][3] += (real)global_window_parameters.camera.viewport_bounds.x0;
				vsh_constants__texanim[1][3] += (real)global_window_parameters.camera.viewport_bounds.y0;
			}
			else if (stage0_map == parameters->convolution_mask)
			{
				vsh_constants__texanim[0][3] += (real)mask_center.x * stage0_scale.i;
				vsh_constants__texanim[1][3] += (real)mask_center.y * stage0_scale.j;
			}

			if (stage1_map == &viewport_bitmap)
			{
				vsh_constants__texanim[2][3] += (real)global_window_parameters.camera.viewport_bounds.x0;
				vsh_constants__texanim[3][3] += (real)global_window_parameters.camera.viewport_bounds.y0;
			}
			else if (stage1_map == parameters->convolution_mask)
			{
				vsh_constants__texanim[2][3] += (real)mask_center.x * stage1_scale.i;
				vsh_constants__texanim[3][3] += (real)mask_center.y * stage1_scale.j;
			}

			if (parameters->convolution_type == _rasterizer_screen_effect_convolution_type_blur)
			{
				real radius = parameters->convolution_radius;

				match_assert(THIS_FILE, 105, !parameters->video_on);
				match_vassert(THIS_FILE, 177, (short)main_get_window_count()<=1, "main_get_window_count()<=1");

				vsh_constants__texanim[0][3] += parameters->convolution_mask ? 0.0f : stage0_scale.i * radius;
				vsh_constants__texanim[1][3] += parameters->convolution_mask ? 0.0f : stage0_scale.j * radius;
				vsh_constants__texanim[2][3] += -radius * stage1_scale.i;
				vsh_constants__texanim[3][3] += -radius * stage1_scale.j;
				vsh_constants__texanim[4][3] += radius * stage2_scale.i;
				vsh_constants__texanim[5][3] += -radius * stage2_scale.j;
				vsh_constants__texanim[6][3] += -radius * stage3_scale.i;
				vsh_constants__texanim[7][3] += radius * stage3_scale.j;
			}
			else if (parameters->convolution_type == _rasterizer_screen_effect_convolution_type_warp)
			{
				real radius = parameters->convolution_radius;
				real radius0 = parameters->convolution_mask ? 0.0f : -radius;
				real radius1 = 0.0f;
				real radius2 = radius;
				real radius3 = parameters->convolution_mask ? -radius : 2.0f * radius;

				match_assert(THIS_FILE, 126, !parameters->video_on);
				match_vassert(THIS_FILE, 199, (short)main_get_window_count()<=1, "main_get_window_count()<=1");

				vsh_constants__texanim[0][0] *= 1.0f - radius0 / stage0_size.i;
				vsh_constants__texanim[1][1] *= 1.0f - radius0 / stage0_size.j;
				vsh_constants__texanim[2][0] *= 1.0f - radius1 / stage1_size.i;
				vsh_constants__texanim[3][1] *= 1.0f - radius1 / stage1_size.j;
				vsh_constants__texanim[4][0] *= 1.0f - radius2 / stage2_size.i;
				vsh_constants__texanim[5][1] *= 1.0f - radius2 / stage2_size.j;
				vsh_constants__texanim[6][0] *= 1.0f - radius3 / stage3_size.i;
				vsh_constants__texanim[7][1] *= 1.0f - radius3 / stage3_size.j;
				vsh_constants__texanim[0][3] += 0.5f * radius0;
				vsh_constants__texanim[1][3] += 0.5f * radius0;
				vsh_constants__texanim[2][3] += 0.5f * radius1;
				vsh_constants__texanim[3][3] += 0.5f * radius1;
				vsh_constants__texanim[4][3] += 0.5f * radius2;
				vsh_constants__texanim[5][3] += 0.5f * radius2;
				vsh_constants__texanim[6][3] += 0.5f * radius3;
				vsh_constants__texanim[7][3] += 0.5f * radius3;
			}
			else if (pass == 1 && parameters->video_on)
			{
				match_vassert(THIS_FILE, 223, (short)main_get_window_count()<=1, "main_get_window_count()<=1");

				{
					real random = real_local_random();

					vsh_constants__texanim[4][3] += stage2_scale.i * random * stage2_size.i;
				}
				{
					real random = real_local_random();

					vsh_constants__texanim[5][3] += stage2_scale.j * random * stage2_size.j;
				}
			}

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, vsh_constants__texanim, 8);
		}
	}

	return;
}

/* ---------- public code */

void _rasterizer_screen_effect(
	struct rasterizer_screen_effect_parameters const *parameters)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 176, global_d3d_device);

	rasterizer_profile_begin(26);

	parameters = rasterizer_screen_effect_get_cinematic_parameters(parameters);

	if (parameters &&
		(parameters->convolution_type != _rasterizer_screen_effect_convolution_type_none ||
		parameters->convolution_mask ||
		parameters->filter_light_enhancement_intensity > 0.0f ||
		parameters->filter_desaturation_intensity > 0.0f ||
		parameters->video_on) &&
		rasterizer_debug_options.screen_effects_enabled &&
		global_window_parameters.rasterizer_target == _rasterizer_target_render_primary &&
		(short)main_get_window_count() == 1)
	{
		short pass;
		short pass_count = 2 * (parameters->convolution_extra_passes + 1);

		match_assert(THIS_FILE, 198, global_window_parameters.camera.viewport_bounds.x0==0);
		match_assert(THIS_FILE, 199, global_window_parameters.camera.viewport_bounds.y0==0);
		match_assert(THIS_FILE, 200, global_window_parameters.camera.viewport_bounds.x1==RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH);
		match_assert(THIS_FILE, 201, global_window_parameters.camera.viewport_bounds.y1==RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT);

		if (parameters->video_on)
		{
			match_vassert(THIS_FILE, 207, parameters->video_scanline_map, "video effect must specify scanline map");
			match_vassert(THIS_FILE, 208, parameters->video_noise_map, "video effect must specify noise map");
			match_vassert(THIS_FILE, 209, parameters->convolution_extra_passes == 0, "video effect cannot specify extra convolution passes");
			match_vassert(THIS_FILE, 210, parameters->convolution_type == _rasterizer_screen_effect_convolution_type_none, "video effect cannot specify convolution type");
			match_vassert(THIS_FILE, 211, parameters->convolution_radius == 0.0f, "video effect cannot specify nonzero convolution radius");
			match_vassert(THIS_FILE, 212, !parameters->convolution_mask, "video effect cannot specify convolution mask");
		}

		if (parameters->convolution_type == _rasterizer_screen_effect_convolution_type_blur)
		{
			match_vassert(THIS_FILE, 217, !parameters->convolution_mask, "blur effect cannot specify convolution mask");
		}

		rasterizer_set_vertex_shader_permutation(0, _rasterizer_vertex_type_dynamic_screen, 0);

		for (pass = 0; pass < pass_count; pass++)
		{
			short source_target;
			short destination_target;

			if (pass_count == 1)
			{
				match_assert(THIS_FILE, 313, pass==0);
				source_target = NONE;
				destination_target = NONE;
			}
			else if ((pass & 1) == 0)
			{
				source_target = _rasterizer_target_render_primary;
				destination_target = _rasterizer_target_water;
			}
			else
			{
				source_target = _rasterizer_target_water;
				destination_target = _rasterizer_target_render_primary;
			}

			if ((pass & 1) && parameters->video_on)
			{
				match_assert(THIS_FILE, 243, pass==1);

				rasterizer_set_target_as_texture(0, source_target, 0);
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_POINT));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_POINT));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_POINT));

				rasterizer_set_texture_bitmap_data(1, parameters->video_scanline_map);
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_POINT));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_POINT));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_POINT));

				match_vassert(THIS_FILE, 260, !TEST_FLAG(parameters->video_noise_map->flags, _bitmap_linear_bit), "video effect noise map cannot be in linear format");
				rasterizer_set_texture_bitmap_data(2, parameters->video_noise_map);
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_POINT));
			}
			else
			{
				short stage;

				for (stage = 0; stage < k_maximum_texture_stages; stage++)
				{
					if (parameters->convolution_type == _rasterizer_screen_effect_convolution_type_none)
					{
						if (pass_count == 1)
						{
							match_assert(THIS_FILE, 371, pass==0);

							if (stage == 0)
							{
								rasterizer_set_texture_bitmap_data(stage, parameters->convolution_mask);
							}
							else
							{
								continue;
							}
						}
						else if (pass == 0)
						{
							if (stage == 0)
							{
								rasterizer_set_target_as_texture(stage, source_target, 0);
							}
							else
							{
								continue;
							}
						}
						else if (pass == 1)
						{
							if (parameters->convolution_mask)
							{
								if (stage == 0)
								{
									rasterizer_set_texture_bitmap_data(stage, parameters->convolution_mask);
								}
								else if (stage == 1)
								{
									rasterizer_set_target_as_texture(stage, source_target, 0);
								}
								else
								{
									continue;
								}
							}
							else
							{
								if (stage == 0)
								{
									rasterizer_set_target_as_texture(stage, source_target, 0);
								}
								else
								{
									continue;
								}
							}
						}
						else
						{
							match_vassert(THIS_FILE, 298, FALSE, "### ERROR non-convolution effect tried to render more than 2 passes");
						}
					}
					else
					{
						if (parameters->convolution_mask)
						{
							if (stage == 0)
							{
								rasterizer_set_texture_bitmap_data(stage, parameters->convolution_mask);
							}
							else if (stage == 1)
							{
								rasterizer_set_target_as_texture(stage, source_target, 0);
							}
							else if (stage == 2)
							{
								rasterizer_set_target_as_texture(stage, source_target, 0);
							}
							else if (stage == 3)
							{
								rasterizer_set_target_as_texture(stage, source_target, 0);
							}
							else
							{
								continue;
							}
						}
						else
						{
							if (stage == 0)
							{
								rasterizer_set_target_as_texture(stage, source_target, 0);
							}
							else if (stage == 1)
							{
								rasterizer_set_target_as_texture(stage, source_target, 0);
							}
							else if (stage == 2)
							{
								rasterizer_set_target_as_texture(stage, source_target, 0);
							}
							else if (stage == 3)
							{
								rasterizer_set_target_as_texture(stage, source_target, 0);
							}
							else
							{
								continue;
							}
						}
					}

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, stage, D3DTSS_MIPFILTER, D3DTEXF_POINT));
				}
			}

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_FALSE));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0));

			rasterizer_screen_effect_set_texture_transforms(parameters, pass, pass_count);

			if (destination_target != NONE)
			{
				rasterizer_set_target(destination_target, 0, 0, 0, FALSE);
			}

			if (parameters->video_on)
			{
				csmemset(&pixel_shader, 0, sizeof(pixel_shader));

				if (pass == 0)
				{
					pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
					pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
				}
				else if (pass == 1)
				{
					long video_overbright_table[NUMBER_OF_RASTERIZER_SCREEN_EFFECT_VIDEO_OVERBRIGHT_MODES] = { PS_COMBINEROUTPUT_IDENTITY, PS_COMBINEROUTPUT_SHIFTLEFT_1, PS_COMBINEROUTPUT_SHIFTLEFT_2 };

					pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
					pixel_shader.definition.PSConstant0[0] = real_alpha_to_pixel32(PIN(parameters->video_noise_intensity, 0.0f, 1.0f));
					pixel_shader.definition.PSAlphaInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2 | PS_CHANNEL_ALPHA);
					pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
					pixel_shader.definition.PSRGBInputs[0] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ONE, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T2);
					pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
					pixel_shader.definition.PSRGBInputs[1] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T1, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_T1 | PS_CHANNEL_ALPHA);
					pixel_shader.definition.PSRGBOutputs[1] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_V0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
					pixel_shader.definition.PSRGBInputs[2] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSRGBOutputs[2] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
					match_assert(THIS_FILE, 394, parameters->video_overbright_mode>=0 && parameters->video_overbright_mode<NUMBER_OF_RASTERIZER_SCREEN_EFFECT_VIDEO_OVERBRIGHT_MODES);
					pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_T0, PS_REGISTER_ONE);
					pixel_shader.definition.PSRGBOutputs[3] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_T0, PS_REGISTER_DISCARD, video_overbright_table[parameters->video_overbright_mode]);
					pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R1, PS_REGISTER_T0, PS_REGISTER_ZERO);
					pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0, PS_REGISTER_ZERO);

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_INVSRCALPHA));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ZERO));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
				}
				else
				{
					match_vassert(THIS_FILE, 410, FALSE, "### ERROR video effect tried to render more than 2 passes");
				}

				rasterizer_set_pixel_shader(&pixel_shader);
			}
			else
			{
				short combiner_count = 0;

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));

				if (parameters->convolution_type == _rasterizer_screen_effect_convolution_type_none)
				{
					if (pass_count == 1)
					{
						match_assert(THIS_FILE, 529, pass==0);

						pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0, PS_REGISTER_ZERO);
						pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
					}
					else if (pass == 0)
					{
						pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
					}
					else if (pass == 1)
					{
						if (parameters->convolution_mask)
						{
							pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
							pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T1, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
							pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
							combiner_count++;
							pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0, PS_REGISTER_ZERO);
							pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
						}
						else
						{
							pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
							pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
							pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
							combiner_count++;
							pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
							pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
						}
					}
					else
					{
						match_vassert(THIS_FILE, 464, FALSE, "### ERROR non-convolution effect tried to render more than 2 passes");
					}
				}
				else
				{
					if (parameters->convolution_mask)
					{
						pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_ONE);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSConstant0[combiner_count] = real_alpha_to_pixel32(1.0f / 3.0f);
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_T3 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE, PS_REGISTER_ONE_HALF, PS_REGISTER_ONE);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_T1, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0, PS_REGISTER_ZERO);
						pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
					}
					else
					{
						pixel_shader.definition.PSTextureModes = PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_ONE);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
						combiner_count++;
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_INPUTMAPPING_HALFBIAS_NORMAL, PS_REGISTER_ONE);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
						combiner_count++;
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
						combiner_count++;
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_SIGNED_IDENTITY, PS_REGISTER_ONE, PS_REGISTER_ONE_HALF, PS_REGISTER_ONE);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
					}
				}

				{
					long light_enhancement_input = parameters->filter_light_enhancement_uses_convolution_mask ? PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NEGATE : PS_REGISTER_ONE;
					long desaturation_input = parameters->filter_desaturation_uses_convolution_mask ? PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NEGATE : PS_REGISTER_ONE;

					pixel_shader.definition.PSConstant0[combiner_count] = real_alpha_to_pixel32(parameters->filter_light_enhancement_intensity);
					pixel_shader.definition.PSConstant1[combiner_count] = real_alpha_to_pixel32(parameters->filter_desaturation_intensity);
					pixel_shader.definition.PSAlphaInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_C0 | PS_CHANNEL_ALPHA, light_enhancement_input, PS_REGISTER_C1 | PS_CHANNEL_ALPHA, desaturation_input);
					pixel_shader.definition.PSAlphaOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);

					if (pass == pass_count - 1 && parameters->filter_light_enhancement_intensity > 0.0f)
					{
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_IDENTITY);
						combiner_count++;
						pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_ZERO);
						pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, parameters->convolution_mask ? PS_REGISTER_T0 : PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					}

					if (pass == pass_count - 1 && parameters->filter_desaturation_intensity > 0.0f)
					{
						real_rgb_color gray = { 1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f };

						if (parameters->filter_light_enhancement_intensity > 0.0f)
						{
							pixel_shader.definition.PSConstant0[combiner_count] = real_alpha_to_pixel32(parameters->filter_light_enhancement_intensity);
							pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_R0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_R1 | PS_INPUTMAPPING_UNSIGNED_INVERT);
							pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
							combiner_count++;
						}

						pixel_shader.definition.PSConstant0[combiner_count] = real_rgb_color_to_pixel32(&gray);
						pixel_shader.definition.PSRGBInputs[combiner_count] = PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_C0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						pixel_shader.definition.PSRGBOutputs[combiner_count] = PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_AB_DOT_PRODUCT);
						combiner_count++;

						if (parameters->filter_desaturation_is_additive)
						{
							pixel_shader.definition.PSFinalCombinerConstant0 = real_rgb_color_to_pixel32(&parameters->filter_desaturation_tint);
							pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_R0);
							pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R1, parameters->convolution_mask ? PS_REGISTER_T0 : PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						}
						else
						{
							pixel_shader.definition.PSFinalCombinerConstant0 = real_rgb_color_to_pixel32(&parameters->filter_desaturation_tint);
							pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_EF_PROD, PS_REGISTER_R0, PS_REGISTER_ZERO);
							pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R1, parameters->convolution_mask ? PS_REGISTER_T0 : PS_REGISTER_ZERO, PS_REGISTER_ZERO);
						}
					}
				}

				match_assert(THIS_FILE, 585, combiner_count<=RASTERIZER_MAXIMUM_COMBINER_STAGES);
				pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(combiner_count, PS_COMBINERCOUNT_MUX_LSB) | PS_COMBINERCOUNT(0, PS_COMBINERCOUNT_UNIQUE_C0) | PS_COMBINERCOUNT(0, PS_COMBINERCOUNT_UNIQUE_C1);
				rasterizer_set_pixel_shader(&pixel_shader);

				if (pass_count == 1)
				{
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_INVSRCALPHA));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ZERO));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
				}
				else if (pass == pass_count - 1)
				{
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_INVSRCALPHA);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ZERO);
					IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
				}
			}

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, -1, -1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH, RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, 1, -1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH, 0));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, 1, 1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, 4, 0, 0));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexData2s(global_d3d_device, VSDE_VERTEX, -1, 1));
			RASTERIZER_XBOX_CALL(IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);
	}

	rasterizer_profile_end(26);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_screen_effect failed");
	}

	return;
}

void _rasterizer_screen_flash(
	void)
{
	match_assert(THIS_FILE, 631, global_d3d_device);

	rasterizer_profile_begin(28);

	if (rasterizer_debug_options.screen_flash_enabled && global_window_parameters.screen_flash.type)
	{
		real_argb_color color;
		real_argb_color inverse;
		pixel32 color_pixel;
		pixel32 inverse_pixel;
		unsigned long final_combiner_abcd;
		unsigned long final_combiner_color;

		color.alpha = global_window_parameters.screen_flash.color.alpha * global_window_parameters.screen_flash.intensity;
		color.red = global_window_parameters.screen_flash.color.red * global_window_parameters.screen_flash.intensity;
		color.green = global_window_parameters.screen_flash.color.green * global_window_parameters.screen_flash.intensity;
		color.blue = global_window_parameters.screen_flash.color.blue * global_window_parameters.screen_flash.intensity;
		inverse.alpha = global_window_parameters.screen_flash.color.alpha * global_window_parameters.screen_flash.intensity;
		inverse.red = (1.0f - global_window_parameters.screen_flash.color.red) * global_window_parameters.screen_flash.intensity;
		inverse.green = (1.0f - global_window_parameters.screen_flash.color.green) * global_window_parameters.screen_flash.intensity;
		inverse.blue = (1.0f - global_window_parameters.screen_flash.color.blue) * global_window_parameters.screen_flash.intensity;

		color_pixel = real_argb_color_to_pixel32(&color);
		inverse_pixel = real_argb_color_to_pixel32(&inverse);

		final_combiner_abcd = 0;
		final_combiner_color = 0;

		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, TRUE);

		switch (global_window_parameters.screen_flash.type)
		{
		case 1:
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			final_combiner_abcd = 0x1200000;
			final_combiner_color = 0x11200000;
			break;
		case 2:
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_ONE);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_REVSUBTRACT);
			final_combiner_abcd = 0x1200000;
			final_combiner_color = 0x11200000;
			break;
		case 3:
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTCOLOR);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_MAX);
			SetRenderStateSmart(D3DRS_BLENDCOLOR, color_pixel);
			final_combiner_abcd = 0x1201140;
			final_combiner_color = 0;
			break;
		case 4:
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTCOLOR);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_MIN);
			SetRenderStateSmart(D3DRS_BLENDCOLOR, color_pixel);
			final_combiner_abcd = 0x1201120;
			final_combiner_color = 0;
			break;
		case 5:
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTCOLOR);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			SetRenderStateSmart(D3DRS_BLENDCOLOR, color_pixel);
			final_combiner_abcd = 0x1411120;
			final_combiner_color = 0;
			break;
		case 6:
			SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_ONE);
			SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVCONSTANTCOLOR);
			SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
			SetRenderStateSmart(D3DRS_BLENDCOLOR, inverse_pixel);
			final_combiner_abcd = 0x11200000;
			final_combiner_color = 0;
			break;
		default:
			match_vassert(THIS_FILE, 720, FALSE, "### ERROR unsupported screen flash type");
			break;
		}

		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
		SetRenderStateSmart(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader_permutation(35, _rasterizer_vertex_type_dynamic_screen, 0);

		{
			short width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real vsh_constants__screenproj[5][4] =
			{
				{ 2.0f / width, 0.0f, 0.0f, -1.0f - 1.0f / width },
				{ 0.0f, -2.0f / height, 0.0f, 1.0f / height + 1.0f },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ 0.0f, 0.0f, 0.0f, 1.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -68, vsh_constants__screenproj, 5);
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(1, 0);
		pixel_shader.definition.PSConstant0[0] = color_pixel;
		pixel_shader.definition.PSAlphaInputs[0] = final_combiner_color;
		pixel_shader.definition.PSAlphaOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[0] = final_combiner_abcd;
		pixel_shader.definition.PSRGBOutputs[0] = PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG = PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_set_pixel_shader(&pixel_shader);

		{
			short width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;

			IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, 0, 0);
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, width, 0);
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, width, height);
			IDirect3DDevice8_SetVertexData2s(global_d3d_device, 0, 0, height);
			IDirect3DDevice8_End(global_d3d_device);
		}
	}

	rasterizer_profile_end(28);

	return;
}
