/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps_inlines.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_vertex_shaders.h"
#include "shaders/shader_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_dynavobgeom.c"

enum
{
	VSDE_VERTEX = 0,
	VSDE_TEXCOORD = 4,
	VSDE_COLOR = 9,

	NUMBER_OF_SCREEN_MAPS = 3,

	_vsh_screen = 35,

	VSH_CONSTANTS__SCREENPROJ_OFFSET = -68,
	VSH_CONSTANTS__SCREENPROJ_COUNT = 5,
	VSH_CONSTANTS__SCREENMAPS_OFFSET = -63,
	VSH_CONSTANTS__SCREENMAPS_COUNT = 6
};

/* rasterizer_dynamic_screen_geometry_parameters.map0_to_1_blend_function, map1_to_2_blend_function */
enum
{
	_screen_blend_function_blend = 0,
	_screen_blend_function_add,
	_screen_blend_function_subtract,
	_screen_blend_function_multiply,
	_screen_blend_function_multiply2x,
	_screen_blend_function_dot
};

/* ---------- prototypes */

static void submit_screen_vertex(struct dynamic_screen_vertex const *vertex);

/* ---------- globals */

static boolean transparent_geometry_warning_issued;

/* ---------- public code */

void _rasterizer_hud_begin(void)
{
	rasterizer_profile_begin(27);
}

void _rasterizer_hud_end(void)
{
	rasterizer_profile_end(27);
}

void _rasterizer_dynamic_unlit_geometry_draw(struct shader const *shader, struct bitmap_data const *primary_map, struct render_animation const *animation, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags)
{
	match_assert(THIS_FILE, 38, global_d3d_device);

	if (rasterizer_debug_options.draw_dynamic_unlit_geometry)
	{
		struct transparent_geometry_group *group;
		real_vector3d camera_to_centroid;

		match_assert(THIS_FILE, 42, !TEST_FLAG(geometry_flags, _rasterizer_geometry_viewspace_bit) || shader->base.type==_shader_type_effect);
		match_assert(THIS_FILE, 44, shader->base.type==_shader_type_effect);
		match_assert(THIS_FILE, 52, centroid);

		vector_from_points3d(&global_window_parameters.camera.position, centroid, &camera_to_centroid);

		group = rasterizer_transparent_geometry_new_group();
		if (group)
		{
			real_plane3d plane;

			plane.n.i = 0.0f;
			plane.n.j = 0.0f;
			plane.n.k = 0.0f;
			plane.d = 0.0f;

			group->geometry_flags = geometry_flags;
			group->object_index = 0;
			group->source_object_index = 0;
			group->shader = shader;
			group->shader_permutation_index = 0;
			group->effect.type = 0;
			group->dynamic_triangle_buffer_index = dynamic_triangle_buffer_index;
			group->triangle_buffer = NULL;
			group->first_triangle_index = 0;
			group->triangle_count = triangle_count;
			group->dynamic_vertex_buffer_index = dynamic_vertex_buffer_index;
			group->vertex_buffers = NULL;
			group->lightmap = primary_map;
			group->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &camera_to_centroid);
			group->centroid = *centroid;
			group->plane = plane;
			group->model_base_map_scale.i = group->model_base_map_scale.j = 1.0f;

			if (shader->base.type == _shader_type_effect)
			{
				struct shader_effect const *effect = (struct shader_effect const *)shader_get_and_verify_type(shader, _shader_type_effect);

				if (effect->effect.flags & 1)
				{
					group->z_sort += 0.25f;
				}
			}

			group->node_matrices = NULL;
			group->node_matrix_count = 0;
			group->lighting = NULL;
			group->animation = NULL;

			if (rasterizer_debug_options.statistics_mode == 2)
			{
				rasterizer_frame_statistics.dynamic_unlit_group_count++;
				rasterizer_frame_statistics.dynamic_unlit_triangle_count += triangle_count;
				if (triangle_count > rasterizer_frame_statistics.dynamic_unlit_maximum_triangle_count)
				{
					rasterizer_frame_statistics.dynamic_unlit_maximum_triangle_count = triangle_count;
				}
				rasterizer_frame_statistics.dynamic_unlit_vertex_count += rasterizer_frame_statistics_count_dynamic_vertices(dynamic_triangle_buffer_index, 0, triangle_count);
			}
		}
		else if (!transparent_geometry_warning_issued)
		{
			error(_error_silent, "### ERROR too many transparent geometry groups");
			transparent_geometry_warning_issued = TRUE;
		}
	}
}

void _rasterizer_dynamic_lit_geometry_draw(struct shader const *shader, struct bitmap_data const *primary_map, struct render_animation const *animation, struct render_lighting const *lighting, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags)
{
}

void _rasterizer_dynamic_screen_geometry_draw(
	struct rasterizer_dynamic_screen_geometry_parameters const *parameters,
	long dynamic_triangle_buffer_index,
	long dynamic_vertex_buffer_index,
	long triangle_count)
{
	match_assert(THIS_FILE, 245, global_d3d_device);

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && !global_window_parameters.rasterizer_target)
	{
		match_assert(THIS_FILE, 250, parameters);
		match_assert(THIS_FILE, 252, parameters->map[0]);
		match_assert(THIS_FILE, 254, !parameters->map[2] || parameters->map[1]);
		match_assert(THIS_FILE, 256, !parameters->map[1] || !parameters->meter_parameters);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
		rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);

		{
			short width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real offset_x = parameters->offset ? parameters->offset->i * 2.0f / width : 0.0f;
			real offset_y = parameters->offset ? parameters->offset->j * -2.0f / height : 0.0f;
						real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ 2.0f / width, 0.0f, 0.0f, offset_x - (1.0f / width + 1.0f) },
				{ 0.0f, -2.0f / height, 0.0f, 1.0f / height + offset_y + 1.0f },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ parameters->map_texture_scale[0].i, parameters->map_texture_scale[0].j, 0.0f, 1.0f }
			};
			real vsh_constants__screenmaps[VSH_CONSTANTS__SCREENMAPS_COUNT][4] =
			{
				{ parameters->map_texture_scale[1].i, parameters->map_texture_scale[1].j, parameters->map_texture_scale[2].i, parameters->map_texture_scale[2].j },
				{ parameters->map_anchor_screen[0] ? 1.0f : 0.0f, parameters->map_anchor_screen[0] ? 0.0f : 1.0f,
					parameters->map_anchor_screen[1] ? 1.0f : 0.0f, parameters->map_anchor_screen[1] ? 0.0f : 1.0f },
				{ parameters->map_anchor_screen[2] ? 1.0f : 0.0f, parameters->map_anchor_screen[2] ? 0.0f : 1.0f,
					parameters->map_offset[0] ? parameters->map_offset[0]->x : 0.0f, parameters->map_offset[0] ? parameters->map_offset[0]->y : 0.0f },
				{ parameters->map_offset[1] ? parameters->map_offset[1]->x : 0.0f, parameters->map_offset[1] ? parameters->map_offset[1]->y : 0.0f,
					parameters->map_offset[2] ? parameters->map_offset[2]->x : 0.0f, parameters->map_offset[2] ? parameters->map_offset[2]->y : 0.0f },
				{ parameters->map_scale[0].i, parameters->map_scale[0].j, parameters->map_scale[1].i, parameters->map_scale[1].j },
				{ parameters->map_scale[2].i, parameters->map_scale[2].j, 0.0f, 0.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENMAPS_OFFSET, vsh_constants__screenmaps, VSH_CONSTANTS__SCREENMAPS_COUNT);
		}

		{
			boolean success= TRUE;
			short map_index;

			for (map_index = 0; map_index < NUMBER_OF_SCREEN_MAPS; map_index++)
			{
				if (parameters->map[map_index])
				{
					rasterizer_set_texture_bitmap_data(map_index, parameters->map[map_index]);
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSU, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSV, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR));
				}
			}

			rasterizer_set_vertex_shader_permutation(_vsh_screen, rasterizer_dynamic_vertices_get_type(dynamic_vertex_buffer_index), 1);


			if (parameters->meter_parameters)
			{
				struct rasterizer_meter_parameters *meter = parameters->meter_parameters;

				match_assert(THIS_FILE, 375, meter->tint_mode_2);
				match_assert(THIS_FILE, 376, meter->gradient==1.0f);

				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_SRCALPHA));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDCOLOR, meter->tint_color));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
				RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_ENABLE));

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes = 1;
				pixel_shader.definition.PSCombinerCount = 0x11104;
				pixel_shader.definition.PSConstant0[0] = meter->gradient_min_color;
				pixel_shader.definition.PSConstant1[0] = real_alpha_to_pixel32(1.0f / MAX(meter->gradient * 8.0f, 1.0f)) |
					(meter->gradient_max_color & 0xFFFFFF);
				pixel_shader.definition.PSAlphaInputs[0] = 0x12081208;
				pixel_shader.definition.PSRGBInputs[0] = 0x1120E820;
				pixel_shader.definition.PSAlphaOutputs[0] = 0x20C00;
				pixel_shader.definition.PSRGBOutputs[0] = 0x20C00;
				pixel_shader.definition.PSConstant0[1] = meter->gradient_min_color;
				pixel_shader.definition.PSConstant1[1] = meter->gradient_max_color;
				pixel_shader.definition.PSAlphaInputs[1] = 0x6C200000;
				pixel_shader.definition.PSAlphaOutputs[1] = 0xC0;
				pixel_shader.definition.PSRGBInputs[1] = 0x3C011C02;
				pixel_shader.definition.PSRGBOutputs[1] = 0xC00;
				pixel_shader.definition.PSConstant0[2] = meter->gradient_min_color;
				pixel_shader.definition.PSConstant1[2] = meter->flash_color;
				pixel_shader.definition.PSAlphaInputs[2] = 0x0820B220;
				pixel_shader.definition.PSAlphaOutputs[2] = 0xC00;
				pixel_shader.definition.PSRGBInputs[2] = (meter->flash_color_is_negative ? 0xE2 : 0x02) | 0x0C201C00;
				pixel_shader.definition.PSRGBOutputs[2] = 0xC00;
				pixel_shader.definition.PSConstant0[3] = meter->background_color;
				pixel_shader.definition.PSConstant1[3] = meter->tint_color;
				pixel_shader.definition.PSAlphaInputs[3] = 0x12201120;
				pixel_shader.definition.PSAlphaOutputs[3] = 0x4C00;
				pixel_shader.definition.PSRGBInputs[3] = 0x0C200120;
				pixel_shader.definition.PSRGBOutputs[3] = 0x4C00;
				pixel_shader.definition.PSFinalCombinerInputsABCD = 0x0C180000;

				rasterizer_set_pixel_shader(&pixel_shader);
			}
			else if (parameters->map[0])
			{
				real_rgb_color color0;
				real_rgb_color color1;
				real_rgb_color color2;
				pixel32 alpha0;
				pixel32 alpha1;
				pixel32 alpha2;

				csmemset(&pixel_shader, 0, sizeof(pixel_shader));
				pixel_shader.definition.PSTextureModes= ((parameters->map[2] != 0) << 10) | ((parameters->map[1] != 0) << 5) | (parameters->map[0] != 0);
				pixel_shader.definition.PSCombinerCount= (parameters->map[2] ? 4 : parameters->map[1] ? 3 : 2) | 0x11100;

				color0= *(parameters->map_tint[0] ? parameters->map_tint[0] : global_real_rgb_white);
				color1= *(parameters->map_tint[1] ? parameters->map_tint[1] : global_real_rgb_white);
				color2= *(parameters->map_tint[2] ? parameters->map_tint[2] : global_real_rgb_white);
				alpha0= parameters->map_fade[0] ? (pixel32)*parameters->map_fade[0]<<24 : 0xFF000000;
				alpha1= parameters->map_fade[1] ? (pixel32)*parameters->map_fade[1]<<24 : 0xFF000000;
				alpha2= parameters->map_fade[2] ? (pixel32)*parameters->map_fade[2]<<24 : 0xFF000000;

				pixel_shader.definition.PSConstant0[0]= real_rgb_color_to_pixel32(&color0) | alpha0;
				pixel_shader.definition.PSConstant1[0]= real_rgb_color_to_pixel32(&color1) | alpha1;
				pixel_shader.definition.PSConstant0[1]= real_rgb_color_to_pixel32(&color2) | alpha2;

				pixel_shader.definition.PSRGBOutputs[0]= 0x89;
				pixel_shader.definition.PSAlphaOutputs[0]= 0x89;
				pixel_shader.definition.PSRGBInputs[0]= 0x08010902;
				pixel_shader.definition.PSAlphaInputs[0]= 0x18111912;
				pixel_shader.definition.PSRGBInputs[1]= 0x0A010804;
				pixel_shader.definition.PSRGBOutputs[1]= 0xAC;
				pixel_shader.definition.PSAlphaInputs[1]= 0x1A111814;
				pixel_shader.definition.PSAlphaOutputs[1]= 0xAC;

				if (parameters->map[1])
				{
					switch (parameters->map0_to_1_blend_function)
					{
					case _screen_blend_function_blend:
						pixel_shader.definition.PSRGBInputs[2]= 0x0C200920;
						pixel_shader.definition.PSRGBOutputs[2]= 0x0C00;
						pixel_shader.definition.PSAlphaInputs[2]= 0x1C201920;
						pixel_shader.definition.PSAlphaOutputs[2]= 0x0C00;
						break;
					case _screen_blend_function_add:
						pixel_shader.definition.PSRGBInputs[2]= 0x0C090000;
						pixel_shader.definition.PSRGBOutputs[2]= 0x00C0;
						pixel_shader.definition.PSAlphaInputs[2]= 0x1C190000;
						pixel_shader.definition.PSAlphaOutputs[2]= 0x00C0;
						break;
					case _screen_blend_function_subtract:
						pixel_shader.definition.PSRGBInputs[2]= 0x0C20E920;
						pixel_shader.definition.PSRGBOutputs[2]= 0x0C00;
						pixel_shader.definition.PSAlphaInputs[2]= 0x1C20F920;
						pixel_shader.definition.PSAlphaOutputs[2]= 0x0C00;
						break;
					case _screen_blend_function_multiply:
						pixel_shader.definition.PSRGBInputs[2]= 0x0C090000;
						pixel_shader.definition.PSRGBOutputs[2]= 0x100C0;
						pixel_shader.definition.PSAlphaInputs[2]= 0x1C190000;
						pixel_shader.definition.PSAlphaOutputs[2]= 0x100C0;
						break;
					case _screen_blend_function_multiply2x:
						pixel_shader.definition.PSRGBInputs[2]= 0x0C090000;
						pixel_shader.definition.PSRGBOutputs[2]= 0x20C0;
						pixel_shader.definition.PSAlphaInputs[2]= 0x1C190000;
						pixel_shader.definition.PSAlphaOutputs[2]= 0x00C0;
						break;
					}
				}

				if (parameters->map[2])
				{
					switch (parameters->map1_to_2_blend_function)
					{
					case _screen_blend_function_blend:
						pixel_shader.definition.PSRGBInputs[3]= 0x0C200A20;
						pixel_shader.definition.PSRGBOutputs[3]= 0x0C00;
						pixel_shader.definition.PSAlphaInputs[3]= 0x1C201A20;
						pixel_shader.definition.PSAlphaOutputs[3]= 0x0C00;
						break;
					case _screen_blend_function_add:
						pixel_shader.definition.PSRGBInputs[3]= 0x0C0A0000;
						pixel_shader.definition.PSRGBOutputs[3]= 0x00C0;
						pixel_shader.definition.PSAlphaInputs[3]= 0x1C1A0000;
						pixel_shader.definition.PSAlphaOutputs[3]= 0x00C0;
						break;
					case _screen_blend_function_subtract:
						pixel_shader.definition.PSRGBInputs[3]= 0x0C20EA20;
						pixel_shader.definition.PSRGBOutputs[3]= 0x0C00;
						pixel_shader.definition.PSAlphaInputs[3]= 0x1C20FA20;
						pixel_shader.definition.PSAlphaOutputs[3]= 0x0C00;
						break;
					case _screen_blend_function_multiply:
						pixel_shader.definition.PSRGBInputs[3]= 0x0C0A0000;
						pixel_shader.definition.PSRGBOutputs[3]= 0x100C0;
						pixel_shader.definition.PSAlphaInputs[3]= 0x1C1A0000;
						pixel_shader.definition.PSAlphaOutputs[3]= 0x100C0;
						break;
					case _screen_blend_function_multiply2x:
						pixel_shader.definition.PSRGBInputs[3]= 0x0C0A0000;
						pixel_shader.definition.PSRGBOutputs[3]= 0x20C0;
						pixel_shader.definition.PSAlphaInputs[3]= 0x1C1A0000;
						pixel_shader.definition.PSAlphaOutputs[3]= 0x00C0;
						break;
					}
				}

				pixel_shader.definition.PSFinalCombinerInputsABCD= 0x0C;
				pixel_shader.definition.PSFinalCombinerInputsEFG= 0x1C00;

				rasterizer_set_pixel_shader(&pixel_shader);
			}

			if (success)
			{
				if (dynamic_triangle_buffer_index>=0)
				{
					rasterizer_draw_dynamic_triangles_dynamic_vertices(dynamic_triangle_buffer_index, 0, triangle_count, dynamic_vertex_buffer_index);
				}
				else
				{
					short vertices_per_primitive= (short)-dynamic_triangle_buffer_index;
					short primitive_count= vertices_per_primitive==3 || vertices_per_primitive==4 ? triangle_count/(vertices_per_primitive-2) : 1;

					rasterizer_draw_dynamic_vertices(0, primitive_count, dynamic_vertex_buffer_index, vertices_per_primitive);
				}
			}

			RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE));

			if (!success)
			{
				error(_error_silent, "### ERROR rasterizer_dynamic_screen_geometry_draw failed");
			}
		}
	}
}

static void submit_screen_vertex(
	struct dynamic_screen_vertex const *vertex)
{
	IDirect3DDevice8_SetVertexDataColor(global_d3d_device, VSDE_COLOR, vertex->color);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_TEXCOORD, vertex->texcoord.x, vertex->texcoord.y);
	IDirect3DDevice8_SetVertexData2f(global_d3d_device, VSDE_VERTEX, vertex->position.x, vertex->position.y);
}

void _rasterizer_psuedo_dynamic_screen_quad_draw(
	struct rasterizer_dynamic_screen_geometry_parameters *parameters,
	struct dynamic_screen_vertex *vertices)
{
	match_assert(THIS_FILE, 748, global_d3d_device);

	if (rasterizer_debug_options.draw_dynamic_screen_geometry && !global_window_parameters.rasterizer_target)
	{
		match_assert(THIS_FILE, 753, parameters);
		match_assert(THIS_FILE, 755, parameters->map[0]);
		match_assert(THIS_FILE, 757, !parameters->map[2] || parameters->map[1]);
		match_assert(THIS_FILE, 759, !parameters->map[1] || !parameters->meter_parameters);

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
		rasterizer_set_framebuffer_blend_function(parameters->framebuffer_blend_function);

		{
			short width = global_window_parameters.camera.viewport_bounds.x1 - global_window_parameters.camera.viewport_bounds.x0;
			short height = global_window_parameters.camera.viewport_bounds.y1 - global_window_parameters.camera.viewport_bounds.y0;
			real offset_x = parameters->offset ? parameters->offset->i * 2.0f / width : 0.0f;
			real offset_y = parameters->offset ? parameters->offset->j * -2.0f / height : 0.0f;
			real inverse_width = 1.0f / width;
			real inverse_height = 1.0f / height;
			real vsh_constants__screenproj[VSH_CONSTANTS__SCREENPROJ_COUNT][4] =
			{
				{ inverse_width + inverse_width, 0.0f, 0.0f, offset_x - (inverse_width + 1.0f) },
				{ 0.0f, -2.0f * inverse_height, 0.0f, inverse_height + offset_y + 1.0f },
				{ 0.0f, 0.0f, 0.0f, 0.5f },
				{ 0.0f, 0.0f, 0.0f, 1.0f },
				{ parameters->map_texture_scale[0].i, parameters->map_texture_scale[0].j, 0.0f, 1.0f }
			};
			real vsh_constants__screenmaps[VSH_CONSTANTS__SCREENMAPS_COUNT][4] =
			{
				{ parameters->map_texture_scale[1].i, parameters->map_texture_scale[1].j, parameters->map_texture_scale[2].i, parameters->map_texture_scale[2].j },
				{ parameters->map_anchor_screen[0] ? 1.0f : 0.0f, parameters->map_anchor_screen[0] ? 0.0f : 1.0f,
					parameters->map_anchor_screen[1] ? 1.0f : 0.0f, parameters->map_anchor_screen[1] ? 0.0f : 1.0f },
				{ parameters->map_anchor_screen[2] ? 1.0f : 0.0f, parameters->map_anchor_screen[2] ? 0.0f : 1.0f,
					parameters->map_offset[0] ? parameters->map_offset[0]->x : 0.0f, parameters->map_offset[0] ? parameters->map_offset[0]->y : 0.0f },
				{ parameters->map_offset[1] ? parameters->map_offset[1]->x : 0.0f, parameters->map_offset[1] ? parameters->map_offset[1]->y : 0.0f,
					parameters->map_offset[2] ? parameters->map_offset[2]->x : 0.0f, parameters->map_offset[2] ? parameters->map_offset[2]->y : 0.0f },
				{ parameters->map_scale[0].i, parameters->map_scale[0].j, parameters->map_scale[1].i, parameters->map_scale[1].j },
				{ parameters->map_scale[2].i, parameters->map_scale[2].j, 0.0f, 0.0f }
			};

			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENPROJ_OFFSET, vsh_constants__screenproj, VSH_CONSTANTS__SCREENPROJ_COUNT);
			IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__SCREENMAPS_OFFSET, vsh_constants__screenmaps, VSH_CONSTANTS__SCREENMAPS_COUNT);
		}

		{
			short map_index;

			for (map_index = 0; map_index < NUMBER_OF_SCREEN_MAPS; map_index++)
			{
				if (parameters->map[map_index])
				{
					rasterizer_set_texture_bitmap_data(map_index, parameters->map[map_index]);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSU, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSV, parameters->map_wrapped[map_index] ? D3DTADDRESS_WRAP : D3DTADDRESS_CLAMP);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MAGFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MINFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MIPFILTER, parameters->point_sampled ? D3DTEXF_POINT : D3DTEXF_LINEAR);
				}
			}
		}

		rasterizer_set_vertex_shader_permutation(_vsh_screen, 8, 1);

		if (parameters->meter_parameters)
		{
			struct rasterizer_meter_parameters *meter = parameters->meter_parameters;

			match_assert(THIS_FILE, 878, meter->tint_mode_2);
			match_assert(THIS_FILE, 879, meter->gradient==1.0f);

			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_CONSTANTCOLOR);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_SRCALPHA);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDCOLOR, meter->tint_color);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD);
			IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_ENABLE);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = 1;
			pixel_shader.definition.PSCombinerCount = 0x11104;
			pixel_shader.definition.PSConstant0[0] = meter->gradient_min_color;
			pixel_shader.definition.PSConstant1[0] = real_alpha_to_pixel32(1.0f / MAX(meter->gradient * 8.0f, 1.0f)) |
				(meter->gradient_max_color & 0xFFFFFF);
			pixel_shader.definition.PSAlphaInputs[0] = 0x12081208;
			pixel_shader.definition.PSRGBInputs[0] = 0x1120E820;
			pixel_shader.definition.PSAlphaOutputs[0] = 0x20C00;
			pixel_shader.definition.PSRGBOutputs[0] = 0x20C00;
			pixel_shader.definition.PSConstant0[1] = meter->gradient_min_color;
			pixel_shader.definition.PSConstant1[1] = meter->gradient_max_color;
			pixel_shader.definition.PSAlphaInputs[1] = 0x6C200000;
			pixel_shader.definition.PSAlphaOutputs[1] = 0xC0;
			pixel_shader.definition.PSRGBInputs[1] = 0x3C011C02;
			pixel_shader.definition.PSRGBOutputs[1] = 0xC00;
			pixel_shader.definition.PSConstant0[2] = meter->gradient_min_color;
			pixel_shader.definition.PSConstant1[2] = meter->flash_color;
			pixel_shader.definition.PSAlphaInputs[2] = 0x0820B220;
			pixel_shader.definition.PSAlphaOutputs[2] = 0xC00;
			pixel_shader.definition.PSRGBInputs[2] = meter->flash_color_is_negative ? 0x0C201CE2 : 0x0C201C02;
			pixel_shader.definition.PSRGBOutputs[2] = 0xC00;
			pixel_shader.definition.PSConstant0[3] = meter->background_color;
			pixel_shader.definition.PSConstant1[3] = meter->tint_color;
			pixel_shader.definition.PSAlphaInputs[3] = 0x12201120;
			pixel_shader.definition.PSAlphaOutputs[3] = 0x4C00;
			pixel_shader.definition.PSRGBInputs[3] = 0x0C200120;
			pixel_shader.definition.PSRGBOutputs[3] = 0x4C00;
			pixel_shader.definition.PSFinalCombinerInputsABCD = 0x0C180000;

			rasterizer_set_pixel_shader(&pixel_shader);
		}
		else if (parameters->map[0])
		{
			real_argb_color color0;
			real_argb_color color1;
			real_argb_color color2;
			short stage_count = 2;

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSTextureModes = ((parameters->map[2] != 0) << 10) | ((parameters->map[1] != 0) << 5) | (parameters->map[0] != 0);

			color0.rgb = *(parameters->map_tint[0] ? parameters->map_tint[0] : global_real_rgb_white);
			color1.rgb = *(parameters->map_tint[1] ? parameters->map_tint[1] : global_real_rgb_white);
			color2.rgb = *(parameters->map_tint[2] ? parameters->map_tint[2] : global_real_rgb_white);
			color0.alpha = parameters->map_fade[0] ? *parameters->map_fade[0] : 1.0f;
			color1.alpha = parameters->map_fade[1] ? *parameters->map_fade[1] : 1.0f;
			color2.alpha = parameters->map_fade[2] ? *parameters->map_fade[2] : 1.0f;

			pixel_shader.definition.PSConstant0[0] = real_argb_color_to_pixel32(&color0);
			pixel_shader.definition.PSConstant1[0] = real_argb_color_to_pixel32(&color1);
			pixel_shader.definition.PSConstant0[1] = real_argb_color_to_pixel32(&color2);

			pixel_shader.definition.PSRGBOutputs[0] = 0x89;
			pixel_shader.definition.PSAlphaOutputs[0] = 0x89;
			pixel_shader.definition.PSRGBInputs[0] = 0x08010902;
			pixel_shader.definition.PSAlphaInputs[0] = 0x18111912;
			pixel_shader.definition.PSRGBInputs[1] = 0x0A010804;
			pixel_shader.definition.PSRGBOutputs[1] = 0xAC;
			pixel_shader.definition.PSAlphaInputs[1] = 0x1A111814;
			pixel_shader.definition.PSAlphaOutputs[1] = 0xAC;

			if (parameters->map[1])
			{
				switch (parameters->map0_to_1_blend_function)
				{
				case _screen_blend_function_blend:
					pixel_shader.definition.PSRGBInputs[2] = 0x0C200920;
					pixel_shader.definition.PSAlphaInputs[2] = 0x1C201920;
					pixel_shader.definition.PSAlphaOutputs[2] = 0xC00;
					pixel_shader.definition.PSRGBOutputs[2] = 0xC00;
					break;
				case _screen_blend_function_add:
					pixel_shader.definition.PSRGBOutputs[2] = 0xC0;
					pixel_shader.definition.PSRGBInputs[2] = 0x0C090000;
					pixel_shader.definition.PSAlphaInputs[2] = 0x1C190000;
					pixel_shader.definition.PSAlphaOutputs[2] = 0xC0;
					break;
				case _screen_blend_function_subtract:
					pixel_shader.definition.PSRGBInputs[2] = 0x0C20E920;
					pixel_shader.definition.PSAlphaInputs[2] = 0x1C20F920;
					pixel_shader.definition.PSAlphaOutputs[2] = 0xC00;
					pixel_shader.definition.PSRGBOutputs[2] = 0xC00;
					break;
				case _screen_blend_function_multiply:
					pixel_shader.definition.PSRGBInputs[2] = 0x0C090000;
					pixel_shader.definition.PSRGBOutputs[2] = 0x100C0;
					pixel_shader.definition.PSAlphaInputs[2] = 0x1C190000;
					pixel_shader.definition.PSAlphaOutputs[2] = 0x100C0;
					break;
				case _screen_blend_function_multiply2x:
					pixel_shader.definition.PSRGBOutputs[2] = 0x20C0;
					pixel_shader.definition.PSRGBInputs[2] = 0x0C090000;
					pixel_shader.definition.PSAlphaInputs[2] = 0x1C190000;
					pixel_shader.definition.PSAlphaOutputs[2] = 0xC0;
					break;
				case _screen_blend_function_dot:
					pixel_shader.definition.PSAlphaInputs[2] = 0x0820A920;
					pixel_shader.definition.PSRGBInputs[2] = 0x1920B820;
					pixel_shader.definition.PSAlphaInputs[3] = 0x1C1C0C0C;
					pixel_shader.definition.PSAlphaOutputs[3] = 0;
					pixel_shader.definition.PSRGBInputs[3] = 0;
					pixel_shader.definition.PSRGBOutputs[3] = 0;
					pixel_shader.definition.PSAlphaInputs[4] = 0x5C5C;
					pixel_shader.definition.PSAlphaOutputs[4] = 0x4D00;
					pixel_shader.definition.PSRGBInputs[4] = 0;
					pixel_shader.definition.PSRGBOutputs[4] = 0;
					pixel_shader.definition.PSAlphaInputs[5] = 0;
					pixel_shader.definition.PSAlphaOutputs[5] = 0xC00;
					pixel_shader.definition.PSRGBInputs[5] = 0x1CA01DA0;
					pixel_shader.definition.PSRGBOutputs[5] = 0xC00;
					pixel_shader.definition.PSAlphaOutputs[2] = 0xC00;
					pixel_shader.definition.PSRGBOutputs[2] = 0xC00;
					stage_count += 3;
					break;
				}

				stage_count++;
			}

			if (parameters->map[2])
			{
				switch (parameters->map1_to_2_blend_function)
				{
				case _screen_blend_function_blend:
					if (parameters->map0_to_1_blend_function == _screen_blend_function_dot)
					{
						pixel_shader.definition.PSRGBInputs[stage_count] = 0x0C010A20;
					}
					else
					{
						pixel_shader.definition.PSRGBInputs[stage_count] = 0x0C200A20;
					}

					pixel_shader.definition.PSRGBOutputs[stage_count] = 0xC00;
					pixel_shader.definition.PSAlphaInputs[stage_count] = 0x1C201A20;
					pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xC00;
					break;
				case _screen_blend_function_add:
					pixel_shader.definition.PSRGBInputs[stage_count] = 0x0C0A0000;
					pixel_shader.definition.PSRGBOutputs[stage_count] = 0xC0;
					pixel_shader.definition.PSAlphaInputs[stage_count] = 0x1C1A0000;
					pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xC0;
					break;
				case _screen_blend_function_subtract:
					pixel_shader.definition.PSRGBInputs[stage_count] = 0x0C20EA20;
					pixel_shader.definition.PSRGBOutputs[stage_count] = 0xC00;
					pixel_shader.definition.PSAlphaInputs[stage_count] = 0x1C20FA20;
					pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xC00;
					break;
				case _screen_blend_function_multiply:
					pixel_shader.definition.PSRGBInputs[stage_count] = 0x0C0A0000;
					pixel_shader.definition.PSRGBOutputs[stage_count] = 0x100C0;
					pixel_shader.definition.PSAlphaInputs[stage_count] = 0x1C1A0000;
					pixel_shader.definition.PSAlphaOutputs[stage_count] = 0x100C0;
					break;
				case _screen_blend_function_multiply2x:
					pixel_shader.definition.PSRGBInputs[stage_count] = 0x0C0A0000;
					pixel_shader.definition.PSRGBOutputs[stage_count] = 0x20C0;
					pixel_shader.definition.PSAlphaInputs[stage_count] = 0x1C1A0000;
					pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xC0;
					break;
				}

				stage_count++;
			}

			pixel_shader.definition.PSCombinerCount = stage_count | 0x11100;
			pixel_shader.definition.PSFinalCombinerInputsABCD = 0xC;
			pixel_shader.definition.PSFinalCombinerInputsEFG = 0x1C00;

			rasterizer_set_pixel_shader(&pixel_shader);
		}

		IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_CCW);
		rasterizer_set_vertex_shader_permutation(_vsh_screen, 8, 1);

		IDirect3DDevice8_Begin(global_d3d_device, D3DPT_TRIANGLEFAN);
		{
			short vertex_index;

			for (vertex_index = 0; vertex_index < 4; vertex_index++)
			{
				submit_screen_vertex(&vertices[vertex_index]);
			}
		}
		IDirect3DDevice8_End(global_d3d_device);

		IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
	}
}

void _rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(struct rasterizer_dynamic_screen_geometry_parameters *base, struct rasterizer_dynamic_screen_geometry_parameters const *multitex_params)
{
	match_assert(THIS_FILE, 212, base);
	match_assert(THIS_FILE, 213, multitex_params);

	base->offset = multitex_params->offset;
	base->map_anchor_screen[1] = multitex_params->map_anchor_screen[1];
	base->map_anchor_screen[2] = multitex_params->map_anchor_screen[2];
	base->map[1] = multitex_params->map[1];
	base->map[2] = multitex_params->map[2];
	base->map_wrapped[1] = multitex_params->map_wrapped[1];
	base->map_wrapped[2] = multitex_params->map_wrapped[2];
	base->map_offset[1] = multitex_params->map_offset[1];
	base->map_offset[2] = multitex_params->map_offset[2];
	base->map_scale[1] = multitex_params->map_scale[1];
	base->map_scale[2] = multitex_params->map_scale[2];
	base->map_texture_scale[1] = multitex_params->map_texture_scale[1];
	base->map_texture_scale[2] = multitex_params->map_texture_scale[2];
	base->map_tint[1] = multitex_params->map_tint[1];
	base->map_tint[2] = multitex_params->map_tint[2];
	base->map_fade[1] = multitex_params->map_fade[1];
	base->map_fade[2] = multitex_params->map_fade[2];
	base->map0_to_1_blend_function = multitex_params->map0_to_1_blend_function;
	base->map1_to_2_blend_function = multitex_params->map1_to_2_blend_function;
}
