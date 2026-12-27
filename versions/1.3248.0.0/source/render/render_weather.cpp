#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "game/players.h"
#include "math/random_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_fullscreen_passes.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_cameras.h"
#include "render/render_weather.h"
#include "render/weather_system_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

#ifdef TAG_BUILD
#include <new>
#endif

/* ---------- constants */

enum
{
	k_maximum_visible_weather_systems = 16,
	MAXIMUM_WEATHER_POLYHEDRA_PER_STRUCTURE = 32
};

/* What the callback of the background plates is asked for. */
enum
{
	_background_plate_position_register = 0,
	_background_plate_screen_texcoord_register,
	_background_plate_depth_blend_register,
	_background_plate_first_texcoord_register,
	_background_plate_color_register = _background_plate_first_texcoord_register + k_background_plate_count
};

enum
{
	_weather_pixel_shader_particles = 0,
	_weather_pixel_shader_rain,
	_weather_pixel_shader_background_plates,
	k_weather_pixel_shader_count
};

#define k_maximum_weather_distance 32767.0f

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_weather.cpp"

/* ---------- types */

struct s_weather_particle_vertex
{
	real_vector4d position;
	pixel32 color;
};

/* ---------- prototypes */

static unsigned long FtoDW(real value);

/* ---------- globals */

bool c_weather_renderer::m_render_weather_enable = true;
real c_weather_renderer::m_elapsed_time_last_frame;
real c_weather_renderer::m_timer;

real c_weather_scripting::m_current_intensity = 1.0f;
real c_weather_scripting::m_target_intensity = 1.0f;
weather_state c_weather_scripting::m_current_state;
weather_scripting_action c_weather_scripting::m_current_action;
real c_weather_scripting::m_intensity_incr;
weather_persistant_data *c_weather_scripting::m_save_game_data;

/* Particles closer to the camera than 0.2 world units fade out. */
static real const k_particle_fade_distance_squared = 0.2f * 0.2f;

/* The compiled shaders are no source; the order is that of the enumeration above. */
extern DWORD const *const weather_pixel_shader_functions[k_weather_pixel_shader_count];

static IDirect3DPixelShader9 *weather_pixel_shaders[k_weather_pixel_shader_count];

static profile_section weather_particle_system_update = { "weather_particle_system_update", NONE, true };

/* ---------- code */

void c_weather_renderer::initialize()
{
	structure_bsp *bsp = global_structure_bsp_get();

	for (long weather_palette_index = 0; weather_palette_index < bsp->weather_palette.count; weather_palette_index++)
	{
		structure_weather_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&bsp->weather_palette, weather_palette_index, structure_weather_palette_entry);

		if (entry->weather_system.index != NONE)
		{
			c_weather_system *weather_system = weather_system_definition_get(entry->weather_system.index);
			match_assert(THIS_FILE, 106, weather_system);

			weather_system->reset();
		}
	}

	c_weather_scripting::initialize();
	m_timer = 0.0f;
}

void c_animated_background_plate::reset()
{
	for (long i = 0; i < k_background_plate_maximum_windows; i++)
	{
		csmemset(m_window_states[i].plate_centers, 0, sizeof(m_window_states[i].plate_centers));
		/* the size is that of the centers, so this clears what follows as well */
		csmemset(m_window_states[i].opacities, 0, sizeof(m_window_states[i].plate_centers));
		csmemset(m_window_states[i].plate_positions, 0, sizeof(m_window_states[i].plate_positions));
		csmemset(&m_window_states[i].camera_position, 0, sizeof(m_window_states[i].camera_position));
		m_window_states[i].opacity_scale = 1.0f;
		m_window_states[i].intensity = 1.0f;
		m_window_states[i].forward_position = 0.0f;
		m_window_states[i].maximum_speeds[0] = magnitude3d(&m_move_speeds[0]);
		m_window_states[i].maximum_speeds[1] = magnitude3d(&m_move_speeds[1]);
		m_window_states[i].maximum_speeds[2] = magnitude3d(&m_move_speeds[2]);
		m_window_states[i].wanders[0].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 297, -1.0f, 1.0f);
		m_window_states[i].wanders[0].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 298, -1.0f, 1.0f);
		m_window_states[i].wanders[0].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 299, -1.0f, 1.0f);
		m_window_states[i].wanders[1].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 300, -1.0f, 1.0f);
		m_window_states[i].wanders[1].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 301, -1.0f, 1.0f);
		m_window_states[i].wanders[1].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 302, -1.0f, 1.0f);
		m_window_states[i].wanders[2].i = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 303, -1.0f, 1.0f);
		m_window_states[i].wanders[2].j = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 304, -1.0f, 1.0f);
		m_window_states[i].wanders[2].k = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 305, -1.0f, 1.0f);
	}
}

bool c_animated_background_plate::destroy()
{
	return true;
}

bool c_animated_background_plate::render()
{
	rasterizer_fullscreen_quad_draw(NULL, begin_render, get_register, end_render, this, 2 + k_background_plate_count, true);

	return true;
}

/* Splits a depth into the two bytes that a pixel shader can read, and returns what they stand for. */
real c_animated_background_plate::quantized_depth(real depth, real *high, real *low)
{
	real scaled_depth = depth * 65536.0f;
	unsigned long integer_depth = (unsigned long)scaled_depth;

	*high = (integer_depth >> 8) * (1.0f / 255.0f);
	*low = (integer_depth & 0xFF) * (1.0f / 255.0f);

	return integer_depth / 65536.0f;
}

void c_animated_background_plate::caculate_depth_mappping(real depth0, real depth1, real *bias_high, real *scale_high, real *bias_low, real *scale_low)
{
	if (depth0 < 0.0f)
	{
		depth0 = 0.0f;
	}
	if (depth0 > 1.0f)
	{
		depth0 = 1.0f;
	}
	if (depth1 < 0.0f)
	{
		depth1 = 0.0f;
	}
	if (depth1 > 1.0f)
	{
		depth1 = 1.0f;
	}

	if (depth1 < depth0)
	{
		real temp = depth1;
		depth1 = depth0;
		depth0 = temp;
	}

	real fAlpha0;
	real fBlue0;
	real quantized_depth0 = quantized_depth(depth0, &fAlpha0, &fBlue0);
	real fAlpha1;
	real fBlue1;
	real quantized_depth1 = quantized_depth(depth1, &fAlpha1, &fBlue1);
	real z_scale = 1.0f / (quantized_depth1 - quantized_depth0);

	if (z_scale > 16.0f)
	{
		z_scale = 16.0f;
		depth0 = (depth0 + depth1) * 0.5f - 0.5f / z_scale;
		depth1 = depth0 + 1.0f / z_scale;

		quantized_depth0 = quantized_depth(depth0, &fAlpha0, &fBlue0);
		quantized_depth1 = quantized_depth(depth1, &fAlpha1, &fBlue1);
	}

	*bias_high = fAlpha0;
	*scale_high = z_scale / 16.0f;
	*scale_low = z_scale * (1.0f / 255.0f);
	*bias_low = fBlue0;
}

bool c_particle_system_lite::destroy()
{
	geometry_cache_block_delete(&m_block_info);

	return true;
}

bool c_particle_system_lite::render()
{
	rasterizer_profile_begin(_rasterizer_profile_weather_particles);
	rasterizer_profile_insert_section_begin("weather particles", NULL);

	bool success = true;
	bool is_rain = m_type == _weather_particle_type_rain;
	real_vector3d camera_forward;

	if (geometry_cache_block_load(&m_block_info))
	{
		particle_system_data *data = TAG_BLOCK_GET_ELEMENT(&m_particle_system_data, 0, particle_system_data);

		rasterizer_shader_submit_reset();
		rasterizer_submit_global_vertex_shader(_rasterizer_global_vertex_shader_weather_particles, 0, 0);
		rasterizer_setup_windows_vertex_shader_constants(false, global_window_parameters.camera, global_window_parameters.projection, global_rasterizer_state.rasterizer_target);

		if (!is_rain)
		{
			rasterizer_submit_renderstate(D3DRS_POINTSPRITEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_POINTSCALEENABLE, TRUE);
			rasterizer_submit_renderstate(D3DRS_POINTSCALE_A, FtoDW(0.0f));
			rasterizer_submit_renderstate(D3DRS_POINTSCALE_B, FtoDW(0.0f));
			rasterizer_submit_renderstate(D3DRS_POINTSCALE_C, FtoDW(1.0f));
		}
		else
		{
			camera_forward = global_window_parameters.camera.forward;
		}

		unsigned long minimum_alpha = (long)(m_minimum_opacity * 256.0f) << 24;
		unsigned long maximum_alpha = (long)(m_maximum_opacity * 256.0f) << 24;

		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHAREF, 0);
		rasterizer_submit_renderstate(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);

		if (!is_rain)
		{
			rasterizer_set_texture_direct(3, m_sprites_bitmap.index, 0, 0.0f);
		}

		long player_window_count = _tmpl_PIN<long>(players_user_active_count(), 1, k_number_of_users);
		match_assert(THIS_FILE, 1360, player_window_count == 1);
		long particle_count = data->particles.count / player_window_count;
		long vertex_count = (is_rain ? 3 : 1) * particle_count;
		s_weather_particle_vertex *vertices = new s_weather_particle_vertex[vertex_count];
		long vertex_index = 0;

		for (long particle_index = 0; particle_index < particle_count; particle_index++)
		{
			c_particle_lite_render *particle = TAG_BLOCK_GET_ELEMENT(&data->particles, particle_index, c_particle_lite_render);
			c_particle_lite_data *particle_state = TAG_BLOCK_GET_ELEMENT(&data->particle_states, particle_index, c_particle_lite_data);

			if (particle_state->creation_time > 0.0f)
			{
				if (!is_rain)
				{
					set_real_vector4d(&vertices[vertex_index].position, particle->position.x, particle->position.y, particle->position.z, particle->size);
					vertices[vertex_index].color = particle->color;
					vertex_index++;
				}
				else
				{
					/* a thin triangle: the tail, the particle, and a point beside it */
					set_real_vector4d(
						&vertices[vertex_index].position,
						particle->position.x - m_rain_streak_scale * particle_state->velocity.i * c_weather_renderer::m_elapsed_time_last_frame,
						particle->position.y - m_rain_streak_scale * particle_state->velocity.j * c_weather_renderer::m_elapsed_time_last_frame,
						particle->position.z - m_rain_streak_scale * particle_state->velocity.k * c_weather_renderer::m_elapsed_time_last_frame,
						1.0f);
					vertices[vertex_index].color = (particle->color & 0x00FFFFFF) | minimum_alpha;
					vertex_index++;
					set_real_vector4d(&vertices[vertex_index].position, particle->position.x, particle->position.y, particle->position.z, 1.0f);
					vertices[vertex_index].color = (particle->color & 0x00FFFFFF) | maximum_alpha;
					vertex_index++;
					set_real_vector4d(
						&vertices[vertex_index].position,
						particle->position.x - m_rain_line_width * camera_forward.j,
						particle->position.y + m_rain_line_width * camera_forward.i,
						particle->position.z,
						1.0f);
					vertices[vertex_index].color = (particle->color & 0x00FFFFFF) | maximum_alpha;
					vertex_index++;
				}
			}
		}

		rasterizer_submit_vertex_declaration(_rasterizer_vertex_declaration_dynamic_screen_transformed_no_color);

		if (!is_rain)
		{
			global_d3d_device->SetPixelShader(weather_pixel_shaders[_weather_pixel_shader_particles]);
			rasterizer_submit_primitive_up(D3DPT_POINTLIST, vertex_index, vertices, sizeof(s_weather_particle_vertex));
		}
		else
		{
			global_d3d_device->SetPixelShader(weather_pixel_shaders[_weather_pixel_shader_rain]);
			rasterizer_submit_primitive_up(D3DPT_TRIANGLELIST, vertex_index / 3, vertices, sizeof(s_weather_particle_vertex));
		}

		delete[] vertices;

		rasterizer_submit_renderstate(D3DRS_POINTSPRITEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_POINTSCALEENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_shader_submit_reset();
	}

	rasterizer_profile_insert_section_end();
	rasterizer_profile_end(_rasterizer_profile_weather_particles);

	return success;
}

void c_weather_system::reset()
{
	for (long plate_index = 0; plate_index < m_background_plates.count; plate_index++)
	{
		c_animated_background_plate *plate = TAG_BLOCK_GET_ELEMENT(&m_background_plates, plate_index, c_animated_background_plate);

		plate->reset();
	}

	for (long system_index = 0; system_index < m_particle_systems.count; system_index++)
	{
		c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&m_particle_systems, system_index, c_particle_system_lite);

		particle_system->initialize();
	}

	m_wind_model.initialize();
}

bool c_weather_system::render(bool render_particles, bool render_background_plates)
{
	bool success = true;

	if (render_background_plates)
	{
		for (long plate_index = 0; plate_index < m_background_plates.count; plate_index++)
		{
			c_animated_background_plate *plate = TAG_BLOCK_GET_ELEMENT(&m_background_plates, plate_index, c_animated_background_plate);

			success = success && plate->render();
		}
	}

	if (render_particles)
	{
		for (long system_index = 0; system_index < m_particle_systems.count; system_index++)
		{
			c_particle_system_lite *particle_system = TAG_BLOCK_GET_ELEMENT(&m_particle_systems, system_index, c_particle_system_lite);

			success = success && particle_system->render();
		}
	}

	return success;
}

bool c_weather_system::destroy()
{
	return true;
}

void c_weather_scripting::initialize()
{
	m_current_state = _weather_state_on;
	m_current_intensity = 1.0f;
	m_target_intensity = 1.0f;
	m_current_action = _weather_scripting_action_none;
	m_intensity_incr = 0.0f;
}

bool c_particle_system_lite::initialize()
{
	m_time = 0.0f;
	m_initialized = false;

	if (m_particle_system_data.count > 0)
	{
		particle_system_data *data = TAG_BLOCK_GET_ELEMENT(&m_particle_system_data, 0, particle_system_data);

		for (long particle_index = 0; particle_index < data->particles.count; particle_index++)
		{
			c_particle_lite_render *particle = TAG_BLOCK_GET_ELEMENT(&data->particles, particle_index, c_particle_lite_render);
			c_particle_lite_data *particle_data = TAG_BLOCK_GET_ELEMENT(&data->particle_states, particle_index, c_particle_lite_data);

			particle->color = 0xFFFFFFFF;

			if ((m_minimum_mass < k_real_epsilon && m_maximum_mass < k_real_epsilon) || m_minimum_mass > m_maximum_mass)
			{
				m_minimum_mass = 0.1f;
				m_maximum_mass = 0.8f;
			}

			match_assert(THIS_FILE, 1646, particle_data);
			particle_data->mass = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 1647, m_minimum_mass, m_maximum_mass);
			particle_data->velocity.i = f_random_01() * m_initial_velocity.i;
			particle_data->velocity.j = f_random_01() * m_initial_velocity.j;
			particle_data->velocity.k = f_random_01() * m_initial_velocity.k;
			normalize3d(&particle_data->velocity);
			particle->size = f_random_01() * (m_maximum_size - m_minimum_size) + m_minimum_size;
			particle_data->creation_time = 0.0f;

			if (m_view_box_width < k_real_epsilon)
			{
				m_view_box_width = 1.0f;
			}
			if (m_view_box_height < k_real_epsilon)
			{
				m_view_box_height = 1.0f;
			}
			if (m_view_box_depth < k_real_epsilon)
			{
				m_view_box_depth = 1.0f;
			}

			particle->position.x = f_random_minus1_to_1() * m_view_box_depth;
			particle->position.y = f_random_minus1_to_1() * m_view_box_width;
			particle->position.z = f_random_minus1_to_1() * m_view_box_height;
			particle_data->wander.i = f_random_minus1_to_1();
			particle_data->wander.j = f_random_minus1_to_1();
			particle_data->wander.k = (f_random_minus1_to_1());
		}

		m_initialized = true;
	}

	m_intensity = 1.0f;

	return true;
}

/* The names of these two are guesses. */

/* The render states take the bits of a real. */
static unsigned long FtoDW(real value)
{
	return *(unsigned long *)&value;
}
