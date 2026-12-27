#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "game/game_time.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "physics/havok_component.h"
#include "physics/havok_collision_damage.h"
#include "render/render_debug.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_collision_damage.cpp"

enum
{
	k_max_debug_collision_damage_cache_count = 32
};

c_debug_collision_damage_cache_entry g_debug_collision_damage_cache_entries[k_max_debug_collision_damage_cache_count];
long g_debug_collision_damage_current_entry_index;

c_debug_collision_damage_cache_entry::c_debug_collision_damage_cache_entry()
{
	m_game_time = NONE;
}

void havok_collision_damage_initialize_for_new_map()
{
	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		cache_entry->clear();
	}
}

void c_debug_collision_damage_cache_entry::set(bool game_damage, long object_index_a, long object_index_b, real game_damage_scale, real damage_scale, real total_acceleration, real environment_accleration, real best_rigid_body_acceleration, real_vector3d const *object_velocity_vector_a, real_vector3d const *object_velocity_vector_b)
{
	m_game_damage = game_damage;
	m_object_index_a = object_index_a;
	m_object_index_b = object_index_b;
	m_game_damage_scale = game_damage_scale;
	m_damage_scale = damage_scale;
	m_total_acceleration = total_acceleration;
	m_environment_accleration = environment_accleration;
	m_best_rigid_body_acceleration = best_rigid_body_acceleration;
	m_object_velocity_vector_a = *object_velocity_vector_a;

	real_vector3d const *velocity_b = object_velocity_vector_b == NULL ? global_zero_vector3d : object_velocity_vector_b;

	m_object_velocity_vector_b = *velocity_b;
	m_game_time = game_time_get();
	object_get_origin(object_index_a, &m_position);
}

bool c_debug_collision_damage_cache_entry::is_alive()
{
	real const k_display_time = 10.0f;

	return m_game_time != NONE
		&& object_try_and_get_and_verify_type(m_object_index_a, _object_mask_all) != NULL
		&& game_ticks_to_seconds((real)(game_time_get() - m_game_time)) < k_display_time;
}

void c_debug_collision_damage_cache_entry::clear()
{
	m_game_time = NONE;
}

void c_debug_collision_damage_cache_entry::render(bool has_focus)
{
	real_argb_color const *color = has_focus ? global_real_argb_green : (m_game_damage ? global_real_argb_red : global_real_argb_blue);
	char buffer[1024];

	csnzprintf(buffer, sizeof(buffer), "%s(%f) %f [%x]", m_game_damage ? "game" : "absolute", m_damage_scale, m_total_acceleration, m_object_index_a);
	render_debug_string_at_point(&m_position, buffer, color);

	if (object_try_and_get_and_verify_type(m_object_index_a, _object_mask_all) != NULL)
	{
		real_point3d origin;

		object_get_origin(m_object_index_a, &origin);
		csnzprintf(buffer, sizeof(buffer), "[%x]", m_object_index_a);
		render_debug_string_at_point(&origin, buffer, global_real_argb_grey);
	}

	if (has_focus)
	{
		console_clear();
		console_printf(buffer);
		console_printf("damage fraction %.3f", m_damage_scale);
		console_printf("speed a %.3f", magnitude3d(&m_object_velocity_vector_a));
		console_printf("total acceleration %.3f", m_total_acceleration);
		console_printf("environment acceleration %.3f", m_environment_accleration);
		console_printf("best rigid body acceleration %.3f", m_best_rigid_body_acceleration);

		if (m_game_damage)
		{
			console_printf("speed b %.3f", magnitude3d(&m_object_velocity_vector_b));
			console_printf("game damage scale %.3f", m_game_damage_scale);
		}
	}
}

c_debug_collision_damage_cache_entry *c_debug_collision_damage_cache_entry::get_next_free_entry()
{
	match_assert(THIS_FILE, 891, IN_RANGE(g_debug_collision_damage_current_entry_index, 0, k_max_debug_collision_damage_cache_count-1));

	c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[g_debug_collision_damage_current_entry_index];

	g_debug_collision_damage_current_entry_index = (g_debug_collision_damage_current_entry_index + 1) % k_max_debug_collision_damage_cache_count;

	return cache_entry;
}

long c_debug_collision_damage_cache_entry::get_object_index_a() const
{
	return m_object_index_a;
}

long c_debug_collision_damage_cache_entry::get_object_index_b() const
{
	return m_object_index_b;
}

bool c_debug_collision_damage_cache_entry::havok_component_applied_damage_in_cache_entry(long havok_component_index)
{
	c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
	bool result = false;

	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		if (cache_entry->is_alive())
		{
			real_point3d position;

			havok_component->get_rigid_body_position(0, &position);

			if (cache_entry->get_object_index_b() == havok_component->get_object_index())
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

bool c_debug_collision_damage_cache_entry::havok_component_recieved_damage_in_cache_entry(long havok_component_index)
{
	c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
	bool result = false;

	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		if (cache_entry->is_alive())
		{
			real_point3d position;

			havok_component->get_rigid_body_position(0, &position);

			if (cache_entry->get_object_index_a() == havok_component->get_object_index())
			{
				result = true;
				break;
			}
		}
	}

	return result;
}
