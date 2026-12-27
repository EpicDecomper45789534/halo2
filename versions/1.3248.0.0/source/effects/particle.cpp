#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "effects/effects.h"
#include "effects/material_effects.h"
#include "effects/particle.h"
#include "effects/particle_definition_interface.h"
#include "effects/particle_event_definitions.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\particle.cpp"

/* ---------- globals */

s_particle_information c_particle::g_particle_information;
s_data_array *c_particle::g_memory_pool = NULL;

/* ---------- public code */

real c_particle::calculate_effect_scale() const
{
	static real const k_minimum_particle_velocity = 0.5f;
	static real const k_maximum_particle_velocity = 1.5f;

	real scale = (magnitude3d(&m_velocity) - k_minimum_particle_velocity) / (k_maximum_particle_velocity - k_minimum_particle_velocity);

	return PIN(scale, 0.0f, 1.0f);
}

void c_particle::build_common_effect_vectors(c_particle_collision_event const *collision_event, s_effect_vector *effect_vectors) const
{
	if (collision_event)
	{
		::build_common_effect_vectors(collision_event->get_collision_point(), collision_event->get_collision_forward(), collision_event->get_collision_normal(), effect_vectors);
	}
	else
	{
		real_point3d position = m_position;
		real_vector3d normal = *global_up3d;
		real_vector3d forward = m_velocity;

		normalize3d_with_default(&forward, global_down3d);
		::build_common_effect_vectors(&position, &forward, &normal, effect_vectors);
	}
}

void c_particle::spawn_effect(long effect_definition_index, c_particle_collision_event const *collision_event) const
{
	s_effect_vector effect_vectors[k_common_effect_vector_count];

	build_common_effect_vectors(collision_event, effect_vectors);
	effect_new_unattached_from_markers(effect_definition_index, NULL, NULL, k_common_effect_vector_count, effect_vectors, calculate_effect_scale(), _effect_not_deterministic);
}

void c_particle::spawn_sound(long sound_definition_index, c_particle_collision_event const *collision_event) const
{
	s_sound_location location;

	location.position = m_position;
	location.quantized_forward = game_sound_quantize_normal3d(global_forward3d);
	location.translational_velocity = *global_zero_vector3d;
	scenario_location_from_point(&location.game_location, &location.position);
	unattached_impulse_sound_new(sound_definition_index, &location, calculate_effect_scale());
}
