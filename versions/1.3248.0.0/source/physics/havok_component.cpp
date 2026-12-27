#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"

#include "game/game_time.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/impacts.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_component.cpp"
static real const k_havok_component_velocity_clipping_time = 0.35f;
#define IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(tick) ((game_time_get() - (tick)) < game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time))

void havok_components_initialize_for_new_map()
{
	data_make_valid(g_havok_component_data);
}

bool c_havok_component::is_last_velocity_clipping_active() const
{
	return IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick);
}

real c_havok_component::get_last_velocity_clipped_change_in_speed() const
{
	match_assert(THIS_FILE, 967, is_last_velocity_clipping_active());
	return m_last_velocity_clipped_change_in_speed;
}

void c_havok_component::expire_next_update_last_clipping_velocity()
{
	match_assert(THIS_FILE, 975, IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
	m_last_velocity_clipped_tick = game_time_get() - game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time) + 1;
	match_assert(THIS_FILE, 980, IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
	match_assert(THIS_FILE, 981, !IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick-1));
}

real calculate_acceleration_magnitude_from_phantom(bool unlimited_velocity, bool acceleration_is_force, real mass, real distance, real base_acceleration, real current_velocity, real maximum_velocity, real stop_distance, real falloff_exponent, bool ignore_distance, real *scale)
{
	real acceleration = falloff_exponent > _valid_real_epsilon ? power(ABS(distance), falloff_exponent) * base_acceleration : base_acceleration;
	real velocity_delta = (acceleration_is_force && mass > _valid_real_epsilon) ? (acceleration / mass) * game_tick_length() : acceleration * game_tick_length();
	real const maximum_change = ABS(velocity_delta);
	real distance_traveled = current_velocity * game_tick_length();
	real target_velocity = current_velocity;
	distance = distance - stop_distance;
	match_assert(THIS_FILE, 3010, scale!=NULL);

	if (velocity_delta > _valid_real_epsilon)
	{
		real speed_ratio = 1.0f + current_velocity / velocity_delta;
		real stopping_distance = 0.5f * speed_ratio * distance_traveled;
		if (ignore_distance)
		{
			target_velocity = target_velocity + velocity_delta;
		}
		else if (stopping_distance < distance && velocity_delta < distance)
		{
			target_velocity = target_velocity + velocity_delta;
		}
		else if (distance < 0.0f)
		{
			target_velocity = current_velocity;
		}
		else
		{
			target_velocity = square_root(2.0f * distance * velocity_delta);
		}
		target_velocity = PIN(target_velocity, unlimited_velocity ? k_real_min : current_velocity, maximum_velocity);
	}
	else
	{
		target_velocity = PIN(target_velocity + velocity_delta, -maximum_velocity, unlimited_velocity ? k_real_max : current_velocity);
	}

	*scale = ABS(maximum_velocity) > _valid_real_epsilon ? ABS(current_velocity / maximum_velocity) : 0.0f;
	return PIN(target_velocity - current_velocity, -maximum_change, maximum_change);
}

void c_havok_component::notify_back_stepped()
{
	m_last_back_step_tick = game_time_get();
}

void c_havok_component::notify_matrices_clean()
{
	DEBUG_validate();
	SET_BIT(m_flags, _matrices_dirty_bit, false);
}

e_rigid_body_size c_havok_component::get_maximum_rigid_body_size() const
{
	match_assert(THIS_FILE, 2054, IN_RANGE(m_maximum_rigid_body_size, 0, k_rigid_body_size_count-1));
	return (e_rigid_body_size)m_maximum_rigid_body_size;
}

bool c_havok_component::is_force_deactivated()
{
	return TEST_BIT(m_flags, _force_deactivated_bit);
}

void c_havok_component::notify_activated(long havok_component_index)
{
	match_assert(THIS_FILE, 2742, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2743, havok_can_modify_state());

	SET_BIT(m_flags, _force_deactivated_bit, false);
	object_wake(get_object_index());
	impacts_create_constraint_impacts_for_havok_component(havok_component_index);
}

void c_havok_component::notify_force_deactivated()
{
	match_assert(THIS_FILE, 2775, havok_can_modify_state());
	SET_BIT(m_flags, _force_deactivated_bit, true);
}

void c_havok_component::update_phantom_physics_version()
{
	match_assert(THIS_FILE, 3053, havok_can_modify_state());

	if (TEST_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit) || TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
	{
		if (!TEST_BIT(m_flags, _phantoms_powered_bit))
		{
			if (TEST_BIT(m_flags, _has_rigid_body_with_no_phantom_power_version_bit) && !TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
			{
				havok_object_rebuild(get_object_index());
			}
		}
		else if (TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
		{
			havok_object_rebuild(get_object_index(), FLAG(_phantoms_powered_bit));
		}
	}
}

bool c_havok_component::compute_function_value(string_id function, real *value, bool *active)
{
	bool result = true;
	match_assert(THIS_FILE, 3512, value!=NULL);

	// MCC uses different string IDs for the phantom functions.
	enum
	{
		k_phantom_speed_string_id = 0x0D00069D,
		k_phantom_power_string_id = 0x0D00069E,
		k_phantom_on_string_id = 0x0A00069F
	};

	switch (function)
	{
	case k_phantom_power_string_id:
		*value = (real)m_phantom_power_scale / 255.0f;
		break;
	case k_phantom_speed_string_id:
		*value = (real)m_phantom_speed_scale / 255.0f;
		break;
	case k_phantom_on_string_id:
		*value = TEST_BIT(m_flags, _phantoms_powered_bit) ? 1.0f : 0.0f;
		break;
	default:
		result = false;
		break;
	}

	if (result)
	{
		*active = *value > 0.0f;
	}
	return result;
}

void c_havok_component::build_creature_component()
{
	creature_datum *creature = creature_get(get_object_index());
	creature_definition *definition = (creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
	match_assert(THIS_FILE, 5529, definition);
	bool const is_dead = creature->creature.physics.get_mode() == c_character_physics_component::_mode_dead;
	match_assert(THIS_FILE, 5533, havok_can_modify_state());

	build_character_component(&definition->creature.physics, &creature->creature.physics, _havok_group_creatures, _havok_group_creatures, false, is_dead);
}

void c_havok_component::build_machine_component()
{
	match_assert(THIS_FILE, 5658, havok_can_modify_state());

	SET_BIT(m_flags, _is_keyframed_bit, true);
	m_maximum_rigid_body_size = build_physics_model_component(false, true, false);
}
