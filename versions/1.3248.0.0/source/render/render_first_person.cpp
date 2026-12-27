#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/particle_system.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/lights.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_first_person.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_primitive.h"
#include "render/render_section_visibility.h"
#include "render/render_submit.h"
#include "render/render_visible_geometry.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_first_person.cpp"

/* ---------- globals */

s_lit_first_person_collection c_first_person_model_renderer::m_lit_collections[MAXIMUM_FIRST_PERSON_DYNAMIC_LIGHTS];
short c_first_person_model_renderer::m_visible_section_indices[MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS];
long c_first_person_model_renderer::m_number_of_visible_sections = 0;
long c_first_person_model_renderer::m_num_of_dynamic_lights = 0;

/* ---------- public code */

void c_first_person_model_renderer::begin_scene()
{
	m_num_of_dynamic_lights = 0;
	m_number_of_visible_sections = 0;

	for (long section_index = 0; section_index < MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS; section_index++)
	{
		m_visible_section_indices[section_index] = NONE;
	}

	for (long collection_index = 0; collection_index < MAXIMUM_FIRST_PERSON_DYNAMIC_LIGHTS; collection_index++)
	{
		m_lit_collections[collection_index].light_index = NONE;
		m_lit_collections[collection_index].section_count = 0;
	}

	m_num_of_dynamic_lights = 0;
}

void c_first_person_model_renderer::create_dynamic_light_render_primitives(long collection_index, long render_pass)
{
	e_collection_type collection_type = _visibility_collection_type_light;

	c_render_primitive_list::reset_primitive_list(collection_type);

	if (m_lit_collections[collection_index].section_count > 0)
	{
		long first_section_index = render_section_visibility_get_camera_sections_last_count();

		render_section_visibility_append_lit_sections(m_lit_collections[collection_index].sections, m_lit_collections[collection_index].section_count);

		unsigned long visible_mask = render_pass == _render_pass_all ? NONE :
			(render_pass == _render_pass_second ? FLAG(_render_visible_section_second_pass_bit) : FLAG(_render_visible_section_first_pass_bit));

		for (long index = 0; index < m_lit_collections[collection_index].section_count; index++)
		{
			long section_index = first_section_index + index;
			s_render_visible_section *visible_section = &m_lit_collections[collection_index].sections[index];

			if ((visible_section->flags & visible_mask)
				&& TEST_BIT(visible_section->flags, _render_visible_section_visible_bit)
				&& visible_section->alpha > 0
				&& visible_section->model_group_index == k_render_visible_section_model_group_none)
			{
				byte pixels_div_4 = render_visible_geometry_get_section_screen_pixels_div_4_private(section_index);
				long region_index = visible_section->region_index;
				long shader_effect_index = render_visible_geometry_get_section_effect_private(section_index);
				geometry_section *section = render_visible_geometry_get_geometry_section(section_index, TEST_BIT(visible_section->flags, _render_visible_section_instanced_geometry_bit), false);

				if (section)
				{
					for (long part_index = 0; part_index < section->parts.count; part_index++)
					{
						render_part_info info;

						if (render_visible_geometry_get_geometry_section_part_info(section_index, part_index, region_index, &info)
							&& render_visible_geometry_part_is_visible(section_index, part_index, visible_section->subpart_visible_bitvector))
						{
							long shader_index = info.shader_index;

							if (shader_effect_index != NONE)
							{
								shader_index = shader_effect_index;
							}

							if (shader_index != NONE)
							{
								render_create_section_part_render_primitive(collection_type, section_index, part_index,
									pixels_div_4, &info, shader_index, true, NONE, 0);
							}
						}
					}
				}
			}
		}
	}
}

bool c_first_person_model_renderer::render_transparency()
{
	rasterizer_transparent_geometry_draw();
	rasterizer_transparent_geometry_stop();
	rasterizer_transparent_geometry_clear_marker();

	return true;
}
