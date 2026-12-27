#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"

#include "game/game_time.h"
#include "physics/havok_component.h"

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
