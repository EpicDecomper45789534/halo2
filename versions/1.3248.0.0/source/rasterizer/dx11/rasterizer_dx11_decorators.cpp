#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "decorators/decorator_definitions.h"
#include "decorators/decorators.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/xbox/rasterizer_xbox_decorators.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_visible_section.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"
#include "tag_files/tag_groups.h"
#include "rasterizer_dx11_constants.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\dx11\\rasterizer_dx11_decorators.cpp"

enum
{
	VSH_CONSTANTS__DECORATOR_FADE_START_INDEX = 53,
	VSH_CONSTANTS__DECORATOR_FADE_COUNT = 1,
	VSH_CONSTANTS__DECORATOR_INSTANCE_START_INDEX = 203,
	VSH_CONSTANTS__DECORATOR_INSTANCE_COUNT = 5
};

/* ---------- private code */

/* its name is ours */
static DWORD real_as_dword(real value)
{
	return *(DWORD *)&value;
}

/* ---------- public code */

bool rasterizer_decorator_model_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	bool renderable;
	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;
	geometry->implementation_index = 0;

	renderable = geometry->implementation_index != (byte)NONE;
	renderable = renderable && layer_index != _render_layer_texaccum;

	if (renderable)
	{
		c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();

		match_assert(THIS_FILE, 40, &placement_definition);

		s_decorator_group const &decorator_group = placement_definition.get_decorator_group(decorator_user_data.group_index);

		match_assert(THIS_FILE, 42, &decorator_group);

		scenario *scenario = global_scenario_get();
		tag_reference const *decorator_palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, decorator_group.decorator_set_index, tag_reference);

		match_assert(THIS_FILE, 45, decorator_palette_entry);

		c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(decorator_palette_entry->index);

		match_assert(THIS_FILE, 47, decorator_set);

		c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(decorator_group.m_decorator_cache_block_index);

		if (decorator_set->loaded_in_cache() && cache_block.loaded_in_cache())
		{
			geometry->geometry_type = _rendered_geometry_type_rigid;
			geometry->primary_sort_key = NONE;
			geometry->secondary_sort_key = user_data;
			geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);
			geometry->vertex_shader_class = _vertex_shader_class_rigid;
			geometry->extern_info = NULL;
			renderable = rasterizer_vertex_shader_classification_exists(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
		}
		else
		{
			renderable = false;
		}
	}

	return renderable;
}

bool rasterizer_decorator_decal_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);

	if (cache_block.loaded_in_cache() && group.vertex_count > 0)
	{
		geometry->implementation_index = 0;
		geometry->geometry_type = _rendered_geometry_type_decorator;
		geometry->primary_sort_key = NONE;
		geometry->secondary_sort_key = user_data;
		geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);
		geometry->vertex_shader_class = _vertex_shader_class_worldspace;
		geometry->extern_info = NULL;

		return rasterizer_vertex_shader_classification_exists(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
	}
	else
	{
		return false;
	}
}

bool rasterizer_decorator_sprite_build(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry *geometry)
{
	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);

	match_assert(THIS_FILE, 134, decorator_set);

	c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);

	if (cache_block.loaded_in_cache() && group.vertex_count > 0)
	{
		geometry->implementation_index = 0;
		geometry->geometry_type = _rendered_geometry_type_decorator;
		geometry->primary_sort_key = NONE;
		geometry->secondary_sort_key = user_data;
		geometry->pass_implementation = shader_get_pass_implementation(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index);

		switch (decorator_class.get_type())
		{
		case _decorator_type_screen_facing_quad:
			geometry->vertex_shader_class = _vertex_shader_class_particle;
			break;
		case _decorator_type_axis_rotating_quad:
			geometry->vertex_shader_class = _vertex_shader_class_particle_axis_aligned;
			break;
		case _decorator_type_cross_quad:
			geometry->vertex_shader_class = _vertex_shader_class_worldspace;
			break;
		default:
			match_unreachable(THIS_FILE, 160);
		}

		geometry->extern_info = NULL;

		return rasterizer_vertex_shader_classification_exists(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
	}
	else
	{
		return false;
	}
}

void rasterizer_decorator_decal_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3]=
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3]=
	{
		k_decorator_block_size * k_decorator_block_size / 4.0f,
		k_decorator_block_size * k_decorator_block_size / 2.0f,
		k_decorator_block_size * k_decorator_block_size
	};

	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);
	scenario *scenario = global_scenario_get();
	tag_reference const *reference = TAG_BLOCK_GET_ELEMENT(&scenario->decorator_palette, group.decorator_set_index, tag_reference);
	c_decorator_set_definition const *decorator_set = c_decorator_set_definition::get(reference->index);
	c_decorator_class_definition const &decorator_class = decorator_set->get_class(group.class_index);

	if (cache_block.loaded_in_cache())
	{
		rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_decal_vertex_buffer();

		if (vertex_buffer->get_hardware_format() != NULL)
		{
			real_vector4d decorator_scale;

			decorator_scale.i = c_decorator_permutation_definition::get_world_fade_multiplier(decorator_user_data.fade_distance);
			decorator_scale.j = c_decorator_permutation_definition::get_world_fade_offset(decorator_user_data.fade_distance);
			decorator_scale.k = 0.0f;
			decorator_scale.l = 1.0f;

			rasterizer_shader_signal_new_extern_info(NULL);
			g_vertex_shader_constants.set(VSH_CONSTANTS__DECORATOR_FADE_START_INDEX, &decorator_scale, VSH_CONSTANTS__DECORATOR_FADE_COUNT);
			rasterizer_submit_geometry_decompression(0, NULL);
			rasterizer_submit_geometry_vertex_shader(geometry->pass_implementation->vertex_shader_index, _geometry_classification_world, 0);
			rasterizer_submit_vertex_buffer(vertex_buffer);
			rasterizer_submit_stream_and_declaration_flush();
			rasterizer_shader_submit(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index, 10000.0f);

			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, real_as_dword(rasterizer_debug_options.decal_depth_bias));
			rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, real_as_dword(rasterizer_debug_options.decal_depth_bias_slope_scale));
			if (decorator_class.get_type() == _decorator_type_floating_decal)
			{
				if (cache_block.get_decal_index_buffer() == 0 || cache_block.get_decal_index_buffer() == NONE)
				{
					cache_block.create_decal_index_buffer();
				}

				rasterizer_submit_indices(D3DPT_TRIANGLELIST, cache_block.get_decal_index_buffer(), group.first_index_index, group.index_count, 0, group.vertex_count - 1, NONE);
			}
			else if (decorator_class.get_type() == _decorator_type_projected_decal)
			{
				rasterizer_submit_primitive(D3DPT_TRIANGLELIST, group.first_vertex_index, group.vertex_count);
			}
			rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
			rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);
		}
	}
}

void rasterizer_decorator_screen_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	static real block_areas[3]=
	{
		k_decorator_block_size * k_decorator_block_size,
		k_decorator_block_size * k_decorator_block_size * 2.0f,
		8.0f * k_decorator_block_size * k_decorator_block_size
	};
	static real block_area_fractions[3]=
	{
		k_decorator_block_size * k_decorator_block_size / 4.0f,
		k_decorator_block_size * k_decorator_block_size / 2.0f,
		k_decorator_block_size * k_decorator_block_size
	};

	s_decorator_render_data decorator_user_data;

	decorator_user_data.value = user_data;

	c_decorator_placement_definition const &placement_definition = c_decorator_placement_definition::get();
	s_decorator_group const &group = placement_definition.get_decorator_group(decorator_user_data.group_index);
	c_decorator_cache_block const &cache_block = placement_definition.get_decorator_cache_block(group.m_decorator_cache_block_index);

	if (cache_block.loaded_in_cache())
	{
		rasterizer_vertex_buffer const *vertex_buffer = cache_block.get_sprite_vertex_buffer();

		if (vertex_buffer->get_hardware_format() != NULL)
		{
			real_vector4d decorator_scale;

			rasterizer_shader_signal_new_extern_info(NULL);
			rasterizer_submit_geometry_decompression(0, NULL);

			decorator_scale.i = c_decorator_permutation_definition::get_world_fade_multiplier(decorator_user_data.fade_distance);
			decorator_scale.j = c_decorator_permutation_definition::get_world_fade_offset(decorator_user_data.fade_distance);
			decorator_scale.k = 0.0f;
			decorator_scale.l = 1.0f;
			g_vertex_shader_constants.set(VSH_CONSTANTS__DECORATOR_FADE_START_INDEX, &decorator_scale, VSH_CONSTANTS__DECORATOR_FADE_COUNT);

			rasterizer_submit_vertex_shader(geometry->pass_implementation->vertex_shader_index, geometry->vertex_shader_class);
			rasterizer_submit_vertex_buffer(vertex_buffer);
			rasterizer_shader_submit(shader_index, level_of_detail, layer_index, pass_index, geometry->implementation_index, 10000.0f);
			rasterizer_submit_stream_and_declaration_flush();

			if (cache_block.get_sprite_index_buffer() == 0 || cache_block.get_sprite_index_buffer() == NONE)
			{
				cache_block.create_sprite_index_buffer();
			}

			rasterizer_submit_indices(D3DPT_TRIANGLELIST, cache_block.get_sprite_index_buffer(), group.first_index_index, group.index_count, 0, group.vertex_count - 1, NONE);
		}
	}
}

void rasterizer_decorator_axis_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	rasterizer_decorator_screen_sprite_render(shader_index, primitive_list_index, level_of_detail, layer_index, pass_index, user_data, geometry);
}

void rasterizer_decorator_cross_sprite_render(long shader_index, short primitive_list_index, long level_of_detail, long layer_index, long pass_index, long user_data, s_rendered_geometry const *geometry)
{
	rasterizer_decorator_screen_sprite_render(shader_index, primitive_list_index, level_of_detail, layer_index, pass_index, user_data, geometry);
}
