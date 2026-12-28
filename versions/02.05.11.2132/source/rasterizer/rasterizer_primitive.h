#ifndef __RASTERIZER_PRIMITIVE_H__
#define __RASTERIZER_PRIMITIVE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "render/render.h"
#include "render/render_layers.h"

/* ---------- constants */

#define RASTERIZER_PRIMITIVE_H "..\\..\\source\\rasterizer\\rasterizer_primitive.h"

/* What the geometry of a primitive list is drawn for; NUMBER_OF_RENDER_SCENE_TYPES of them. */
enum
{
	_render_scene_type_visible = 0,
	_render_scene_type_lit,
	_render_scene_type_shadow_casting
};

/* ---------- types */

struct s_rasterizer_primitive_sort_key
{
	word primitive_index;
	byte pad2;
	byte pass_index;
	word shader_pass_index;
	word field_6;
	word field_8;
	word field_a;
	unsigned long field_c;
};

typedef bool (*rasterizer_primitive_prepare_function)(long shader_index, long scene_type, long global_lighting_model_index, long layer_index, long pass_index, long user_data, s_rasterizer_primitive_sort_key *sort_key);
typedef void (*rasterizer_primitive_rasterize_function)(long shader_index, long scene_type, long global_lighting_model_index, long layer_index, long pass_index, long user_data, s_rasterizer_primitive_sort_key const *sort_key);

class c_rasterizer_primitive_list
{
public:
	static void initialize_for_game();
	static void initialize_for_map();
	static void dispose_from_map();
	static void dispose_from_game();

	bool add_primitive(long shader_index, long global_lighting_model_index, long part_type, rasterizer_primitive_prepare_function prepare, rasterizer_primitive_rasterize_function rasterize, long user_data, long pass_index);
	void render_primitives(long scene_type, long layer_index);

	static c_rasterizer_primitive_list *get_by_scene_type(long scene_type)
	{
		match_assert(RASTERIZER_PRIMITIVE_H, 95, scene_type>= 0 && scene_type<NUMBEROF(g_rasterizer_primitives_by_scene_type));

		return &g_rasterizer_primitives_by_scene_type[scene_type];
	}

	void reset()
	{
		m_primitive_count = 0;
		m_layer_flags = 0;
	}

	bool get_has_layer(long layer_index) const;

private:
	struct s_rasterizer_primitive
	{
		rasterizer_primitive_prepare_function prepare;
		rasterizer_primitive_rasterize_function rasterize;
		long shader_index;
		long user_data;
		unsigned long layer_flags;
		byte pass_index;
		byte global_lighting_model_index;
		word pad;
	};

	long build_rendered_geometry(long scene_type, long layer_index, s_rasterizer_primitive_sort_key *sort_keys, long max_sort_keys);

	static bool sort_order_0(void const *a, void const *b, void const *compare_data);
	static bool sort_order_1(void const *a, void const *b, void const *compare_data);
	static bool sort_order_2(void const *a, void const *b, void const *compare_data);

	static c_rasterizer_primitive_list g_rasterizer_primitives_by_scene_type[NUMBER_OF_RENDER_SCENE_TYPES];

	long m_maximum_primitive_count;
	long m_primitive_count;
	unsigned long m_layer_flags;
	s_rasterizer_primitive *m_primitives;
};

#endif // __RASTERIZER_PRIMITIVE_H__
