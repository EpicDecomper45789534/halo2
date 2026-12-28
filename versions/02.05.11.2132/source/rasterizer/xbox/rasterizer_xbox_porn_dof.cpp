/* ---------- headers */

#include "bitmaps/bitmaps_inlines.h"
#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"

#include <math.h>
#include <xtl.h>

/* ---------- constants */

enum
{
	k_filter_sample_count = 4
};

/* ---------- types */

/* the samples that a pass takes, one for each texture stage */
class c_filter_pass
{
public:
	void build_box_filter(void);
	void scale(real scale);

	struct s_sample
	{
		real x;
		real y;
	};

	s_sample samples[k_filter_sample_count];
};

struct s_filter_pass_parameters
{
	c_filter_pass const *filter;
	bool skip_filter;
	real filter_scale_x;
	real filter_scale_y;
	long source;
	long destination;
	real source_scale;
	real destination_scale;
	real_rgb_color const *color0;
	real_rgb_color const *color1;
	real_rgb_color const *color2;
	real_rgb_color const *color3;
};

struct s_crossfade_parameters
{
	long source;
	long destination;
	real alpha;
	real exponent;
};

struct s_fixup_alpha_parameters
{
	real z;
	bool is_near;
};

/* ---------- globals */

static real g_dof_downscale= 0.5f;
static real g_bloom_downscale= 0.25f;

/* ---------- prototypes */

static void rasterizer_dof_supablur(
	real amount,
	long iteration_count,
	long source_target,
	long target,
	long temporary_target1,
	long temporary_target2,
	real downscale,
	real filter_scale,
	bool bloom,
	real_rgb_color const *color0,
	real_rgb_color const *color1,
	real_rgb_color const *color2,
	real_rgb_color const *color3);
static void filter_copy(
	c_filter_pass const *filter,
	bool skip_filter,
	real filter_scale_x,
	real filter_scale_y,
	long source,
	long destination,
	real source_scale,
	real destination_scale,
	long mode,
	real_rgb_color const *color0,
	real_rgb_color const *color1,
	real_rgb_color const *color2,
	real_rgb_color const *color3);
static bool filter_copy_pass_setup(void *data);
static bool bloom_extract_pass_setup(void *data);
static bool bloom_composite_pass_setup(void *data);
static bool filter_copy_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool dof_fake_far_plane_setup(void *data);
static bool dof_fake_far_plane_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool dof_composite_pass_setup(void *data);
static bool dof_composite_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);
static bool crossfade_pass_setup(void *data);
static void fixup_alpha(real z);
static bool fixup_alpha_pass_setup(void *data);
static bool fixup_alpha_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data);

/* ---------- public code */

void rasterizer_dof_blur_near_field(real amount, real z)
{
	fixup_alpha(z);
	if (amount > 0.0f)
	{
		rasterizer_dof_supablur(
			amount,
			4,
			_rasterizer_target_depth_of_field_near,
			_rasterizer_target_depth_of_field_near,
			_rasterizer_target_bump_accumulate,
			_rasterizer_target_render_secondary,
			g_dof_downscale,
			1.5f,
			false,
			NULL,
			NULL,
			NULL,
			NULL);
	}
}

void rasterizer_dof_blur_far_field(real amount)
{
	if (amount > 0.0f)
	{
		rasterizer_dof_supablur(
			amount,
			4,
			global_rasterizer_state.rasterizer_target,
			global_rasterizer_state.rasterizer_target,
			_rasterizer_target_bump_accumulate,
			_rasterizer_target_render_secondary,
			g_dof_downscale,
			1.5f,
			false,
			NULL,
			NULL,
			NULL,
			NULL);
	}
}

void rasterizer_dof_bloom(real amount, real threshold, real intensity)
{
	real_rgb_color threshold_color;
	real_rgb_color intensity_color;

	threshold_color.red= threshold_color.green= threshold_color.blue= threshold;
	intensity_color.red= intensity_color.green= intensity_color.blue= intensity;
	if (intensity_color.red > 0.0f || intensity_color.green > 0.0f || intensity_color.blue > 0.0f)
	{
		rasterizer_dof_supablur(
			amount,
			4,
			global_rasterizer_state.rasterizer_target,
			global_rasterizer_state.rasterizer_target,
			_rasterizer_target_texture_accumulate,
			_rasterizer_target_depth_of_field_near,
			g_bloom_downscale,
			1.5f,
			true,
			global_real_rgb_black,
			&threshold_color,
			global_real_rgb_white,
			&intensity_color);
	}
}

void rasterizer_dof_bloom_color(real_rgb_color const *color0, real_rgb_color const *color1, real amount, real_rgb_color const *color2, real_rgb_color const *color3)
{
	if (color3->red > 0.0f || color3->green > 0.0f || color3->blue > 0.0f)
	{
		rasterizer_dof_supablur(
			amount,
			4,
			global_rasterizer_state.rasterizer_target,
			global_rasterizer_state.rasterizer_target,
			_rasterizer_target_shadow_primary,
			_rasterizer_target_shadow_secondary,
			g_bloom_downscale,
			1.5f,
			true,
			color0,
			color1,
			color2,
			color3);
	}
}

static void rasterizer_dof_supablur(
	real amount,
	long iteration_count,
	long source_target,
	long target,
	long temporary_target1,
	long temporary_target2,
	real downscale,
	real filter_scale,
	bool bloom,
	real_rgb_color const *color0,
	real_rgb_color const *color1,
	real_rgb_color const *color2,
	real_rgb_color const *color3)
{
	real const filter_growth_factor= square_root(2.0f);
	c_filter_pass filter;
	long iteration_index;

	filter.build_box_filter();

	rasterizer_submit_texture_stage_state(0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	rasterizer_submit_texture_stage_state(1, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	rasterizer_submit_texture_stage_state(2, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	rasterizer_submit_texture_stage_state(3, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);

	for (iteration_index= 0; iteration_index < iteration_count; iteration_index++)
	{
		real start_amount= (real)iteration_index / iteration_count;
		real end_amount= (real)(iteration_index + 1) / iteration_count;
		real blend= (amount - start_amount) / (end_amount - start_amount);
		bool last_iteration= false;

		if (blend <= 1.0f || iteration_index == iteration_count - 1)
		{
			last_iteration= true;
		}

		long const subpass_count= 2;
		long step_index;
		for (step_index= 0; step_index < subpass_count; step_index++)
		{
			bool first_step= iteration_index == 0 && step_index == 0;
			bool last_step= last_iteration && step_index > 0;
			long mode= 0;

			if (bloom)
			{
				if (first_step)
				{
					mode= 1;
				}
				else if (last_step)
				{
					mode= 2;
				}
			}

			real destination_scale= last_step ? 1.0f : downscale;
			real source_scale= first_step ? 1.0f : downscale;
			long destination= last_step ? target : step_index > 0 ? temporary_target2 : temporary_target1;
			long source= first_step ? source_target : step_index > 0 ? temporary_target1 : temporary_target2;

			filter_copy(
				&filter,
				last_step,
				PIN(blend, 0.0f, 1.0f) * filter_scale,
				PIN(blend, 0.0f, 1.0f) * filter_scale,
				source,
				destination,
				source_scale,
				destination_scale,
				mode,
				color0,
				color1,
				color2,
				color3);
			filter.scale(filter_growth_factor);
		}

		if (last_iteration)
		{
			break;
		}
	}
}

static void filter_copy(
	c_filter_pass const *filter,
	bool skip_filter,
	real filter_scale_x,
	real filter_scale_y,
	long source,
	long destination,
	real source_scale,
	real destination_scale,
	long mode,
	real_rgb_color const *color0,
	real_rgb_color const *color1,
	real_rgb_color const *color2,
	real_rgb_color const *color3)
{
	s_filter_pass_parameters parameters;
	real_rectangle2d bounds;
	fullscreen_quad_callback setup;

	parameters.filter= filter;
	parameters.filter_scale_x= filter_scale_x;
	parameters.filter_scale_y= filter_scale_y;
	parameters.source= source;
	parameters.destination= destination;
	parameters.source_scale= source_scale;
	parameters.destination_scale= destination_scale;
	parameters.skip_filter= skip_filter;
	parameters.color0= color0;
	parameters.color1= color1;
	parameters.color2= color2;
	parameters.color3= color3;
	real y1= global_window_parameters.camera.viewport_bounds.y1;
	real y0= global_window_parameters.camera.viewport_bounds.y0;
	real x1= global_window_parameters.camera.viewport_bounds.x1;
	real x0= global_window_parameters.camera.viewport_bounds.x0;
	switch (mode)
	{
		case 0:
			set_real_rectangle2d(&bounds, x0, x1, y0, y1);
			setup= filter_copy_pass_setup;
			break;
		case 1:
			set_real_rectangle2d(&bounds, x0, x1, y0, y1);
			setup= bloom_extract_pass_setup;
			break;
		default:
			set_real_rectangle2d(&bounds, x0, x1, y0, y1);
			setup= bloom_composite_pass_setup;
			break;
	}
	rasterizer_draw_fullscreen_quad(&bounds, setup, filter_copy_pass_get_register, NULL, &parameters);
}

inline void c_filter_pass::build_box_filter(void)
{
	samples[0].x= -0.5f;
	samples[0].y= -0.5f;
	samples[1].x= 0.5f;
	samples[1].y= -0.5f;
	samples[2].x= -0.5f;
	samples[2].y= 0.5f;
	samples[3].x= 0.5f;
	samples[3].y= 0.5f;
}

inline void c_filter_pass::scale(real scale)
{
	for (long i= 0; i < NUMBEROF(samples); i++)
	{
		samples[i].x= scale * samples[i].x;
		samples[i].y= scale * samples[i].y;
	}
}

static bool filter_copy_pass_setup(void *data)
{
	s_filter_pass_parameters const *parameters= (s_filter_pass_parameters const *)data;

	rasterizer_set_target((short)parameters->destination, 0, true);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);

	for (long stage= 0; stage < k_filter_sample_count; stage++)
	{
		rasterizer_set_target_as_texture((short)stage, (short)parameters->source, 0);
		rasterizer_set_texture_stage_usage(stage, _texture_stage_usage_target_linear);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	if (parameters->skip_filter)
	{
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
	}
	else
	{
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(4, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSAlphaInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_R1 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE);
		pixel_shader.definition.PSAlphaOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, 0);
	}
	rasterizer_submit_pixel_shader(&pixel_shader);

	return true;
}

static bool bloom_extract_pass_setup(void *data)
{
	s_filter_pass_parameters const *parameters= (s_filter_pass_parameters const *)data;

	rasterizer_set_target((short)parameters->destination, 0, true);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);

	for (long stage= 0; stage < k_filter_sample_count; stage++)
	{
		rasterizer_set_target_as_texture((short)stage, (short)parameters->source, 0);
		rasterizer_set_texture_stage_usage(stage, _texture_stage_usage_target_linear);
	}

	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(8, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T1 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_T3 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_V1, PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
	pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_ONE, PS_REGISTER_R0, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSRGBInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSRGBInputs[6]= PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_ONE, PS_REGISTER_V1, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[6]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_V0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSRGBInputs[7]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
	pixel_shader.definition.PSRGBOutputs[7]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
	pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(parameters->color0);
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0, PS_REGISTER_V0, PS_REGISTER_ZERO);
	pixel_shader.definition.PSFinalCombinerInputsEFG= 0;
	rasterizer_submit_pixel_shader(&pixel_shader);

	return true;
}

static bool bloom_composite_pass_setup(void *data)
{
	s_filter_pass_parameters const *parameters= (s_filter_pass_parameters const *)data;

	if (true)
	{
		rasterizer_set_target((short)parameters->destination, 0, true);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);

		for (long stage= 0; stage < k_filter_sample_count; stage++)
		{
			rasterizer_set_target_as_texture((short)stage, (short)parameters->source, 0);
			rasterizer_set_texture_stage_usage(stage, _texture_stage_usage_target_linear);
		}

		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		if (stencilshadow_control.unknown20)
		{
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_INVDESTCOLOR);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
			rasterizer_submit_renderstate(D3DRS_BLENDCOLOR, real_rgb_color_to_pixel32(parameters->color3));
		}
		if (global_frame_parameters.frame_type != 6)
		{
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		}
		else
		{
			rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		}
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);

		if (parameters->skip_filter)
		{
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32(parameters->color1);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T0, PS_REGISTER_C0);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(parameters->color3);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		}
		else
		{
			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
			pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(6, PS_COMBINERCOUNT_UNIQUE_C0 | PS_COMBINERCOUNT_UNIQUE_C1);
			pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE, PS_REGISTER_T1, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
			pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE, PS_REGISTER_T3, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R1, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
			pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R1, PS_REGISTER_ONE);
			pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_SHIFTRIGHT_1);
			pixel_shader.definition.PSConstant0[3]= real_rgb_color_to_pixel32(parameters->color1);
			pixel_shader.definition.PSRGBInputs[3]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_ONE, PS_REGISTER_R0, PS_REGISTER_C0);
			pixel_shader.definition.PSRGBOutputs[3]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSRGBInputs[4]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[4]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSRGBInputs[5]= PS_COMBINERINPUTS(PS_REGISTER_R1, PS_REGISTER_R1, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
			pixel_shader.definition.PSRGBOutputs[5]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY);
			pixel_shader.definition.PSFinalCombinerConstant0= real_rgb_color_to_pixel32(parameters->color2);
			pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_C0, PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_ZERO);
		}
		rasterizer_submit_pixel_shader(&pixel_shader);
	}

	return true;
}

static bool filter_copy_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	s_filter_pass_parameters const *parameters= (s_filter_pass_parameters const *)data;

	switch (register_index)
	{
		case 0:
			rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
			output->i= output->i * parameters->destination_scale;
			output->j= output->j * parameters->destination_scale;
			break;
		case 1:
		case 2:
		case 3:
		case 4:
			rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
			if (!parameters->skip_filter)
			{
				output->i= parameters->filter->samples[register_index - 1].x * parameters->filter_scale_x + output->i;
				output->j= parameters->filter->samples[register_index - 1].y * parameters->filter_scale_y + output->j;
			}
			output->i= output->i * parameters->source_scale;
			output->j= parameters->source_scale * output->j;
			break;
		default:
			return false;
	}

	return true;
}

void rasterizer_dof_prepare_fake_far_plane(real z)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_draw_fullscreen_quad(&bounds, dof_fake_far_plane_setup, dof_fake_far_plane_get_register, NULL, &z);
}

void rasterizer_dof_begin_far_region(real z)
{
}

void rasterizer_dof_end_far_region(void)
{
}

void rasterizer_dof_begin_near_region(real z)
{
}

void rasterizer_dof_end_near_region(void)
{
}

void rasterizer_dof_restore(void)
{
}

static bool dof_fake_far_plane_setup(void *data)
{
	if (true)
	{
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerConstant0= 0;
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0);
		rasterizer_submit_pixel_shader(&pixel_shader);
	}

	return true;
}

static bool dof_fake_far_plane_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	real z= *(real const *)data;

	switch (register_index)
	{
		case 0:
			rasterizer_fullscreen_quad_set_position(bounds, location, z, output);
			break;
		default:
			return false;
	}

	return true;
}

void rasterizer_dof_composite(void)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_draw_fullscreen_quad(&bounds, dof_composite_pass_setup, dof_composite_pass_get_register, NULL, NULL);
}

static bool dof_composite_pass_setup(void *data)
{
	if (true)
	{
		rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
		rasterizer_set_target_as_texture(0, _rasterizer_target_depth_of_field_near, 0);
		rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA, 0);
		rasterizer_submit_pixel_shader(&pixel_shader);
	}

	return true;
}

static bool dof_composite_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	switch (register_index)
	{
		case 0:
			rasterizer_fullscreen_quad_set_position(bounds, location, 1.0f, output);
			break;
		case 1:
		case 2:
			rasterizer_fullscreen_quad_set_fullscreen_texture(bounds, location, output);
			break;
		default:
			return false;
	}

	return true;
}

void rasterizer_crossfade_capture(void)
{
	s_crossfade_parameters parameters;
	real_rectangle2d bounds;

	parameters.source= global_rasterizer_state.rasterizer_target;
	parameters.destination= _rasterizer_target_depth_of_field_near;
	parameters.alpha= 1.0f;
	set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_draw_fullscreen_quad(&bounds, crossfade_pass_setup, dof_composite_pass_get_register, NULL, &parameters);
}

void rasterizer_crossfade(real alpha, real exponent)
{
	if (alpha > 0.0f)
	{
		s_crossfade_parameters parameters;
		real_rectangle2d bounds;

		parameters.source= _rasterizer_target_depth_of_field_near;
		parameters.destination= global_rasterizer_state.rasterizer_target;
		parameters.alpha= alpha;
		parameters.exponent= exponent;
		set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
		rasterizer_draw_fullscreen_quad(&bounds, crossfade_pass_setup, dof_composite_pass_get_register, NULL, &parameters);
	}
}

static bool crossfade_pass_setup(void *data)
{
	s_crossfade_parameters const *parameters= (s_crossfade_parameters const *)data;

	rasterizer_set_target((short)parameters->destination, 0, true);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	rasterizer_set_target_as_texture(0, (short)parameters->source, 0);
	rasterizer_set_texture_stage_usage(0, _texture_stage_usage_target_point);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, parameters->alpha < 1.0f ? TRUE : FALSE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerConstant0= real_alpha_to_pixel32((real)pow(parameters->alpha, parameters->exponent));
	pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	return true;
}

static void fixup_alpha(real z)
{
	real_rectangle2d bounds;

	set_real_rectangle2d(&bounds, global_window_parameters.camera.viewport_bounds.x0, global_window_parameters.camera.viewport_bounds.x1, global_window_parameters.camera.viewport_bounds.y0, global_window_parameters.camera.viewport_bounds.y1);
	rasterizer_draw_fullscreen_quad(&bounds, fixup_alpha_pass_setup, fixup_alpha_pass_get_register, NULL, &z);
	rasterizer_draw_fullscreen_quad(&bounds, fixup_alpha_pass_setup, fixup_alpha_pass_get_register, NULL, &z);
}

static bool fixup_alpha_pass_setup(void *data)
{
	s_fixup_alpha_parameters const *parameters= (s_fixup_alpha_parameters const *)data;

	rasterizer_set_target(_rasterizer_target_depth_of_field_near, 0, true);
	rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_fullscreen_quad);
	rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
	rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
	rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
	rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_ZFUNC, parameters->is_near ? D3DCMP_GREATER : D3DCMP_LESSEQUAL);
	rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
	rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
	rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
	rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	csmemset(&pixel_shader, 0, sizeof(pixel_shader));
	pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
	pixel_shader.definition.PSFinalCombinerConstant0= parameters->is_near ? 0xff000000 : 0;
	pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, 0);
	rasterizer_submit_pixel_shader(&pixel_shader);

	return true;
}

static bool fixup_alpha_pass_get_register(long register_index, real_rectangle2d const *bounds, real_point2d const *location, real_vector4d *output, void *data)
{
	real z= *(real const *)data;

	switch (register_index)
	{
		case 0:
			rasterizer_fullscreen_quad_set_position(bounds, location, z, output);
			break;
		default:
			return false;
	}

	return true;
}
