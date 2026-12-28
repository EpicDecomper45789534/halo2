/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "effects/lens_flare_definitions.h"
#include "game/game_globals.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_widgets.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_lens_flares.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"

#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\rasterizer\\xbox\\rasterizer_xbox_widgets.cpp"

#define SUN_GLOW_ENABLED true

enum
{
	_rasterizer_vertex_register_texcoord = 3,
	k_maximum_occlusion_test_spin_count = 0x1000000,
	RASTERIZER_TARGET_SUN_GLOW_SIZE = 64,
	k_sun_glow_texture_stage_count = 4,
	k_sun_glow_convolution_pass_count = 4
};

/* ---------- macros */

/* ---------- structures */

typedef void (*widget_render_proc)(long object_index, long widget_index);

struct s_widget_node_data
{
	long object_index;
	long widget_index;
	widget_render_proc render_proc;
};

/* ---------- prototypes */

bool rasterizer_widget_project_billboard(real_point3d const *point, real_vector4d *projected_center, real radius, real_vector2d *projected_axes);
static void widget_node_draw(byte *data);
static void rasterizer_sun_glow_copy_source(short target, real_rectangle2d const *bounds);
static short rasterizer_sun_glow_convolve(short primary_target, short secondary_target, short passes);

/* ---------- code */

void rasterizer_widget_submit(long object_index, long widget_index, real_point3d const *centroid, widget_render_proc render_proc, char const *name)
{
	static bool warned= false;

	if (render_proc)
	{
		s_rasterizer_transparent_node *node= rasterizer_transparent_geometry_new_node();

		match_assert(THIS_FILE, 38, centroid);

		if (node)
		{
			s_widget_node_data *node_data= (s_widget_node_data *)node->render_func_data;
			real_vector3d forward;

			match_assert(THIS_FILE, 45, sizeof(s_widget_node_data)<=k_rasterizer_transparent_node_data_size);

			vector_from_points3d(&global_window_parameters.camera.position, centroid, &forward);
			node->sort_layer= 0;
			node->z_sort= -dot_product3d(&global_window_parameters.camera.forward, &forward);
			node->render_func= widget_node_draw;
			node->centroid= *centroid;
			csstrnzcpy(node->name, name, sizeof(node->name));

			node_data->object_index= object_index;
			node_data->widget_index= widget_index;
			node_data->render_proc= render_proc;
		}
		else if (!warned)
		{
			error(_error_silent, "### ERROR too many transparent geometry groups");
			warned= true;
		}
	}
}

void rasterizer_widget_begin(short type, word flags)
{
	bool success= true;

	match_assert(THIS_FILE, 82, global_d3d_device);

	switch (type)
	{
	case _rasterizer_widget_type_sprite:
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_bit) ? D3DZB_USEW : D3DZB_FALSE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, TEST_FLAG(flags, _rasterizer_widget_zbuffer_write_bit) ? TRUE : FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_widget_set_tint_factor(1.0f);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
		rasterizer_submit_stipple(1.0f);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(3, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_R1, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[2]= PS_COMBINERINPUTS(PS_REGISTER_V0, PS_REGISTER_T0, PS_REGISTER_V0 | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_V1 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[2]= PS_COMBINEROUTPUTS(PS_REGISTER_V0, PS_REGISTER_V1, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_V1, PS_REGISTER_EF_PROD, PS_REGISTER_ZERO, PS_REGISTER_V0);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_R1, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_submit_pixel_shader(&pixel_shader);
		break;
	case _rasterizer_widget_type_occlusion_test:
		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, rasterizer_debug_options.lens_flares_occlusion_debug ? D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE : 0);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, rasterizer_debug_options.lens_flares_occlusion_debug);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);
		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
		rasterizer_submit_stipple(1.0f);

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ONE);
		rasterizer_submit_pixel_shader(&pixel_shader);
		break;
	default:
		match_vassert(THIS_FILE, 190, false, "### ERROR unsupported widget type");
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_begin failed");
	}
}

bool rasterizer_widget_set_texture(short stage, long bitmap_group_index, short bitmap_index)
{
	bool success= true;
	bool missing;

	match_assert(THIS_FILE, 209, global_d3d_device);

	if (bitmap_group_index != NONE)
	{
		missing= rasterizer_set_texture_non_blocking(stage, _bitmap_type_2d, _bitmap_usage_multiplicative, bitmap_group_index, bitmap_index);
	}
	else
	{
		missing= rasterizer_set_texture_direct_non_blocking(stage, global_rasterizer_data->glow.index, bitmap_index);
	}

	if (!missing)
	{
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_texture failed");
	}

	return missing;
}

void rasterizer_widget_set_tint_factor(real tint_factor)
{
	bool success= true;

	match_assert(THIS_FILE, 242, global_d3d_device);

	RASTERIZER_XBOX_CALL(244, IDirect3DDevice8_SetVertexData2f(global_d3d_device, 8, tint_factor, 0.0f));

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_begin failed");
	}
}

void rasterizer_widget_set_zbuffer_enable(bool zbuffer_enable)
{
	bool success= true;

	match_assert(THIS_FILE, 258, global_d3d_device);

	rasterizer_submit_renderstate(D3DRS_ZENABLE, zbuffer_enable ? D3DZB_USEW : D3DZB_FALSE);

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_set_zbuffer_read failed");
	}
}

void rasterizer_widget_draw_sprite2d(real_point2d const *point, real radius, real_vector2d const *scale, real_vector2d const *texture_size, real rotation, unsigned long color)
{
	bool success= true;

	match_assert(THIS_FILE, 280, point);
	match_assert(THIS_FILE, 281, global_d3d_device);

	if (radius > 0.0f)
	{
		real dx;
		real dy;
		real sx;
		real sy;
		short u1;
		short v1;

		if (rotation != 0.0f)
		{
			real cos_theta= cosine(rotation);
			real sin_theta= sine(rotation);

			match_assert(THIS_FILE, 293, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

			dx= cos_theta - sin_theta;
			dy= sin_theta + cos_theta;
		}
		else
		{
			dx= dy= 1.0f;
		}

		if (scale)
		{
			sx= scale->i;
			sy= scale->j;
		}
		else
		{
			sx= sy= 1.0f;
		}

		u1= texture_size ? (short)texture_size->i : 1;
		v1= texture_size ? (short)texture_size->j : 1;

		rasterizer_synchronize_textures();

		RASTERIZER_XBOX_CALL(317, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
		RASTERIZER_XBOX_CALL(318, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, color));
		RASTERIZER_XBOX_CALL(319, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
		RASTERIZER_XBOX_CALL(320, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, point->x - dx*sx, point->y - dy*sy));
		RASTERIZER_XBOX_CALL(321, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, u1, 0));
		RASTERIZER_XBOX_CALL(322, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, point->x + dy*sx, point->y - dx*sy));
		RASTERIZER_XBOX_CALL(323, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, u1, v1));
		RASTERIZER_XBOX_CALL(324, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, point->x + dx*sx, point->y + dy*sy));
		RASTERIZER_XBOX_CALL(325, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, v1));
		RASTERIZER_XBOX_CALL(326, IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, point->x - dy*sx, point->y + dx*sy));
		RASTERIZER_XBOX_CALL(327, IDirect3DDevice8_End(global_d3d_device));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_sprite2d failed");
	}
}

void rasterizer_widget_draw_sprite3d(real_point3d const *point, real radius, real_vector2d const *scale, real rotation, unsigned long color)
{
	bool success= true;
	real_vector4d center;
	real_vector2d axes;

	rotation += 30.0f;

	match_assert(THIS_FILE, 350, point);
	match_assert(THIS_FILE, 351, global_d3d_device);

	if (radius > 0.0f && rasterizer_widget_project_billboard(point, &center, radius, &axes))
	{
		real dx;
		real dy;
		real sx;
		real sy;

		if (rotation != 0.0f)
		{
			real cos_theta= cosine((_pi / 180.0f) * rotation);
			real sin_theta= sine((_pi / 180.0f) * rotation);

			match_assert(THIS_FILE, 362, fabs(cos_theta*cos_theta + sin_theta*sin_theta - 1.0f)<_real_epsilon);

			dx= cos_theta * axes.i - sin_theta * axes.j;
			dy= sin_theta * axes.i + cos_theta * axes.j;
		}
		else
		{
			dx= axes.i;
			dy= axes.j;
		}

		if (scale)
		{
			sx= scale->i;
			sy= scale->j;
		}
		else
		{
			sx= sy= 1.0f;
		}

		rasterizer_synchronize_textures();

		RASTERIZER_XBOX_CALL(384, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
		RASTERIZER_XBOX_CALL(385, IDirect3DDevice8_SetVertexDataColor(global_d3d_device, 9, color));
		RASTERIZER_XBOX_CALL(386, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
		RASTERIZER_XBOX_CALL(387, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i - dx*sx, center.j - dy*sy, center.k, center.l));
		RASTERIZER_XBOX_CALL(388, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
		RASTERIZER_XBOX_CALL(389, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i + dy*sx, center.j - dx*sy, center.k, center.l));
		RASTERIZER_XBOX_CALL(390, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
		RASTERIZER_XBOX_CALL(391, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i + dx*sx, center.j + dy*sy, center.k, center.l));
		RASTERIZER_XBOX_CALL(392, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
		RASTERIZER_XBOX_CALL(393, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, center.i - dy*sx, center.j + dx*sy, center.k, center.l));
		RASTERIZER_XBOX_CALL(394, IDirect3DDevice8_End(global_d3d_device));
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_draw_sprite3d failed");
	}
}

void rasterizer_widget_end(void)
{
}

long rasterizer_widget_submit_occlusion_test(real_point3d const *point, real radius, long index)
{
	bool success= true;
	long occlusion_pixels= 0;
	real_vector4d center;
	real_vector2d axes;

	if (rasterizer_debug_options.lens_flares_occlusion)
	{
		if (rasterizer_widget_project_billboard(point, &center, radius, &axes))
		{
			rectangle2d bounds;

			axes.i= MAX(1.0f, axes.i);
			axes.j= MAX(1.0f, axes.j);
			bounds.x0= (short)real_to_long_floor(PIN(center.i - axes.i, -SHORT_MAX, SHORT_MAX));
			bounds.y0= (short)real_to_long_floor(PIN(center.j - axes.j, -SHORT_MAX, SHORT_MAX));
			bounds.x1= (short)real_to_long_floor(PIN(center.i + axes.i, -SHORT_MAX, SHORT_MAX));
			bounds.y1= (short)real_to_long_floor(PIN(center.j + axes.j, -SHORT_MAX, SHORT_MAX));
			occlusion_pixels= MAX(0, (bounds.x1 - bounds.x0) * (bounds.y1 - bounds.y0));
			center.k= PIN(center.k, 0.0f, 16777215.0f);
			center.l= PIN(center.l, 0.0f, 16777215.0f);

			if (occlusion_pixels > 0)
			{
				rasterizer_synchronize_textures();

				RASTERIZER_XBOX_CALL(445, IDirect3DDevice8_BeginVisibilityTest(global_d3d_device));
				RASTERIZER_XBOX_CALL(446, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(447, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, (real)bounds.x0, (real)bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(448, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, (real)bounds.x1, (real)bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(449, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, (real)bounds.x1, (real)bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(450, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, (real)bounds.x0, (real)bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(451, IDirect3DDevice8_End(global_d3d_device));
				RASTERIZER_XBOX_CALL(452, IDirect3DDevice8_EndVisibilityTest(global_d3d_device, index));
			}
		}
		else
		{
			occlusion_pixels= 0;
		}
	}
	else
	{
		occlusion_pixels= 1;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_submit_occlusion_test failed");
	}

	return occlusion_pixels;
}

long rasterizer_widget_get_occlusion_test_result(long index)
{
	bool success= true;
	UINT occlusion_test_result= NONE;

	if (rasterizer_debug_options.lens_flares_occlusion)
	{
		ULONGLONG timestamp;
		HRESULT hr= IDirect3DDevice8_GetVisibilityTestResult(global_d3d_device, index, &occlusion_test_result, &timestamp);

		if (hr == D3DERR_TESTINCOMPLETE)
		{
			long spin_count= 0;

			rasterizer_profile_stall_spin_begin(_rasterizer_profile_stall_occlusion_test);
			while (hr == D3DERR_TESTINCOMPLETE)
			{
				hr= IDirect3DDevice8_GetVisibilityTestResult(global_d3d_device, index, &occlusion_test_result, &timestamp);
				spin_count++;
				if (spin_count > k_maximum_occlusion_test_spin_count)
				{
					error(_error_silent, "### WARNING widget occlusion failed - filthy hobbitses!");
					occlusion_test_result= 0;
					timestamp= 0;
					break;
				}
			}
			rasterizer_profile_stall_spin_end();
		}

		RASTERIZER_XBOX_CALL(512, hr);

		match_assert(THIS_FILE, 514, (occlusion_test_result&0x80000000)==0);
	}
	else
	{
		occlusion_test_result= 1;
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_widget_get_occlusion_test_result failed");
	}

	return occlusion_test_result;
}

bool rasterizer_widget_project_billboard(real_point3d const *point, real_vector4d *projected_center, real radius, real_vector2d *projected_axes)
{
	bool result= false;

	if (radius > 0.0f)
	{
		real dx;
		real z;
		real x;
		real y;
		real dy;
		real w;
		short viewport_width= global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
		short viewport_height= global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;

		{
			real_point3d p_view;

			matrix4x3_transform_point(&global_window_parameters.projection.world_to_view, point, &p_view);
			x= global_window_parameters.projection.projection_matrix[0][0] * p_view.x + global_window_parameters.projection.projection_matrix[1][0] * p_view.y + global_window_parameters.projection.projection_matrix[2][0] * p_view.z + global_window_parameters.projection.projection_matrix[3][0];
			y= global_window_parameters.projection.projection_matrix[0][1] * p_view.x + global_window_parameters.projection.projection_matrix[1][1] * p_view.y + global_window_parameters.projection.projection_matrix[2][1] * p_view.z + global_window_parameters.projection.projection_matrix[3][1];
			z= global_window_parameters.projection.projection_matrix[0][2] * p_view.x + global_window_parameters.projection.projection_matrix[1][2] * p_view.y + global_window_parameters.projection.projection_matrix[2][2] * p_view.z + global_window_parameters.projection.projection_matrix[3][2];
			w= global_window_parameters.projection.projection_matrix[0][3] * p_view.x + global_window_parameters.projection.projection_matrix[1][3] * p_view.y + global_window_parameters.projection.projection_matrix[2][3] * p_view.z + global_window_parameters.projection.projection_matrix[3][3];

			dx= global_window_parameters.projection.projection_matrix[0][0] * radius;
			dy= global_window_parameters.projection.projection_matrix[1][1] * radius;
		}

		if (z > 0.0f)
		{
			real one_over_w= 1.0f / w;

			projected_center->i= ((x * one_over_w + 1.0f) * viewport_width - 1.0f) * 0.5f;
			projected_center->j= ((1.0f - y * one_over_w) * viewport_height - 1.0f) * 0.5f;
			projected_center->k= 16777215.0f * MIN(1.0f, z * one_over_w);
			projected_center->l= 16777215.0f * (w / global_window_parameters.camera.z_far);
			projected_axes->i= 0.5f * dx * one_over_w * viewport_width;
			projected_axes->j= 0.5f * dy * one_over_w * viewport_height;
			result= true;
		}
	}

	return result;
}

static void widget_node_draw(byte *data)
{
	s_widget_node_data *node_data= (s_widget_node_data *)data;

	node_data->render_proc(node_data->object_index, node_data->widget_index);
}

void rasterizer_sun_glow_draw(rasterizer_lens_flare_submit_parameters const *flare)
{
	static profile_section profile_section_rasterizer_sun_glow_draw= { "rasterizer_sun_glow_draw", NONE, true };

	bool success= true;

	profile_enter(profile_section_rasterizer_sun_glow_draw);

	match_assert(THIS_FILE, 586, global_d3d_device);

	if (SUN_GLOW_ENABLED)
	{
		real_vector3d eye_to_corona_vector;
		real cosine_angle;
		real brightness;
		real_point3d position;
		real_vector4d center;
		real_vector2d axes;

		vector_from_points3d(&global_window_parameters.camera.position, &flare->position, &eye_to_corona_vector);
		normalize3d(&eye_to_corona_vector);
		cosine_angle= dot_product3d(&global_window_parameters.camera.forward, &eye_to_corona_vector);
		brightness= PIN((cosine_angle - 0.70710677f) / (1.0f - 0.70710677f), 0.0f, 1.0f);
		point_from_line3d(&global_window_parameters.camera.position, &eye_to_corona_vector, global_window_parameters.camera.z_far / cosine_angle, &position);

		/* Local function pointer keeps VC 7.0 from assuming center/axes do not escape. */
		bool (*const project_billboard)(real_point3d const *, real_vector4d *, real, real_vector2d *)= rasterizer_widget_project_billboard;

		if (project_billboard(&position, &center, flare->definition->occlusion_radius, &axes))
		{
			real_rectangle2d bounds;
			real_rectangle2d screen_bounds;

			center.i= floor(center.i + 0.5f);
			center.j= floor(center.j + 0.5f);
			bounds.x0= center.i - 32.0f;
			bounds.y0= center.j - 32.0f;
			bounds.x1= center.i + 32.0f;
			bounds.y1= center.j + 32.0f;
			screen_bounds.x0= global_window_parameters.camera.viewport_bounds.x0 + bounds.x0;
			screen_bounds.y0= global_window_parameters.camera.viewport_bounds.y0 + bounds.y0;
			screen_bounds.x1= global_window_parameters.camera.viewport_bounds.x0 + bounds.x1;
			screen_bounds.y1= global_window_parameters.camera.viewport_bounds.y0 + bounds.y1;

			if (screen_bounds.x0 < global_window_parameters.camera.viewport_bounds.x1 &&
				screen_bounds.y0 < global_window_parameters.camera.viewport_bounds.y1 &&
				screen_bounds.x1 > global_window_parameters.camera.viewport_bounds.x0 &&
				screen_bounds.y1 > global_window_parameters.camera.viewport_bounds.y0)
			{
				short target= NONE;

				center.k= 16777215.0f;
				center.l= 16777215.0f;

				rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
				pixel_shader.definition.PSFinalCombinerConstant0= D3DCOLOR_ARGB(0, 0, 0, 0);
				pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
				rasterizer_submit_pixel_shader(&pixel_shader);

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(686, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(687, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(688, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(689, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(690, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(691, IDirect3DDevice8_End(global_d3d_device));

				rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
				rasterizer_set_texture_direct(0, global_rasterizer_data->glow.index, 0, 0.0f);
				rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
				rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
				rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
				rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_USEW);
				rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
				rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
				pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
				pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_CHANNEL_ALPHA, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
				pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_2);
				pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA);
				pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
				rasterizer_submit_pixel_shader(&pixel_shader);

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(729, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(730, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
				RASTERIZER_XBOX_CALL(731, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(732, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
				RASTERIZER_XBOX_CALL(733, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y0, center.k, center.l));
				RASTERIZER_XBOX_CALL(734, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
				RASTERIZER_XBOX_CALL(735, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1, bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(736, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
				RASTERIZER_XBOX_CALL(737, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0, bounds.y1, center.k, center.l));
				RASTERIZER_XBOX_CALL(738, IDirect3DDevice8_End(global_d3d_device));

				rasterizer_sun_glow_copy_source(_rasterizer_target_sun_glow_primary, &screen_bounds);
				rasterizer_sun_glow_copy_source(_rasterizer_target_sun_glow_secondary, &screen_bounds);
				target= rasterizer_sun_glow_convolve(_rasterizer_target_sun_glow_primary, _rasterizer_target_sun_glow_secondary, k_sun_glow_convolution_pass_count);

				{
					short const num_passes= 16;
					short pass;

					rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_lens_flare);
					rasterizer_set_target_as_texture(0, target, 0);
					rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
					rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
					rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
					rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
					rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
					rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
					rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ONE);
					rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
					rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
					rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_ALWAYS);
					rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
					pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
					pixel_shader.definition.PSConstant0[0]= D3DCOLOR_ARGB(0, 176, 176, 128);
					pixel_shader.definition.PSConstant1[0]= D3DCOLOR_ARGB(0, 255, 255, 255);
					pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0 | PS_INPUTMAPPING_EXPAND_NORMAL, PS_REGISTER_ONE, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA | PS_INPUTMAPPING_UNSIGNED_INVERT, PS_REGISTER_C0, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C1);
					pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
					pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_R0, PS_REGISTER_T0, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
					pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_V0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
					rasterizer_submit_pixel_shader(&pixel_shader);

					for (pass= 0; pass < num_passes; pass++)
					{
						real r= (real)pass / 16.0f;

						r *= 80.0f;
						r -= 4.0f;

						rasterizer_synchronize_textures();
						RASTERIZER_XBOX_CALL(806, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
						RASTERIZER_XBOX_CALL(807, IDirect3DDevice8_SetVertexData4f(global_d3d_device, 9, 0.0f, 0.0f, 0.0f, brightness/(real)(pass + 1)));
						RASTERIZER_XBOX_CALL(808, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
						RASTERIZER_XBOX_CALL(809, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0 - r, bounds.y0 - r, center.k, center.l));
						RASTERIZER_XBOX_CALL(810, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
						RASTERIZER_XBOX_CALL(811, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1 + r, bounds.y0 - r, center.k, center.l));
						RASTERIZER_XBOX_CALL(812, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
						RASTERIZER_XBOX_CALL(813, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x1 + r, bounds.y1 + r, center.k, center.l));
						RASTERIZER_XBOX_CALL(814, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
						RASTERIZER_XBOX_CALL(815, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, bounds.x0 - r, bounds.y1 + r, center.k, center.l));
						RASTERIZER_XBOX_CALL(816, IDirect3DDevice8_End(global_d3d_device));
					}
				}
			}
		}
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_draw failed");
	}

	profile_exit(profile_section_rasterizer_sun_glow_draw);
}

static void rasterizer_sun_glow_copy_source(short target, real_rectangle2d const *bounds)
{
	bool success= true;

	match_assert(THIS_FILE, 324, bounds);
	match_assert(THIS_FILE, 325, global_d3d_device);

	if (SUN_GLOW_ENABLED)
	{
		rasterizer_set_target_as_texture(0, _rasterizer_target_render_primary, 0);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(0, D3DTSS_MIPFILTER, D3DTEXF_POINT);

		rasterizer_set_texture_direct(1, global_rasterizer_data->glow.index, 0, 0.0f);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_texture_stage_state(1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_convolution);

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

			RASTERIZER_XBOX_CALL(372, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_NONE, PS_TEXTUREMODES_NONE);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(1, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSConstant0[0]= D3DCOLOR_ARGB(192, 0, 0, 0);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T1 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO, PS_REGISTER_ZERO);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_R0, PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_COMBINEROUTPUT_SHIFTLEFT_1);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_T0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSFinalCombinerInputsEFG= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_ZERO);
		rasterizer_submit_pixel_shader(&pixel_shader);

		rasterizer_set_target(target, 0, false);

		{
			real z= 16777215.0f;
			real w= 16777215.0f;
			real offset= 0.53125f;
			real width= 64.0f;
			real height= 64.0f;

			rasterizer_synchronize_textures();
			RASTERIZER_XBOX_CALL(397, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
			RASTERIZER_XBOX_CALL(398, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
			RASTERIZER_XBOX_CALL(399, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, offset, offset, z, w));
			RASTERIZER_XBOX_CALL(400, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
			RASTERIZER_XBOX_CALL(401, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, width + offset, offset, z, w));
			RASTERIZER_XBOX_CALL(402, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
			RASTERIZER_XBOX_CALL(403, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, width + offset, height + offset, z, w));
			RASTERIZER_XBOX_CALL(404, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
			RASTERIZER_XBOX_CALL(405, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, offset, height + offset, z, w));
			RASTERIZER_XBOX_CALL(406, IDirect3DDevice8_End(global_d3d_device));
		}

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_copy_source failed");
	}
}

static short rasterizer_sun_glow_convolve(short primary_target, short secondary_target, short passes)
{
	bool success= true;

	match_assert(THIS_FILE, 428, primary_target>=0 && primary_target<NUMBER_OF_RASTERIZER_TARGETS);
	match_assert(THIS_FILE, 429, secondary_target>=0 && secondary_target<NUMBER_OF_RASTERIZER_TARGETS);
	match_assert(THIS_FILE, 430, global_d3d_device);

	if (passes > 0)
	{
		short pass;

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_DESTALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZBIAS, 0);

		rasterizer_set_vertex_shader(_rasterizer_global_vertex_shader_convolution);

		{
			real const scale= 1.0f / RASTERIZER_TARGET_SUN_GLOW_SIZE;
			real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4]=
			{
				{ 1.0f, 0.0f, 0.0f, -0.5f * scale },
				{ 0.0f, 1.0f, 0.0f, -0.5f * scale },
				{ 1.0f, 0.0f, 0.0f, 0.5f * scale },
				{ 0.0f, 1.0f, 0.0f, 0.5f * scale },
				{ 1.0f, 0.0f, 0.0f, -0.5f * scale },
				{ 0.0f, 1.0f, 0.0f, 0.5f * scale },
				{ 1.0f, 0.0f, 0.0f, 0.5f * scale },
				{ 0.0f, 1.0f, 0.0f, -0.5f * scale }
			};

			RASTERIZER_XBOX_CALL(505, IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT));
		}

		csmemset(&pixel_shader, 0, sizeof(pixel_shader));
		pixel_shader.definition.PSTextureModes= PS_TEXTUREMODES(PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D, PS_TEXTUREMODES_PROJECT2D);
		pixel_shader.definition.PSCombinerCount= PS_COMBINERCOUNT(2, PS_COMBINERCOUNT_MUX_LSB | PS_COMBINERCOUNT_SAME_C0 | PS_COMBINERCOUNT_SAME_C1);
		pixel_shader.definition.PSConstant0[0]= D3DCOLOR_ARGB(255, 0, 0, 0);
		pixel_shader.definition.PSAlphaInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T0, PS_REGISTER_ONE_HALF, PS_REGISTER_T1, PS_REGISTER_ONE_HALF);
		pixel_shader.definition.PSAlphaOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[0]= PS_COMBINERINPUTS(PS_REGISTER_T2, PS_REGISTER_ONE_HALF, PS_REGISTER_T3, PS_REGISTER_ONE_HALF);
		pixel_shader.definition.PSRGBOutputs[0]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSRGBInputs[1]= PS_COMBINERINPUTS(PS_REGISTER_R0 | PS_CHANNEL_ALPHA, PS_REGISTER_C0 | PS_CHANNEL_ALPHA, PS_REGISTER_R0, PS_REGISTER_C0 | PS_CHANNEL_ALPHA);
		pixel_shader.definition.PSRGBOutputs[1]= PS_COMBINEROUTPUTS(PS_REGISTER_DISCARD, PS_REGISTER_DISCARD, PS_REGISTER_R0, PS_COMBINEROUTPUT_IDENTITY | PS_COMBINEROUTPUT_AB_MULTIPLY | PS_COMBINEROUTPUT_AB_CD_SUM);
		pixel_shader.definition.PSFinalCombinerInputsABCD= PS_COMBINERINPUTS(PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_ZERO, PS_REGISTER_R0);
		rasterizer_submit_pixel_shader(&pixel_shader);

		for (pass= 0; pass < passes; pass++)
		{
			short stage_index;
			short source_target= (pass & 1) ? secondary_target : primary_target;
			short destination_target= (pass & 1) ? primary_target : secondary_target;

			for (stage_index= 0; stage_index < k_sun_glow_texture_stage_count; stage_index++)
			{
				rasterizer_set_target_as_texture(stage_index, source_target, 0);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSU, D3DTADDRESS_BORDER);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_ADDRESSV, D3DTADDRESS_BORDER);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
				rasterizer_submit_texture_stage_state(stage_index, D3DTSS_MIPFILTER, D3DTEXF_POINT);
			}

			rasterizer_set_target(destination_target, 0, false);

			pixel_shader.definition.PSConstant0[0]= (pass > 0 ? 127 : 255) << 24;
			rasterizer_submit_pixel_shader(&pixel_shader);

			{
				real z= 16777215.0f;
				real w= 16777215.0f;
				real offset= 0.53125f;
				real width= 64.0f;
				real height= 64.0f;

				rasterizer_synchronize_textures();
				RASTERIZER_XBOX_CALL(554, IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN));
				RASTERIZER_XBOX_CALL(555, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 0));
				RASTERIZER_XBOX_CALL(556, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, offset, offset, z, w));
				RASTERIZER_XBOX_CALL(557, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 0));
				RASTERIZER_XBOX_CALL(558, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, width + offset, offset, z, w));
				RASTERIZER_XBOX_CALL(559, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 1, 1));
				RASTERIZER_XBOX_CALL(560, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, width + offset, height + offset, z, w));
				RASTERIZER_XBOX_CALL(561, IDirect3DDevice8_SetVertexData2s(global_d3d_device, _rasterizer_vertex_register_texcoord, 0, 1));
				RASTERIZER_XBOX_CALL(562, IDirect3DDevice8_SetVertexData4f(global_d3d_device, VSDE_VERTEX, offset, height + offset, z, w));
				RASTERIZER_XBOX_CALL(563, IDirect3DDevice8_End(global_d3d_device));
			}
		}

		rasterizer_set_target((short)global_rasterizer_state.rasterizer_target, 0, true);
	}

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_sun_glow_convolve failed");
	}

	return (passes & 1) ? secondary_target : primary_target;
}
