#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "physics/character_physics_definitions.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_flying.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\character_physics_mode_flying.cpp"

/* ---------- globals */

static real const k_turning_disabled_duration = 1.5f;

/* ---------- public code */

void c_character_physics_mode_flying_datum::initialize()
{
	m_turning_disabled_counter = 0;
	m_uprighting_angular_velocity = *global_zero_vector3d;
}

void c_character_physics_mode_flying_datum::disable_turning()
{
	m_turning_disabled_counter = game_seconds_to_ticks_round(k_turning_disabled_duration);
	m_uprighting_angular_velocity = *global_zero_vector3d;
	match_assert(THIS_FILE, 213, m_turning_disabled_counter>=1);
}

bool c_character_physics_mode_flying_datum::is_turning_disabled() const
{
	return m_turning_disabled_counter > 0;
}

void c_character_physics_mode_flying_datum::dispose()
{
}

void c_character_physics_mode_flying_datum::move(s_character_physics_move_output_datum *character_physics_move_output_datum, s_character_physics_move_input_datum const *character_physics_move_input_datum)
{
}
