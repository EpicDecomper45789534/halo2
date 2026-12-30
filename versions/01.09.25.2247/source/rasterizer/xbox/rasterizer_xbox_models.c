/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_memory_pool.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_active_camouflage.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_models.c"

enum
{
	_rasterizer_model_mode_default = 0,
	_rasterizer_model_mode_active_camouflage,
	_rasterizer_model_mode_2
};

enum
{
	NUMBER_OF_SHADER_MODEL_DETAIL_FUNCTIONS = 3,
	NUMBER_OF_SHADER_MODEL_DETAIL_MASKS = 9
};

/* ---------- forward declarations */

void rasterizer_model_draw_environment_shader(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer, long dynamic_triangle_buffer_index, long triangle_count, struct vertex_buffer const *vertex_buffer, long dynamic_vertex_buffer_index);

/* ---------- globals */

boolean rasterizer_model_cortana_hack;

static struct rasterizer_model_begin_parameters const *local_parameters;
static boolean local_model_data_cached;
static short local_model_mode;
static boolean local_models_first_person;
static boolean local_model_fogged;
static boolean local_model_fog_screen;
static boolean local_model_first_person;
static boolean local_too_many_groups;
static boolean local_model_pixel_shader_changed= TRUE;
static struct render_animation *local_cached_animation;
static struct render_lighting *local_cached_lighting;
static short local_cached_node_matrix_count;
static real_matrix4x3 *local_cached_node_matrices;
static struct transparent_geometry_group local_group;

/* ---------- private code */

static void rasterizer_model_set_pixel_shader(
	pixel32 self_illumination_color,
	short detail_mask,
	short detail_function,
	pixel32 diffuse_change_color,
	pixel32 fog_color0,
	pixel32 fog_color_error,
	pixel32 fog_color1,
	boolean self_illumination_change_color,
	boolean alpha_blended)
{
	long detail_mask_inputs[9];
	long detail_function_inputs[3];

	match_assert(THIS_FILE, 106, detail_function>=0 && detail_function<NUMBER_OF_SHADER_MODEL_DETAIL_FUNCTIONS);
	match_assert(THIS_FILE, 107, detail_mask>=0 && detail_mask<NUMBER_OF_SHADER_MODEL_DETAIL_MASKS);

	detail_mask_inputs[0] = PS_REGISTER_ONE;
	detail_mask_inputs[1] = PS_REGISTER_R1 | PS_CHANNEL_BLUE | PS_INPUTMAPPING_UNSIGNED_INVERT;
	detail_mask_inputs[2] = PS_REGISTER_R1 | PS_CHANNEL_BLUE;
	detail_mask_inputs[3] = PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT;
	detail_mask_inputs[4] = PS_REGISTER_R0 | PS_CHANNEL_ALPHA;
	detail_mask_inputs[5] = PS_REGISTER_T1 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT;
	detail_mask_inputs[6] = PS_REGISTER_T1 | PS_CHANNEL_ALPHA;
	detail_mask_inputs[7] = PS_REGISTER_T2 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT;
	detail_mask_inputs[8] = PS_REGISTER_T2 | PS_CHANNEL_ALPHA;
	detail_function_inputs[0] = 0xa0;
	detail_function_inputs[1] = 0x20;
	detail_function_inputs[2] = 0xa0;

	pixel_shader.definition.PSConstant0[1] = self_illumination_color;
	pixel_shader.definition.PSConstant0[2] = diffuse_change_color;
	pixel_shader.definition.PSRGBInputs[3] = PS_COMBINERINPUTS(detail_mask_inputs[detail_mask] ^ PS_INPUTMAPPING_UNSIGNED_INVERT, detail_function_inputs[detail_function], detail_mask_inputs[detail_mask], PS_REGISTER_T1);

	if (self_illumination_change_color)
	{
		long detail_outputs[3];

		detail_outputs[0] = 0xc090c09;
		detail_outputs[1] = 0xc090000;
		detail_outputs[2] = 0xc204920;

		pixel_shader.definition.PSRGBInputs[6] = 0x8040b1d;
		pixel_shader.definition.PSRGBOutputs[6] = 0xc00;
		pixel_shader.definition.PSRGBInputs[7] = detail_outputs[detail_function];
	}
	else
	{
		long detail_outputs[3];

		detail_outputs[0] = 0x8090809;
		detail_outputs[1] = 0x8090000;
		detail_outputs[2] = 0x8204920;

		pixel_shader.definition.PSRGBInputs[6] = detail_outputs[detail_function];
		pixel_shader.definition.PSRGBOutputs[6] = 0x800;
		pixel_shader.definition.PSRGBInputs[7] = 0x8040b1d;
	}
	pixel_shader.definition.PSRGBOutputs[7] = 0xc00;

	if (alpha_blended)
	{
		pixel_shader.definition.PSFinalCombinerInputsABCD = 0x330c0300;
		pixel_shader.definition.PSFinalCombinerInputsEFG = 0x1800;
	}
	else
	{
		pixel_shader.definition.PSConstant0[5] = fog_color_error;
		pixel_shader.definition.PSConstant1[5] = fog_color1;
		pixel_shader.definition.PSFinalCombinerConstant0 = fog_color0;
		pixel_shader.definition.PSFinalCombinerConstant1 = fog_color1;
		pixel_shader.definition.PSFinalCombinerInputsABCD = 0x340f010d;
		pixel_shader.definition.PSFinalCombinerInputsEFG = 0xc111800;
	}

	if (local_model_pixel_shader_changed)
	{
		pixel_shader.definition.PSTextureModes = 0x18421;
		pixel_shader.definition.PSCombinerCount = PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
		pixel_shader.definition.PSConstant0[0] = 0xff0000;
		pixel_shader.definition.PSConstant1[0] = 0xff00;
		pixel_shader.definition.PSAlphaInputs[0] = 0xa200000;
		pixel_shader.definition.PSAlphaOutputs[0] = 0xc0;
		pixel_shader.definition.PSRGBInputs[0] = 0xa020a01;
		pixel_shader.definition.PSRGBOutputs[0] = 0x30cd;
		pixel_shader.definition.PSAlphaInputs[1] = 0x1c200000;
		pixel_shader.definition.PSAlphaOutputs[1] = 0x90;
		pixel_shader.definition.PSRGBInputs[1] = 0x4200c01;
		pixel_shader.definition.PSRGBOutputs[1] = 0x400;
		pixel_shader.definition.PSAlphaInputs[2] = 0xc200d15;
		pixel_shader.definition.PSAlphaOutputs[2] = 0xcd;
		pixel_shader.definition.PSRGBInputs[2] = 0x3c201c01;
		pixel_shader.definition.PSRGBOutputs[2] = 0xc00;
		pixel_shader.definition.PSRGBOutputs[3] = 0x900;
		pixel_shader.definition.PSRGBInputs[4] = 0xb05040c;
		pixel_shader.definition.PSRGBOutputs[4] = 0xb4;
		pixel_shader.definition.PSRGBInputs[5] = 0x22014e1;
		pixel_shader.definition.PSRGBOutputs[5] = 0xd00;

		rasterizer_set_pixel_shader(&pixel_shader);
		local_model_pixel_shader_changed = FALSE;
	}
	else
	{
		SetRenderStateSmart(D3DRS_PSCONSTANT0_1, pixel_shader.definition.PSConstant0[1]);
		SetRenderStateSmart(D3DRS_PSCONSTANT0_2, pixel_shader.definition.PSConstant0[2]);
		SetRenderStateSmart(D3DRS_PSCONSTANT0_5, pixel_shader.definition.PSConstant0[5]);
		SetRenderStateSmart(D3DRS_PSCONSTANT1_5, pixel_shader.definition.PSConstant1[5]);
		SetRenderStateSmart(D3DRS_PSRGBINPUTS3, pixel_shader.definition.PSRGBInputs[3]);
		SetRenderStateSmart(D3DRS_PSRGBINPUTS6, pixel_shader.definition.PSRGBInputs[6]);
		SetRenderStateSmart(D3DRS_PSRGBOUTPUTS6, pixel_shader.definition.PSRGBOutputs[6]);
		SetRenderStateSmart(D3DRS_PSRGBINPUTS7, pixel_shader.definition.PSRGBInputs[7]);
		SetRenderStateSmart(D3DRS_PSRGBOUTPUTS7, pixel_shader.definition.PSRGBOutputs[7]);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERCONSTANT0, pixel_shader.definition.PSFinalCombinerConstant0);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERCONSTANT1, pixel_shader.definition.PSFinalCombinerConstant1);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERINPUTSABCD, pixel_shader.definition.PSFinalCombinerInputsABCD);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERINPUTSEFG, pixel_shader.definition.PSFinalCombinerInputsEFG);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_15C += 0x2c;
		}
	}

	return;
}

/* ---------- public code */

void _rasterizer_models_begin(
	boolean first_person)
{
	if (rasterizer_debug_options.draw_models)
	{
		local_model_pixel_shader_changed = TRUE;
		local_models_first_person = first_person;

		if (first_person)
		{
			rasterizer_profile_begin(1);
		}
		else
		{
			rasterizer_profile_begin(2);
		}
	}

	return;
}

void _rasterizer_model_end(
	void)
{
	if (rasterizer_debug_options.draw_models)
	{
		match_assert(THIS_FILE, 1491, local_parameters);

		if (local_model_fog_screen)
		{
			rasterizer_environment_fog_screen_model_end();
		}

		if (TEST_FLAG(local_parameters->geometry_flags, _rasterizer_geometry_first_person_bit) && !local_model_first_person)
		{
			rasterizer_set_stencil_mode(2);
			rasterizer_set_frustum_z(0.0f, 0.0f);
		}

		local_parameters = NULL;
	}

	return;
}

void _rasterizer_models_end(
	void)
{
	if (rasterizer_debug_options.draw_models)
	{
		if (local_models_first_person)
		{
			rasterizer_profile_end(1);
		}
		else
		{
			rasterizer_profile_end(2);
		}
	}

	return;
}

void rasterizer_model_ambient_reflection_tint(
	real alpha,
	real red,
	real green,
	real blue)
{
	if (global_rasterizer_model_ambient_reflection_tint)
	{
		global_rasterizer_model_ambient_reflection_tint->alpha = alpha;
		global_rasterizer_model_ambient_reflection_tint->red = red;
		global_rasterizer_model_ambient_reflection_tint->green = green;
		global_rasterizer_model_ambient_reflection_tint->blue = blue;
	}

	return;
}

void rasterizer_model_draw_environment_shader(
	struct shader const *shader,
	short shader_permutation_index,
	struct triangle_buffer const *triangle_buffer,
	long dynamic_triangle_buffer_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer,
	long dynamic_vertex_buffer_index)
{
	match_assert(THIS_FILE, 245, global_d3d_device);

	if (rasterizer_debug_options.draw_models)
	{
		struct shader_environment const *shader_environment;
		real_vector3d delta;
		short vertex_shader_permutation;
		real_argb_color perpendicular_color;
		real_argb_color parallel_color;
		pixel32 cc0_pixel;
		pixel32 cc0_error_pixel;
		pixel32 cc1_pixel;

		match_assert(THIS_FILE, 251, local_parameters);
		match_assert(THIS_FILE, 252, shader);

		shader_environment = (struct shader_environment const *)shader_get_and_verify_type(shader, _shader_type_environment);

		vector_from_points3d(&global_window_parameters.camera.position, &local_parameters->centroid, &delta);

		if (TEST_FLAG(local_parameters->geometry_flags, 3))
		{
			SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
		}
		else
		{
			SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZWRITEENABLE, TRUE);
			SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		}
		SetRenderStateSmart(D3DRS_ZBIAS, 0);
		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
		SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, FALSE);
		SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		SetRenderStateSmart(D3DRS_ALPHATESTENABLE, TEST_FLAG(shader_environment->environment.flags, 0));
		SetRenderStateSmart(D3DRS_ALPHAREF, 0x7f);

		rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, shader_environment->environment.diffuse.base_map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_detail, shader_environment->environment.diffuse.primary_detail_map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		rasterizer_set_texture(2, _bitmap_type_2d, _bitmap_usage_multiplicative, TEST_FLAG(shader_environment->environment.flags, 0) ? shader_environment->environment.diffuse.bump_map.index : NONE, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		rasterizer_set_texture(3, _bitmap_type_cube_map, _bitmap_usage_additive, shader_environment->environment.reflection.map.index, shader_permutation_index);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		if (TEST_FLAG(shader_environment->environment.flags, 2))
		{
			vertex_shader_permutation = 2;
		}
		else if (local_model_fogged)
		{
			vertex_shader_permutation = 0;
		}
		else if (local_parameters->lighting.point_light_count>0)
		{
			vertex_shader_permutation = 1;
		}
		else if (shader_environment->environment.reflection.map.index==NONE && local_parameters->skinning.node_matrix_count<=1)
		{
			vertex_shader_permutation = 3;
		}
		else
		{
			vertex_shader_permutation = 2;
		}

		rasterizer_set_vertex_shader_permutation(10, vertex_buffer ? vertex_buffer->type : rasterizer_dynamic_vertices_get_type(dynamic_vertex_buffer_index), vertex_shader_permutation);

		if (rasterizer_debug_options.statistics_mode>=1)
		{
			rasterizer_frame_statistics.unknown_14[vertex_shader_permutation] += vertex_buffer->count;
		}

		perpendicular_color.alpha = shader_environment->environment.reflection.view_perpendicular_brightness*local_parameters->lighting.reflection_tint_color.alpha;
		perpendicular_color.red = shader_environment->environment.specular.view_perpendicular_color.red*local_parameters->lighting.reflection_tint_color.red;
		perpendicular_color.green = shader_environment->environment.specular.view_perpendicular_color.green*local_parameters->lighting.reflection_tint_color.green;
		perpendicular_color.blue = shader_environment->environment.specular.view_perpendicular_color.blue*local_parameters->lighting.reflection_tint_color.blue;
		parallel_color.alpha = shader_environment->environment.reflection.view_parallel_brightness*local_parameters->lighting.reflection_tint_color.alpha;
		parallel_color.red = shader_environment->environment.specular.view_parallel_color.red*local_parameters->lighting.reflection_tint_color.red;
		parallel_color.green = shader_environment->environment.specular.view_parallel_color.green*local_parameters->lighting.reflection_tint_color.green;
		parallel_color.blue = shader_environment->environment.specular.view_parallel_color.blue*local_parameters->lighting.reflection_tint_color.blue;

		{
			real vsh_constants__texanim[3][4] =
			{
				{ shader_environment->environment.diffuse.primary_detail_map_scale, shader_environment->environment.diffuse.primary_detail_map_scale, 1.0f, 1.0f },
				{ local_parameters->base_map_scale.i, 0.0f, 0.0f, 0.0f },
				{ 0.0f, local_parameters->base_map_scale.j, 0.0f, 0.0f }
			};
			real vsh_constants__eyelight[2][4] =
			{
				{ perpendicular_color.red - parallel_color.red, perpendicular_color.green - parallel_color.green, perpendicular_color.blue - parallel_color.blue, perpendicular_color.alpha - parallel_color.alpha },
				{ parallel_color.red, parallel_color.green, parallel_color.blue, parallel_color.alpha }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants__texanim, 3);
			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, vsh_constants__eyelight, 2);
		}

		match_assert(THIS_FILE, 436, global_window_parameters.fog.atmospheric_maximum_distance>global_window_parameters.fog.atmospheric_minimum_distance);
		match_assert(THIS_FILE, 437, global_window_parameters.fog.atmospheric_maximum_distance>0.0f);
		match_assert(THIS_FILE, 438, global_window_parameters.fog.planar_maximum_distance>0.0f);
		match_assert(THIS_FILE, 439, global_window_parameters.fog.planar_maximum_depth>0.0f);

		{
			real_argb_color cc0;
			real_rgb_color cc0_error;
			real_rgb_color cc1;

			if (rasterizer_debug_options.draw_environment_fog &&
				!TEST_FLAG(local_parameters->geometry_flags, 2))
			{
			real distance = plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position);
			real atmospheric_eye_density = PIN(distance/global_window_parameters.fog.atmospheric_maximum_distance, 0.0f, 1.0f);
				real atmospheric_vertex_density = PIN((dot_product3d(&delta, &global_window_parameters.camera.forward) - global_window_parameters.fog.atmospheric_minimum_distance)/(global_window_parameters.fog.atmospheric_maximum_distance - global_window_parameters.fog.atmospheric_minimum_distance), 0.0f, 1.0f) * global_window_parameters.fog.atmospheric_maximum_density;

				if (TEST_FLAG(global_window_parameters.fog.fog_definition_flags, 1))
				{
					atmospheric_eye_density = 1.0f;
				}

				cc0.alpha = 1.0f - atmospheric_vertex_density;
				cc0.red = global_window_parameters.fog.planar_color.red - (global_window_parameters.fog.planar_color.red*atmospheric_eye_density + (1.0f - atmospheric_eye_density)*global_window_parameters.fog.atmospheric_color.red)*atmospheric_vertex_density;
				cc0.green = global_window_parameters.fog.planar_color.green - (global_window_parameters.fog.planar_color.green*atmospheric_eye_density + (1.0f - atmospheric_eye_density)*global_window_parameters.fog.atmospheric_color.green)*atmospheric_vertex_density;
				cc0.blue = global_window_parameters.fog.planar_color.blue - (global_window_parameters.fog.planar_color.blue*atmospheric_eye_density + (1.0f - atmospheric_eye_density)*global_window_parameters.fog.atmospheric_color.blue)*atmospheric_vertex_density;
				cc0_error.red = PIN(-cc0.red, 0.0f, 1.0f);
				cc0_error.green = PIN(-cc0.green, 0.0f, 1.0f);
				cc0_error.blue = PIN(-cc0.blue, 0.0f, 1.0f);
				cc0.red = PIN(cc0.red, 0.0f, 1.0f);
				cc0.green = PIN(cc0.green, 0.0f, 1.0f);
				cc0.blue = PIN(cc0.blue, 0.0f, 1.0f);
				cc1.red = global_window_parameters.fog.atmospheric_color.red*atmospheric_vertex_density;
				cc1.green = global_window_parameters.fog.atmospheric_color.green*atmospheric_vertex_density;
				cc1.blue = global_window_parameters.fog.atmospheric_color.blue*atmospheric_vertex_density;

				match_assert(THIS_FILE, 478, cc0.red >=0.0f && cc0.red <=1.0f);
				match_assert(THIS_FILE, 479, cc0.green>=0.0f && cc0.green<=1.0f);
				match_assert(THIS_FILE, 480, cc0.blue >=0.0f && cc0.blue <=1.0f);
				match_assert(THIS_FILE, 481, cc1.red >=0.0f && cc1.red <=1.0f);
				match_assert(THIS_FILE, 482, cc1.green>=0.0f && cc1.green<=1.0f);
				match_assert(THIS_FILE, 483, cc1.blue >=0.0f && cc1.blue <=1.0f);
				match_assert(THIS_FILE, 484, cc0_error.red >=0.0f && cc0_error.red <=1.0f);
				match_assert(THIS_FILE, 485, cc0_error.green>=0.0f && cc0_error.green<=1.0f);
				match_assert(THIS_FILE, 486, cc0_error.blue >=0.0f && cc0_error.blue <=1.0f);

				cc0_pixel = real_argb_color_to_pixel32(&cc0);
				cc0_error_pixel = real_rgb_color_to_pixel32(&cc0_error);
				cc1_pixel = real_rgb_color_to_pixel32(&cc1);
			}
			else
			{
				cc0_pixel = cc0_error_pixel = cc1_pixel = 0xff000000;
			}
		}

		rasterizer_model_set_pixel_shader(0, 0, shader_environment->environment.diffuse.detail_map_function, 0xffffffff, cc0_pixel, cc0_error_pixel, cc1_pixel, FALSE, TEST_FLAG(shader_environment->environment.flags, 2));

		SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
		SetRenderStateSmart(D3DRS_PSRGBINPUTS0, 0xa021819);
		SetRenderStateSmart(D3DRS_PSRGBOUTPUTS0, 0x20cd);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERINPUTSEFG, 0xc111a00);

		rasterizer_draw(triangle_buffer, dynamic_triangle_buffer_index, 0, triangle_count, vertex_buffer, dynamic_vertex_buffer_index);

		SetRenderStateSmart(D3DRS_PSRGBINPUTS0, 0xa020a01);
		SetRenderStateSmart(D3DRS_PSRGBOUTPUTS0, 0x30cd);
		SetRenderStateSmart(D3DRS_PSFINALCOMBINERINPUTSEFG, 0xc111800);

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_15C += 0x18;
			rasterizer_frame_statistics.unknown_E0++;
			rasterizer_frame_statistics.unknown_DC += triangle_count;
			rasterizer_frame_statistics.unknown_D8 += rasterizer_frame_statistics_count_static_vertices(triangle_buffer, vertex_buffer);
		}
	}

	return;
}

boolean _rasterizer_model_begin(
	struct rasterizer_model_begin_parameters const *parameters,
	boolean first_person)
{
	if (rasterizer_debug_options.draw_models)
	{
		match_assert(THIS_FILE, 587, parameters);

		if (TEST_FLAG(parameters->geometry_flags, _rasterizer_geometry_first_person_bit) && !first_person)
		{
			rasterizer_set_stencil_mode(1);
			rasterizer_set_frustum_z(rasterizer_globals.z_near_first_person, rasterizer_globals.z_far_first_person);
		}

		local_parameters = parameters;
		local_model_data_cached = FALSE;
		local_model_first_person = first_person;

		if (rasterizer_debug_options.active_camouflage_enabled &&
			global_window_parameters.rasterizer_target==_rasterizer_target_render_primary &&
			parameters->effect.type==_render_model_effect_type_active_camouflage &&
			parameters->effect.intensity>0.0f)
		{
			local_model_mode = _rasterizer_model_mode_active_camouflage;
		}
		else if (parameters->effect.type==_rasterizer_model_mode_2)
		{
			local_model_mode = _rasterizer_model_mode_2;
		}
		else
		{
			long count = rasterizer_frame_statistics.unknown_150;
			long count2;

			rasterizer_set_model_skinning(&parameters->skinning);
			count = rasterizer_frame_statistics.unknown_150 - count;
			count2 = rasterizer_frame_statistics.unknown_154;
			rasterizer_set_model_lighting(&parameters->lighting);
			rasterizer_frame_statistics.unknown_160 += count;
			rasterizer_frame_statistics.unknown_164 += rasterizer_frame_statistics.unknown_154 - count2;

			local_model_mode = _rasterizer_model_mode_default;
		}

		if (global_window_parameters.fog.planar_mode && !TEST_FLAG(parameters->geometry_flags, 2) &&
			(!TEST_FLAG(parameters->geometry_flags, 6) ||
			plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position)<0.0f))
		{
			local_model_fogged = TRUE;
		}
		else
		{
			local_model_fogged = FALSE;
		}

		if (!local_models_first_person && rasterizer_environment_fog_screen_model_begin(parameters))
		{
			local_model_fog_screen = TRUE;
		}
		else
		{
			local_model_fog_screen = FALSE;
		}

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_D4++;
		}
	}
}

struct transparent_geometry_group *_rasterizer_model_transparent_geometry_submit(
	struct shader const *shader,
	short shader_permutation_index,
	struct triangle_buffer const *triangle_buffer,
	long dynamic_triangle_buffer_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer,
	long dynamic_vertex_buffer_index,
	real_point3d const *centroid,
	struct render_sort_filth *sort_filth)
{
	struct transparent_geometry_group *result = NULL;

	if (rasterizer_debug_options.draw_models && rasterizer_debug_options.draw_model_transparent_geometry)
	{
		boolean disabled = shader && shader->base.type==_shader_type_model &&
			TEST_FLAG(((struct shader_model const *)shader_get_and_verify_type(shader, _shader_type_model))->model.flags, 3);
		boolean queue = local_model_mode!=_rasterizer_model_mode_active_camouflage ||
			(shader && shader->base.type==_shader_type_model &&
			((struct shader_model const *)shader_get_and_verify_type(shader, _shader_type_model))->model.flags);

		if (!disabled)
		{
			unsigned long geometry_flags;
			struct transparent_geometry_group *group;

			match_assert(THIS_FILE, 1301, shader);
			match_assert(THIS_FILE, 1302, shader_type_is_valid_for_model(shader->base.type));
			match_assert(THIS_FILE, 1303, centroid);
			match_assert(THIS_FILE, 1304, local_parameters);

			geometry_flags = local_parameters->geometry_flags;

			if (queue)
			{
				if (shader_is_decal(shader))
				{
					geometry_flags |= FLAG(0) | FLAG(_rasterizer_geometry_no_queue_bit);
				}
			}

			if (queue && TEST_FLAG(geometry_flags, _rasterizer_geometry_no_queue_bit))
			{
				group = &local_group;
				local_group.sorted_index = NONE;
			}
			else
			{
				if (local_model_mode==_rasterizer_model_mode_active_camouflage && shader->base.type!=_shader_type_model)
				{
					result = rasterizer_transparent_geometry_new_group2();
				}
				else
				{
					result = rasterizer_transparent_geometry_new_group();
				}
				group = result;
			}

			if (sort_filth)
			{
				sort_filth->group_presorted_index = rasterizer_transparent_geometry_get_group_presorted_index(group);
				sort_filth->prev_group_presorted_index = &group->prev_group_presorted_index;
				sort_filth->next_group_presorted_index = &group->next_group_presorted_index;
			}

			if (group)
			{
				real_plane3d plane = { 0.0f, 0.0f, 0.0f, 0.0f };

				group->geometry_flags = geometry_flags;
				group->object_index = local_parameters->unique_id;

				if (local_parameters->effect.type==0)
				{
					group->source_object_index = 0;
					group->centroid = *centroid;
				}
				else
				{
					match_assert(THIS_FILE, 1356, local_parameters->effect.source_object_index!=0);
					group->source_object_index = local_parameters->effect.source_object_index;
					group->centroid = local_parameters->effect.source_object_centroid;
				}

				group->shader_permutation_index = shader_permutation_index;
				group->shader = shader;
				group->effect = local_parameters->effect;
				group->dynamic_triangle_buffer_index = dynamic_triangle_buffer_index;
				group->triangle_buffer = triangle_buffer;
				group->triangle_count = triangle_count;
				group->dynamic_vertex_buffer_index = dynamic_vertex_buffer_index;
				group->vertex_buffers = vertex_buffer;
				group->first_triangle_index = 0;
				group->lightmap = NULL;
				{
					real_vector3d delta;

					vector_from_points3d(&global_window_parameters.camera.position, &group->centroid, &delta);
					group->z_sort = -dot_product3d(&delta, &global_window_parameters.camera.forward);
				}
				group->plane = plane;
				group->model_base_map_scale = local_parameters->base_map_scale;
				group->prev_group_presorted_index = NONE;
				group->next_group_presorted_index = NONE;

				if (local_model_mode==_rasterizer_model_mode_active_camouflage && shader->base.type!=_shader_type_model)
				{
					group->active_camouflage_transparent_source_object_index = local_parameters->effect.source_object_index;
					match_assert(THIS_FILE, 1389, group->active_camouflage_transparent_source_object_index);
				}
				else
				{
					group->active_camouflage_transparent_source_object_index = 0;
				}

				group->cortana_hack = rasterizer_model_cortana_hack;

				if (TEST_FLAG(geometry_flags, _rasterizer_geometry_no_queue_bit))
				{
					group->node_matrices = local_parameters->skinning.node_matrices;
					group->node_matrix_count = local_parameters->skinning.node_matrix_count;
					group->lighting = &local_parameters->lighting;
					group->animation = &local_parameters->animation;

					rasterizer_transparent_geometry_groups_begin();
					rasterizer_transparent_geometry_group_draw(group, FALSE);
					rasterizer_transparent_geometry_groups_end();
					local_model_pixel_shader_changed = TRUE;
				}
				else
				{
					if (!local_model_data_cached)
					{
						local_cached_node_matrices = (real_matrix4x3 *)rasterizer_memory_alloc_const(local_parameters->skinning.node_matrices, local_parameters->skinning.node_matrix_count * sizeof(real_matrix4x3));
						local_cached_node_matrix_count = local_parameters->skinning.node_matrix_count;
						local_cached_lighting = (struct render_lighting *)rasterizer_memory_alloc_const(&local_parameters->lighting, sizeof(struct render_lighting));
						local_cached_animation = (struct render_animation *)rasterizer_memory_alloc_const(&local_parameters->animation, sizeof(struct render_animation));
						local_model_data_cached = TRUE;
					}

					group->node_matrices = local_cached_node_matrices;
					group->node_matrix_count = local_cached_node_matrix_count;
					group->lighting = local_cached_lighting;
					group->animation = local_cached_animation;
				}

				if (rasterizer_debug_options.statistics_mode==2)
				{
					rasterizer_frame_statistics.unknown_58++;
					rasterizer_frame_statistics.unknown_50 += triangle_count;
					if (triangle_count>rasterizer_frame_statistics.unknown_54)
					{
						rasterizer_frame_statistics.unknown_54 = triangle_count;
					}
					rasterizer_frame_statistics.unknown_4C += rasterizer_frame_statistics_count_static_vertices(triangle_buffer, vertex_buffer);
				}
			}
			else
			{
				if (!local_too_many_groups)
				{
					error(2, "### ERROR too many transparent geometry groups");
					local_too_many_groups = TRUE;
				}
			}
		}
		else
		{
			if (sort_filth)
			{
				sort_filth->group_presorted_index = NONE;
				sort_filth->prev_group_presorted_index = NULL;
				sort_filth->next_group_presorted_index = NULL;
			}
		}
	}

	return result;
}

void _rasterizer_model_draw(
	struct shader const *shader,
	short shader_permutation_index,
	struct triangle_buffer const *triangle_buffer,
	long dynamic_triangle_buffer_index,
	long triangle_count,
	struct vertex_buffer const *vertex_buffer,
	long dynamic_vertex_buffer_index)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 671, global_d3d_device);

	if (rasterizer_debug_options.draw_models)
	{
		match_assert(THIS_FILE, 675, local_parameters);
		match_assert(THIS_FILE, 676, shader);

		if (local_parameters->effect.modifier_shader)
		{
			boolean disabled = FALSE;

			if (local_parameters->effect.modifier_shader->base.type==_shader_type_transparent_plasma)
			{
				struct _shader_transparent_plasma const *plasma = &((struct shader_transparent_plasma const *)shader_get_and_verify_type(local_parameters->effect.modifier_shader, _shader_type_transparent_plasma))->plasma;

				if (plasma->intensity_source>=1 && plasma->intensity_source<=4 &&
					local_parameters->effect.modifier_animation.values &&
					local_parameters->effect.modifier_animation.values[plasma->intensity_source - 1]==0.0f)
				{
					disabled = TRUE;
				}
			}

			if (!disabled)
			{
				struct transparent_geometry_group *group = _rasterizer_model_transparent_geometry_submit(local_parameters->effect.modifier_shader, shader_permutation_index, triangle_buffer, dynamic_triangle_buffer_index, triangle_count, vertex_buffer, dynamic_vertex_buffer_index, &local_parameters->centroid, NULL);

				if (group)
				{
					group->animation = (struct render_animation const *)rasterizer_memory_alloc(&local_parameters->effect.modifier_animation, sizeof(struct render_animation));
				}
			}
		}

		if (local_model_mode==_rasterizer_model_mode_active_camouflage)
		{
			match_assert(THIS_FILE, 729, shader->base.type==_shader_type_model);

			_rasterizer_model_transparent_geometry_submit(shader, shader_permutation_index, triangle_buffer, dynamic_triangle_buffer_index, triangle_count, vertex_buffer, dynamic_vertex_buffer_index, &local_parameters->centroid, NULL);
			rasterizer_active_camouflage_set_visibility(TRUE);
		}
		else if (local_model_mode==_rasterizer_model_mode_default)
		{
			if (shader->base.type==_shader_type_environment)
			{
				rasterizer_model_draw_environment_shader(shader, shader_permutation_index, triangle_buffer, dynamic_triangle_buffer_index, triangle_count, vertex_buffer, dynamic_vertex_buffer_index);
			}
			else
			{
				struct shader_model const *shader_model = (struct shader_model const *)shader_get_and_verify_type(shader, _shader_type_model);
				boolean alpha_blended = TEST_FLAG(shader_model->model.flags, 3);
				real z;
				real reflection_fade;
				unsigned long seed;
				real time_offset;
				real_vector3d delta;
				real_rgb_color self_illumination_color;
				real_rgb_color diffuse_change_color;
				long bytes;
				short vertex_shader_permutation;
				real_argb_color perpendicular_color;
				real_argb_color parallel_color;
				pixel32 cc0_pixel;
				pixel32 cc0_error_pixel;
				pixel32 cc1_pixel;

				match_vassert(THIS_FILE, 771, local_model_mode==_rasterizer_model_mode_default, "local_model_effect_type==_render_model_effect_type_none");

				{
					real_vector3d to_centroid;

					vector_from_points3d(&global_window_parameters.camera.position, &local_parameters->centroid, &to_centroid);
					z = dot_product3d(&to_centroid, &global_window_parameters.camera.forward);
				}

				if (shader_model->model.reflection_cutoff_distance!=0.0f)
				{
					reflection_fade = PIN((z - shader_model->model.reflection_cutoff_distance)/(shader_model->model.reflection_falloff_distance - shader_model->model.reflection_cutoff_distance), 0.0f, 1.0f);
				}
				else
				{
					reflection_fade = 1.0f;
				}

				if (TEST_FLAG(local_parameters->geometry_flags, 3))
				{
					SetRenderStateSmart(D3DRS_ZENABLE, FALSE);
					SetRenderStateSmart(D3DRS_ZBIAS, 0);
				}
				else
				{
					SetRenderStateSmart(D3DRS_ZENABLE, TRUE);
					SetRenderStateSmart(D3DRS_ZWRITEENABLE, !alpha_blended);
					SetRenderStateSmart(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
#ifdef DEBUG
					SetRenderStateSmart(D3DRS_ZBIAS, alpha_blended ? rasterizer_debug_options.zbias : 0);
#else
					SetRenderStateSmart(D3DRS_ZBIAS, alpha_blended ? 8 : 0);
#endif
				}
				SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);
				SetRenderStateSmart(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
				SetRenderStateSmart(D3DRS_ALPHABLENDENABLE, alpha_blended);
				SetRenderStateSmart(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
				SetRenderStateSmart(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
				SetRenderStateSmart(D3DRS_BLENDOP, D3DBLENDOP_ADD);
				SetRenderStateSmart(D3DRS_ALPHATESTENABLE, !alpha_blended && !TEST_FLAG(shader_model->model.flags, 2));
				SetRenderStateSmart(D3DRS_ALPHAREF, 0x7f);

				rasterizer_set_texture(0, _bitmap_type_2d, _bitmap_usage_multiplicative, shader_model->model.base_map.index, shader_permutation_index);
				SetTextureStageStateSmart(0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
				SetTextureStageStateSmart(0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
				SetTextureStageStateSmart(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				SetTextureStageStateSmart(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				SetTextureStageStateSmart(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				rasterizer_set_texture(1, _bitmap_type_2d, _bitmap_usage_detail, shader_model->model.detail_map.index, shader_permutation_index);
				SetTextureStageStateSmart(1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
				SetTextureStageStateSmart(1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
				SetTextureStageStateSmart(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				SetTextureStageStateSmart(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				SetTextureStageStateSmart(1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				rasterizer_set_texture(2, _bitmap_type_2d, _bitmap_usage_multiplicative, shader_model->model.multipurpose_map.index, shader_permutation_index);
				SetTextureStageStateSmart(2, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP);
				SetTextureStageStateSmart(2, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP);
				SetTextureStageStateSmart(2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				SetTextureStageStateSmart(2, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				SetTextureStageStateSmart(2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				rasterizer_set_texture(3, _bitmap_type_cube_map, _bitmap_usage_additive, shader_model->model.reflection_map.index, shader_permutation_index);
				SetTextureStageStateSmart(3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				SetTextureStageStateSmart(3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
				SetTextureStageStateSmart(3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP);
				SetTextureStageStateSmart(3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				SetTextureStageStateSmart(3, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				SetTextureStageStateSmart(3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

				seed = local_parameters->unique_id;
				time_offset = TEST_FLAG(shader_model->model.self_illumination_flags, 0) ? 0.0f : real_seed_random(&seed);

				match_assert(THIS_FILE, 864, shader_model->model.self_illumination_animation_period!=0.0f);

				subtract_vectors3d((real_vector3d const *)&shader_model->model.self_illumination_animation_color_upper_bound, (real_vector3d const *)&shader_model->model.self_illumination_animation_color_lower_bound, &delta);
				point_from_line3d((real_point3d const *)&shader_model->model.self_illumination_animation_color_lower_bound, &delta, periodic_function_evaluate(shader_model->model.self_illumination_animation_function, global_frame_parameters.game_time_sec/shader_model->model.self_illumination_animation_period + time_offset), (real_point3d *)&self_illumination_color);

				match_assert(THIS_FILE, 876, self_illumination_color.red >=0.0f && self_illumination_color.red <=1.0f);
				match_assert(THIS_FILE, 877, self_illumination_color.green>=0.0f && self_illumination_color.green<=1.0f);
				match_assert(THIS_FILE, 878, self_illumination_color.blue >=0.0f && self_illumination_color.blue <=1.0f);

				if (shader_model->model.self_illumination_color_source>0 && shader_model->model.self_illumination_color_source<5)
				{
					real_rgb_color const *external_color = &local_parameters->animation.colors[shader_model->model.self_illumination_color_source - 1];

					match_assert(THIS_FILE, 887, external_color->red >=0.0f && external_color->red <=1.0f);
					match_assert(THIS_FILE, 888, external_color->green>=0.0f && external_color->green<=1.0f);
					match_assert(THIS_FILE, 889, external_color->blue >=0.0f && external_color->blue <=1.0f);

					self_illumination_color.red *= external_color->red;
					self_illumination_color.green *= external_color->green;
					self_illumination_color.blue *= external_color->blue;
				}

				if (shader_model->model.diffuse_change_color_source>0 && shader_model->model.diffuse_change_color_source<5)
				{
					diffuse_change_color = local_parameters->animation.colors[shader_model->model.diffuse_change_color_source - 1];

					match_assert(THIS_FILE, 904, diffuse_change_color.red >=0.0f && diffuse_change_color.red <=1.0f);
					match_assert(THIS_FILE, 905, diffuse_change_color.green>=0.0f && diffuse_change_color.green<=1.0f);
					match_assert(THIS_FILE, 906, diffuse_change_color.blue >=0.0f && diffuse_change_color.blue <=1.0f);
				}
				else
				{
					diffuse_change_color = *global_real_rgb_white;
				}

				bytes = rasterizer_frame_statistics.unknown_158;

				if (TEST_FLAG(shader_model->model.flags, 4))
				{
					vertex_shader_permutation = 2;
				}
				else if (local_model_fogged)
				{
					vertex_shader_permutation = 0;
				}
				else if (local_parameters->lighting.point_light_count>0)
				{
					vertex_shader_permutation = 1;
				}
				else if (local_parameters->skinning.node_matrix_count<=1 &&
					(shader_model->model.multipurpose_map.index==NONE ||
					(shader_model->model.detail_mask==0 &&
					self_illumination_color.red==0.0f && self_illumination_color.green==0.0f && self_illumination_color.blue==0.0f &&
					diffuse_change_color.red==1.0f && diffuse_change_color.green==1.0f && diffuse_change_color.blue==1.0f)) &&
					(shader_model->model.reflection_map.index==NONE || reflection_fade<=0.0f))
				{
					vertex_shader_permutation = 3;
				}
				else
				{
					vertex_shader_permutation = 2;
				}

				rasterizer_set_vertex_shader_permutation(10, vertex_buffer ? vertex_buffer->type : rasterizer_dynamic_vertices_get_type(dynamic_vertex_buffer_index), vertex_shader_permutation);

				if (rasterizer_debug_options.statistics_mode>=1)
				{
					rasterizer_frame_statistics.unknown_168 += rasterizer_frame_statistics.unknown_158 - bytes;
					rasterizer_frame_statistics.unknown_14[vertex_shader_permutation] += vertex_buffer->count;
				}

				perpendicular_color.alpha = reflection_fade*shader_model->model.reflection_view_perpendicular_color.alpha*local_parameters->lighting.reflection_tint_color.alpha;
				perpendicular_color.red = shader_model->model.reflection_view_perpendicular_color.red*local_parameters->lighting.reflection_tint_color.red;
				perpendicular_color.green = shader_model->model.reflection_view_perpendicular_color.green*local_parameters->lighting.reflection_tint_color.green;
				perpendicular_color.blue = shader_model->model.reflection_view_perpendicular_color.blue*local_parameters->lighting.reflection_tint_color.blue;
				parallel_color.alpha = reflection_fade*shader_model->model.reflection_view_parallel_color.alpha*local_parameters->lighting.reflection_tint_color.alpha;
				parallel_color.red = shader_model->model.reflection_view_parallel_color.red*local_parameters->lighting.reflection_tint_color.red;
				parallel_color.green = shader_model->model.reflection_view_parallel_color.green*local_parameters->lighting.reflection_tint_color.green;
				parallel_color.blue = shader_model->model.reflection_view_parallel_color.blue*local_parameters->lighting.reflection_tint_color.blue;

				{
					real vsh_constants__texanim[3][4] =
					{
						{ shader_model->model.detail_map_scale, shader_model->model.detail_map_scale*shader_model->model.detail_map_v_scale, 1.0f, 1.0f },
						{ 1.0f, 0.0f, 0.0f, 0.0f },
						{ 0.0f, 1.0f, 0.0f, 0.0f }
					};
					real vsh_constants__eyelight[2][4] =
					{
						{ perpendicular_color.red - parallel_color.red, perpendicular_color.green - parallel_color.green, perpendicular_color.blue - parallel_color.blue, perpendicular_color.alpha - parallel_color.alpha },
						{ parallel_color.red, parallel_color.green, parallel_color.blue, parallel_color.alpha }
					};

					shader_texture_animation_evaluate(&shader_model->model.animation, &local_parameters->animation,
						local_parameters->base_map_scale.i*shader_model->model.map_scale.i, local_parameters->base_map_scale.j*shader_model->model.map_scale.j,
						0.0f, 0.0f, 0.0f, global_frame_parameters.game_time_sec,
						(real_vector4d *)vsh_constants__texanim[1], (real_vector4d *)vsh_constants__texanim[2]);
					vsh_constants__texanim[2][2] = shader_model->model.translucency;

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants__texanim, 3));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, vsh_constants__eyelight, 2));

					if (global_rasterizer_model_ambient_reflection_tint &&
						(global_rasterizer_model_ambient_reflection_tint->alpha>0.0f ||
						global_rasterizer_model_ambient_reflection_tint->red>0.0f ||
						global_rasterizer_model_ambient_reflection_tint->green>0.0f ||
						global_rasterizer_model_ambient_reflection_tint->blue>0.0f))
					{
						vsh_constants__eyelight[0][0] = 0.0f;
						vsh_constants__eyelight[0][1] = 0.0f;
						vsh_constants__eyelight[0][2] = 0.0f;
						vsh_constants__eyelight[0][3] = 0.0f;
						*(real_argb_color *)vsh_constants__eyelight[1] = *global_rasterizer_model_ambient_reflection_tint;

						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -81, vsh_constants__eyelight, 2));
					}
				}

				match_assert(THIS_FILE, 1074, global_window_parameters.fog.atmospheric_maximum_distance>global_window_parameters.fog.atmospheric_minimum_distance);
				match_assert(THIS_FILE, 1075, global_window_parameters.fog.atmospheric_maximum_distance>0.0f);
				match_assert(THIS_FILE, 1076, global_window_parameters.fog.planar_maximum_distance>0.0f);
				match_assert(THIS_FILE, 1077, global_window_parameters.fog.planar_maximum_depth>0.0f);

				{
					real_argb_color cc0;
					real_rgb_color cc0_error;
					real_rgb_color cc1;

					if (rasterizer_debug_options.draw_environment_fog &&
						!TEST_FLAG(local_parameters->geometry_flags, 2))
					{
						real distance = plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position);
						real atmospheric_eye_density = PIN(distance/global_window_parameters.fog.atmospheric_maximum_distance, 0.0f, 1.0f);
						real atmospheric_vertex_density = PIN((z - global_window_parameters.fog.atmospheric_minimum_distance)/(global_window_parameters.fog.atmospheric_maximum_distance - global_window_parameters.fog.atmospheric_minimum_distance), 0.0f, 1.0f) * global_window_parameters.fog.atmospheric_maximum_density;

						if (TEST_FLAG(global_window_parameters.fog.fog_definition_flags, 1))
						{
							atmospheric_eye_density = 1.0f;
						}

						cc0.alpha = 1.0f - atmospheric_vertex_density;
						cc0.red = global_window_parameters.fog.planar_color.red - (global_window_parameters.fog.planar_color.red*atmospheric_eye_density + (1.0f - atmospheric_eye_density)*global_window_parameters.fog.atmospheric_color.red)*atmospheric_vertex_density;
						cc0.green = global_window_parameters.fog.planar_color.green - (global_window_parameters.fog.planar_color.green*atmospheric_eye_density + (1.0f - atmospheric_eye_density)*global_window_parameters.fog.atmospheric_color.green)*atmospheric_vertex_density;
						cc0.blue = global_window_parameters.fog.planar_color.blue - (global_window_parameters.fog.planar_color.blue*atmospheric_eye_density + (1.0f - atmospheric_eye_density)*global_window_parameters.fog.atmospheric_color.blue)*atmospheric_vertex_density;
						cc0_error.red = PIN(-cc0.red, 0.0f, 1.0f);
						cc0_error.green = PIN(-cc0.green, 0.0f, 1.0f);
						cc0_error.blue = PIN(-cc0.blue, 0.0f, 1.0f);
						cc0.red = PIN(cc0.red, 0.0f, 1.0f);
						cc0.green = PIN(cc0.green, 0.0f, 1.0f);
						cc0.blue = PIN(cc0.blue, 0.0f, 1.0f);
						cc1.red = global_window_parameters.fog.atmospheric_color.red*atmospheric_vertex_density;
						cc1.green = global_window_parameters.fog.atmospheric_color.green*atmospheric_vertex_density;
						cc1.blue = global_window_parameters.fog.atmospheric_color.blue*atmospheric_vertex_density;

						match_assert(THIS_FILE, 1115, cc0.red >=0.0f && cc0.red <=1.0f);
						match_assert(THIS_FILE, 1116, cc0.green>=0.0f && cc0.green<=1.0f);
						match_assert(THIS_FILE, 1117, cc0.blue >=0.0f && cc0.blue <=1.0f);
						match_assert(THIS_FILE, 1118, cc1.red >=0.0f && cc1.red <=1.0f);
						match_assert(THIS_FILE, 1119, cc1.green>=0.0f && cc1.green<=1.0f);
						match_assert(THIS_FILE, 1120, cc1.blue >=0.0f && cc1.blue <=1.0f);
						match_assert(THIS_FILE, 1121, cc0_error.red >=0.0f && cc0_error.red <=1.0f);
						match_assert(THIS_FILE, 1122, cc0_error.green>=0.0f && cc0_error.green<=1.0f);
						match_assert(THIS_FILE, 1123, cc0_error.blue >=0.0f && cc0_error.blue <=1.0f);

						cc0_pixel = real_argb_color_to_pixel32(&cc0);
						cc0_error_pixel = real_rgb_color_to_pixel32(&cc0_error);
						cc1_pixel = real_rgb_color_to_pixel32(&cc1);
					}
					else
					{
						cc0_pixel = cc0_error_pixel = cc1_pixel = 0xff000000;
					}
				}

				rasterizer_model_set_pixel_shader(real_rgb_color_to_pixel32(&self_illumination_color), shader_model->model.detail_mask, shader_model->model.detail_function, real_rgb_color_to_pixel32(&diffuse_change_color), cc0_pixel, cc0_error_pixel, cc1_pixel, TEST_FLAG(shader_model->model.flags, 0), TEST_FLAG(shader_model->model.flags, 4));

				SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CCW);

				rasterizer_draw(triangle_buffer, dynamic_triangle_buffer_index, 0, triangle_count, vertex_buffer, dynamic_vertex_buffer_index);

				if (rasterizer_debug_options.statistics_mode==2)
				{
					rasterizer_frame_statistics.unknown_DC += triangle_count;
					rasterizer_frame_statistics.unknown_E0++;
					rasterizer_frame_statistics.unknown_D8 += rasterizer_frame_statistics_count_static_vertices(triangle_buffer, vertex_buffer);
				}

				if (TEST_FLAG(shader_model->model.flags, 1))
				{
					real vsh_constants__texanim[3][4] =
					{
						{ shader_model->model.detail_map_scale, shader_model->model.detail_map_scale*shader_model->model.detail_map_v_scale, 1.0f, -1.0f },
						{ 1.0f, 0.0f, 0.0f, 0.0f },
						{ 0.0f, 1.0f, 0.0f, 0.0f }
					};

					shader_texture_animation_evaluate(&shader_model->model.animation, &local_parameters->animation,
						local_parameters->base_map_scale.i*shader_model->model.map_scale.i, local_parameters->base_map_scale.j*shader_model->model.map_scale.j,
						0.0f, 0.0f, 0.0f, global_frame_parameters.game_time_sec,
						(real_vector4d *)vsh_constants__texanim[1], (real_vector4d *)vsh_constants__texanim[2]);
					vsh_constants__texanim[2][2] = shader_model->model.translucency;

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, -84, vsh_constants__texanim, 3));

					SetRenderStateSmart(D3DRS_CULLMODE, D3DCULL_CW);

					rasterizer_draw(triangle_buffer, dynamic_triangle_buffer_index, 0, triangle_count, vertex_buffer, dynamic_vertex_buffer_index);

					if (rasterizer_debug_options.statistics_mode==2)
					{
						rasterizer_frame_statistics.unknown_E0++;
						rasterizer_frame_statistics.unknown_DC += triangle_count;
						rasterizer_frame_statistics.unknown_D8 += rasterizer_frame_statistics_count_static_vertices(triangle_buffer, vertex_buffer);
					}
				}
			}

			if (local_model_fog_screen)
			{
				rasterizer_environment_fog_screen_model_submit(shader, shader_permutation_index, triangle_buffer, dynamic_triangle_buffer_index, triangle_count, vertex_buffer, dynamic_vertex_buffer_index);
			}
		}
		else
		{
			error(2, "### ERROR model effect type #%d can't render opaque shader", local_model_mode);
		}
	}

	return;

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_model_draw failed");
	}
}
