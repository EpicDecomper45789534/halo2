/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "rasterizer/rasterizer_profile.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- types (pending shared header updates for may11) */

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

struct s_may11_shader_postprocess_layer
{
	short first_pass_index;
	short pass_count;
};

struct s_may11_shader_postprocess_pass
{
	tag_reference shader_pass;
	long field_10;
};

struct s_may11_shader_postprocess_global_lighting_model
{
	word lighting_model;
	byte pad2[6];
	tag_block layers;
	tag_block passes;
	byte pad20[0x54];
};

struct s_may11_shader_definition
{
	tag_reference shader_template;
	string_id material_name;
	tag_block runtime_properties;
	word runtime_flags;
	word pad22;
	tag_block parameters;
	tag_block postprocess_definition;
	long runtime_profile_taco;
	tag_block lighting_model_indices;
};

struct s_may11_rasterizer_debug_options
{
	bool karma_events_detailed;
	bool sort;
	short sort_force_layer;
	short sort_force_order;
};

static s_may11_rasterizer_debug_options g_temp_debug_options;

class c_rasterizer_primitive_list
{
public:
	static void initialize_for_game();
	static void initialize_for_map();
	static void dispose_from_map();
	static void dispose_from_game();

	bool add_primitive(long shader_index, long global_lighting_model_index, long part_type, rasterizer_primitive_prepare_function prepare, rasterizer_primitive_rasterize_function rasterize, long user_data, long pass_index);
	bool get_has_layer(long layer_index) const;
	void render_primitives(long scene_type, long layer_index);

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

/* ---------- constants */

enum
{
	k_maximum_visible_primitives = 2560,
	k_maximum_lit_primitives = 1024,
	k_maximum_shadow_casting_primitives = 512
};

/* ---------- globals */

c_rasterizer_primitive_list c_rasterizer_primitive_list::g_rasterizer_primitives_by_scene_type[NUMBER_OF_RENDER_SCENE_TYPES];

/* ---------- code */

void c_rasterizer_primitive_list::initialize_for_game()
{
	g_rasterizer_primitives_by_scene_type[0].m_maximum_primitive_count = k_maximum_visible_primitives;
	g_rasterizer_primitives_by_scene_type[0].m_primitive_count = 0;
	g_rasterizer_primitives_by_scene_type[0].m_primitives = (s_rasterizer_primitive *)system_malloc(k_maximum_visible_primitives * sizeof(s_rasterizer_primitive));

	g_rasterizer_primitives_by_scene_type[1].m_maximum_primitive_count = k_maximum_lit_primitives;
	g_rasterizer_primitives_by_scene_type[1].m_primitive_count = 0;
	g_rasterizer_primitives_by_scene_type[1].m_primitives = (s_rasterizer_primitive *)system_malloc(k_maximum_lit_primitives * sizeof(s_rasterizer_primitive));

	g_rasterizer_primitives_by_scene_type[2].m_maximum_primitive_count = k_maximum_shadow_casting_primitives;
	g_rasterizer_primitives_by_scene_type[2].m_primitive_count = 0;
	g_rasterizer_primitives_by_scene_type[2].m_primitives = (s_rasterizer_primitive *)system_malloc(k_maximum_shadow_casting_primitives * sizeof(s_rasterizer_primitive));
}

void c_rasterizer_primitive_list::initialize_for_map()
{
}

void c_rasterizer_primitive_list::dispose_from_map()
{
}

void c_rasterizer_primitive_list::dispose_from_game()
{
	if (g_rasterizer_primitives_by_scene_type[0].m_primitives)
	{
		system_free(g_rasterizer_primitives_by_scene_type[0].m_primitives);
		g_rasterizer_primitives_by_scene_type[0].m_primitives = NULL;
	}

	if (g_rasterizer_primitives_by_scene_type[1].m_primitives)
	{
		system_free(g_rasterizer_primitives_by_scene_type[1].m_primitives);
		g_rasterizer_primitives_by_scene_type[1].m_primitives = NULL;
	}

	if (g_rasterizer_primitives_by_scene_type[2].m_primitives)
	{
		system_free(g_rasterizer_primitives_by_scene_type[2].m_primitives);
		g_rasterizer_primitives_by_scene_type[2].m_primitives = NULL;
	}
}

bool c_rasterizer_primitive_list::add_primitive(long shader_index, long global_lighting_model_index, long part_type, rasterizer_primitive_prepare_function prepare, rasterizer_primitive_rasterize_function rasterize, long user_data, long pass_index)
{
	bool result = false;

	if (m_primitive_count < m_maximum_primitive_count)
	{
		s_may11_shader_definition const *shader = (s_may11_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, shader_index);
		s_may11_shader_postprocess_global_lighting_model const *light_model = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, global_lighting_model_index, s_may11_shader_postprocess_global_lighting_model const);
		s_rasterizer_primitive *primitive = &m_primitives[m_primitive_count++];
		long layer_index;

		primitive->prepare = prepare;
		primitive->rasterize = rasterize;
		primitive->shader_index = shader_index;
		primitive->user_data = user_data;
		primitive->pass_index = (byte)pass_index;
		primitive->global_lighting_model_index = (byte)global_lighting_model_index;
		primitive->layer_flags = 0;

		for (layer_index = 0; layer_index < k_number_of_render_layers; layer_index++)
		{
			s_may11_shader_postprocess_layer const *layer = TAG_BLOCK_GET_ELEMENT(&light_model->layers, layer_index, s_may11_shader_postprocess_layer const);
			bool has_pass = primitive->pass_index < layer->pass_count;
			bool valid_part = (part_type == NONE) || TEST_FLAG(g_valid_part_types_from_render_layer[layer_index], part_type);

			SET_FLAG(primitive->layer_flags, layer_index, has_pass && valid_part);
		}

		m_layer_flags |= primitive->layer_flags;
		result = true;
	}

	return result;
}

bool c_rasterizer_primitive_list::get_has_layer(long layer_index) const
{
	return !TEST_FLAG(m_layer_flags, layer_index);
}

bool c_rasterizer_primitive_list::sort_order_2(void const *a, void const *b, void const *compare_data)
{
	s_rasterizer_primitive_sort_key const *key_a = (s_rasterizer_primitive_sort_key const *)a;
	s_rasterizer_primitive_sort_key const *key_b = (s_rasterizer_primitive_sort_key const *)b;

	if (key_a->pass_index > key_b->pass_index)
	{
		return true;
	}
	if (key_a->pass_index >= key_b->pass_index)
	{
		if (key_a->shader_pass_index > key_b->shader_pass_index)
		{
			return true;
		}
		if (key_a->shader_pass_index >= key_b->shader_pass_index)
		{
			if (key_a->field_8 > key_b->field_8)
			{
				return true;
			}
			if (key_a->field_8 >= key_b->field_8)
			{
				if (key_a->field_6 > key_b->field_6)
				{
					return true;
				}
				if (key_a->field_6 >= key_b->field_6)
				{
					if (key_a->field_a > key_b->field_a)
					{
						return true;
					}
					if (key_a->field_a >= key_b->field_a)
					{
						if (key_a->field_c > key_b->field_c)
						{
							return true;
						}
						if (key_a->field_c >= key_b->field_c)
						{
							if (key_a->primitive_index > key_b->primitive_index)
							{
								return true;
							}
						}
					}
				}
			}
		}
	}

	return false;
}

bool c_rasterizer_primitive_list::sort_order_0(void const *a, void const *b, void const *compare_data)
{
	s_rasterizer_primitive_sort_key const *key_a = (s_rasterizer_primitive_sort_key const *)a;
	s_rasterizer_primitive_sort_key const *key_b = (s_rasterizer_primitive_sort_key const *)b;

	if (key_a->pass_index > key_b->pass_index)
	{
		return true;
	}
	if (key_a->pass_index >= key_b->pass_index)
	{
		if (key_a->shader_pass_index > key_b->shader_pass_index)
		{
			return true;
		}
		if (key_a->shader_pass_index >= key_b->shader_pass_index)
		{
			if (key_a->field_8 > key_b->field_8)
			{
				return true;
			}
			if (key_a->field_8 >= key_b->field_8)
			{
				if (key_a->field_c > key_b->field_c)
				{
					return true;
				}
				if (key_a->field_c >= key_b->field_c)
				{
					if (key_a->field_a > key_b->field_a)
					{
						return true;
					}
					if (key_a->field_a >= key_b->field_a)
					{
						if (key_a->field_6 > key_b->field_6)
						{
							return true;
						}
						if (key_a->field_6 >= key_b->field_6)
						{
							if (key_a->primitive_index > key_b->primitive_index)
							{
								return true;
							}
						}
					}
				}
			}
		}
	}

	return false;
}

bool c_rasterizer_primitive_list::sort_order_1(void const *a, void const *b, void const *compare_data)
{
	s_rasterizer_primitive_sort_key const *key_a = (s_rasterizer_primitive_sort_key const *)a;
	s_rasterizer_primitive_sort_key const *key_b = (s_rasterizer_primitive_sort_key const *)b;

	if (key_a->pass_index > key_b->pass_index)
	{
		return true;
	}
	if (key_a->pass_index >= key_b->pass_index)
	{
		if (key_a->shader_pass_index > key_b->shader_pass_index)
		{
			return true;
		}
		if (key_a->shader_pass_index >= key_b->shader_pass_index)
		{
			if (key_a->field_8 > key_b->field_8)
			{
				return true;
			}
			if (key_a->field_8 >= key_b->field_8)
			{
				if (key_a->field_a > key_b->field_a)
				{
					return true;
				}
				if (key_a->field_a >= key_b->field_a)
				{
					if (key_a->field_c > key_b->field_c)
					{
						return true;
					}
					if (key_a->field_c >= key_b->field_c)
					{
						if (key_a->field_6 > key_b->field_6)
						{
							return true;
						}
						if (key_a->field_6 >= key_b->field_6)
						{
							if (key_a->primitive_index > key_b->primitive_index)
							{
								return true;
							}
						}
					}
				}
			}
		}
	}

	return false;
}

long c_rasterizer_primitive_list::build_rendered_geometry(long scene_type, long layer_index, s_rasterizer_primitive_sort_key *sort_keys, long max_sort_keys)
{
	long count = 0;

	{
		static profile_section profile_section_build = { "rasterizer_primitive_build_rendered_geometry", NONE, true };
		profile_enter(profile_section_build);

		for (long primitive_index = 0; primitive_index < m_primitive_count; primitive_index++)
		{
			s_rasterizer_primitive const *primitive = &m_primitives[primitive_index];

			if (TEST_FLAG(primitive->layer_flags, layer_index))
			{
				s_rasterizer_primitive_sort_key *entry = &sort_keys[count++];
				entry->primitive_index = (word)primitive_index;

				if (!primitive->prepare(
					primitive->shader_index,
					scene_type,
					primitive->global_lighting_model_index,
					layer_index,
					primitive->pass_index,
					primitive->user_data,
					entry))
				{
					count--;
				}
			}
		}

		profile_exit(profile_section_build);
	}

	if (g_temp_debug_options.sort)
	{
		sort_elements_compare_function compare_function;

		switch (layer_index)
		{
		case _render_layer_bumpaccum:
		case _render_layer_texaccum:
		case _render_layer_lightmap_shadow:
		case _render_layer_stencil_shadow:
			compare_function = sort_order_0;
			break;
		case _render_layer_lightmap_indirect:
			compare_function = sort_order_1;
			break;
		case _render_layer_self_illumination:
		case _render_layer_environment_map:
		case _render_layer_lightaccum_utility:
		case _render_layer_lightaccum:
		case _render_layer_lightaccum_diffuse:
		case _render_layer_lightaccum_specular:
		case _render_layer_transparent:
			compare_function = sort_order_2;
			break;
		default:
			compare_function = sort_order_2;
			break;
		}

		if (g_temp_debug_options.sort_force_layer == layer_index)
		{
			switch (g_temp_debug_options.sort_force_order)
			{
			case 0:
				compare_function = sort_order_0;
				break;
			case 1:
				compare_function = sort_order_1;
				break;
			default:
				compare_function = sort_order_2;
				break;
			}
		}

		{
			static profile_section profile_section_sort = { "rasterizer_primitive_sort_rendered_geometry", NONE, true };
			profile_enter(profile_section_sort);
			qsort_elements(sort_keys, count, sizeof(s_rasterizer_primitive_sort_key), compare_function, NULL);
			profile_exit(profile_section_sort);
		}
	}

	return count;
}

void c_rasterizer_primitive_list::render_primitives(long scene_type, long layer_index)
{
	s_rasterizer_primitive_sort_key sort_keys[k_maximum_visible_primitives];
	long count = build_rendered_geometry(scene_type, layer_index, sort_keys, k_maximum_visible_primitives);

	for (long i = 0; i < count; i++)
	{
		s_rasterizer_primitive const *primitive = &m_primitives[sort_keys[i].primitive_index];

		if (g_temp_debug_options.karma_events_detailed)
		{
			s_may11_shader_definition const *shader = (s_may11_shader_definition const *)tag_get(SHADER_DEFINITION_TAG, primitive->shader_index);
			s_may11_shader_postprocess_global_lighting_model const *light_model = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, primitive->global_lighting_model_index, s_may11_shader_postprocess_global_lighting_model const);
			s_may11_shader_postprocess_layer const *layer = TAG_BLOCK_GET_ELEMENT(&light_model->layers, layer_index, s_may11_shader_postprocess_layer const);
			s_may11_shader_postprocess_pass const *pass = TAG_BLOCK_GET_ELEMENT(&light_model->passes, layer->first_pass_index + primitive->pass_index, s_may11_shader_postprocess_pass const);
			char buffer[1024];

			csnzprintf(
				buffer,
				sizeof(buffer),
				"%s %s",
				tag_name_strip_path(tag_get_name(pass->shader_pass.index)),
				tag_name_strip_path(tag_get_name(primitive->shader_index)));
			rasterizer_profile_insert_section_begin(buffer, global_real_argb_grey);
		}

		primitive->rasterize(
			primitive->shader_index,
			scene_type,
			primitive->global_lighting_model_index,
			layer_index,
			primitive->pass_index,
			primitive->user_data,
			&sort_keys[i]);

		if (g_temp_debug_options.karma_events_detailed)
		{
			rasterizer_profile_insert_section_end();
		}
	}
}
