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

bool c_first_person_model_renderer::render_transparency()
{
	rasterizer_transparent_geometry_draw();
	rasterizer_transparent_geometry_stop();
	rasterizer_transparent_geometry_clear_marker();

	return true;
}
