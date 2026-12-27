#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "effects/effect_definitions.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_definitions.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_particles.h"
#ifdef _XBOX
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#endif
#include "render/render.h"
#include "render/render_submit.h"
#include "render/shader_extern_info.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_postprocess_definitions.h"

/* ---------- constants */

/* How one particle shows its sprite. */
enum
{
	_particle_flip_u_bit = 0,
	_particle_flip_v_bit
};

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_definitions.cpp"

/* ---------- types */

class c_particle_state
{
public:
	enum
	{
		k_count = 17,
		k_all_states = 0x1ffff,
		k_particle_states = 0xf80f,
		k_system_states = 0x670,
		k_location_states = 0x13080,
	};
};

class c_particle_state_list
{
public:
	c_particle_state_list(void)
	{
		m_updated_states = 0;
		m_particle_system = NULL;
		m_particle_location = NULL;
		m_particle = NULL;
	}

	void set_particle_system(c_particle_system const *system)
	{
		if (system != m_particle_system)
		{
			m_updated_states &= ~c_particle_state::k_system_states;
			m_particle_system = system;
		}
	}

	void set_particle_location(c_particle_location const *location)
	{
		if (location != m_particle_location)
		{
			m_updated_states &= ~c_particle_state::k_location_states;
			m_particle_location = location;
		}
	}

	void update_states(unsigned long states);

private:
	real m_state_values[c_particle_state::k_count];
	unsigned long m_updated_states;
	c_particle_system const *m_particle_system;
	c_particle_location const *m_particle_location;
	c_particle const *m_particle;
};

struct s_particle_render_context
{
	c_particle_definition const *definition;
	bitmap_group const *bitmap_group;
	bitmap_group_sequence const *bitmap_sequence;
	real aspect_ratio;
};

/* ---------- globals */

extern long g_vertex_shader_platform;

#ifdef _XBOX
static shader_extern_info g_particle_extern_info;
#endif

/* ---------- public code */

long c_particle_sprite_definition_interface::get_collision_effect_type(void) const
{
	return m_definition->m_collision_effect.group_tag;
}

long c_particle_sprite_definition_interface::get_collision_effect(void) const
{
	return m_definition->m_collision_effect.index;
}

long c_particle_sprite_definition_interface::get_death_effect_type(void) const
{
	return m_definition->m_death_effect.group_tag;
}

long c_particle_sprite_definition_interface::get_death_effect(void) const
{
	return m_definition->m_death_effect.index;
}

long c_particle_sprite_definition_interface::get_birth_effect_type(void) const
{
	return NONE;
}

long c_particle_sprite_definition_interface::get_birth_effect(void) const
{
	return NONE;
}

long c_particle_sprite_definition_interface::get_attached_system_count(void) const
{
	return m_definition->m_attached_particle_systems.count;
}

c_particle_system_definition const *c_particle_sprite_definition_interface::get_attached_system_definition(
	long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_definition->m_attached_particle_systems, index, c_particle_system_definition const);
}

long c_particle_sprite_definition_interface::get_effect_location_count(void) const
{
	return m_definition->m_locations.count;
}

effect_location_definition const *c_particle_sprite_definition_interface::get_effect_locations(void) const
{
	return (effect_location_definition const *)tag_block_get_address(&m_definition->m_locations);
}

s_shader_postprocess_definition_new const *c_particle_sprite_definition_interface::get_postprocess_definition(void) const
{
	return m_definition->get_postprocess_definition();
}

void c_particle_sprite_definition_interface::render(
	c_particle_system const *system,
	c_particle_location const *location,
	long layer_index,
	long pass_index) const
{
	m_definition->render_particles(system, location, m_tag_index, layer_index, pass_index);
}

bool c_particle_sprite_definition_interface::get_has_sweetener(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_has_sweetener_bit);
}

bool c_particle_sprite_definition_interface::get_particle_dies_at_rest(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_at_rest_bit);
}

bool c_particle_sprite_definition_interface::get_particle_dies_on_structure_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_structure_collision_bit);
}

bool c_particle_sprite_definition_interface::get_particle_dies_on_media_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_media_collision_bit);
}

bool c_particle_sprite_definition_interface::get_particle_dies_on_air_collision(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_dies_on_air_collision_bit);
}

bool c_particle_sprite_definition_interface::get_particle_lightmap_lit(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_lightmap_lit_bit);
}

bool c_particle_sprite_definition_interface::get_particle_tint_from_diffuse_texture(void) const
{
	return TEST_BIT(m_definition->m_flags, _particle_tint_from_diffuse_texture_bit);
}

real c_particle_sprite_definition_interface::get_max_particle_radius(void) const
{
	c_function_definition const &definition = m_definition->m_scale.get_function();
	real range_min = definition.get_clamp_range_min();
	real range_max = definition.get_clamp_range_max();

	return MAX(range_min, range_max);
}

void c_particle_sprite_definition_interface::set_tag_index(
	long tag_index)
{
	c_particle_definition_interface::set_tag_index(tag_index);
	m_definition = c_particle_definition::get(tag_index);
}

void c_particle_definition::render_particles(
	c_particle_system const *system,
	c_particle_location const *location,
	long shader_index,
	long layer_index,
	long pass_index) const
{
	if (!render_particles_enabled)
	{
		return;
	}

	bool valid = true;

	if (m_postprocess_definition.count > 0)
	{
		if (rasterizer_particle_group_begin(m_billboard_type, 0, shader_index, layer_index, pass_index, global_identity4x3))
		{
			s_particle_render_context callback_data;
			c_particle_state_list particle_states;
			s_shader_postprocess_definition_new const *postprocess_definition = get_postprocess_definition();
			long bitmap_group_index = NONE;

			render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_count);
			render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_primitives);
			render_submit_profile_increment(_render_submit_profile_type_visible, _render_submit_geometry_type_particles, _render_submit_attribute_calls);

			callback_data.definition = this;
			callback_data.aspect_ratio = 1.0f;
			callback_data.bitmap_group = NULL;
			callback_data.bitmap_sequence = NULL;

			bitmap_group_index = postprocess_definition->get_bitmap_property(_shader_bitmap_property_diffuse_map)->bitmap_index;

			if (bitmap_group_index != NONE)
			{
				bitmap_group_index = postprocess_definition->get_bitmap(bitmap_group_index)->bitmap_group_index;

				if (bitmap_group_index != NONE)
				{
					callback_data.bitmap_group = bitmap_group_get(bitmap_group_index);

					if (callback_data.bitmap_group->sequences.count > 0)
					{
						callback_data.bitmap_sequence = TAG_BLOCK_GET_ELEMENT(&callback_data.bitmap_group->sequences, callback_data.definition->m_first_sequence_index % callback_data.bitmap_group->sequences.count, bitmap_group_sequence);
					}

					if (callback_data.bitmap_group->bitmaps.count > 0)
					{
						bitmap_data const *bitmap = TAG_BLOCK_GET_ELEMENT(&callback_data.bitmap_group->bitmaps, 0, bitmap_data);

						if (bitmap->width != bitmap->height)
						{
							callback_data.aspect_ratio = (real)bitmap->width / (real)bitmap->height;
						}
					}
					else
					{
						valid = false;
					}
				}
			}

			if (valid)
			{
				particle_states.set_particle_system(system);
				particle_states.set_particle_location(location);
				particle_states.update_states(m_used_particle_states & (c_particle_state::k_all_states & ~c_particle_state::k_particle_states));
				::render_particles(system, location, &particle_states, render_callback, &callback_data);
			}

			rasterizer_particle_group_end();
		}
	}
}

tag_block *c_particle_definition::get_shader_parameters(void)
{
	return &m_shader_parameters;
}

tag_block const *c_particle_definition::get_shader_parameters(void) const
{
	return &m_shader_parameters;
}

s_shader_postprocess_definition_new const *c_particle_definition::get_postprocess_definition(void) const
{
	return TAG_BLOCK_GET_ELEMENT(&m_postprocess_definition, g_vertex_shader_platform, s_shader_postprocess_definition_new const);
}
