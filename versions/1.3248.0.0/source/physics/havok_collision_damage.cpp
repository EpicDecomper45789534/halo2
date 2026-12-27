#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/damage.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/character_physics.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_component.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_collision_damage.cpp"

enum
{
	k_max_debug_collision_damage_cache_count = 32
};

static real const k_minimum_velocity_for_absolute_damage = 4.0f;

struct s_game_globals_collision_damage
{
	tag_reference collision_damage;
	real minimum_game_acceleration;
	real maximum_game_acceleration;
	real minimum_game_scale;
	real maximum_game_scale;
	real minimum_absolute_acceleration;
	real maximum_absolute_acceleration;
	real minimum_absolute_scale;
	real maximum_absolute_scale;
	long unused[8];
};

__declspec(noinline) bool havok_collision_damage_can_apply_to_object(long object_index);
__declspec(noinline) bool havok_collision_damage_object_is_running_melee_physics(long object_index);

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

__declspec(noinline) c_debug_collision_damage_cache_entry *c_debug_collision_damage_cache_entry::get_next_free_entry()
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

void havok_collision_damage_render_debug()
{
	long best_index = NONE;
	real best_score = k_real_min;

	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		if (cache_entry->is_alive())
		{
			real_vector3d camera_to_cache;

			vector_from_points3d(&render.camera.position, cache_entry->get_position(), &camera_to_cache);

			if (magnitude3d(&camera_to_cache) < 15.0f)
			{
				normalize3d(&camera_to_cache);

				real dot_product = dot_product3d(&camera_to_cache, &render.camera.forward);

				if (dot_product > best_score)
				{
					best_score = dot_product;
					best_index = collision_damage_cache_entry_index;
				}
			}
		}
	}

	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		if (cache_entry->is_alive())
		{
			cache_entry->render(best_index == collision_damage_cache_entry_index);
		}
	}
}

bool havok_collision_damage_apply_absolute_damage(real_point3d const *origin, long object_index_a, real object_velocity_magnitude_a, real environment_acceleration_maximum, real object_acceleration_maximum, bool recieved_game_damage, long game_damage_owner_object_index)
{
	object_datum *object_a = object_get(object_index_a);
	object_definition *object_definition_a = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_a->definition_index);
	bool recieved_absolute_damage = false;
	real acceleration_maximum = MAX(object_acceleration_maximum, environment_acceleration_maximum);

	if (object_a->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component_a = DATUM_GET(g_havok_component_data, object_a->object.havok_component_index, c_havok_component);

		if ((object_velocity_magnitude_a > k_minimum_velocity_for_absolute_damage || match_assert_return(THIS_FILE, 659, havok_component_a)->is_last_velocity_clipping_active())
			&& acceleration_maximum > match_assert_return(THIS_FILE, 660, object_definition_a)->object.minimum_absolute_acceleration
			&& object_definition_a->object.maximum_absolute_acceleration - object_definition_a->object.minimum_absolute_acceleration >= _valid_real_epsilon
			&& havok_collision_damage_can_apply_to_object(object_index_a))
		{
			s_game_globals_collision_damage *collision_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->collision_damage, 0, s_game_globals_collision_damage);
			real const scale_minimum = object_definition_a->object.minimum_absolute_scale;
			real const scale_maximum = object_definition_a->object.maximum_absolute_scale;
			real scale_range = scale_maximum - scale_minimum;
			s_damage_data damage_data;

			match_assert(THIS_FILE, 670, collision_damage);

			damage_data_new(&damage_data, collision_damage->collision_damage.index);
			damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_collision_damage, _damage_reporting_modifier_none);
			damage_data.scale = (acceleration_maximum - object_definition_a->object.minimum_absolute_acceleration) * scale_range / (object_definition_a->object.maximum_absolute_acceleration - object_definition_a->object.minimum_absolute_acceleration);
			damage_data.scale = PIN(damage_data.scale + scale_minimum, scale_minimum, scale_maximum);
			damage_data.epicenter = *origin;
			damage_data.origin = damage_data.epicenter;

			if (recieved_game_damage)
			{
				damage_compute_damage_owner_from_object_index(game_damage_owner_object_index, &damage_data.damage_owner);
				damage_data.collision_damage_object_index = game_damage_owner_object_index;
			}
			else
			{
				damage_compute_damage_owner_from_object_index(havok_component_a->get_object_index(), &damage_data.damage_owner);
			}

			SET_BIT(damage_data.flags, _damage_collision_bit, true);
			object_cause_damage_simple(&damage_data, havok_component_a->get_object_index());

			if (havok_component_a->is_last_velocity_clipping_active())
			{
				havok_component_a->expire_next_update_last_clipping_velocity();
			}

			recieved_absolute_damage = true;

			{
				c_debug_collision_damage_cache_entry *cache_entry = c_debug_collision_damage_cache_entry::get_next_free_entry();

				cache_entry->set(false, object_index_a, NONE, 0.0f, damage_data.scale, acceleration_maximum, environment_acceleration_maximum, 0.0f, &object_a->object.translational_velocity, NULL);
			}
		}
	}

	return recieved_absolute_damage;
}

real_point3d const *c_debug_collision_damage_cache_entry::get_position()
{
	return &m_position;
}

bool havok_collision_damage_can_apply_to_object(long object_index)
{
	bool can_apply = true;

	if (TEST_BIT(_object_mask_biped, object_get_type(object_index)))
	{
		biped_datum *biped = (biped_datum *)object_get_and_verify_type(object_index, _object_mask_biped);

		if (biped->biped.physics.is_immune_to_collision_damage())
		{
			/* An original bug: this is not returned, so the immunity does nothing here. */
			can_apply = false;
		}
	}

	return !havok_collision_damage_object_is_running_melee_physics(object_index);
}

bool havok_collision_damage_object_is_running_melee_physics(long object_index)
{
	bool melee_phyiscs = false;

	if (TEST_BIT(_object_mask_biped, object_get_type(object_index)))
	{
		biped_datum *biped = (biped_datum *)object_get_and_verify_type(object_index, _object_mask_biped);

		if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee)
		{
			melee_phyiscs = true;
		}
	}

	return melee_phyiscs;
}
