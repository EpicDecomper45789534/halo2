/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "bitmaps/bitmaps.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps_inlines.h"
#include "interface/hud_definitions.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_active_camouflage.h"
#include "rasterizer/xbox/rasterizer_xbox_draw_primitives.h"
#include "rasterizer/xbox/rasterizer_xbox_errors.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_pixel_shader.h"
#include "rasterizer/xbox/rasterizer_xbox_plasma_energy.h"
#include "rasterizer/xbox/rasterizer_xbox_render_state.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_water.h"
#include "rasterizer/xbox/shader_transparent_chicago_preprocessor.h"
#include "rasterizer/xbox/shader_transparent_generic_preprocessor.h"
#include "render/render_debug.h"
#include "shaders/shader_definitions.h"
#include "shaders/shaders.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

#include <stdio.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_transparent_geometry.c"

enum
{
	RASTERIZER_TRANSPARENT_GEOMETRY_TEXCOORD_STREAM_SIZE = 0x2000,
	RASTERIZER_VISIBILITY_TEST_OVERDRAW_INDEX = 0xfff
};

enum
{
	VSH_CONSTANTS__INVERSE_OFFSET = 88,
	VSH_CONSTANTS__INVERSE_COUNT = 3,

	VSH_CONSTANTS__ZSPRITE_OFFSET = -63,
	VSH_CONSTANTS__ZSPRITE_COUNT = 2,

	VSH_CONSTANTS__TEXSCALE_OFFSET = -84,
	VSH_CONSTANTS__TEXSCALE_COUNT = 3,

	VSH_CONSTANTS__TEXANIM_OFFSET = -81,
	VSH_CONSTANTS__TEXANIM_COUNT = 8
};

/* ---------- macros */

#define RASTERIZER_STATIC_BUFFER_USAGE D3DUSAGE_WRITEONLY
#define RASTERIZER_STATIC_BUFFER_POOL D3DPOOL_MANAGED

/* ---------- globals */

static long rasterizer_transparent_geometry_group_count;
static IDirect3DVertexBuffer8 *rasterizer_xbox_transparent_geometry_texcoord_stream;

/* ---------- public code */

void rasterizer_transparent_geometry_group_draw__internal(
	struct transparent_geometry_group const *group,
	boolean has_lightmap)
{
	match_assert(THIS_FILE, 107, group);

	if (group->triangle_buffer)
	{
		match_assert(THIS_FILE, 111, !has_lightmap);

		if (group->vertex_buffers)
		{
			rasterizer_draw_static_triangles_static_vertices(group->triangle_buffer, group->first_triangle_index, group->triangle_count, group->vertex_buffers);
		}
		else
		{
			rasterizer_draw_static_triangles_dynamic_vertices(group->triangle_buffer, group->first_triangle_index, group->triangle_count, group->dynamic_vertex_buffer_index);
		}
	}
	else if (group->vertex_buffers)
	{
		if (has_lightmap)
		{
			rasterizer_draw_dynamic_triangles_static_vertices2(group->dynamic_triangle_buffer_index, group->first_triangle_index, group->triangle_count, group->vertex_buffers, group->vertex_buffers + 1);
		}
		else
		{
			rasterizer_draw_dynamic_triangles_static_vertices(group->dynamic_triangle_buffer_index, group->first_triangle_index, group->triangle_count, group->vertex_buffers);
		}
	}
	else
	{
		match_assert(THIS_FILE, 154, !has_lightmap);

		if (group->dynamic_triangle_buffer_index >= 0)
		{
			rasterizer_draw_dynamic_triangles_dynamic_vertices(group->dynamic_triangle_buffer_index, group->first_triangle_index, group->triangle_count, group->dynamic_vertex_buffer_index);
		}
		else
		{
			short vertices_per_primitive = -group->dynamic_triangle_buffer_index;
			short primitive_count;

			if (vertices_per_primitive!=3 && vertices_per_primitive!=4)
			{
				primitive_count = 1;
				match_assert(THIS_FILE, 178, group->triangle_count==vertices_per_primitive-2);
			}
			else
			{
				primitive_count = group->triangle_count / (vertices_per_primitive - 2);
			}

			rasterizer_draw_dynamic_vertices(0, primitive_count, group->dynamic_vertex_buffer_index, vertices_per_primitive);
		}
	}

	return;
}

void rasterizer_transparent_geometry_group_draw(
	struct transparent_geometry_group const *group)
{
	boolean success = TRUE;

	match_assert(THIS_FILE, 210, group);
	match_assert(THIS_FILE, 211, global_d3d_device);

	if (rasterizer_debug_options.debug_transparent_geometry_enabled)
	{
		if (!TEST_FLAG(group->geometry_flags, 1) && group->shader && group->sorted_index!=NONE)
		{
			short vertex_shader_table[NUMBER_OF_RASTERIZER_VERTEX_TYPES] =
			{
				8, 8, 8, 8, 44, 44, 5, 5, NONE, NONE, NONE, NONE
			};
			short vertex_type = rasterizer_transparent_geometry_get_primary_vertex_type(group);
			real_argb_color color;
			unsigned long seed;
			real maximum;
			real minimum;
			real scale;
			struct render_skinning skinning;

			match_assert(THIS_FILE, 239, vertex_type>=0 && vertex_type<NUMBER_OF_RASTERIZER_VERTEX_TYPES);
			match_assert(THIS_FILE, 240, vertex_shader_table[vertex_type]!=NONE);

			rasterizer_set_vertex_shader_permutation(vertex_shader_table[vertex_type], vertex_type, 0);

			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));

			seed = rasterizer_debug_options.pad3 + group->sorted_index;
			color.alpha = 1.f;
			color.rgb.red = real_seed_random(&seed);
			color.rgb.green = real_seed_random(&seed);
			color.rgb.blue = real_seed_random(&seed);

			maximum = MAX(color.rgb.red, MAX(color.rgb.green, color.rgb.blue));
			minimum = MIN(color.rgb.red, MIN(color.rgb.green, color.rgb.blue));
			scale = 0.18f / (maximum - minimum);
			color.rgb.red = (color.rgb.red - minimum) * scale + 0.15f;
			color.rgb.green = (color.rgb.green - minimum) * scale + 0.15f;
			color.rgb.blue = (color.rgb.blue - minimum) * scale + 0.15f;

			pixel_shader.definition.PSFinalCombinerConstant0 = real_rgb_color_to_pixel32(&color.rgb);
			pixel_shader.definition.PSCombinerCount = 1;
			pixel_shader.definition.PSFinalCombinerInputsABCD = 1;
			rasterizer_set_pixel_shader(&pixel_shader);

			if (group->node_matrices && group->node_matrix_count)
			{
				skinning.node_matrices = (real_matrix4x3 *)group->node_matrices;
				skinning.node_matrix_count = group->node_matrix_count;
			}
			else
			{
				skinning.node_matrices = (real_matrix4x3 *)global_identity4x3;
				skinning.node_matrix_count = 1;
			}

			rasterizer_set_model_skinning(&skinning);

			{
				real vsh_constants__inverse[VSH_CONSTANTS__INVERSE_COUNT][4] =
				{
					{1.f, 0.f, 0.f, 0.f},
					{0.f, 1.f, 0.f, 0.f},
					{0.f, 0.f, 1.f, 0.f}
				};

				if (TEST_FLAG(group->geometry_flags, 5))
				{
					real_matrix4x3 const *view_to_world = &global_window_parameters.frustum.view_to_world;

					vsh_constants__inverse[0][0] = view_to_world->forward.i;
					vsh_constants__inverse[0][1] = view_to_world->left.i;
					vsh_constants__inverse[0][2] = view_to_world->up.i;
					vsh_constants__inverse[0][3] = global_window_parameters.camera.position.x;
					vsh_constants__inverse[1][0] = view_to_world->forward.j;
					vsh_constants__inverse[1][1] = view_to_world->left.j;
					vsh_constants__inverse[1][2] = view_to_world->up.j;
					vsh_constants__inverse[1][3] = global_window_parameters.camera.position.y;
					vsh_constants__inverse[2][0] = view_to_world->forward.k;
					vsh_constants__inverse[2][1] = view_to_world->left.k;
					vsh_constants__inverse[2][2] = view_to_world->up.k;
					vsh_constants__inverse[2][3] = global_window_parameters.camera.position.z;
				}

				IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_OFFSET, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_COUNT);
				rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
			}

			{
				char string[256];
			
				sprintf(string, "%.03f", group->z_sort);
				color.rgb.red*= 3.f;
				color.rgb.green*= 3.f;
				color.rgb.blue*= 3.f;
				render_debug_string_at_point(FALSE, &group->centroid, string, &color);
			}
		}
	}
	else
	{
		if (group->effect.type==2 && group->source_object_index!=rasterizer_transparent_geometry_group_count)
		{
			struct transparent_geometry_group const *other;

			rasterizer_set_vertex_shader_permutation(44, rasterizer_transparent_geometry_get_primary_vertex_type(group), 0);

			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, 0);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, TRUE);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);

			csmemset(&pixel_shader, 0, sizeof(pixel_shader));
			pixel_shader.definition.PSCombinerCount = 1;
			rasterizer_set_pixel_shader(&pixel_shader);

			for (other = group;
				other && other->source_object_index==group->source_object_index && other->effect.type==2;
				other = rasterizer_transparent_geometry_next_group(other))
			{
				if (!shader_ignores_effect(other->shader))
				{
					struct render_skinning skinning;

					if (other->node_matrices && other->node_matrix_count)
					{
						skinning.node_matrices = (real_matrix4x3 *)other->node_matrices;
						skinning.node_matrix_count = other->node_matrix_count;
					}
					else
					{
						skinning.node_matrices = (real_matrix4x3 *)global_identity4x3;
						skinning.node_matrix_count = 1;
					}

					rasterizer_set_model_skinning(&skinning);

					if (group->lighting)
					{
						rasterizer_set_model_lighting(other->lighting);
					}

					rasterizer_transparent_geometry_group_draw__internal(other, FALSE);
				}
			}
		}

		if (!TEST_FLAG(group->geometry_flags, 1))
		{
			if (global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
			{
				if (rasterizer_debug_options.active_camouflage_multipass_enabled)
				{
					if (group->shader && group->shader->base.type==_shader_type_model &&
						group->effect.type==1 && group->source_object_index!=rasterizer_transparent_geometry_group_count)
					{
						rasterizer_active_camouflage_cache_primary_render_target();
					}
				}
				else if (!group->shader || (group->shader->base.type!=_shader_type_transparent_water && !shader_is_water_decal(group->shader)))
				{
					rasterizer_active_camouflage_cache_primary_render_target();
				}
			}
		}

		if (!group->shader)
		{
			((void (*)(long, long))group->triangle_buffer)(group->first_triangle_index, group->triangle_count);
		}
		else
		{
			short permutation = shader_get_vertex_shader_permutation(group->shader);
			short vertex_type = rasterizer_transparent_geometry_get_primary_vertex_type(group);
			short pass;

			if (!TEST_FLAG(group->geometry_flags, 1))
			{
				struct render_skinning skinning;

				if (group->node_matrices && group->node_matrix_count)
				{
					skinning.node_matrices = (real_matrix4x3 *)group->node_matrices;
					skinning.node_matrix_count = group->node_matrix_count;
				}
				else
				{
					skinning.node_matrices = (real_matrix4x3 *)global_identity4x3;
					skinning.node_matrix_count = 1;
				}

				rasterizer_set_model_skinning(&skinning);

				if (group->lighting)
				{
					rasterizer_set_model_lighting(group->lighting);
				}
			}

			if (TEST_FLAG(group->geometry_flags, 3))
			{
				if (global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
				{
					rasterizer_set_frustum_z(1.f / 256.f, 1024.f);
				}

				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, FALSE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, 0);
			}
			else
			{
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, TRUE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZWRITEENABLE, FALSE);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
				IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZBIAS, shader_is_decal(group->shader) ? rasterizer_debug_options.zbias : 0);
			}

			for (pass = 0; pass<2; pass++)
			{
				if (TEST_FLAG(group->geometry_flags, 7))
				{
					if (pass==0)
					{
						rasterizer_set_stencil_mode(3);
					}
					else
					{
						rasterizer_set_stencil_mode(2);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ZENABLE, D3DZB_FALSE));
					}
				}
				else if (pass>0)
				{
					break;
				}

				switch (group->shader->base.type)
				{
				case _shader_type_model:
					switch (group->effect.type)
					{
					case 1:
						rasterizer_active_camouflage_draw(group);
						break;

					default:
						match_vassert(THIS_FILE, 562, FALSE, "### ERROR unsupported model effect type in transparent group");
						break;
					}
					break;

				case _shader_type_effect:
				{
					struct shader_effect const *shader_effect = (struct shader_effect const *)shader_get_and_verify_type(group->shader, _shader_type_effect);
					boolean has_secondary_map = shader_effect->effect.secondary_map.index!=NONE && shader_effect->effect.secondary_map_anchor!=2;
					boolean tinted = TEST_FLAG(shader_effect->effect.flags, 1);
					short stage_count;

					rasterizer_set_texture_bitmap_data(0, (struct bitmap_data *)group->lightmap);
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, TEST_FLAG(shader_effect->effect.primary_map_flags, _shader_effect_map_u_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, TEST_FLAG(shader_effect->effect.primary_map_flags, _shader_effect_map_v_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, TEST_FLAG(shader_effect->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, TEST_FLAG(shader_effect->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, TEST_FLAG(shader_effect->effect.primary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));

					if (has_secondary_map)
					{
						rasterizer_set_texture(1, 0, 1, shader_effect->effect.secondary_map.index, group->shader_permutation_index);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, TEST_FLAG(shader_effect->effect.secondary_map_flags, _shader_effect_map_u_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, TEST_FLAG(shader_effect->effect.secondary_map_flags, _shader_effect_map_v_clamp_bit) ? D3DTADDRESS_CLAMP : D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, TEST_FLAG(shader_effect->effect.secondary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, TEST_FLAG(shader_effect->effect.secondary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, TEST_FLAG(shader_effect->effect.secondary_map_flags, _shader_effect_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
					}

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, D3DCULL_NONE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE));
					rasterizer_set_framebuffer_blend_function(shader_effect->effect.framebuffer_blend_function);
					rasterizer_set_vertex_shader_permutation(5, vertex_type, permutation);

					{
						real vsh_constants__inverse[VSH_CONSTANTS__INVERSE_COUNT][4] =
						{
							{1.f, 0.f, 0.f, 0.f},
							{0.f, 1.f, 0.f, 0.f},
							{0.f, 0.f, 1.f, 0.f}
						};
						real vsh_constants__texanim[4][4] =
						{
							{1.f, 0.f, 0.f, 0.f},
							{0.f, 1.f, 0.f, 0.f},
							{0.f, 0.f, 0.f, 0.f},
							{0.f, 0.f, 0.f, 0.f}
						};

						if (TEST_FLAG(group->geometry_flags, 5))
						{
							real_matrix4x3 const *view_to_world = &global_window_parameters.frustum.view_to_world;

							vsh_constants__inverse[0][0] = view_to_world->forward.i;
							vsh_constants__inverse[0][1] = view_to_world->left.i;
							vsh_constants__inverse[0][2] = view_to_world->up.i;
							vsh_constants__inverse[0][3] = global_window_parameters.camera.position.x;
							vsh_constants__inverse[1][0] = view_to_world->forward.j;
							vsh_constants__inverse[1][1] = view_to_world->left.j;
							vsh_constants__inverse[1][2] = view_to_world->up.j;
							vsh_constants__inverse[1][3] = global_window_parameters.camera.position.y;
							vsh_constants__inverse[2][0] = view_to_world->forward.k;
							vsh_constants__inverse[2][1] = view_to_world->left.k;
							vsh_constants__inverse[2][2] = view_to_world->up.k;
							vsh_constants__inverse[2][3] = global_window_parameters.camera.position.z;
						}

						if (has_secondary_map)
						{
							shader_texture_animation_evaluate(&shader_effect->effect.animation, group->animation,
								group->model_base_map_scale.i, group->model_base_map_scale.j, 0.f, 0.f, 0.f,
								global_frame_parameters.game_time_sec,
								(real_vector4d *)vsh_constants__texanim[2], (real_vector4d *)vsh_constants__texanim[3]);
						}

						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__INVERSE_OFFSET, vsh_constants__inverse, VSH_CONSTANTS__INVERSE_COUNT));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, 4));

						if (rasterizer_debug_options.zsprite_enabled && shader_effect->effect.secondary_map_anchor==2 &&
							shader_effect->effect.secondary_map.index!=NONE && !TEST_FLAG(group->geometry_flags, 7))
						{
							real radius_scale = shader_effect->effect.secondary_map_radius_scale!=0.f ? shader_effect->effect.secondary_map_radius_scale : 1.f;
							real maximum_depth = rasterizer_globals.use_floating_point_zbuffer ? 1.e30f : 16777215.f;
							real z_near = global_window_parameters.camera.z_near;
							real z_far = global_window_parameters.camera.z_far;
							real q = maximum_depth * z_far / (z_far - z_near);
							real vsh_constants__zsprite[VSH_CONSTANTS__ZSPRITE_COUNT][4];

							vsh_constants__zsprite[0][0] = q;
							vsh_constants__zsprite[0][1] = -(z_near * q);
							vsh_constants__zsprite[0][2] = radius_scale * shader_effect->effect.secondary_map_radius;
							vsh_constants__zsprite[0][3] = global_window_parameters.camera.z_near + 0.01f;
							vsh_constants__zsprite[1][0] = global_window_parameters.camera.forward.i;
							vsh_constants__zsprite[1][1] = global_window_parameters.camera.forward.j;
							vsh_constants__zsprite[1][2] = global_window_parameters.camera.forward.k;
							vsh_constants__zsprite[1][3] = -dot_product3d(&global_window_parameters.camera.forward, (real_vector3d const *)&global_window_parameters.camera.position);

							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__ZSPRITE_OFFSET, vsh_constants__zsprite, VSH_CONSTANTS__ZSPRITE_COUNT));
						}
					}

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					pixel_shader.definition.PSAlphaInputs[0] = 0x18201415;
					pixel_shader.definition.PSAlphaOutputs[0] = 0xc4;
					pixel_shader.definition.PSFinalCombinerInputsABCD = 0xc;
					pixel_shader.definition.PSFinalCombinerInputsEFG = 0x1c00;

					if (tinted)
					{
						pixel_shader.definition.PSRGBInputs[0] = 0x8080000;
						pixel_shader.definition.PSRGBOutputs[0] = 0xc0;
						pixel_shader.definition.PSRGBInputs[1] = 0xc0c0000;
						pixel_shader.definition.PSRGBOutputs[1] = 0xc0;
						pixel_shader.definition.PSRGBInputs[2] = 0x250c0508;
						pixel_shader.definition.PSRGBOutputs[2] = 0xc00;
						stage_count = 3;
					}
					else
					{
						pixel_shader.definition.PSRGBInputs[0] = 0x8050000;
						pixel_shader.definition.PSRGBOutputs[0] = 0xc0;
						stage_count = 1;
					}

					if (has_secondary_map)
					{
						pixel_shader.definition.PSAlphaInputs[stage_count] = 0x1c190000;
						pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xc0;
						pixel_shader.definition.PSRGBInputs[stage_count] = 0xc090000;
						pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc0;
						stage_count++;
					}

					if (rasterizer_debug_options.zsprite_enabled && shader_effect->effect.secondary_map_anchor==2 &&
						shader_effect->effect.secondary_map.index!=NONE && !TEST_FLAG(group->geometry_flags, 7))
					{
						pixel_shader.definition.PSTextureModes = 0x54421;
						pixel_shader.definition.PSInputTexture = 0x110000;
						pixel_shader.definition.PSDotMapping = 0;

						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetStreamSource(global_d3d_device, 1, rasterizer_xbox_transparent_geometry_texcoord_stream, 2*sizeof(byte)));
						rasterizer_set_texture(1, 0, 0, shader_effect->effect.secondary_map.index, group->shader_permutation_index);
					}
					else
					{
						pixel_shader.definition.PSTextureModes = has_secondary_map ? 0x21 : 1;
					}

					if (rasterizer_debug_options.draw_environment_fog && !TEST_FLAG(group->geometry_flags, 2))
					{
						switch (shader_effect->effect.framebuffer_blend_function)
						{
						case 0:
							pixel_shader.definition.PSAlphaInputs[stage_count] = 0x1c140000;
							pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xc00;
							break;

						case 1:
						case 5:
							pixel_shader.definition.PSRGBInputs[stage_count] = 0xc142034;
							pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
							break;

						case 2:
							pixel_shader.definition.PSRGBInputs[stage_count] = 0xc14a034;
							pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
							break;

						case 3:
						case 4:
						case 6:
							pixel_shader.definition.PSRGBInputs[stage_count] = 0xc140000;
							pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
							break;

						case 7:
							pixel_shader.definition.PSAlphaInputs[stage_count] = 0x1c140000;
							pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xc00;
							pixel_shader.definition.PSRGBInputs[stage_count] = 0xc140000;
							pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
							break;

						default:
							match_vassert(THIS_FILE, 930, FALSE, "### ERROR unsupported framebuffer fade mode");
							break;
						}

						stage_count++;
					}

					pixel_shader.definition.PSCombinerCount = stage_count;
					rasterizer_set_pixel_shader(&pixel_shader);
					rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
					break;
				}

				case _shader_type_transparent_generic:
				{
					struct shader_transparent_generic const *shader_transparent_generic = (struct shader_transparent_generic const *)shader_get_and_verify_type(group->shader, _shader_type_transparent_generic);
					short permutation_index = group->shader_permutation_index;
					short layer_index;
					short map_index;
					real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4];

					for (layer_index = 0; layer_index<shader_transparent_generic->generic.extra_layers.count; layer_index++)
					{
						struct transparent_geometry_group layer_group;

						csmemcpy(&layer_group, group, sizeof(layer_group));
						layer_group.sorted_index = NONE;
						layer_group.shader = (struct shader const *)tag_get('shdr', ((struct tag_reference const *)TAG_BLOCK_GET_ELEMENT(&shader_transparent_generic->generic.extra_layers, layer_index, struct tag_reference))->index);
						rasterizer_transparent_geometry_group_draw(&layer_group);
					}

					rasterizer_set_vertex_shader_permutation(45, vertex_type, permutation);

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, TEST_FLAG(shader_transparent_generic->generic.flags, _shader_transparent_generic_two_sided_bit) ? D3DCULL_NONE : D3DCULL_CCW));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TEST_FLAG(shader_transparent_generic->generic.flags, _shader_transparent_generic_alpha_tested_bit) ? TRUE : FALSE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, PIXEL32_ONE_HALF));
					rasterizer_set_framebuffer_blend_function(shader_transparent_generic->generic.framebuffer_blend_function);

					if (TEST_FLAG(shader_transparent_generic->generic.flags, _shader_transparent_numeric_bit) &&
						group->animation && shader_transparent_generic->generic.maps.count>0)
					{
						struct shader_transparent_generic_map const *map = TAG_BLOCK_GET_ELEMENT(&shader_transparent_generic->generic.maps, 0, struct shader_transparent_generic_map);
						struct bitmap_group const *bitmap_group = (struct bitmap_group const *)tag_get('bitm', map->map.index);
						short bitmap_count = (short)bitmap_group->bitmaps.count;
						real limit = (real)shader_transparent_generic->generic.numeric_counter_limit;
						short value_index = bitmap_count==8 ? 3 : 0;
						short value = PIN((long)floor(limit * group->animation->values[value_index] + 0.5f), 0, shader_transparent_generic->generic.numeric_counter_limit);
						short digit_index;

						for (digit_index = group->shader_permutation_index; digit_index>0; digit_index--)
						{
							value /= bitmap_count;
						}

						permutation_index = value % bitmap_count;
					}

					for (map_index = 0; map_index<4; map_index++)
					{
						if (map_index<shader_transparent_generic->generic.maps.count)
						{
							struct shader_transparent_generic_map const *map = TAG_BLOCK_GET_ELEMENT(&shader_transparent_generic->generic.maps, map_index, struct shader_transparent_generic_map);
							short type = shader_transparent_generic->generic.type;
							short bitmap_types[4] = {0, 2, 2, 2};
							long bitmap_address_table[4] = {D3DTADDRESS_WRAP, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP};
							short bitmap_type = map_index==0 ? bitmap_types[type] : 0;
							long u_address;
							long v_address;

							match_assert(THIS_FILE, 900, !TEST_FLAG(shader_transparent_generic->shader.radiosity.flags, _shader_radiosity_FILTHY_transparent_lit_bit) || shader_transparent_generic->generic.type==_shader_transparent_generic_type_2d_map);
							match_assert(THIS_FILE, 901, type>=0 && type<NUMBER_OF_SHADER_TRANSPARENT_GENERIC_TYPES);

							rasterizer_set_texture(map_index, bitmap_type, 0, map->map.index, permutation_index);

							u_address= bitmap_type==0 && TEST_FLAG(map->flags, 1) ? D3DTADDRESS_CLAMP : (map_index==0 ? bitmap_address_table[type] : D3DTADDRESS_WRAP);
							v_address= bitmap_type==0 && TEST_FLAG(map->flags, 2) ? D3DTADDRESS_CLAMP : (map_index==0 ? bitmap_address_table[type] : D3DTADDRESS_WRAP);
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSU, u_address));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSV, v_address));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSW, map_index ? D3DTADDRESS_WRAP : bitmap_address_table[type]));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MINFILTER, TEST_FLAG(map->flags, _shader_transparent_generic_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MIPFILTER, TEST_FLAG(map->flags, _shader_transparent_generic_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
						}

						if (map_index<shader_transparent_generic->generic.maps.count &&
							(map_index>0 || shader_transparent_generic->generic.type==_shader_transparent_generic_type_2d_map))
						{
							struct shader_transparent_generic_map const *map = TAG_BLOCK_GET_ELEMENT(&shader_transparent_generic->generic.maps, map_index, struct shader_transparent_generic_map);
							real u_scale = map->scale.i;
							real v_scale = map->scale.j;

							if (map_index==0 && TEST_FLAG(shader_transparent_generic->generic.flags, _shader_transparent_scale_first_map_with_distance_bit))
							{
								u_scale = -(u_scale * group->z_sort);
								v_scale = -(v_scale * group->z_sort);
							}

							if (map_index>0 || !TEST_FLAG(shader_transparent_generic->generic.flags, _shader_transparent_first_map_in_screen_space_bit))
							{
								u_scale *= group->model_base_map_scale.i;
								v_scale *= group->model_base_map_scale.j;
							}

							shader_texture_animation_evaluate(&map->animation, group->animation, u_scale, v_scale,
								map->offset.i, map->offset.j, map->rotation, global_frame_parameters.game_time_sec,
								(real_vector4d *)vsh_constants__texanim[2*map_index], (real_vector4d *)vsh_constants__texanim[2*map_index+1]);
						}
						else
						{
							if (map_index<shader_transparent_generic->generic.maps.count &&
								TEST_FLAG(shader_transparent_generic->generic.flags, _shader_transparent_first_map_in_screen_space_bit))
							{
								real_matrix4x3 const *view_to_world = &global_window_parameters.frustum.view_to_world;

								vsh_constants__texanim[2*map_index][0] = view_to_world->forward.i;
								vsh_constants__texanim[2*map_index][1] = view_to_world->forward.j;
								vsh_constants__texanim[2*map_index][2] = view_to_world->forward.k;
								vsh_constants__texanim[2*map_index+1][0] = view_to_world->left.i;
								vsh_constants__texanim[2*map_index+1][1] = view_to_world->left.j;
								vsh_constants__texanim[2*map_index+1][2] = view_to_world->left.k;
							}
							else
							{
								vsh_constants__texanim[2*map_index][0] = 1.f;
								vsh_constants__texanim[2*map_index][1] = 0.f;
								vsh_constants__texanim[2*map_index][2] = 0.f;
								vsh_constants__texanim[2*map_index+1][0] = 0.f;
								vsh_constants__texanim[2*map_index+1][1] = 1.f;
								vsh_constants__texanim[2*map_index+1][2] = 0.f;
							}

							vsh_constants__texanim[2*map_index][3] = 0.f;
							vsh_constants__texanim[2*map_index+1][3] = 0.f;
						}
					}

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT));
					success = success && shader_transparent_generic_create(group->shader, &pixel_shader);

					if (rasterizer_debug_options.draw_environment_fog)
					{
						short stage_count = (short)MAX(shader_transparent_generic->generic.stages.count, 1);

						if (TEST_FLAG(group->geometry_flags, 4) && shader_transparent_generic->generic.framebuffer_blend_function==0)
						{
							real density = -(plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position) / global_window_parameters.fog.planar_maximum_depth);

							density = PIN(density, 0.f, 1.f);
							pixel_shader.definition.PSConstant0[stage_count] = real_a_rgb_color_to_pixel32(density * global_window_parameters.fog.planar_maximum_density, &global_window_parameters.fog.planar_color);
							pixel_shader.definition.PSRGBInputs[stage_count] = 0x310c1101;
							pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
						}
						else
						{
							real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
							{
								{0.f, 0.f, 0.f, 0.f},
								{0.f, 0.f, 0.f, 0.f},
								{0.f, 0.f, 1.f, 0.f}
							};
							short source = shader_transparent_generic->generic.framebuffer_fade_source;
							long fade_register;

							if (group->effect.type==1)
							{
								vsh_constants__texscale[2][2] = PIN(1.f - group->effect.intensity, 0.f, 1.f);
							}

							if (source>0 && group->animation && group->animation->values)
							{
								vsh_constants__texscale[2][2] *= group->animation->values[source - 1];
							}

							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));

							switch (shader_transparent_generic->generic.framebuffer_fade_mode)
							{
							case 0:
								fade_register = 0x14;
								break;

							case 1:
								fade_register = 0x15;
								break;

							case 2:
								fade_register = 0x5;
								break;

							default:
								match_vassert(THIS_FILE, 1049, FALSE, "### ERROR unsupported framebuffer fade mode");
								break;
							}

							switch (shader_transparent_generic->generic.framebuffer_blend_function)
							{
							case 0:
								pixel_shader.definition.PSAlphaInputs[stage_count] = (fade_register | 0x1c00) << 16;
								pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xc00;
								break;

							case 1:
							case 5:
								pixel_shader.definition.PSRGBInputs[stage_count] = (fade_register << 16) | (fade_register ^ 0x20) | 0xc002000;
								pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
								break;

							case 2:
								pixel_shader.definition.PSRGBInputs[stage_count] = (fade_register << 16) | (fade_register ^ 0x20) | 0xc00a000;
								pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
								break;

							case 3:
							case 4:
							case 6:
								pixel_shader.definition.PSRGBInputs[stage_count] = (fade_register | 0xc00) << 16;
								pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
								break;

							case 7:
								pixel_shader.definition.PSAlphaInputs[stage_count] = (fade_register | 0x1c00) << 16;
								pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xc00;
								pixel_shader.definition.PSRGBInputs[stage_count] = (fade_register | 0xc00) << 16;
								pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
								break;

							default:
								match_vassert(THIS_FILE, 1080, FALSE, "### ERROR unsupported framebuffer fade mode");
								break;
							}
						}
					}

					{
						short stage_index;

						for (stage_index = 0; stage_index<shader_transparent_generic->generic.stages.count; stage_index++)
						{
							struct shader_transparent_generic_stage const *stage = TAG_BLOCK_GET_ELEMENT(&shader_transparent_generic->generic.stages, stage_index, struct shader_transparent_generic_stage);
							real_argb_color delta;
							real_argb_color constant_color0;
							real time_value;
							short source;

							match_assert(THIS_FILE, 1099, stage->constant_color0_animation_period!=0.0f);

							if (group->animation && TEST_FLAG(stage->flags, 2))
							{
								time_value = group->animation->values[0];
							}
							else
							{
								time_value = periodic_function_evaluate(stage->constant_color0_animation_function, global_frame_parameters.game_time_sec / stage->constant_color0_animation_period);
							}

							subtract_vectors4d((real_vector4d const *)&stage->constant_color0_animation_upper_bound, (real_vector4d const *)&stage->constant_color0_animation_lower_bound, (real_vector4d *)&delta);
							offset_vector4d((real_vector4d const *)&stage->constant_color0_animation_lower_bound, (real_vector4d const *)&delta, time_value, (real_vector4d *)&constant_color0);

							match_assert(THIS_FILE, 1120, constant_color0.red >=0.0f && constant_color0.red <=1.0f);
							match_assert(THIS_FILE, 1121, constant_color0.green>=0.0f && constant_color0.green<=1.0f);
							match_assert(THIS_FILE, 1122, constant_color0.blue >=0.0f && constant_color0.blue <=1.0f);

							source = stage->constant_color0_source;

							if (source>0 && source<5 && group->animation && group->animation->colors)
							{
								real_rgb_color const *external_color = &group->animation->colors[source - 1];

								match_assert(THIS_FILE, 1133, external_color->red >=0.0f && external_color->red <=1.0f);
								match_assert(THIS_FILE, 1134, external_color->green>=0.0f && external_color->green<=1.0f);
								match_assert(THIS_FILE, 1135, external_color->blue >=0.0f && external_color->blue <=1.0f);

								constant_color0.rgb.red *= external_color->red;
								constant_color0.rgb.green *= external_color->green;
								constant_color0.rgb.blue *= external_color->blue;
							}

							pixel_shader.definition.PSConstant0[stage_index] = real_argb_color_to_pixel32(&constant_color0);
						}
					}

					rasterizer_set_pixel_shader(&pixel_shader);
					rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
					break;
				}

				case _shader_type_transparent_chicago:
				{
					struct shader_transparent_chicago const *shader_transparent_chicago = (struct shader_transparent_chicago const *)shader_get_and_verify_type(group->shader, _shader_type_transparent_chicago);
					short permutation_index = group->shader_permutation_index;
					short layer_index;
					short map_index;
					real vsh_constants__texanim[VSH_CONSTANTS__TEXANIM_COUNT][4];

					for (layer_index = 0; layer_index<shader_transparent_chicago->chicago.extra_layers.count; layer_index++)
					{
						struct transparent_geometry_group layer_group;

						csmemcpy(&layer_group, group, sizeof(layer_group));
						layer_group.sorted_index = NONE;
						layer_group.shader = (struct shader const *)tag_get('shdr', ((struct tag_reference const *)TAG_BLOCK_GET_ELEMENT(&shader_transparent_chicago->chicago.extra_layers, 0, struct tag_reference))->index);
						rasterizer_transparent_geometry_group_draw(&layer_group);
					}

					rasterizer_set_vertex_shader_permutation(45, vertex_type, permutation);

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, TEST_FLAG(shader_transparent_chicago->chicago.flags, _shader_transparent_chicago_two_sided_bit) ? D3DCULL_NONE : D3DCULL_CCW));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TEST_FLAG(shader_transparent_chicago->chicago.flags, _shader_transparent_chicago_alpha_tested_bit) ? TRUE : FALSE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, PIXEL32_ONE_HALF));
					rasterizer_set_framebuffer_blend_function(shader_transparent_chicago->chicago.framebuffer_blend_function);

					if (TEST_FLAG(shader_transparent_chicago->chicago.flags, _shader_transparent_numeric_bit) &&
						group->animation && shader_transparent_chicago->chicago.maps.count>0)
					{
						struct shader_transparent_chicago_map const *map = TAG_BLOCK_GET_ELEMENT(&shader_transparent_chicago->chicago.maps, 0, struct shader_transparent_chicago_map);
						struct bitmap_group const *bitmap_group = (struct bitmap_group const *)tag_get('bitm', map->map.index);
						short bitmap_count = (short)bitmap_group->bitmaps.count;

						if (TEST_FLAG(shader_transparent_chicago->chicago.extra_flags, 1))
						{
							permutation_index = numeric_countdown_timer_get(group->shader_permutation_index);
						}
						else
						{
							real limit = (real)shader_transparent_chicago->chicago.numeric_counter_limit;
							short value_index = bitmap_count==8 ? 3 : 0;
							short value = PIN((long)floor(limit * group->animation->values[value_index] + 0.5f), 0, shader_transparent_chicago->chicago.numeric_counter_limit);
							short digit_index;

							for (digit_index = group->shader_permutation_index; digit_index>0; digit_index--)
							{
								value /= bitmap_count;
							}

							permutation_index = value % bitmap_count;
						}
					}

					for (map_index = 0; map_index<4; map_index++)
					{
						if (map_index<shader_transparent_chicago->chicago.maps.count)
						{
							struct shader_transparent_chicago_map const *map = TAG_BLOCK_GET_ELEMENT(&shader_transparent_chicago->chicago.maps, map_index, struct shader_transparent_chicago_map);
							short type = shader_transparent_chicago->chicago.type;
							short bitmap_types[4] = {0, 2, 2, 2};
							long bitmap_address_table[4] = {D3DTADDRESS_WRAP, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP, D3DTADDRESS_CLAMP};
							short bitmap_type = map_index==0 ? bitmap_types[type] : 0;
							long u_address;
							long v_address;

							match_assert(THIS_FILE, 1239, !TEST_FLAG(shader_transparent_chicago->shader.radiosity.flags, _shader_radiosity_FILTHY_transparent_lit_bit) || shader_transparent_chicago->chicago.type==_shader_transparent_chicago_type_2d_map);
							match_assert(THIS_FILE, 1240, type>=0 && type<NUMBER_OF_SHADER_TRANSPARENT_CHICAGO_TYPES);

							rasterizer_set_texture(map_index, bitmap_type, 0, map->map.index, permutation_index);

							u_address= bitmap_type==0 && TEST_FLAG(map->flags, 2) ? D3DTADDRESS_CLAMP : (map_index==0 ? bitmap_address_table[type] : D3DTADDRESS_WRAP);
							v_address= bitmap_type==0 && TEST_FLAG(map->flags, 3) ? D3DTADDRESS_CLAMP : (map_index==0 ? bitmap_address_table[type] : D3DTADDRESS_WRAP);
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSU, u_address));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSV, v_address));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_ADDRESSW, map_index ? D3DTADDRESS_WRAP : bitmap_address_table[type]));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MINFILTER, TEST_FLAG(map->flags, _shader_transparent_chicago_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, map_index, D3DTSS_MIPFILTER, TEST_FLAG(map->flags, _shader_transparent_chicago_map_point_sampled_bit) ? D3DTEXF_POINT : D3DTEXF_LINEAR));
						}

						if (map_index<shader_transparent_chicago->chicago.maps.count &&
							(map_index>0 || shader_transparent_chicago->chicago.type==_shader_transparent_chicago_type_2d_map))
						{
							struct shader_transparent_chicago_map const *map = TAG_BLOCK_GET_ELEMENT(&shader_transparent_chicago->chicago.maps, map_index, struct shader_transparent_chicago_map);
							real u_scale = map->scale.i;
							real v_scale = map->scale.j;

							if (map_index==0 && TEST_FLAG(shader_transparent_chicago->chicago.flags, _shader_transparent_scale_first_map_with_distance_bit))
							{
								u_scale = -(u_scale * group->z_sort);
								v_scale = -(v_scale * group->z_sort);
							}

							if (map_index>0 || !TEST_FLAG(shader_transparent_chicago->chicago.flags, _shader_transparent_first_map_in_screen_space_bit))
							{
								u_scale *= group->model_base_map_scale.i;
								v_scale *= group->model_base_map_scale.j;
							}

							shader_texture_animation_evaluate(&map->animation, group->animation, u_scale, v_scale,
								map->offset.i, map->offset.j, map->rotation, global_frame_parameters.game_time_sec,
								(real_vector4d *)vsh_constants__texanim[2*map_index], (real_vector4d *)vsh_constants__texanim[2*map_index+1]);
						}
						else
						{
							if (map_index<shader_transparent_chicago->chicago.maps.count &&
								TEST_FLAG(shader_transparent_chicago->chicago.flags, _shader_transparent_first_map_in_screen_space_bit))
							{
								real_matrix4x3 const *view_to_world = &global_window_parameters.frustum.view_to_world;

								vsh_constants__texanim[2*map_index][0] = view_to_world->forward.i;
								vsh_constants__texanim[2*map_index][1] = view_to_world->forward.j;
								vsh_constants__texanim[2*map_index][2] = view_to_world->forward.k;
								vsh_constants__texanim[2*map_index+1][0] = view_to_world->left.i;
								vsh_constants__texanim[2*map_index+1][1] = view_to_world->left.j;
								vsh_constants__texanim[2*map_index+1][2] = view_to_world->left.k;
							}
							else
							{
								vsh_constants__texanim[2*map_index][0] = 1.f;
								vsh_constants__texanim[2*map_index][1] = 0.f;
								vsh_constants__texanim[2*map_index][2] = 0.f;
								vsh_constants__texanim[2*map_index+1][0] = 0.f;
								vsh_constants__texanim[2*map_index+1][1] = 1.f;
								vsh_constants__texanim[2*map_index+1][2] = 0.f;
							}

							vsh_constants__texanim[2*map_index][3] = 0.f;
							vsh_constants__texanim[2*map_index+1][3] = 0.f;
						}
					}

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXANIM_OFFSET, vsh_constants__texanim, VSH_CONSTANTS__TEXANIM_COUNT));
					success = success && shader_transparent_chicago_create(group->shader, &pixel_shader);

					if (rasterizer_debug_options.draw_environment_fog)
					{
						short stage_count = (short)shader_transparent_chicago->chicago.maps.count;

						if (TEST_FLAG(group->geometry_flags, 4) && shader_transparent_chicago->chicago.framebuffer_blend_function==0)
						{
							real density = -(plane3d_distance_to_point(&global_window_parameters.fog.plane, &global_window_parameters.camera.position) / global_window_parameters.fog.planar_maximum_depth);

							density = PIN(density, 0.f, 1.f);
							pixel_shader.definition.PSConstant0[stage_count] = real_a_rgb_color_to_pixel32(density * global_window_parameters.fog.planar_maximum_density, &global_window_parameters.fog.planar_color);
							pixel_shader.definition.PSRGBInputs[stage_count] = 0x310c1101;
							pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
						}
						else
						{
							real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
							{
								{0.f, 0.f, 0.f, 0.f},
								{0.f, 0.f, 0.f, 0.f},
								{0.f, 0.f, 1.f, 0.f}
							};
							short source = shader_transparent_chicago->chicago.framebuffer_fade_source;
							long fade_register;

							if (group->effect.type==1 && !TEST_FLAG(shader_transparent_chicago->chicago.extra_flags, 0))
							{
								vsh_constants__texscale[2][2] = PIN(1.f - group->effect.intensity, 0.f, 1.f);
							}

							if (source>0 && group->animation && group->animation->values)
							{
								vsh_constants__texscale[2][2] *= group->animation->values[source - 1];
							}

							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));

							switch (shader_transparent_chicago->chicago.framebuffer_fade_mode)
							{
							case 0:
								fade_register = 0x14;
								break;

							case 1:
								fade_register = 0x15;
								break;

							case 2:
								fade_register = 0x5;
								break;

							default:
								match_vassert(THIS_FILE, 1388, FALSE, "### ERROR unsupported framebuffer fade mode");
								break;
							}

							switch (shader_transparent_chicago->chicago.framebuffer_blend_function)
							{
							case 0:
								pixel_shader.definition.PSAlphaInputs[stage_count] = (fade_register | 0x1c00) << 16;
								pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xc00;
								break;

							case 1:
							case 5:
								pixel_shader.definition.PSRGBInputs[stage_count] = (fade_register << 16) | (fade_register ^ 0x20) | 0xc002000;
								pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
								break;

							case 2:
								pixel_shader.definition.PSRGBInputs[stage_count] = (fade_register << 16) | (fade_register ^ 0x20) | 0xc00a000;
								pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
								break;

							case 3:
							case 4:
							case 6:
								pixel_shader.definition.PSRGBInputs[stage_count] = (fade_register | 0xc00) << 16;
								pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
								break;

							case 7:
								pixel_shader.definition.PSAlphaInputs[stage_count] = (fade_register | 0x1c00) << 16;
								pixel_shader.definition.PSAlphaOutputs[stage_count] = 0xc00;
								pixel_shader.definition.PSRGBInputs[stage_count] = (fade_register | 0xc00) << 16;
								pixel_shader.definition.PSRGBOutputs[stage_count] = 0xc00;
								break;

							default:
								match_vassert(THIS_FILE, 1570, FALSE, "### ERROR unsupported framebuffer fade mode");
								break;
							}
						}
					}

					rasterizer_set_pixel_shader(&pixel_shader);
					rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
					break;
				}

				case _shader_type_transparent_water:
					rasterizer_water_draw(group);
					break;

				case _shader_type_transparent_glass:
				{
					struct shader_transparent_glass const *shader_transparent_glass = (struct shader_transparent_glass const *)shader_get_and_verify_type(group->shader, _shader_type_transparent_glass);
					short reflection_type = shader_transparent_glass->glass.reflection_type;

					if (reflection_type==_shader_transparent_glass_reflection_type_mirror && !global_window_parameters.has_mirror)
					{
						continue;
					}

					if (global_window_parameters.rasterizer_target!=_rasterizer_target_render_primary)
					{
						continue;
					}

					if (reflection_type==_shader_transparent_glass_reflection_type_bumped_cube_map &&
						(TEST_FLAG(shader_transparent_glass->glass.flags, 3) || shader_transparent_glass->glass.reflection_bump_map.index==NONE))
					{
						reflection_type = _shader_transparent_glass_reflection_type_flat_cube_map;
					}

					if (shader_transparent_glass->glass.tint_map.index!=NONE || shader_transparent_glass->glass.tint_color.red!=0.f ||
						shader_transparent_glass->glass.tint_color.green!=0.f || shader_transparent_glass->glass.tint_color.blue!=0.f)
					{
						real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
						{
							{0.f, 0.f, 1.f, 1.f},
							{0.f, 0.f, 0.f, 0.f},
							{0.f, 0.f, 0.f, 0.f}
						};

						rasterizer_set_texture(0, 0, 1, shader_transparent_glass->glass.tint_map.index, group->shader_permutation_index);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, TEST_FLAG(shader_transparent_glass->glass.flags, _shader_transparent_glass_two_sided_bit) ? D3DCULL_NONE:D3DCULL_CCW));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_ZERO));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0));
						rasterizer_set_vertex_shader_permutation(62, vertex_type, permutation);

						vsh_constants__texscale[0][0] = group->model_base_map_scale.i * shader_transparent_glass->glass.tint_map_scale;
						vsh_constants__texscale[0][1] = group->model_base_map_scale.j * shader_transparent_glass->glass.tint_map_scale;
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));

						csmemset(&pixel_shader, 0, sizeof(pixel_shader));
						pixel_shader.definition.PSTextureModes = 1;
						pixel_shader.definition.PSCombinerCount = 1;
						pixel_shader.definition.PSConstant0[0] = real_rgb_color_to_pixel32(&shader_transparent_glass->glass.tint_color);
						pixel_shader.definition.PSRGBInputs[0] = 0x8010000;
						pixel_shader.definition.PSRGBOutputs[0] = 0xc0;

						if (group->effect.type==1)
						{
							pixel_shader.definition.PSConstant1[0] = real_alpha_to_pixel32(group->effect.intensity);
							pixel_shader.definition.PSAlphaInputs[0] = 0x14320000;
							pixel_shader.definition.PSAlphaOutputs[0] = 0x40;
						}

						pixel_shader.definition.PSFinalCombinerInputsABCD = 0x140c2000;
						pixel_shader.definition.PSFinalCombinerInputsEFG = 0x1400;
						rasterizer_set_pixel_shader(&pixel_shader);
						rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
					}

					if ((shader_transparent_glass->glass.reflection_view_perpendicular_color.alpha>0.f || shader_transparent_glass->glass.reflection_view_parallel_color.alpha>0.f) &&
						(shader_transparent_glass->glass.reflection_map.index!=NONE || reflection_type==_shader_transparent_glass_reflection_type_mirror))
					{
						real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
						{
							{0.f, 0.f, 320.f, 240.f},
							{0.f, 0.f, 0.f, 0.f},
							{0.f, 0.f, 0.f, 0.f}
						};

						match_assert(THIS_FILE, 1533, reflection_type>=0 && reflection_type<NUMBER_OF_SHADER_TRANSPARENT_GLASS_REFLECTION_TYPES);

						rasterizer_set_texture(0, 0, 3, shader_transparent_glass->glass.reflection_bump_map.index, group->shader_permutation_index);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

						rasterizer_set_texture_direct(1, global_rasterizer_data->vector_normalization.index, 0);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_POINT));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_POINT));

						rasterizer_set_texture_direct(2, global_rasterizer_data->vector_normalization.index, 0);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_POINT));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_POINT));

						if (reflection_type==_shader_transparent_glass_reflection_type_mirror)
						{
							rasterizer_set_target_as_texture(3, 1, 0);
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_POINT));
						}
						else
						{
							rasterizer_set_texture(3, 2, 0, shader_transparent_glass->glass.reflection_map.index, group->shader_permutation_index);
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_ADDRESSW, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 3, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
						}

						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, TEST_FLAG(shader_transparent_glass->glass.flags, _shader_transparent_glass_two_sided_bit) ? D3DCULL_NONE:D3DCULL_CCW));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_ONE));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE));
						rasterizer_set_vertex_shader_permutation(60, vertex_type, reflection_type);

						vsh_constants__texscale[0][0] = group->model_base_map_scale.i * shader_transparent_glass->glass.reflection_bump_map_scale;
						vsh_constants__texscale[0][1] = group->model_base_map_scale.j * shader_transparent_glass->glass.reflection_bump_map_scale;
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));

						csmemset(&pixel_shader, 0, sizeof(pixel_shader));

						switch (reflection_type)
						{
						case _shader_transparent_glass_reflection_type_mirror:
							pixel_shader.definition.PSTextureModes = 0x8c61;
							break;

						case _shader_transparent_glass_reflection_type_flat_cube_map:
							pixel_shader.definition.PSTextureModes = 0x18c61;
							break;

						case _shader_transparent_glass_reflection_type_bumped_cube_map:
							pixel_shader.definition.PSTextureModes = 0x62e21;
							pixel_shader.definition.PSInputTexture = 0;
							pixel_shader.definition.PSDotMapping = 0x111;
							break;

						default:
							match_vassert(THIS_FILE, 1638, FALSE, "### ERROR unsupported reflection type");
							break;
						}

						pixel_shader.definition.PSCombinerCount = 0x11005;

						if (reflection_type!=_shader_transparent_glass_reflection_type_bumped_cube_map &&
							shader_transparent_glass->glass.reflection_bump_map.index!=NONE)
						{
							pixel_shader.definition.PSRGBInputs[0] = 0x49480b0b;
						}
						else
						{
							real_rgb_color color;

							color.red = PIN(0.5f - global_window_parameters.camera.forward.i * 0.5f, 0.f, 1.f);
							color.green = PIN(0.5f - global_window_parameters.camera.forward.j * 0.5f, 0.f, 1.f);
							color.blue = PIN(0.5f - global_window_parameters.camera.forward.k * 0.5f, 0.f, 1.f);
							pixel_shader.definition.PSConstant0[0] = real_rgb_color_to_pixel32(&color);
							pixel_shader.definition.PSRGBInputs[0] = 0x4a410b0b;
						}

						pixel_shader.definition.PSRGBOutputs[0] = 0x20cd;
						pixel_shader.definition.PSRGBInputs[1] = 0xc0c0d0d;
						pixel_shader.definition.PSRGBOutputs[1] = 0xcd;

						if (group->effect.type==1)
						{
							pixel_shader.definition.PSConstant1[1] = real_alpha_to_pixel32(group->effect.intensity);
							pixel_shader.definition.PSAlphaInputs[1] = 0x14320000;
							pixel_shader.definition.PSAlphaOutputs[1] = 0x40;
						}

						pixel_shader.definition.PSRGBInputs[2] = 0xc0c0d0d;
						pixel_shader.definition.PSRGBOutputs[2] = 0xd;
						pixel_shader.definition.PSConstant0[3] = real_argb_color_to_pixel32(&shader_transparent_glass->glass.reflection_view_perpendicular_color);
						pixel_shader.definition.PSConstant1[3] = real_argb_color_to_pixel32(&shader_transparent_glass->glass.reflection_view_parallel_color);
						pixel_shader.definition.PSAlphaOutputs[3] = 0xc00;
						pixel_shader.definition.PSRGBOutputs[3] = 0xc00;
						pixel_shader.definition.PSRGBOutputs[4] = 0xc00;
						pixel_shader.definition.PSAlphaInputs[3] = 0x2c120c11;
						pixel_shader.definition.PSRGBInputs[3] = 0x2c020c01;
						pixel_shader.definition.PSRGBInputs[4] = 0x2c0d0c0b;
						pixel_shader.definition.PSFinalCombinerInputsABCD = 0xc0f0000;
						pixel_shader.definition.PSFinalCombinerInputsEFG = ((TEST_FLAG(shader_transparent_glass->glass.flags, 3) ? 0x8 : 0x14) << 16) | 0x1c002000;
						rasterizer_set_pixel_shader(&pixel_shader);
						rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
					}

					if (shader_transparent_glass->glass.diffuse_map.index!=NONE || shader_transparent_glass->glass.diffuse_detail_map.index!=NONE)
					{
						real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
						{
							{0.f, 0.f, 0.f, 0.f},
							{0.f, 0.f, 0.f, 0.f},
							{0.f, 0.f, 0.f, 0.f}
						};

						rasterizer_set_texture(0, 0, 1, shader_transparent_glass->glass.diffuse_map.index, group->shader_permutation_index);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

						rasterizer_set_texture(1, 0, 2, shader_transparent_glass->glass.diffuse_detail_map.index, group->shader_permutation_index);
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSU, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_ADDRESSV, D3DTADDRESS_WRAP));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 1, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, TEST_FLAG(shader_transparent_glass->glass.flags, _shader_transparent_glass_two_sided_bit) ? D3DCULL_NONE:D3DCULL_CCW));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, D3DBLEND_SRCALPHA));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, TRUE));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHAREF, 0));

						if (group->lightmap)
						{
							rasterizer_set_texture_bitmap_data(2, (struct bitmap_data *)group->lightmap);
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
						}
						else
						{
							rasterizer_set_texture(2, 0, 0, NONE, 0);
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
							RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 2, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));
						}

						rasterizer_set_vertex_shader_permutation(55, vertex_type, permutation);

						vsh_constants__texscale[0][0] = shader_transparent_glass->glass.diffuse_map_scale * group->model_base_map_scale.i;
						vsh_constants__texscale[0][1] = shader_transparent_glass->glass.diffuse_map_scale * group->model_base_map_scale.j;
						vsh_constants__texscale[0][2] = shader_transparent_glass->glass.diffuse_detail_map_scale * group->model_base_map_scale.i;
						vsh_constants__texscale[0][3] = shader_transparent_glass->glass.diffuse_detail_map_scale * group->model_base_map_scale.j;
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));

						csmemset(&pixel_shader, 0, sizeof(pixel_shader));
						pixel_shader.definition.PSTextureModes = 0x421;
						pixel_shader.definition.PSCombinerCount = 3;
						pixel_shader.definition.PSAlphaInputs[0] = 0x18190000;
						pixel_shader.definition.PSAlphaOutputs[0] = 0xc0;
						pixel_shader.definition.PSRGBInputs[0] = 0x8090000;
						pixel_shader.definition.PSRGBOutputs[0] = 0x100c0;
						pixel_shader.definition.PSAlphaInputs[1] = 0x1c140000;
						pixel_shader.definition.PSAlphaOutputs[1] = 0xc0;
						pixel_shader.definition.PSRGBInputs[1] = 0xa200420;
						pixel_shader.definition.PSRGBOutputs[1] = 0xd00;
						pixel_shader.definition.PSRGBInputs[2] = 0xc0d0000;
						pixel_shader.definition.PSRGBOutputs[2] = 0xc0;
						pixel_shader.definition.PSFinalCombinerInputsABCD = 0xc;
						pixel_shader.definition.PSFinalCombinerInputsEFG = 0x1c00;
						rasterizer_set_pixel_shader(&pixel_shader);
						rasterizer_transparent_geometry_group_draw__internal(group, group->lightmap!=NULL);
					}
					break;
				}

				case _shader_type_transparent_meter:
				{
					struct shader_transparent_meter const *shader_transparent_meter = (struct shader_transparent_meter const *)shader_get_and_verify_type(group->shader, _shader_type_transparent_meter);
					real meter_brightness = 1.f;
					real flash_brightness = 1.f;
					real value = 1.f;
					real gradient = 1.f;
					real flash_extension = 1.f;
					real_rgb_color flash_color;
					real_rgb_color tint_color;
					real gradient_scale;
					pixel32 gradient_min_color;
					pixel32 gradient_max_color;
					pixel32 background_color;
					pixel32 flash_pixel_color;
					pixel32 meter_tint_color;
					real vsh_constants__texscale[VSH_CONSTANTS__TEXSCALE_COUNT][4] =
					{
						{1.f, 1.f, 1.f, 1.f},
						{0.f, 0.f, 0.f, 0.f},
						{0.f, 0.f, 0.f, 0.f}
					};

					if (group->animation && group->animation->values)
					{
						real const *values = group->animation->values;
						short source;

						source = shader_transparent_meter->meter.meter_brightness_source;
						if (source>=1 && source<=4)
						{
							meter_brightness = values[source - 1];
						}

						source = shader_transparent_meter->meter.flash_brightness_source;
						if (source>=1 && source<=4)
						{
							flash_brightness = values[source - 1];
						}

						source = shader_transparent_meter->meter.value_source;
						if (source>=1 && source<=4)
						{
							value = values[source - 1];
						}

						source = shader_transparent_meter->meter.gradient_source;
						if (source>=1 && source<=4)
						{
							gradient = values[source - 1];
						}

						source = shader_transparent_meter->meter.flash_extension_source;
						if (source>=1 && source<=4)
						{
							flash_extension = values[source - 1];
						}
					}

					if (rasterizer_debug_options.debug_meter_shader_enabled)
					{
						real wave = periodic_function_evaluate(_periodic_function_cosine, global_frame_parameters.game_time_sec / rasterizer_debug_options.pad3_scale);

						meter_brightness = rasterizer_debug_options.f[0]>=0.f ? rasterizer_debug_options.f[0] : wave;
						flash_brightness = rasterizer_debug_options.f[1]>=0.f ? rasterizer_debug_options.f[1] : wave;
						value = rasterizer_debug_options.f[2]>=0.f ? rasterizer_debug_options.f[2] : wave;
						gradient = rasterizer_debug_options.f[3]>=0.f ? rasterizer_debug_options.f[3] : wave;
						flash_extension = rasterizer_debug_options.f[4]>=0.f ? rasterizer_debug_options.f[4] : wave;
					}

					flash_color.red = flash_brightness * shader_transparent_meter->meter.flash_color.red;
					flash_color.green = flash_brightness * shader_transparent_meter->meter.flash_color.green;
					flash_color.blue = flash_brightness * shader_transparent_meter->meter.flash_color.blue;
					gradient_scale = 1.f / MIN(gradient * 8.f, 1.f);

					if (TEST_FLAG(shader_transparent_meter->meter.flags, 3))
					{
						tint_color.red = meter_brightness * shader_transparent_meter->meter.tint_color.red;
						tint_color.green = meter_brightness * shader_transparent_meter->meter.tint_color.green;
						tint_color.blue = meter_brightness * shader_transparent_meter->meter.tint_color.blue;

						gradient_min_color = real_a_rgb_color_to_pixel32(value, &shader_transparent_meter->meter.gradient_min_color);
						gradient_max_color = real_a_rgb_color_to_pixel32(gradient_scale, &shader_transparent_meter->meter.gradient_max_color);
						background_color = real_a_rgb_color_to_pixel32(shader_transparent_meter->meter.background_transparency, &shader_transparent_meter->meter.background_color);
						flash_pixel_color = real_a_rgb_color_to_pixel32(flash_extension, &flash_color);
						meter_tint_color = real_a_rgb_color_to_pixel32(shader_transparent_meter->meter.meter_transparency, &tint_color);
					}
					else
					{
						gradient_min_color = real_a_rgb_color_to_pixel32(value, &shader_transparent_meter->meter.gradient_min_color);
						gradient_max_color = real_a_rgb_color_to_pixel32(gradient_scale, &shader_transparent_meter->meter.gradient_max_color);
						background_color = real_a_rgb_color_to_pixel32(0.f, &shader_transparent_meter->meter.background_color);
						flash_pixel_color = real_a_rgb_color_to_pixel32(flash_extension, &flash_color);
						meter_tint_color = real_a_rgb_color_to_pixel32(meter_brightness, &shader_transparent_meter->meter.tint_color);
					}

					rasterizer_set_texture(0, 0, 1, shader_transparent_meter->meter.map.index, group->shader_permutation_index);
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MINFILTER, D3DTEXF_LINEAR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR));

					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_CULLMODE, TEST_FLAG(shader_transparent_meter->meter.flags, _shader_transparent_meter_two_sided_bit) ? D3DCULL_NONE : D3DCULL_CCW));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_COLORWRITEENABLE, _color_channel));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, TRUE));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_SRCBLEND, TEST_FLAG(shader_transparent_meter->meter.flags, _shader_transparent_meter_tint_mode_2_bit) ? D3DBLEND_CONSTANTCOLOR : D3DBLEND_CONSTANTALPHA));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_DESTBLEND, TEST_FLAG(shader_transparent_meter->meter.flags, _shader_transparent_meter_tint_mode_2_bit) ? D3DBLEND_SRCALPHA : D3DBLEND_CONSTANTCOLOR));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDCOLOR, meter_tint_color));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_BLENDOP, D3DBLENDOP_ADD));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHATESTENABLE, FALSE));
					rasterizer_set_vertex_shader_permutation(64, vertex_type, permutation);

					vsh_constants__texscale[1][0] = group->model_base_map_scale.i;
					vsh_constants__texscale[2][1] = group->model_base_map_scale.j;
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetVertexShaderConstant(global_d3d_device, VSH_CONSTANTS__TEXSCALE_OFFSET, vsh_constants__texscale, VSH_CONSTANTS__TEXSCALE_COUNT));

					csmemset(&pixel_shader, 0, sizeof(pixel_shader));
					RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_ENABLE));
					pixel_shader.definition.PSAlphaOutputs[0] = 0x20c00;
					pixel_shader.definition.PSRGBOutputs[0] = 0x20c00;
					pixel_shader.definition.PSConstant0[0] = flash_pixel_color;
					pixel_shader.definition.PSConstant1[2] = flash_pixel_color;
					pixel_shader.definition.PSConstant1[0] = gradient_max_color;
					pixel_shader.definition.PSConstant1[1] = gradient_max_color;
					pixel_shader.definition.PSConstant0[1] = gradient_min_color;
					pixel_shader.definition.PSConstant0[2] = gradient_min_color;
					pixel_shader.definition.PSTextureModes = 1;
					pixel_shader.definition.PSCombinerCount = 0x11104;
					pixel_shader.definition.PSAlphaInputs[0] = 0x12081208;
					pixel_shader.definition.PSRGBInputs[0] = 0x1120e820;
					pixel_shader.definition.PSAlphaInputs[1] = 0x6c200000;
					pixel_shader.definition.PSAlphaOutputs[1] = 0xc0;
					pixel_shader.definition.PSRGBInputs[1] = 0x3c011c02;
					pixel_shader.definition.PSRGBOutputs[1] = 0xc00;
					pixel_shader.definition.PSAlphaInputs[2] = 0x820b120;
					pixel_shader.definition.PSAlphaOutputs[2] = 0xc00;
					pixel_shader.definition.PSConstant0[3] = background_color;
					pixel_shader.definition.PSAlphaOutputs[3] = 0x4c00;
					pixel_shader.definition.PSRGBOutputs[3] = 0x4c00;
					pixel_shader.definition.PSRGBOutputs[2] = 0xc00;
					pixel_shader.definition.PSRGBInputs[2] = (TEST_FLAG(shader_transparent_meter->meter.flags, 2) ? 0xe2 : 0x2) | 0xc201c00;
					pixel_shader.definition.PSConstant1[3] = meter_tint_color;
					pixel_shader.definition.PSAlphaInputs[3] = 0x12201120;
					pixel_shader.definition.PSRGBInputs[3] = 0xc200120;
					pixel_shader.definition.PSFinalCombinerInputsABCD = 0xc180000;
					pixel_shader.definition.PSFinalCombinerInputsEFG = 0x1c00;

					if (rasterizer_debug_options.debug_meter_shader_enabled && rasterizer_debug_options.pad3!=0)
					{
						csmemset(&pixel_shader, 0, sizeof(pixel_shader));
						RASTERIZER_XBOX_CALL(IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE));
						IDirect3DDevice8_SetRenderState(global_d3d_device, D3DRS_ALPHABLENDENABLE, FALSE);
						pixel_shader.definition.PSTextureModes = 1;
						pixel_shader.definition.PSCombinerCount = 1;
						pixel_shader.definition.PSFinalCombinerInputsABCD = rasterizer_debug_options.pad3>0 ? 0x18 : 0x8;
					}

					rasterizer_set_pixel_shader(&pixel_shader);
					rasterizer_transparent_geometry_group_draw__internal(group, FALSE);
					IDirect3DDevice8_SetTextureStageState(global_d3d_device, 0, D3DTSS_ALPHAKILL, D3DTALPHAKILL_DISABLE);
					break;
				}

				case _shader_type_transparent_plasma:
					rasterizer_plasma_energy_draw(group);
					break;

				default:
					error(_error_silent, "### ERROR unsupported shader type");
					success = FALSE;
					break;
				}
			}

			if (TEST_FLAG(group->geometry_flags, 3) && global_window_parameters.rasterizer_target==_rasterizer_target_render_primary)
			{
				rasterizer_set_frustum_z(0.f, 0.f);
			}
		}
	}

	rasterizer_transparent_geometry_group_count = group->source_object_index;

	if (!success)
	{
		error(_error_silent, "### ERROR rasterizer_transparent_geometry_group_draw failed");
	}

	return;
}

void rasterizer_transparent_geometry_groups_end(
	void)
{
	return;
}

boolean rasterizer_transparent_geometry_initialize_aux_buffer(
	void)
{
	boolean success = TRUE;
	byte *vertices = NULL;

	RASTERIZER_XBOX_CALL(IDirect3DDevice8_CreateVertexBuffer(global_d3d_device, RASTERIZER_TRANSPARENT_GEOMETRY_TEXCOORD_STREAM_SIZE*(2*sizeof(byte)), RASTERIZER_STATIC_BUFFER_USAGE, 0, RASTERIZER_STATIC_BUFFER_POOL, &rasterizer_xbox_transparent_geometry_texcoord_stream));

	RASTERIZER_XBOX_CALL(IDirect3DVertexBuffer8_Lock(rasterizer_xbox_transparent_geometry_texcoord_stream, 0, RASTERIZER_TRANSPARENT_GEOMETRY_TEXCOORD_STREAM_SIZE*(2*sizeof(byte)), (unsigned char**)&vertices, 0));

	if (success && vertices)
	{
		char texcoords[8];
		short quad_index;

		texcoords[0] = 0;
		texcoords[1] = 0;
		texcoords[2] = 0;
		texcoords[3] = -1;
		texcoords[4] = -1;
		texcoords[5] = -1;
		texcoords[6] = -1;
		texcoords[7] = 0;

		for (quad_index = 0; quad_index<RASTERIZER_TRANSPARENT_GEOMETRY_TEXCOORD_STREAM_SIZE/8; quad_index++)
		{
			csmemcpy(vertices, texcoords, sizeof(texcoords));
			vertices += sizeof(texcoords);
		}

		IDirect3DVertexBuffer8_Unlock(rasterizer_xbox_transparent_geometry_texcoord_stream);
	}
	else
	{
		success = FALSE;
		error(2, "### ERROR failed to allocate texcoord stream");
	}

	return success;
}

void rasterizer_transparent_geometry_dispose_aux_buffer(
	void)
{
	if (rasterizer_xbox_transparent_geometry_texcoord_stream)
	{
		IDirect3DVertexBuffer8_Release(rasterizer_xbox_transparent_geometry_texcoord_stream);
		rasterizer_xbox_transparent_geometry_texcoord_stream = NULL;
	}

	return;
}

void rasterizer_transparent_geometry_groups_begin(
	void)
{
	rasterizer_transparent_geometry_group_count = 0;

	return;
}
