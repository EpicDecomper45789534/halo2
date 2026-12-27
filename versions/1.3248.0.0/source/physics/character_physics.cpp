#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/character_physics.h"
#include "physics/character_physics_definitions.h"
#include "physics/character_physics_input.h"
#include "physics/character_physics_mode_dead.h"
#include "physics/character_physics_mode_flying.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/character_physics_mode_melee.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/havok_constants.h"
#include "tag_files/tag_groups.h"

void havok_object_rebuild(long object_index);

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\character_physics.cpp"

/* ---------- globals */

/* ---------- public code */

void c_character_physics_component::initialize(long object_index)
{
	m_object_index = object_index;
	m_mode = _mode_none;
	m_localized_physics_object_index = NONE;
	m_localized_physics_object_in_use_index = NONE;
	match_assert(THIS_FILE, 38, m_object_index!=NONE);
}

void c_character_physics_component::set_mode(e_mode mode)
{
	e_mode old_mode = (e_mode)m_mode;

	if (m_mode != _mode_none)
	{
		switch (get_mode())
		{
		case _mode_ground:
			get_mode_ground()->dispose();
			break;
		case _mode_flying:
			get_mode_flying()->dispose();
			break;
		case _mode_dead:
			get_mode_dead()->dispose();
			break;
		case _mode_melee:
			get_mode_melee()->dispose();
			break;
		case _mode_posture:
		case _mode_climbing:
			get_mode_sentinel()->dispose(m_object_index);
			break;
		default:
			match_unreachable(THIS_FILE, 69);
			break;
		}
	}

	m_mode = (byte)mode;

	switch (get_mode())
	{
	case _mode_ground:
		get_mode_ground()->initialize();
		break;
	case _mode_flying:
		get_mode_flying()->initialize();
		break;
	case _mode_dead:
		get_mode_dead()->initialize();
		break;
	case _mode_melee:
		get_mode_melee()->initialize();
		break;
	case _mode_posture:
	case _mode_climbing:
		{
			real_point3d position;

			object_get_origin(m_object_index, &position);
			get_mode_sentinel()->initialize(get_mode() == _mode_climbing, &position);
		}
		break;
	default:
		match_unreachable(THIS_FILE, 101);
		break;
	}

	if (old_mode != get_mode() &&
		(old_mode == _mode_dead ||
		get_mode() == _mode_dead ||
		old_mode == _mode_posture ||
		old_mode == _mode_climbing ||
		get_mode() == _mode_posture ||
		get_mode() == _mode_climbing))
	{
		havok_object_rebuild(m_object_index);
	}
}

c_character_physics_component::e_mode c_character_physics_component::get_mode() const
{
	match_assert(THIS_FILE, 122, IN_RANGE(m_mode, _mode_first, _mode_last));

	return (e_mode)m_mode;
}

bool c_character_physics_component::is_sentinel_mode() const
{
	e_mode mode = get_mode();

	return mode == _mode_posture || mode == _mode_climbing;
}

long c_character_physics_component::get_localized_physics_object_index() const
{
	return m_localized_physics_object_index;
}

long c_character_physics_component::get_localized_physics_object_in_use_index() const
{
	return m_localized_physics_object_in_use_index;
}

void c_character_physics_component::move(s_character_physics_move_output_datum *physics_output, s_character_physics_move_input_datum const *physics_input)
{
	match_assert(THIS_FILE, 264, physics_input->sub_initialized);
	match_assert(THIS_FILE, 265, physics_input->mode==get_mode());

	physics_output->flags = 0;
	physics_output->ground.ground_contact_point_index = NONE;
	physics_output->ground.bumped_object_index = NONE;
	physics_output->localized_physics_in_use_object_index = NONE;
	SET_BIT(physics_output->flags, s_character_physics_move_output_datum::_no_contact_with_ground_bit, true);

	switch (get_mode())
	{
	case _mode_ground:
		get_mode_ground()->move(physics_output, physics_input);
		break;
	case _mode_flying:
		get_mode_flying()->move(physics_output, physics_input);
		break;
	case _mode_dead:
		get_mode_dead()->move(physics_output, physics_input);
		break;
	case _mode_melee:
		get_mode_melee()->move(physics_output, physics_input);
		break;
	case _mode_posture:
	case _mode_climbing:
		get_mode_sentinel()->move(physics_output, physics_input);
		break;
	default:
		match_unreachable(THIS_FILE, 292);
		break;
	}

	if (physics_output->localized_physics_in_use_object_index == get_localized_physics_object_index())
	{
		m_localized_physics_object_in_use_index = physics_output->localized_physics_in_use_object_index;
	}
	else if (m_localized_physics_object_index == NONE)
	{
		m_localized_physics_object_in_use_index = NONE;
	}
}

void c_character_physics_component::snap_facing(real_vector3d *forward, real_vector3d *up, s_character_physics_update_input_datum const *physics_input)
{
	match_assert(THIS_FILE, 313, physics_input->mode==get_mode());
	match_assert(THIS_FILE, 314, physics_input->sub_initialized);

	switch (get_mode())
	{
	case _mode_ground:
		get_mode_ground()->snap_facing(forward, up, physics_input);
		break;
	case _mode_flying:
		get_mode_flying()->snap_facing(forward, up, physics_input);
		break;
	case _mode_dead:
		get_mode_dead()->snap_facing(forward, up, physics_input);
		break;
	case _mode_melee:
		get_mode_melee()->snap_facing(forward, up, physics_input);
		break;
	case _mode_posture:
	case _mode_climbing:
		get_mode_sentinel()->snap_facing(forward, up, physics_input);
		break;
	default:
		match_unreachable(THIS_FILE, 335);
		break;
	}
}

void c_character_physics_component::copy_localized_physics(c_character_physics_component const *source_physics_component)
{
	match_assert(THIS_FILE, 343, source_physics_component!=NULL);

	m_localized_physics_object_index = source_physics_component->m_localized_physics_object_index;
	m_localized_physics_object_in_use_index = source_physics_component->m_localized_physics_object_in_use_index;
}

void c_character_physics_component::update_animation(s_character_physics_update_output_datum *physics_output, s_character_physics_update_input_datum const *physics_input)
{
	match_assert(THIS_FILE, 355, physics_input->mode==get_mode());
	match_assert(THIS_FILE, 356, physics_input->sub_initialized);

	if (TEST_BIT(physics_input->flags, s_character_physics_update_input_datum::_urgent_transition_to_idle_state_bit))
	{
		physics_output->animation_state = s_character_physics_update_output_datum::_state_idle;
		physics_output->animation_state_urgent = true;
	}
	else
	{
		switch (get_mode())
		{
		case _mode_ground:
			get_mode_ground()->update_animation(physics_output, physics_input);
			break;
		case _mode_flying:
			get_mode_flying()->update_animation(physics_output, physics_input);
			break;
		case _mode_dead:
			get_mode_dead()->update_animation(physics_output, physics_input);
			break;
		case _mode_melee:
			get_mode_melee()->update_animation(physics_output, physics_input);
			break;
		case _mode_posture:
		case _mode_climbing:
			get_mode_sentinel()->update_animation(physics_output, physics_input);
			break;
		default:
			match_unreachable(THIS_FILE, 385);
			break;
		}
	}
}

void c_character_physics_component::ping_collision_damage_immunity_counter()
{
	real const k_collision_damage_immunity_duration = 0.3f;

	match_assert(THIS_FILE, 404, game_seconds_to_ticks_round(k_collision_damage_immunity_duration)<=UNSIGNED_CHAR_MAX);

	m_collision_damage_immunity_counter = (byte)game_seconds_to_ticks_round(k_collision_damage_immunity_duration);
}

c_character_physics_mode_ground_datum *c_character_physics_component::get_mode_ground()
{
	match_assert(THIS_FILE, 415, get_mode()==_mode_ground);

	return (c_character_physics_mode_ground_datum *)m_character_physics_mode_datum_buffer;
}

c_character_physics_mode_flying_datum *c_character_physics_component::get_mode_flying()
{
	match_assert(THIS_FILE, 424, get_mode()==_mode_flying);

	return (c_character_physics_mode_flying_datum *)m_character_physics_mode_datum_buffer;
}

c_character_physics_mode_dead_datum *c_character_physics_component::get_mode_dead()
{
	match_assert(THIS_FILE, 433, get_mode()==_mode_dead);

	return (c_character_physics_mode_dead_datum *)m_character_physics_mode_datum_buffer;
}

c_character_physics_mode_sentinel_datum *c_character_physics_component::get_mode_sentinel()
{
	match_assert(THIS_FILE, 442, is_sentinel_mode());

	return (c_character_physics_mode_sentinel_datum *)m_character_physics_mode_datum_buffer;
}

c_character_physics_mode_melee_datum *c_character_physics_component::get_mode_melee()
{
	match_assert(THIS_FILE, 451, get_mode()==_mode_melee);

	return (c_character_physics_mode_melee_datum *)m_character_physics_mode_datum_buffer;
}

void character_physics_update_input_datum_initialize_dead(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool update_size, bool in_relaxation_state)
{
	match_assert(THIS_FILE, 829, physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 830, physics_input->mode==c_character_physics_component::_mode_dead && physics_input->sub_initialized==false);

	physics_input->dead.resting_surface_normal = *characer_physics_component->get_mode_dead()->get_resting_surface_normal();
	physics_input->dead.update_size = update_size;
	physics_input->dead.in_relaxation_state = in_relaxation_state;
	physics_input->sub_initialized = true;
}

void character_physics_update_input_datum_initialize_sentinel(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, c_animation_id animation_id, real_point3d const *position, real_point3d const *animation_position, real_vector3d const *desired_velocity)
{
	match_assert(THIS_FILE, 848, physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 849, characer_physics_component->is_sentinel_mode() && physics_input->sub_initialized==false);

	physics_input->sentinel.animation_id = animation_id;
	physics_input->sentinel.position = *position;
	physics_input->sentinel.animation_position = *animation_position;
	physics_input->sentinel.desired_velocity = *desired_velocity;
	physics_input->sub_initialized = true;
}

void character_physics_update_input_datum_initialize_melee(s_character_physics_update_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool has_target, real_point3d const *target_position, real_vector3d const *target_velocity, real target_distance)
{
	match_assert(THIS_FILE, 868, physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 869, physics_input->mode==c_character_physics_component::_mode_melee && physics_input->sub_initialized==false);

	physics_input->melee.has_target = has_target;
	physics_input->melee.target_position = *target_position;
	physics_input->melee.target_velocity = *target_velocity;
	physics_input->melee.target_distance = target_distance;
	physics_input->sub_initialized = true;
}

void character_physics_move_input_datum_initialize(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, s_character_physics_definition const *character_physics_definition, long havok_component_index, long local_physics_space_object_index, bool at_rest, bool airborne, bool running_custom_animation_with_no_translation, bool recovering_from_jump, bool jumped, real_point3d const *position, real_vector3d const *aiming, real_vector3d const *throttle)
{
	physics_input->localized_physics_object_index = characer_physics_component->get_localized_physics_object_index();
	physics_input->localized_physics_in_use_object_index = characer_physics_component->get_localized_physics_object_in_use_index();
	physics_input->local_physics_space_object_index = local_physics_space_object_index;
	physics_input->mode = characer_physics_component->get_mode();
	physics_input->sub_initialized = false;
	physics_input->character_physics_definition = character_physics_definition;
	physics_input->havok_component_index = havok_component_index;
	physics_input->flags = 0;
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_at_rest_bit, at_rest);
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_airborne_bit, airborne);
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_running_custom_animation_with_no_translation_bit, running_custom_animation_with_no_translation);
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_recovering_from_jump_bit, recovering_from_jump);
	SET_BIT(physics_input->flags, s_character_physics_move_input_datum::_jumped_bit, jumped);
	physics_input->position = *position;
	physics_input->aiming = *aiming;
	physics_input->throttle = *throttle;
}

void character_physics_move_input_datum_initialize_ground(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component)
{
	match_assert(THIS_FILE, 921, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 922, characer_physics_component->get_mode()==c_character_physics_component::_mode_ground);

	physics_input->sub_initialized = true;
	physics_input->ground.last_support_havok_component_index = characer_physics_component->get_mode_ground()->get_support_havok_component_index();
}

void character_physics_move_input_datum_initialize_flying(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component)
{
	match_assert(THIS_FILE, 934, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 935, characer_physics_component->get_mode()==c_character_physics_component::_mode_flying);

	physics_input->sub_initialized = true;
}

void character_physics_move_input_datum_initialize_dead(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, bool in_relaxation_state)
{
	match_assert(THIS_FILE, 947, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 948, characer_physics_component->get_mode()==c_character_physics_component::_mode_dead);

	physics_input->dead.in_relaxation_state = in_relaxation_state;
	physics_input->sub_initialized = true;
}

void character_physics_move_input_datum_initialize_sentinel(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component, real_point3d const *sentinel_physics_position)
{
	match_assert(THIS_FILE, 961, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 962, characer_physics_component->is_sentinel_mode());

	physics_input->sentinel.sentinel_physics_position = *sentinel_physics_position;
	physics_input->sub_initialized = true;
}

void character_physics_move_input_datum_initialize_melee(s_character_physics_move_input_datum *physics_input, c_character_physics_component *characer_physics_component)
{
	match_assert(THIS_FILE, 974, physics_input->sub_initialized==false && physics_input->mode==characer_physics_component->get_mode());
	match_assert(THIS_FILE, 975, characer_physics_component->get_mode()==c_character_physics_component::_mode_melee);

	physics_input->sub_initialized = true;
}

void c_character_physics_component::set_localized_physics_object_index(long object_index)
{
	m_localized_physics_object_index = object_index;
}

bool c_character_physics_component::is_immune_to_collision_damage() const
{
	return m_collision_damage_immunity_counter != 0;
}
