/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "shaders/shader_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_dynavobgeom.c"

enum
{
	VSDE_VERTEX = 0,
	VSDE_TEXCOORD = 4,
	VSDE_COLOR = 9
};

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
			group->model_base_map_scale.i = 1.0f;
			group->model_base_map_scale.j = 1.0f;
			group->prev_group_presorted_index = NONE;
			group->next_group_presorted_index = NONE;
			group->active_camouflage_transparent_source_object_index = 0;
			group->cortana_hack = FALSE;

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

void _rasterizer_dynamic_screen_geometry_draw(struct rasterizer_dynamic_screen_geometry_parameters const *parameters, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count)
{
	match_vassert(THIS_FILE, 255, FALSE, "_rasterizer_dynamic_screen_geometry_draw not supported no mo'");
}

void _rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(struct rasterizer_dynamic_screen_geometry_parameters *base, struct rasterizer_dynamic_screen_geometry_parameters const *multitex_params)
{
	match_assert(THIS_FILE, 220, base);
	match_assert(THIS_FILE, 221, multitex_params);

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
