#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_id.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_sentinel.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\character_physics_mode_sentinel.cpp"

/* ---------- public code */

void c_character_physics_mode_sentinel_datum::initialize(bool climbing, real_point3d const *sentinel_physics_position)
{
	match_assert(THIS_FILE, 20, sentinel_physics_position!=NULL);

	m_accumulated_sentinel_physics_translation = *global_zero_vector3d;
	m_sentinel_physics_position = *sentinel_physics_position;
	m_accumulated_sentinel_physics_translation_flag = false;
	m_sentinel_velocity = *global_zero_vector3d;
	m_climbing = climbing;
	m_animation_id.clear();
}

void c_character_physics_mode_sentinel_datum::move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input)
{
	m_sentinel_physics_position = physics_input->sentinel.sentinel_physics_position;
}

void c_character_physics_mode_sentinel_datum::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	if (is_climbing())
	{
		if (physics_input->throttle.k < 0.0f)
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_climb_down;
		}
		else if (physics_input->throttle.k > 0.0f)
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_climb_up;
		}
		else
		{
			physics_output->animation_state = s_character_physics_update_output_datum::_state_idle;
		}
	}
}

bool c_character_physics_mode_sentinel_datum::is_climbing() const
{
	return m_climbing;
}

void c_character_physics_mode_sentinel_datum::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
}

void c_character_physics_mode_sentinel_datum::set_accumulated_sentinel_physics_translation(real_vector3d const *translation)
{
	match_assert(THIS_FILE, 195, translation!=NULL);

	m_accumulated_sentinel_physics_translation_flag = true;
	m_accumulated_sentinel_physics_translation = *translation;
}
