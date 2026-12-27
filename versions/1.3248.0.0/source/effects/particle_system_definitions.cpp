#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "effects/effects.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_movement_definitions.h"
#include "effects/particle_states.h"
#include "effects/particle_system.h"
#include "effects/particle_system_definitions.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle_system_definitions.cpp"

/* The least time in seconds that a particle lives. */
#define MINIMUM_PARTICLE_LIFESPAN 0.01f

/* ---------- public code */

real c_particle_emitter_definition::get_max_emission_rate(void) const
{
	c_function_definition const &definition = m_emission_rate.get_function();
	real range_min = definition.get_clamp_range_min();
	real range_max = definition.get_clamp_range_max();

	return MAX(range_min, range_max);
}

c_particle_definition_interface const *c_particle_system_definition::get_particle_definition_interface(void) const
{
	return c_particle_definition_interface::get(m_particle.index);
}

bool c_particle_system_definition::get_valid(void) const
{
	return m_particle.index != NONE && c_particle_definition_interface::get(m_particle.index) && m_emitters.count > 0;
}

real c_particle_system_definition::calc_lod_amount(
	real distance) const
{
	real result = 0.0f;

	if (!cinematic_in_progress())
	{
		if (distance > m_lod_in_distance && distance < m_lod_out_distance)
		{
			if (distance < m_lod_in_distance + m_lod_in_feather_distance)
			{
				result = (distance - m_lod_in_distance) * m_inverse_lod_in_feather_distance;
			}
			else if (distance > m_lod_out_distance - m_lod_out_feather_distance)
			{
				result = (m_lod_out_distance - distance) * m_inverse_lod_out_feather_distance;
			}
			else
			{
				result = 1.0f;
			}
		}
	}
	else
	{
		result = 1.0f;
	}

	return result;
}
