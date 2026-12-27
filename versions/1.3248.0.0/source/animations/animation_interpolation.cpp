#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_interpolation.h"
#include "game/game_time.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\animations\\animation_interpolation.cpp"

enum
{
	k_maximum_interpolation_ticks = 127
};

/* ---------- globals */

extern real const k_standard_interpolation_time = 0.267f;

/* ---------- public code */

void c_interpolator_control::disable()
{
	m_ticks_total = 0;
	m_ticks_elapsed = 0;
	m_flags = 0;
}

bool c_interpolator_control::update()
{
	bool awake = false;

	if (enabled() && !finished())
	{
		if (TEST_BIT(m_flags, k_interpolating_on))
		{
			m_ticks_elapsed++;
			if (m_ticks_elapsed >= m_ticks_total)
			{
				m_ticks_elapsed = m_ticks_total;
				SET_BIT(m_flags, k_finished, true);
			}
		}
		else
		{
			m_ticks_elapsed--;
			if (m_ticks_elapsed <= 0)
			{
				m_ticks_elapsed = 0;
				SET_BIT(m_flags, k_finished, true);
			}
		}

		awake = true;
	}

	return awake;
}

bool c_interpolator_control::enabled() const
{
	return m_ticks_total != 0;
}

bool c_interpolator_control::finished() const
{
	return TEST_BIT(m_flags, k_finished);
}

bool c_interpolator_control::interpolating_on() const
{
	return enabled() && TEST_BIT(m_flags, k_interpolating_on);
}

bool c_interpolator_control::interpolating_off() const
{
	return enabled() && !TEST_BIT(m_flags, k_interpolating_on);
}

real c_interpolator_control::get_time_remaining() const
{
	real time_remaining = 0.0f;

	if (enabled())
	{
		long ticks_remaining;

		if (TEST_BIT(m_flags, k_interpolating_on))
		{
			ticks_remaining = m_ticks_total - m_ticks_elapsed;
		}
		else
		{
			ticks_remaining = m_ticks_elapsed;
		}

		time_remaining = game_ticks_to_seconds((real)ticks_remaining);
	}

	return time_remaining;
}

void c_interpolator_control::interpolate_node_orientations(long node_count, c_static_flags<k_max_nodes_per_animation> const *node_mask, real_orientation *original_node_orientations, real_orientation *target_node_orientations) const
{
	if (enabled())
	{
		real ratio = get_ratio();

		for (short node_index = 0; node_index < node_count; node_index++)
		{
			if (node_mask == NULL || node_mask->test(node_index))
			{
				orientations_interpolate(original_node_orientations, target_node_orientations, ratio, target_node_orientations);
			}

			original_node_orientations++;
			target_node_orientations++;
		}
	}
}

/* Switched off: the target orientations stay as they are. */
