#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "render/render_layers.h"
#include "render/render_primitive.h"
#include "render/render_submit.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_primitive.cpp"

/* ---------- globals */

c_render_primitive_list c_render_primitive_list::g_render_primitives_by_primitive_list_type[k_primitive_list_types_count];

static profile_section profile_section_sort_rendered_geometry = { "render_primitive_sort_rendered_geometry", NONE, true };
static profile_section profile_section_build_rendered_geometry = { "render_primitive_build_rendered_geometry", NONE, true };

/* ---------- public code */

void c_render_primitive_list::initialize_for_game()
{
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_visible].initialize(k_maximum_visible_primitives);
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_lit].initialize(k_maximum_lit_primitives);
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_shadow_casting].initialize(k_maximum_shadow_casting_primitives);
}

void c_render_primitive_list::dispose_from_game()
{
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_visible].dispose();
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_lit].dispose();
	g_render_primitives_by_primitive_list_type[_render_primitive_list_type_shadow_casting].dispose();
}

void c_render_primitive_list::initialize(short max_primitive_count)
{
	match_assert(THIS_FILE, 68, max_primitive_count>0);

	m_max_primitive_count = max_primitive_count;
	m_primitive_count = 0;
	m_primitives = (s_render_primitive *)debug_malloc(m_max_primitive_count * sizeof(s_render_primitive), 0, THIS_FILE, 72, NULL, NULL, NULL);
	match_malloc_assert(THIS_FILE, 73, m_primitives);
}

void c_render_primitive_list::dispose()
{
	if (m_primitives)
	{
		debug_free(m_primitives, THIS_FILE, 80);
		m_primitives = NULL;
	}
}

bool c_render_primitive_list::layer_is_empty(long layer_index) const
{
	match_assert(THIS_FILE, 134, layer_index>=0 && layer_index<k_number_of_render_layers);

	return (FLAG(layer_index) & m_layer_mask) == 0;
}

bool c_render_primitive_list::sort_rendered_geometry_by_shader(void const *a, void const *b, void const *compare_data)
{
	s_rendered_geometry const *geometry_a = (s_rendered_geometry const *)a;
	s_rendered_geometry const *geometry_b = (s_rendered_geometry const *)b;

	if (geometry_a->pass_implementation > geometry_b->pass_implementation)
	{
		return true;
	}
	else if (geometry_a->pass_implementation < geometry_b->pass_implementation)
	{
		return false;
	}

	if (geometry_a->shader_absolute_index > geometry_b->shader_absolute_index)
	{
		return true;
	}
	else if (geometry_a->shader_absolute_index < geometry_b->shader_absolute_index)
	{
		return false;
	}

	if (geometry_a->geometry_type > geometry_b->geometry_type)
	{
		return true;
	}
	else if (geometry_a->geometry_type < geometry_b->geometry_type)
	{
		return false;
	}

	if (geometry_a->vertex_shader_class > geometry_b->vertex_shader_class)
	{
		return true;
	}
	else if (geometry_a->vertex_shader_class < geometry_b->vertex_shader_class)
	{
		return false;
	}

	return false;
}

bool c_render_primitive_list::sort_rendered_geometry_prt(void const *a, void const *b, void const *compare_data)
{
	s_rendered_geometry const *geometry_a = (s_rendered_geometry const *)a;
	s_rendered_geometry const *geometry_b = (s_rendered_geometry const *)b;

	if (geometry_a->geometry_type > geometry_b->geometry_type)
	{
		return true;
	}
	else if (geometry_a->geometry_type < geometry_b->geometry_type)
	{
		return false;
	}

	if (geometry_a->primary_sort_key > geometry_b->primary_sort_key)
	{
		return true;
	}
	else if (geometry_a->primary_sort_key < geometry_b->primary_sort_key)
	{
		return false;
	}

	if (geometry_a->pass_implementation > geometry_b->pass_implementation)
	{
		return true;
	}
	else if (geometry_a->pass_implementation < geometry_b->pass_implementation)
	{
		return false;
	}

	if (geometry_a->shader_absolute_index > geometry_b->shader_absolute_index)
	{
		return true;
	}
	else if (geometry_a->shader_absolute_index < geometry_b->shader_absolute_index)
	{
		return false;
	}

	if (geometry_a->secondary_sort_key > geometry_b->secondary_sort_key)
	{
		return true;
	}
	else if (geometry_a->secondary_sort_key < geometry_b->secondary_sort_key)
	{
		return false;
	}

	if (geometry_a->render_primitive_index > geometry_b->render_primitive_index)
	{
		return true;
	}
	else if (geometry_a->render_primitive_index < geometry_b->render_primitive_index)
	{
		return false;
	}

	return false;
}
