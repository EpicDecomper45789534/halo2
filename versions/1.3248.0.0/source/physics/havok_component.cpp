#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"

#include "editor/editor_stubs.h"
#include "game/game_time.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "objects/crates.h"
#include "cseries/allocation.h"
#include <exception>
#include <new>
#include "physics/character_physics.h"
#include "physics/character_physics_mode_sentinel.h"
#include "physics/character_physics_mode_dead.h"
#include "physics/havok.h"
#include "models/model_definitions.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_component.h"
#include "havok_entity_layout.h"
#include "havok_math_layout.h"
#include "physics_model_layout.h"
#include "physics_model_constraint_layout.h"
#include "havok_shape_layout.h"
#include "havok_shape_construction_layout.h"
#include "havok_constraint_layout.h"
#include "physics/havok_constants.h"
#include "physics/havok_shapes.h"
#include "physics/havok_utilities.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/havok_vehicle_physics.h"
#include "units/vehicles.h"
#include "units/vehicle_definitions.h"
#include "physics/impacts.h"
#include "physics/physics_models.h"
#include <string.h>
#undef memcpy
#undef memset
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_component.cpp"
#define DATA_ARRAY_GET_DATA(data) ((data)->data_ofs ? (void*)((byte*)(data) + (data)->data_ofs) : 0)
enum
{
	k_havok_component_alignment_bits = 4,
	k_havok_component_alignment_mask = MASK(k_havok_component_alignment_bits)
};

/* All dead bipeds share a system group, so they do not collide with each other. */
enum
{
	k_dead_bipeds_system_group = 2050,
	k_maximum_rigid_body_construction_templates = 32
};

// Read-only counterpart of the MCC object pool accessor in havok.cpp.
object_datum const *object_header_get_datum(object_header_datum const *object_header);

enum { k_maximum_rigid_bodies_per_physics_model = 64 };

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

c_havok_component::c_havok_component(long object_index) :
	m_flags(0),
	m_object_index(object_index),
	m_last_back_step_tick(NONE),
	m_last_velocity_clipped_tick(-game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time)),
	m_last_velocity_clipped_change_in_speed(0.0f),
	m_object_postion_controlling_rigid_body_index(NONE),
	m_object_postion_controlling_node_index(NONE),
	m_phantom_power_scale(0),
	m_phantom_speed_scale(0),
	m_maximum_rigid_body_size(_rigid_body_size_default),
	m_impact_array_index(NONE),
	m_havok_rigid_bodies(),
	m_constraints(),
	m_havok_contact_points(),
	m_bodies_in_phantom(NULL),
	m_simple_shape_phantom(NULL),
	m_aabb_phantom(NULL)
{
	match_assert(THIS_FILE, 790, havok_can_modify_state());
	match_assert(THIS_FILE, 791, object_index != NONE);
	match_assert(THIS_FILE, 792, object_get(object_index) != NULL);
	match_assert(THIS_FILE, 793, !IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
}

c_havok_component::~c_havok_component()
{
	match_assert(THIS_FILE, 801, havok_can_modify_state());

	if (TEST_BIT(m_flags, _connected_to_world_bit))
	{
		try
		{
			disconnect_from_havok_world();
		}
		catch (std::exception const &le)
		{
			match_vassert(THIS_FILE, 812, false, le.what());
		}
	}
	clear_rigid_bodies();

	if (m_bodies_in_phantom != NULL)
	{
		delete m_bodies_in_phantom;
		m_bodies_in_phantom = NULL;
	}

	match_assert(THIS_FILE, 829, m_simple_shape_phantom==NULL);
	match_assert(THIS_FILE, 830, m_aabb_phantom==NULL);
	match_assert(THIS_FILE, 831, m_impact_array_index==NONE);
}

void c_havok_component::DEBUG_validate()
{
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		match_assert_valid_real_matrix4x3(THIS_FILE, 850, &matrix);
	}
}

bool c_havok_component::has_dynamic_object_position_controlling_rigid_body()
{
	long rigid_body_index = get_object_postion_controlling_rigid_body_index();
	bool has_dynamic_object_position_controlling_rigid_body = false;
	if (rigid_body_index != NONE)
	{
		has_dynamic_object_position_controlling_rigid_body = !get_rigid_body_is_keyframed(rigid_body_index) && !get_rigid_body_is_fixed(rigid_body_index);
	}
	return has_dynamic_object_position_controlling_rigid_body;
}

void c_havok_component::notify_deactivated()
{
	match_assert(THIS_FILE, 2759, havok_can_modify_state());

	if (is_connected_to_world())
	{
		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			update_rigid_body_pre_simulation_state(rigid_body_index);
		}
	}
}

__declspec(noinline) void c_havok_component::calculate_object_transform(real_matrix4x3 *object_transform)
{
	real_matrix4x3 object_space_rigid_body_transform;
	match_assert(THIS_FILE, 3990, havok_can_modify_state());

	if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		get_rigid_body_transform(get_object_postion_controlling_rigid_body_index(), &object_space_rigid_body_transform);
	}
	else
	{
		object_get_world_matrix(get_object_index(), &object_space_rigid_body_transform);
	}
	calculate_object_transform(object_transform, &object_space_rigid_body_transform);
}

void c_havok_component::build_biped_component()
{
	biped_datum *biped = biped_get(get_object_index());
	biped_definition *definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 5492, definition);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
	bool const crouching = biped->unit.flags.test(_unit_crouching_bit) || biped_is_running_invisible_crouched_uber_melee(get_object_index());
	bool const is_dead = biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead;
	match_assert(THIS_FILE, 5498, havok_can_modify_state());

	if (is_dead && model_definition->physics_model.index != NONE &&
		(biped->biped.relaxation_state == _biped_relaxation_state_in_progress || definition->biped.flags.test(_biped_always_ragdoll_when_dead_bit)))
	{
		m_maximum_rigid_body_size = build_physics_model_component(false, false, true);
		if (get_rigid_body_count() == 0)
		{
			clear_rigid_bodies();
			build_character_component(&definition->biped.physics, &biped->biped.physics, _havok_group_bipeds, _havok_group_dead_bipeds, crouching, is_dead);
		}
		else
		{
			SET_BIT(m_flags, _automatic_conveyor_motion_disabled_bit, true);
		}
	}
	else
	{
		build_character_component(&definition->biped.physics, &biped->biped.physics, _havok_group_bipeds,
			biped->biped.relaxation_state == _biped_relaxation_state_finished ? _havok_group_ragdoll_bipeds : _havok_group_dead_bipeds, crouching, is_dead);
	}
}

real c_havok_contact_point::get_distance() const
{
	return m_distance;
}

real c_havok_contact_point::get_instantaneous_acceleration_applied() const
{
	return m_instantaneous_acceleration_applied;
}

real_point3d const *c_havok_contact_point::get_position() const
{
	return &m_position;
}

real_vector3d const *c_havok_contact_point::get_normal() const
{
	return &m_normal;
}

bool c_havok_contact_point::is_surface_climbable() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_climbable_bit);
}

bool c_havok_contact_point::is_physics_only_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_invisible_bit);
}

bool c_havok_contact_point::is_conveyor_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_conveyor_bit);
}

bool c_havok_contact_point::is_breakable_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_breakable_bit);
}

long c_havok_contact_point::get_contact_point_object_index() const
{
	return m_contact_point_object_index;
}

long c_havok_contact_point::get_contact_havok_component_index() const
{
	return m_contact_havok_component_index;
}

long c_havok_contact_point::get_contact_surfce_index() const
{
	return m_surface_index;
}

void havok_components_initialize_global_allocations()
{
	match_assert(THIS_FILE, 117, g_havok_component_data == NULL);
	g_havok_component_data = data_new("havok components", c_havok_component::k_maximum_havok_component_count, sizeof(c_havok_component), k_havok_component_alignment_bits, THIS_FILE, 119, g_normal_allocation);
	match_assert(THIS_FILE, 121, g_havok_component_data!=NULL);
	match_assert(THIS_FILE, 122, DATA_ARRAY_GET_DATA(g_havok_component_data)==align_pointer(DATA_ARRAY_GET_DATA(g_havok_component_data), k_havok_component_alignment_bits));
}

void havok_components_dispose_global_allocations()
{
	match_assert(THIS_FILE, 130, g_havok_component_data != NULL);
	data_dispose(g_havok_component_data, THIS_FILE, 132);
	g_havok_component_data = NULL;
}

void havok_components_dispose_from_old_map()
{
	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		havok_component_get(iterator.get_index())->~c_havok_component();
	}
	data_make_invalid(g_havok_component_data);
}

void DEBUG_validate_havok_components()
{
	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		c_havok_component *havok_component = iterator.get_datum();
		havok_component->DEBUG_validate();
	}
}

void havok_components_disconnect_from_havok_world()
{
	match_assert(THIS_FILE, 200, havok_can_modify_state());

	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		c_havok_component *havok_component = iterator.get_datum();
		if (havok_component->is_connected_to_world())
		{
			havok_component->disconnect_from_havok_world();
		}
	}
}

long havok_component_new(long object_index)
{
	long havok_component_index = datum_new(g_havok_component_data);
	match_assert(THIS_FILE, 336, havok_can_modify_state());

	c_havok_component *havok_component = havok_component_get(havok_component_index);
	new (havok_component) c_havok_component(object_index);
	match_vassert(THIS_FILE, 342, (reinterpret_cast<size_t>(havok_component)&k_havok_component_alignment_mask) == 0, "(reinterpret_cast<long>(havok_component)&k_havok_component_alignment_mask) == 0");

	havok_notify_havok_component_created(object_index);
	return havok_component_index;
}

void havok_component_construct_rigid_bodies(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	object_header_datum const *object_header = DATUM_GET(object_header_data, havok_component->get_object_index(), object_header_datum);
	object_datum const *object = object_header_get_datum(object_header);
	bool const active = TEST_BIT(object_header->flags, _object_header_active_bit);

	match_assert(THIS_FILE, 357, havok_can_modify_state());
	match_assert(THIS_FILE, 358, havok_component->get_rigid_body_count() == 0);

	switch (object->object.object_identifier.get_type())
	{
	case _object_type_crate:
		havok_component->build_crate_component();
		break;
	case _object_type_biped:
		havok_component->build_biped_component();
		break;
	case _object_type_creature:
		havok_component->build_creature_component();
		break;
	case _object_type_machine:
		havok_component->build_machine_component();
		break;
	case _object_type_vehicle:
		havok_component->build_vehicle_component();
		break;
	default:
		match_unreachable(THIS_FILE, 383);
		break;
	}

	havok_object_set_velocities(havok_component->get_object_index(), &object->object.translational_velocity, &object->object.angular_velocity, false);
	SET_BIT(havok_component->m_flags, c_havok_component::_records_contact_points_bit, true);
	SET_BIT(havok_component->m_flags, c_havok_component::_was_constructed_active_bit, active);
	havok_component->DEBUG_validate();
}

void havok_component_delete(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	long object_index = havok_component->get_object_index();
	match_assert(THIS_FILE, 408, havok_can_modify_state());

	havok_component->~c_havok_component();
	datum_delete(g_havok_component_data, havok_component_index);
	havok_notify_havok_component_deleted(object_index);
}

long c_havok_component::get_last_back_step_tick() const
{
	return m_last_back_step_tick;
}

real_vector3d const *c_havok_component::get_rigid_body_pre_simulation_linear_velocity(long rigid_body_index)
{
	match_assert(THIS_FILE, 1984, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_linear_velocity();
}

real_vector3d const *c_havok_component::get_rigid_body_pre_simulation_angular_velocity(long rigid_body_index)
{
	match_assert(THIS_FILE, 1994, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_angular_velocity();
}

real_point3d const *c_havok_component::get_rigid_body_pre_simulation_position(long rigid_body_index)
{
	match_assert(THIS_FILE, 2004, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_position();
}

bool c_havok_component::rigid_body_plays_impact_effects(long rigid_body_index)
{
	match_assert(THIS_FILE, 2024, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->plays_impact_effects();
}

void c_havok_component::build_crate_component()
{
	crate_datum *crate = crate_get(get_object_index());
	match_assert(THIS_FILE, 4642, havok_can_modify_state());

	m_maximum_rigid_body_size = build_physics_model_component(false, false, true);
	crate->crate.flags.set(_crate_non_collidable_bit, get_maximum_rigid_body_size() <= _rigid_body_size_tiny);
}

void c_havok_component::save_rigid_body_state(s_havok_component_rigid_body_state *state)
{
	memset(&state->m_valid_bitvector, 0, sizeof(state->m_valid_bitvector));
	match_assert(THIS_FILE, 2596, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			if (physics_model_rigid_body_index >= 0 && physics_model_rigid_body_index < k_maximum_rigid_bodies_per_physics_model)
			{
				state->m_valid_bitvector.set(physics_model_rigid_body_index, true);
				get_rigid_body_transform(rigid_body_index, &state->initial_rigid_body_transforms[physics_model_rigid_body_index]);
				get_rigid_body_linear_velocity(rigid_body_index, &state->initial_rigid_body_linear_velocities[physics_model_rigid_body_index]);
				get_rigid_body_angular_velocity(rigid_body_index, &state->initial_rigid_body_angular_velocities[physics_model_rigid_body_index]);
			}
		}
	}
}

void c_havok_component::restore_rigid_body_state(s_havok_component_rigid_body_state const *state)
{
	match_assert(THIS_FILE, 2622, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			if (physics_model_rigid_body_index >= 0 && physics_model_rigid_body_index < k_maximum_rigid_bodies_per_physics_model && state->m_valid_bitvector.test(physics_model_rigid_body_index))
			{
				set_rigid_body_transform(rigid_body_index, &state->initial_rigid_body_transforms[physics_model_rigid_body_index]);
				set_rigid_body_linear_velocity(rigid_body_index, &state->initial_rigid_body_linear_velocities[physics_model_rigid_body_index]);
				set_rigid_body_angular_velocity(rigid_body_index, &state->initial_rigid_body_angular_velocities[physics_model_rigid_body_index]);
			}
		}
	}
}

bool c_havok_component::make_space_for_new_impact(real score, long rigid_body_index)
{
	long index_to_delete = NONE;
	bool has_space = false;

	match_assert(THIS_FILE, 4582, havok_can_modify_state());

	if (rigid_body_index == NONE || rigid_body_plays_impact_effects(rigid_body_index))
	{
		if (get_impact_count() == k_maximum_impacts_per_havok_component)
		{
			for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
			{
				c_impact *impact = impact_get(get_impact_datum_index(impact_index));
				if (impact->get_score() > score)
				{
					index_to_delete = impact_index;
				}
			}
		}

		if (get_impact_count() < k_maximum_impacts_per_havok_component || index_to_delete != NONE)
		{
			match_assert(THIS_FILE, 4604, g_impact_data != NULL);
			match_assert(THIS_FILE, 4605, g_impact_data->maximum_count == c_impact::k_maximum_impact_count);
			match_assert(THIS_FILE, 4606, IN_RANGE(g_impact_data->actual_count, 0, c_impact::k_maximum_impact_count));

			if (index_to_delete != NONE)
			{
				impact_delete(get_impact_datum_index(index_to_delete));

				match_assert(THIS_FILE, 4612, get_impact_count()<c_impact::k_maximum_impact_count);
			}
			else if (g_impact_data->actual_count == c_impact::k_maximum_impact_count)
			{
				long datum_index_to_delete = impacts_get_highest_score_datum_index();
				if (datum_index_to_delete != NONE)
				{
					c_impact *impact = impact_get(datum_index_to_delete);
					if (impact->get_score() > score)
					{
						impact_delete(datum_index_to_delete);
						impacts_pop_highest_score_datum_index();
					}
				}
			}

			has_space = g_impact_data->actual_count < c_impact::k_maximum_impact_count && get_impact_count() < k_maximum_impacts_per_havok_component;
		}
	}

	return has_space;
}

c_havok_component::e_conveyor_belt_state c_havok_component::get_rigid_body_conveyor_belt_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 2062, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	return m_havok_rigid_bodies[rigid_body_index].get_conveyor_belt_state();
}

struct s_simulation_island_layout
{
	byte unknown00[0xF0];
	long flags_update_time;
	short flags;
};

struct s_rigid_body_motion_layout
{
	byte unknown00[0x68];
	s_motion_velocity_layout const *motion;
	byte fixed;
	byte unknown71[7];
	s_simulation_island_layout *island;
};

static_assert(offsetof(s_rigid_body_motion_layout, island) == 0x78);
static_assert(offsetof(s_motion_velocity_layout, position) == 0xC0);
static_assert(offsetof(s_motion_velocity_layout, center_of_mass) == 0x80);
static_assert(offsetof(s_simulation_island_layout, flags_update_time) == 0xF0);
static_assert(offsetof(s_simulation_island_layout, flags) == 0xF4);

static_assert(offsetof(s_rigid_body_motion_layout, motion) == 0x68);
static_assert(offsetof(s_rigid_body_motion_layout, fixed) == 0x70);

hkRigidBody *c_havok_component::get_rigid_body(long rigid_body_index)
{
	match_assert(HAVOK_COMPONENT_H, 654, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	return m_havok_rigid_bodies[rigid_body_index].get_rigid_body();
}

void c_havok_component::get_rigid_body_linear_velocity(long rigid_body_index, real_vector3d *linear_velocity)
{
	match_assert(THIS_FILE, 1882, linear_velocity!=NULL);

	if (!reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index))->fixed)
	{
		s_rigid_body_motion_layout const *body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_vector3d_from_hkVector4(linear_velocity, reinterpret_cast<hkVector4 const *>(body->motion->linear_velocity));
	}
	else
	{
		*linear_velocity = *global_zero_vector3d;
	}
}

void c_havok_component::get_rigid_body_angular_velocity(long rigid_body_index, real_vector3d *angular_velocity)
{
	match_assert(THIS_FILE, 1927, angular_velocity!=NULL);

	if (!reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index))->fixed)
	{
		s_rigid_body_motion_layout const *body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_vector3d_from_hkVector4(angular_velocity, reinterpret_cast<hkVector4 const *>(body->motion->angular_velocity));
	}
	else
	{
		*angular_velocity = *global_zero_vector3d;
	}
}

__forceinline bool c_havok_component::c_rigid_body::is_fixed() const
{
	match_assert(THIS_FILE, 6610, m_rigid_body!=NULL);
	return reinterpret_cast<s_rigid_body_motion_layout const *>(m_rigid_body)->fixed != 0;
}

__forceinline bool c_havok_component::c_rigid_body::is_keyframed() const
{
	match_assert(THIS_FILE, 6618, m_rigid_body!=NULL);
	s_motion_velocity_layout const *motion = reinterpret_cast<s_rigid_body_motion_layout const *>(m_rigid_body)->motion;
	enum { k_motion_keyframed = 6 };
	return motion->get_motion_type() == k_motion_keyframed;
}

void c_havok_component::get_rigid_body_position(long rigid_body_index, real_point3d *position)
{
	if (has_phantom_transform())
	{
		match_assert(THIS_FILE, 1804, position!=NULL);

		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		*position = matrix.position;
	}
	else
	{
		s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_point3d_from_hkVector4(position, reinterpret_cast<hkVector4 const *>(rigid_body->motion->position));
	}
}

void c_havok_component::get_rigid_body_center_of_mass(long rigid_body_index, real_point3d *center_of_mass)
{
	s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
	real_point3d_from_hkVector4(center_of_mass, reinterpret_cast<hkVector4 const *>(rigid_body->motion->center_of_mass));
}

void c_havok_component::get_rigid_body_world_center_of_mass(long rigid_body_index, real_point3d *center_of_mass)
{
	match_assert(THIS_FILE, 1966, center_of_mass!=NULL);

	s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
	real_point3d_from_hkVector4(center_of_mass, reinterpret_cast<hkVector4 const *>(rigid_body->motion->center_of_mass));
}

bool c_havok_component::get_rigid_body_is_fixed(long rigid_body_index)
{
	match_assert(THIS_FILE, 2034, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->is_fixed();
}

bool c_havok_component::get_rigid_body_is_keyframed(long rigid_body_index)
{
	match_assert(THIS_FILE, 2044, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->is_keyframed();
}

void c_havok_component::set_rigid_body_simulation_island_flag(long rigid_body_index, long flag, bool value)
{
	s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
	s_simulation_island_layout *simulation_island = rigid_body->island;
	match_assert(THIS_FILE, 2192, havok_can_modify_state());

	if (simulation_island != NULL)
	{
		if (simulation_island->flags_update_time != game_time_get())
		{
			simulation_island->flags = 0;
		}
		SET_BIT(simulation_island->flags, flag, value);
		simulation_island->flags_update_time = game_time_get();
	}
}

void havok_components_initialize()
{
}

void havok_components_dispose()
{
}

hkConstraint *c_havok_component::c_constraint::get_constraint()
{
	match_assert(HAVOK_COMPONENT_H, 1026, m_constraint!=NULL);
	return m_constraint;
}

enum e_havok_property
{
	_havok_property_havok_component_index = 0x2001,
	_havok_property_havok_component_rigid_body_index,
	_havok_property_surface_velocity_vector
};

__declspec(noinline) long havok_entity_get_havok_component_index(hkEntity const *entity)
{
	match_assert(THIS_FILE, 421, havok_can_modify_state());
	match_assert(THIS_FILE, 422, entity != NULL);

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_index)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	return property_value.asInt;
}

void havok_entity_set_havok_component_index(hkEntity *entity, long havok_component_index)
{
	match_assert(THIS_FILE, 435, havok_can_modify_state());

	s_entity_property_value hk_property_value;
	hk_property_value.asInt = havok_component_index;
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_index)
		{
			entity->removeProperty(_havok_property_havok_component_index);
			break;
		}
	}
	entity->addProperty(_havok_property_havok_component_index, hk_property_value);
}

__declspec(noinline) long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity)
{
	match_assert(THIS_FILE, 452, entity != NULL);
	match_assert(THIS_FILE, 453, havok_can_modify_state());

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_rigid_body_index)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	return property_value.asInt;
}

hkVector4 const *__cdecl havok_entity_get_surface_velocity_vector(hkEntity const *entity)
{
	match_assert(THIS_FILE, 485, entity != NULL);
	match_assert(THIS_FILE, 486, havok_can_modify_state());

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_surface_velocity_vector)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	match_assert(THIS_FILE, 492, !is_havok_environment_rigid_body(static_cast<const hkRigidBody *>(entity)));
	match_assert(THIS_FILE, 494, property_value.asPtr==NULL || !havok_component_get(havok_entity_get_havok_component_index(entity))->automatic_conveyor_motion_disabled());
	return static_cast<hkVector4 const *>(property_value.asPtr);
}

void havok_entity_set_surface_velocity_vector(hkEntity *entity, hkVector4 *surface_velocity)
{
	match_assert(THIS_FILE, 507, havok_can_modify_state());

	s_entity_property_value hk_property_value;
	hk_property_value.asPtr = surface_velocity;
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_surface_velocity_vector)
		{
			entity->removeProperty(_havok_property_surface_velocity_vector);
			break;
		}
	}
	entity->addProperty(_havok_property_surface_velocity_vector, hk_property_value);
}

bool c_havok_component::is_active()
{
	bool active = false;
	match_assert(THIS_FILE, 2649, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		if (rigid_body->isActive().value != 0)
		{
			active = true;
			break;
		}
	}
	return active;
}

bool c_havok_component::is_active(long rigid_body_index)
{
	match_assert(THIS_FILE, 2669, havok_can_modify_state());
	return get_rigid_body(rigid_body_index)->isActive().value != 0;
}

__declspec(noinline) bool c_havok_component::is_connected_to_world()
{
	match_assert(THIS_FILE, 2566, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		match_assert(HAVOK_COMPONENT_H, 654, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
		hkRigidBody *rigid_body = m_havok_rigid_bodies[rigid_body_index].get_rigid_body();
		if (TEST_BIT(m_flags, _connected_to_world_bit))
		{
			match_vassert(THIS_FILE, 2576, rigid_body->simulation_island != NULL, "rigid_body->getSimulationIsland() != NULL");
		}
		else
		{
			match_vassert(THIS_FILE, 2580, rigid_body->simulation_island == NULL, "rigid_body->getSimulationIsland() == NULL");
		}
	}

	match_vassert(THIS_FILE, 2584, TEST_BIT(m_flags, _connected_to_world_bit)==object_get(get_object_index())->object.physics_flags.test(_object_connected_to_physics_bit), "TEST_BIT(m_flags, _connected_to_world_bit)==TEST_FLAG(object_get(get_object_index())->object.physics_flags, _object_connected_to_physics_bit)");
	return TEST_BIT(m_flags, _connected_to_world_bit);
}

void c_havok_component::notify_velocity_clipped(real change_in_speed, long rigid_body_index, hkContactPointAddedEvent *event)
{
	match_assert(THIS_FILE, 922, havok_can_modify_state());
	match_assert(THIS_FILE, 923, event!=NULL);

	short const count = 2;
	real restitutions[count];
	for (long body_index = 0; body_index < count; body_index++)
	{
		hkCdBody const *body = body_index == 0 ? event->body_a : event->body_b;
		hkCdBody const *root = body;
		while (root->parent)
		{
			root = root->parent;
		}
		hkCollidable const *collidable = reinterpret_cast<hkCollidable const *>(root);
		hkRigidBody const *rigid_body = collidable->type == 1 ? collidable->rigid_body : NULL;
		hkShape const *shape = body->shape;
		c_global_material_type global_material_type;
		real friction;
		calculate_havok_shape_properties(shape, rigid_body, &friction, &restitutions[body_index], &global_material_type);
	}

	{
		real combined_restitution = sqrtf(restitutions[0] * restitutions[1]);
		change_in_speed *= combined_restitution;
		if (change_in_speed > m_last_velocity_clipped_change_in_speed || !is_last_velocity_clipping_active())
		{
			m_last_velocity_clipped_change_in_speed = change_in_speed;
		}
	}
	m_last_velocity_clipped_tick = game_time_get();
}

object_datum *object_header_get_datum(object_header_datum *object_header);

bool entity_belongs_in_phantom(long havok_component_index, long body_havok_component_index, long body_rigid_body_index, long physics_model_material_index)
{
	bool in_phantom = false;

	match_assert(THIS_FILE, 2790, havok_can_modify_state());

	if (body_havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		object_datum *object = object_get(havok_component->get_object_index());
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
		match_assert(THIS_FILE, 2800, material);
		s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		object_header_datum *body_object_header = DATUM_GET(object_header_data, body_havok_component->get_object_index(), object_header_datum);
		object_datum *body_object = object_header_get_datum(body_object_header);
		e_rigid_body_size rigid_body_size = body_havok_component->get_maximum_rigid_body_size();
		bool is_player = (FLAG(body_object_header->type) & _object_mask_unit) && unit_get(body_havok_component->get_object_index())->unit.player_index != NONE ? true : false;
		bool is_dead_biped = (FLAG(body_object_header->type) & _object_mask_biped) && body_object->object.damage_flags.test(_object_dead_bit) ? true : false;

		if (rigid_body_size == _rigid_body_size_default || IN_RANGE(rigid_body_size, phantom_type->minimum_physics_size, phantom_type->maximum_physics_size))
		{
			if ((!is_player || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_players_bit)) &&
				(is_player || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_nonplayers_bit)) &&
				(!is_dead_biped || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_dead_bipeds_bit)) &&
				!TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_first_object_type_bit + body_object_header->type))
			{
				in_phantom = true;
			}
		}
	}

	return in_phantom;
}

#include <xmmintrin.h>
extern "C" __m128 _mm_mul_ps(__m128, __m128);
extern "C" __m128 _mm_shuffle_ps(__m128, __m128, int);

struct hkSimpleShapePhantomCinfo;
class hkPhantom : public hkReferencedObject
{
public:
	static void *operator new(size_t size)
	{
		return havok_allocate_referenced_object(size, k_havok_memory_class_phantom);
	}

	static void operator delete(void *phantom)
	{
		havok_free_referenced_object(phantom, k_havok_memory_class_phantom);
	}
};

class hkSimpleShapePhantom : public hkPhantom
{
public:
	hkSimpleShapePhantom(hkSimpleShapePhantomCinfo const &construction_info);

	void setTransform(hkTransform const &transform);

	byte unknown10[0x100 - 0x10];
};
static_assert(sizeof(hkSimpleShapePhantom) == 0x100);

struct alignas(16) s_hk_vector4_local
{
	real x;
	real y;
	real z;
	real w;

	s_hk_vector4_local() {}

	void mul4(real const &s)
	{
		__m128 v = _mm_set_ss(s);
		*reinterpret_cast<__m128 *>(this) = _mm_mul_ps(*reinterpret_cast<__m128 const *>(this), _mm_shuffle_ps(v, v, 0));
	}
};

struct alignas(16) s_hk_matrix3_local
{
	s_hk_vector4_local col0;
	s_hk_vector4_local col1;
	s_hk_vector4_local col2;

	s_hk_matrix3_local() {}
};

struct alignas(16) s_hk_transform_local
{
	s_hk_matrix3_local rotation;
	s_hk_vector4_local translation;

	s_hk_transform_local() {}
};

struct s_havok_motion_full
{
	virtual void vslot_00() = 0;
	virtual void vslot_08() = 0;
	virtual void vslot_10() = 0;
	virtual void vslot_18() = 0;
	virtual void vslot_20() = 0;
	virtual void vslot_28() = 0;
	virtual long get_motion_type() const = 0;
	virtual void vslot_38() = 0;
	virtual void vslot_40() = 0;
	virtual void getInertiaLocal(hkMatrix3 &inertia) = 0;
	virtual void vslot_50() = 0;
	virtual void vslot_58() = 0;
	virtual void vslot_60() = 0;
	virtual void getInertiaInvLocal(hkMatrix3 &inertia) = 0;
	virtual void vslot_70() = 0;
	virtual void vslot_78() = 0;
	virtual void vslot_80() = 0;
	virtual void vslot_88() = 0;
	virtual void vslot_90() = 0;
	virtual void vslot_98() = 0;
	virtual void setLinearVelocity(hkVector4 const &vel) = 0;
	virtual void setAngularVelocity(hkVector4 const &vel) = 0;
	virtual void getPointVelocity(hkVector4 const &point, hkVector4 &vel_out) const = 0;
	virtual void vslot_b8() = 0;
	virtual void applyPointImpulse(hkVector4 const &impulse, hkVector4 const &point) = 0;

	byte unknown08[0x3c - 0x08];
	real inv_mass;
	byte unknown40[0x50 - 0x40];
	byte linear_velocity[0x10];
	byte angular_velocity[0x10];
	byte unknown70[0x10];
	byte center_of_mass[0x10];
	byte unknown90[0x30];
	byte position[0x10];

	real get_mass() const
	{
		return inv_mass != 0.0f ? 1.0f / inv_mass : 0.0f;
	}
};

static_assert(offsetof(s_havok_motion_full, inv_mass) == 0x3c);
static_assert(offsetof(s_havok_motion_full, linear_velocity) == 0x50);
static_assert(offsetof(s_havok_motion_full, angular_velocity) == 0x60);
static_assert(offsetof(s_havok_motion_full, center_of_mass) == 0x80);
static_assert(offsetof(s_havok_motion_full, position) == 0xc0);

struct s_havok_rigid_body_full
{
	byte unknown00[0x18];
	hkShape const *shape;
	byte unknown20[0x68 - 0x20];
	s_havok_motion_full *motion;
	byte fixed;
	byte unknown71[7];
	hkSimulationIsland *simulation_island;
};

static_assert(offsetof(s_havok_rigid_body_full, shape) == 0x18);
static_assert(offsetof(s_havok_rigid_body_full, motion) == 0x68);
static_assert(offsetof(s_havok_rigid_body_full, fixed) == 0x70);
static_assert(offsetof(s_havok_rigid_body_full, simulation_island) == 0x78);

// External Havok / havok_utilities declarations (already in DLL)
void matrix3x3_from_hkMatrix3(real_matrix3x3 *matrix, hkMatrix3 const *hk_matrix);
void hkTransform_from_matrix4x3(hkTransform *transform, real_matrix4x3 const *matrix);
real calculate_havok_shape_bounding_sphere_radius(hkShape const *shape);
void hkVector4_from_real_point3d(hkVector4 *vector, real_point3d const *point);
void hkVector4_from_real_vector3d(hkVector4 *vector, real_vector3d const *src);

void c_havok_component::get_rigid_body_inverse_inertia_tensor(long rigid_body_index, real_matrix3x3 *inverse_inertia_tensor)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	s_hk_matrix3_local havok_inverse_inertia;
	reinterpret_cast<s_havok_rigid_body_full *>(rigid_body)->motion->getInertiaInvLocal(*reinterpret_cast<hkMatrix3 *>(&havok_inverse_inertia));
	matrix3x3_from_hkMatrix3(inverse_inertia_tensor, reinterpret_cast<hkMatrix3 const *>(&havok_inverse_inertia));
}

void c_havok_component::get_rigid_body_inertia_tensor(long rigid_body_index, real_matrix3x3 *inertia_tensor)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	s_hk_matrix3_local havok_inertia;
	reinterpret_cast<s_havok_rigid_body_full *>(rigid_body)->motion->getInertiaLocal(*reinterpret_cast<hkMatrix3 *>(&havok_inertia));
	matrix3x3_from_hkMatrix3(inertia_tensor, reinterpret_cast<hkMatrix3 const *>(&havok_inertia));
}

bool c_havok_component::rigid_body_is_shape_current_shape(long rigid_body_index, hkShape const *shape)
{
	s_havok_rigid_body_full const *rigid_body = reinterpret_cast<s_havok_rigid_body_full const *>(get_rigid_body(rigid_body_index));
	if (rigid_body->shape->getType() == HK_SHAPE_UTILITY_CONVEX_SWEEP)
	{
		hkConvexSweepShape const *sweep_shape = static_cast<hkConvexSweepShape const *>(rigid_body->shape);
		return sweep_shape == shape || sweep_shape->getChildShape() == shape;
	}
	else
	{
		return rigid_body->shape == shape;
	}
}

hkRigidBody *c_havok_component::DEBUG_get_rigid_body(long rigid_body_index)
{
	return get_rigid_body(rigid_body_index);
}

hkSimpleShapePhantom *c_havok_component::get_simple_shape_phantom()
{
	return is_connected_to_world() ? m_simple_shape_phantom : NULL;
}

hkAabbPhantom *c_havok_component::get_aabb_phantom()
{
	return is_connected_to_world() ? m_aabb_phantom : NULL;
}

/* the name is ours */
long c_havok_component::get_body_in_phantom_count() const
{
	if (!m_bodies_in_phantom)
	{
		return 0;
	}

	return m_bodies_in_phantom->getSize();
}

real c_havok_component::rigid_body_calculate_radius(long rigid_body_index)
{
	match_assert(THIS_FILE, 2298, havok_can_modify_state());
	return calculate_havok_shape_bounding_sphere_radius(reinterpret_cast<s_havok_rigid_body_full *>(get_rigid_body(rigid_body_index))->shape);
}

void c_havok_component::move_simple_shape_phantom(real_matrix4x3 const *matrix)
{
	match_assert(THIS_FILE, 882, havok_can_modify_state());

	if (m_simple_shape_phantom != NULL)
	{
		s_hk_transform_local havok_transform;
		hkTransform_from_matrix4x3(reinterpret_cast<hkTransform *>(&havok_transform), matrix);
		m_simple_shape_phantom->setTransform(*reinterpret_cast<hkTransform const *>(&havok_transform));
	}
}

void c_havok_component::get_rigid_body_linear_velocity_at_point(long rigid_body_index, real_vector3d *linear_velocity, real_point3d const *world_point)
{
	match_assert(THIS_FILE, 1901, linear_velocity != NULL);

	if (!reinterpret_cast<s_havok_rigid_body_full *>(get_rigid_body(rigid_body_index))->fixed)
	{
		match_assert(THIS_FILE, 1905, world_point != NULL);

		s_hk_vector4_local havok_result;
		s_hk_vector4_local havok_world_point;
		hkVector4_from_real_point3d(reinterpret_cast<hkVector4 *>(&havok_world_point), world_point);
		reinterpret_cast<s_havok_rigid_body_full *>(get_rigid_body(rigid_body_index))->motion->getPointVelocity(
			*reinterpret_cast<hkVector4 const *>(&havok_world_point),
			*reinterpret_cast<hkVector4 *>(&havok_result));
		real_vector3d_from_hkVector4(linear_velocity, reinterpret_cast<hkVector4 const *>(&havok_result));
	}
	else
	{
		*linear_velocity = *global_zero_vector3d;
	}
}

void c_havok_component::rigid_body_apply_acceleration(long rigid_body_index, real_vector3d const *acceleration)
{
	match_assert(THIS_FILE, 2238, havok_can_modify_state());
	match_assert(THIS_FILE, 2239, acceleration);

	real_vector3d linear_velocity;
	get_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
	add_vectors3d(&linear_velocity, acceleration, &linear_velocity);
	set_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
}

__declspec(noinline) void c_havok_component::update_rigid_body_pre_simulation_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 315, havok_can_modify_state());
	match_assert(THIS_FILE, 316, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body_state = &m_havok_rigid_bodies[rigid_body_index];
	real_point3d position;
	real_vector3d linear_velocity;
	real_vector3d angular_velocity;

	if (has_phantom_transform())
	{
		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		position = matrix.position;
	}
	else
	{
		s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_point3d_from_hkVector4(&position, reinterpret_cast<hkVector4 const *>(rigid_body->motion->position));
	}

	if (!reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index))->fixed)
	{
		s_rigid_body_motion_layout const *body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_vector3d_from_hkVector4(&linear_velocity, reinterpret_cast<hkVector4 const *>(body->motion->linear_velocity));
	}
	else
	{
		linear_velocity = *global_zero_vector3d;
	}

	if (!reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index))->fixed)
	{
		s_rigid_body_motion_layout const *body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_vector3d_from_hkVector4(&angular_velocity, reinterpret_cast<hkVector4 const *>(body->motion->angular_velocity));
	}
	else
	{
		angular_velocity = *global_zero_vector3d;
	}

	rigid_body_state->set_pre_simulation_state(&position, &linear_velocity, &angular_velocity);
}

struct s_physics_model_node_local
{
	byte unknown00[6];
	short parent_node_index;
	byte unknown08[4];
};
static_assert(sizeof(s_physics_model_node_local) == 0xC);

long c_havok_component::calculate_rigid_body_index_from_node_index(long node_index)
{
	object_datum *object = object_get(get_object_index());
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 991, object_definition);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	match_assert(THIS_FILE, 993, model_definition);
	s_physics_model_definition *physics_model_definition = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model_definition->physics_model.index);
	match_assert(THIS_FILE, 995, physics_model_definition);
	long physics_model_rigid_body_parent_of_node_index = NONE;

	match_assert(THIS_FILE, 998, havok_can_modify_state());

	if (node_index < physics_model_definition->nodes.count)
	{
		long current_node_index = node_index;
		s_physics_model_node_local *physics_model_node = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->nodes, current_node_index, s_physics_model_node_local);
		do
		{
			for (long rigid_body_index = 0; rigid_body_index < physics_model_definition->rigid_bodies.count; rigid_body_index++)
			{
				s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
				if (physics_model_rigid_body->node_index == current_node_index)
				{
					physics_model_rigid_body_parent_of_node_index = rigid_body_index;
					break;
				}
			}
			current_node_index = physics_model_node->parent_node_index;
		}
		while (physics_model_node->parent_node_index != NONE && physics_model_rigid_body_parent_of_node_index == NONE);
	}

	if (physics_model_rigid_body_parent_of_node_index == NONE)
	{
		for (long rigid_body_index = 0; rigid_body_index < physics_model_definition->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_definition->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			if (rigid_body->node_index == NONE)
			{
				physics_model_rigid_body_parent_of_node_index = rigid_body_index;
				break;
			}
		}
	}

	long result_rigid_body_index = NONE;
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
		{
			long physics_model_rigid_body_iterator_index = get_physics_model_rigid_body_index(rigid_body_index, index);
			if (get_physics_model_rigid_body_index(rigid_body_index, index) == physics_model_rigid_body_iterator_index)
			{
				result_rigid_body_index = rigid_body_index;
				break;
			}
		}
	}
	return result_rigid_body_index;
}

void c_havok_component::notify_entity_entered_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index)
{
	match_assert(THIS_FILE, 2829, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2830, havok_can_modify_state());

	long body_havok_component_index = havok_entity_get_havok_component_index(entity);
	long body_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(entity);
	if (body_havok_component_index != NONE && body_havok_component_index != havok_component_index && entity_belongs_in_phantom(havok_component_index, body_havok_component_index, body_rigid_body_index, physics_model_material_index))
	{
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		long body_object_index = body_havok_component->get_object_index();
		if (!m_bodies_in_phantom)
		{
			m_bodies_in_phantom = new hkArray<s_body_in_phantom>();
		}

		match_assert(THIS_FILE, 2848, m_bodies_in_phantom!=NULL);

		hkArray<s_body_in_phantom> *bodies_in_phantom = m_bodies_in_phantom;
		s_body_in_phantom *matching_body = NULL;
		for (long body_index = 0; body_index < bodies_in_phantom->getSize(); body_index++)
		{
			s_body_in_phantom *body = &(*bodies_in_phantom)[body_index];
			if (body->object_index == body_object_index && body->self_rigid_body_index == rigid_body_index && body->rigid_body_index == body_rigid_body_index && body->physics_model_material_index == physics_model_material_index)
			{
				matching_body = body;
				break;
			}
		}

		if (!matching_body)
		{
			object_datum *object = object_get(get_object_index());
			struct object_definition *definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
			s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
			matching_body = &bodies_in_phantom->expandOne();

			match_assert(THIS_FILE, 2880, IN_RANGE(physics_model_material_index, 0, CHAR_MAX));
			match_assert(THIS_FILE, 2881, IN_RANGE(body_rigid_body_index, 0, CHAR_MAX));

			matching_body->self_rigid_body_index = rigid_body_index;
			matching_body->physics_model_material_index = physics_model_material_index;
			matching_body->rigid_body_index = body_rigid_body_index;
			matching_body->reference_count = 0;
			matching_body->object_index = body_object_index;

			if (TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_localizes_physics_bit) && (FLAG(object_get_type(body_object_index)) & _object_mask_biped))
			{
				biped_datum *biped = biped_get(body_object_index);
				if (biped->biped.physics.get_localized_physics_object_index() == NONE)
				{
					biped->biped.physics.set_localized_physics_object_index(get_object_index());
				}
			}
		}

		match_assert(THIS_FILE, 2903, matching_body!=NULL);
		match_assert(THIS_FILE, 2904, IN_RANGE(matching_body->reference_count+1, 0, CHAR_MAX));

		matching_body->reference_count++;
	}
}

#include <math.h>

void c_havok_component::scale_constraint_limits(long constraint_index, real scale)
{
	c_constraint *constraint = &m_constraints[constraint_index];
	object_datum *object = object_get(get_object_index());
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 3562, object_definition);
	s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	match_assert(THIS_FILE, 3564, model);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
	real friction = 0.0f;

	match_assert(THIS_FILE, 3568, havok_can_modify_state());

	for (long edge_index = 0; edge_index < physics_model->node_constraint_edges.count; edge_index++)
	{
		s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, edge_index, s_physics_model_node_constraint_edge);
		for (long index = 0; index < edge->constraint_references.count; index++)
		{
			s_physics_model_node_constraint_edge_constraint *edge_constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, index, s_physics_model_node_constraint_edge_constraint);
			if (edge_constraint->constraint_reference.constraint_type == constraint->get_constraint_type() && edge_constraint->constraint_reference.constraint_type_index == constraint->get_constraint_type_index())
			{
				friction = edge_constraint->friction;
				break;
			}
		}
	}

	switch (constraint->get_constraint_type())
	{
	case _physics_model_constraint_type_limited_hinge:
	{
		s_physics_model_limited_hinge_constraint *limited_hinge_definition = TAG_BLOCK_GET_ELEMENT(&physics_model->limited_hinge_constraints, constraint->get_constraint_type_index(), s_physics_model_limited_hinge_constraint);
		match_assert(THIS_FILE, 3593, limited_hinge_definition);
		hkLimitedHingeConstraint *limited_hinge_constraint = reinterpret_cast<hkLimitedHingeConstraint *>(constraint->get_constraint());
		limited_hinge_constraint->setMaxFrictionTorque(scale * (friction != 0.0f ? friction : limited_hinge_definition->limit_friction));
		limited_hinge_constraint->setMinAngularLimit(scale * 0.017453292f * MIN(-limited_hinge_definition->limit_min_angle, -limited_hinge_definition->limit_max_angle));
		limited_hinge_constraint->setMaxAngularLimit(scale * 0.017453292f * MAX(-limited_hinge_definition->limit_min_angle, -limited_hinge_definition->limit_max_angle));
		break;
	}
	case _physics_model_constraint_type_ragdoll:
	{
		s_physics_model_ragdoll_constraint *ragdoll_definition = TAG_BLOCK_GET_ELEMENT(&physics_model->ragdoll_constraints, constraint->get_constraint_type_index(), s_physics_model_ragdoll_constraint);
		match_assert(THIS_FILE, 3605, ragdoll_definition);
		hkRagdollConstraint *ragdoll_constraint = reinterpret_cast<hkRagdollConstraint *>(constraint->get_constraint());
		ragdoll_constraint->setTwistMinAngularLimit(scale * 0.017453292f * MIN(ragdoll_definition->min_twist, ragdoll_definition->max_twist));
		ragdoll_constraint->setTwistMaxAngularLimit(scale * 0.017453292f * MAX(ragdoll_definition->min_twist, ragdoll_definition->max_twist));
		ragdoll_constraint->setPlaneMinAngularLimit(scale * 0.017453292f * MIN(ragdoll_definition->min_plane, ragdoll_definition->max_plane));
		ragdoll_constraint->setPlaneMaxAngularLimit(scale * 0.017453292f * MAX(ragdoll_definition->min_plane, ragdoll_definition->max_plane));
		ragdoll_constraint->setConeMinAngularLimit(scale * 0.017453292f * MAX(ragdoll_definition->min_cone, ragdoll_definition->max_cone));
		ragdoll_constraint->setMaxFrictionTorque(scale * (friction != 0.0f ? friction : ragdoll_definition->max_friction_torque));
		break;
	}
	}
}

void c_havok_component::notify_entity_left_phantom_material(long havok_component_index, long rigid_body_index, hkRigidBody const *phantom_rigid_body, hkEntity const *entity, long physics_model_material_index)
{
	match_assert(THIS_FILE, 2920, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2921, havok_can_modify_state());

	long body_havok_component_index = havok_entity_get_havok_component_index(entity);
	long body_rigid_body_index = havok_entity_get_havok_component_rigid_body_index(entity);
	if (body_havok_component_index != NONE && body_havok_component_index != havok_component_index && m_bodies_in_phantom)
	{
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		long body_object_index = body_havok_component->get_object_index();
		hkArray<s_body_in_phantom> *bodies_in_phantom = m_bodies_in_phantom;
		for (long body_index = 0; body_index < bodies_in_phantom->getSize(); body_index++)
		{
			s_body_in_phantom &body = (*bodies_in_phantom)[body_index];
			if (body.object_index == body_object_index && body.self_rigid_body_index == rigid_body_index && body.rigid_body_index == body_rigid_body_index && body.physics_model_material_index == physics_model_material_index)
			{
				match_assert(THIS_FILE, 2946, IN_RANGE(body.reference_count, 1, CHAR_MAX));

				body.reference_count--;
				if (body.reference_count == 0)
				{
					object_datum *object = object_get(get_object_index());
					struct object_definition *definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
					s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
					s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
					s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
					s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
					bodies_in_phantom->removeAt(body_index);
					if (TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_localizes_physics_bit) && (FLAG(object_get_type(body_object_index)) & _object_mask_biped))
					{
						biped_datum *biped = biped_get(body_object_index);
						if (biped->biped.physics.get_localized_physics_object_index() == get_object_index())
						{
							biped->biped.physics.set_localized_physics_object_index(NONE);
						}
					}
				}
				break;
			}
		}

		if (bodies_in_phantom->getSize() == 0)
		{
			delete m_bodies_in_phantom;
			m_bodies_in_phantom = NULL;
		}
	}
}

long c_havok_component::c_constraint::get_result_count()
{
	match_assert(THIS_FILE, 1487, m_constraint!=NULL);
	match_assert(THIS_FILE, 1488, havok_can_modify_state());
	return m_constraint->getNumSolverResults();
}

real c_havok_component::c_constraint::get_result(long result_index)
{
	match_assert(THIS_FILE, 1496, m_constraint!=NULL);
	match_assert(THIS_FILE, 1497, _tmpl_IN_RANGE<long>(result_index, 0, m_constraint->getNumSolverResults()-1));
	match_assert(THIS_FILE, 1498, havok_can_modify_state());
	return m_constraint->getSolverResults()[result_index].impulse;
}

hkTransform const *c_havok_component::get_phantom_transform() const
{
	match_assert(HAVOK_COMPONENT_H, 889, has_phantom_transform());
	match_assert(HAVOK_COMPONENT_H, 890, get_rigid_body_count() <= 1);
	return reinterpret_cast<hkTransform const *>(m_phantom_transform);
}

real c_havok_component::get_rigid_body_mass(long rigid_body_index)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	return FLOOR(motion_mass(rigid_body->motion->inverse_mass), 1.0f);
}

void c_havok_component::set_rigid_body_transform(long rigid_body_index, real_matrix4x3 const *matrix)
{
	s_transform_storage havok_transform;
	match_assert(THIS_FILE, 2108, havok_can_modify_state());

	hkTransform_from_matrix4x3(reinterpret_cast<hkTransform *>(&havok_transform), matrix);
	set_rigid_body_transform_internal(rigid_body_index, reinterpret_cast<hkTransform const *>(&havok_transform));
}

__declspec(noinline) void c_havok_component::set_rigid_body_linear_velocity(long rigid_body_index, real_vector3d const *linear_velocity)
{
	hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
	match_assert(THIS_FILE, 2153, havok_can_modify_state());

	if (!rigid_body->fixed)
	{
		s_vector_storage havok_linear_velocity;
		hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(&havok_linear_velocity), linear_velocity);
		if (!rigid_body->isActive().value && rigid_body->simulation_island)
		{
			rigid_body->activate();
		}
		rigid_body->motion->set_linear_velocity(reinterpret_cast<hkVector4 const &>(havok_linear_velocity));
	}
}

__declspec(noinline) void c_havok_component::set_rigid_body_angular_velocity(long rigid_body_index, real_vector3d const *angular_velocity)
{
	match_assert(THIS_FILE, 2170, havok_can_modify_state());

	if (!has_infinite_inertia_tensor() && !get_rigid_body(rigid_body_index)->fixed)
	{
		s_vector_storage havok_angular_velocity;
		hkVector4_from_real_vector3d(reinterpret_cast<hkVector4 *>(&havok_angular_velocity), angular_velocity);
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		if (!rigid_body->isActive().value && rigid_body->simulation_island)
		{
			rigid_body->activate();
		}
		rigid_body->motion->set_angular_velocity(reinterpret_cast<hkVector4 const &>(havok_angular_velocity));
	}
}

class alignas(16) hkVector4
{
public:
	hkVector4() {}

	hkVector4(real x, real y, real z, real w) :
		m_x(x),
		m_y(y),
		m_z(z),
		m_w(w)
	{
	}

	hkVector4(hkVector4 const &vector) :
		m_x(vector.m_x),
		m_y(vector.m_y),
		m_z(vector.m_z),
		m_w(vector.m_w)
	{
	}

	hkVector4 &operator=(hkVector4 const &vector)
	{
		m_x = vector.m_x;
		m_y = vector.m_y;
		m_z = vector.m_z;
		m_w = vector.m_w;
		return *this;
	}

	void setZero4()
	{
		m_x = m_y = m_z = m_w = 0.0f;
	}

	void set(real x, real y, real z, real w)
	{
		m_x = x;
		m_y = y;
		m_z = z;
		m_w = w;
	}

	void setAdd4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		*this = hkVector4(vector_a.m_x + vector_b.m_x, vector_a.m_y + vector_b.m_y, vector_a.m_z + vector_b.m_z, vector_a.m_w + vector_b.m_w);
	}

	void setSub4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		*this = hkVector4(vector_a.m_x - vector_b.m_x, vector_a.m_y - vector_b.m_y, vector_a.m_z - vector_b.m_z, vector_a.m_w - vector_b.m_w);
	}

	void setMin4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		m_x = MIN(vector_b.m_x, vector_a.m_x);
		m_y = MIN(vector_b.m_y, vector_a.m_y);
		m_z = MIN(vector_b.m_z, vector_a.m_z);
		m_w = MIN(vector_b.m_w, vector_a.m_w);
	}

	void setMax4(hkVector4 const &vector_a, hkVector4 const &vector_b)
	{
		m_x = MAX(vector_a.m_x, vector_b.m_x);
		m_y = MAX(vector_a.m_y, vector_b.m_y);
		m_z = MAX(vector_a.m_z, vector_b.m_z);
		m_w = MAX(vector_a.m_w, vector_b.m_w);
	}

	real length3() const
	{
		real const x = m_x;
		real const y = m_y;
		real const z = m_z;
		return sqrtf(x * x + y * y + z * z);
	}

	void setTransformedPos(hkTransform const &transform, hkVector4 const &position);

	real &operator()(long index)
	{
		return (&m_x)[index];
	}

	real lengthSquared4() const
	{
		real const x = m_x;
		real const y = m_y;
		real const z = m_z;
		real const w = m_w;
		return x * x + y * y + z * z + w * w;
	}

	real distanceTo3(hkVector4 const &vector) const
	{
		real const x = m_x - vector.m_x;
		real const y = m_y - vector.m_y;
		real const z = m_z - vector.m_z;
		return sqrtf(x * x + y * y + z * z);
	}

	real lengthInverse4() const
	{
		real const length_squared = lengthSquared4();
		return length_squared != 0.0f ? 1.0f / sqrtf(length_squared) : 0.0f;
	}

	void normalize4()
	{
		mul4(lengthInverse4());
	}

	void mul4(real scale)
	{
		m_x *= scale;
		m_y *= scale;
		m_z *= scale;
		m_w *= scale;
	}

private:
	real m_x;
	real m_y;
	real m_z;
	real m_w;
};

class hkMatrix3
{
public:
	hkMatrix3() {}

	void setZero()
	{
		m_col0.setZero4();
		m_col1.setZero4();
		m_col2.setZero4();
	}

	void setCols(hkVector4 const &column_0, hkVector4 const &column_1, hkVector4 const &column_2)
	{
		m_col0 = column_0;
		m_col1 = column_1;
		m_col2 = column_2;
	}

	hkVector4 const &getColumn(long column) const
	{
		return (&m_col0)[column];
	}

	void setIdentity()
	{
		setZero();
		m_col0(0) = 1.0f;
		m_col1(1) = 1.0f;
		m_col2(2) = 1.0f;
	}

	hkVector4 m_col0;
	hkVector4 m_col1;
	hkVector4 m_col2;
};

class hkRotation : public hkMatrix3
{
public:
	hkRotation() {}
};

class hkTransform
{
public:
	hkTransform() {}

	hkRotation const &getRotation() const
	{
		return m_rotation;
	}

	hkVector4 const &getTranslation() const
	{
		return m_translation;
	}

	void setIdentity()
	{
		m_rotation.setIdentity();
		m_translation.setZero4();
	}

	void setInverse(hkTransform const &transform);
	void setMul(hkTransform const &transform_a, hkTransform const &transform_b);
	void setMulEq(hkTransform const &transform);

private:
	hkRotation m_rotation;
	hkVector4 m_translation;
};
static_assert(sizeof(hkTransform) == 0x40);

class alignas(16) hkQuaternion
{
public:
	hkQuaternion() {}
	hkQuaternion(hkRotation const &rotation);

	void normalize()
	{
		m_vector.normalize4();
	}

private:
	hkVector4 m_vector;
};

class hkTransformShape : public s_havok_library_shape_layout
{
public:
	static void *operator new(size_t size)
	{
		return g_visibility_query_memory->chunkAllocate((long)size, k_havok_memory_class_shape);
	}

	static void operator delete(void *shape)
	{
		g_visibility_query_memory->chunkFree(shape, (long)sizeof(hkTransformShape), k_havok_memory_class_shape);
	}

	hkTransformShape(hkShape const *child_shape);

	hkShape const *getChildShape() const
	{
		return m_child_shape;
	}

	hkTransform const &getTransform() const
	{
		return m_transform;
	}

	void setTransform(hkTransform const &transform)
	{
		m_transform = transform;
	}

private:
	byte unknown08[0x10];
	hkShape const *m_child_shape;
	hkTransform m_transform;
};
static_assert(sizeof(hkTransformShape) == 0x60);

class hkMassProperties
{
public:
	hkMassProperties() :
		m_volume(0.0f),
		m_mass(0.0f)
	{
		m_centerOfMass.setZero4();
		m_inertiaTensor.setZero();
	}

	real m_volume;
	real m_mass;
	hkVector4 m_centerOfMass;
	hkMatrix3 m_inertiaTensor;
};
static_assert(sizeof(hkMassProperties) == 0x50);

struct hkMassElement
{
	hkMassProperties m_properties;
	hkTransform m_transform;
};
static_assert(sizeof(hkMassElement) == 0x90);

class hkInertiaTensorComputer
{
public:
	static void combineMassProperties(hkArray<hkMassElement> const &elements, hkMassProperties &result);
};

// The construction information of entities and phantoms begins like this.
class hkWorldObjectCinfo
{
public:
	unsigned long m_collisionFilterInfo;
	hkShape const *m_shape;
	void *unknown10;
	hkArray<void *> m_properties;
	void *unknown28;
};
static_assert(sizeof(hkWorldObjectCinfo) == 0x30);

class hkRigidBodyCinfo : public hkWorldObjectCinfo
{
public:
	hkRigidBodyCinfo();

	hkVector4 m_position;
	hkQuaternion m_rotation;
	hkVector4 m_linearVelocity;
	hkVector4 m_angularVelocity;
	hkMatrix3 m_inertiaTensor;
	hkVector4 m_centerOfMass;
	real m_mass;
	real m_linearDamping;
	real m_angularDamping;
	real m_friction;
	real m_restitution;
	char m_motionType;
};
static_assert(offsetof(hkRigidBodyCinfo, m_centerOfMass) == 0xA0);
static_assert(offsetof(hkRigidBodyCinfo, m_motionType) == 0xC4);

struct hkSimpleShapePhantomCinfo : public hkWorldObjectCinfo
{
	hkSimpleShapePhantomCinfo();

	hkTransform m_transform;
};
static_assert(sizeof(hkSimpleShapePhantomCinfo) == 0x70);

struct hkAabbPhantomCinfo : public hkWorldObjectCinfo
{
	hkAabbPhantomCinfo();

	hkVector4 m_min;
	hkVector4 m_max;
};
static_assert(sizeof(hkAabbPhantomCinfo) == 0x50);

class hkAabbPhantom : public hkPhantom
{
public:
	hkAabbPhantom(hkAabbPhantomCinfo const &construction_info);

	byte unknown10[0xC0 - 0x10];
};
static_assert(sizeof(hkAabbPhantom) == 0xC0);

namespace hkGroupFilter
{
	inline unsigned long calcFilterInfo(long layer, long system_group)
	{
		return layer | (system_group << 16);
	}
}

class hkCapsuleShape : public hkShape
{
public:
	hkVector4 const &getVertex(long index) const
	{
		return m_vertices[index];
	}

private:
	byte unknown08[0x10];
	real m_radius;
	byte unknown1C[4];
	hkVector4 m_vertices[2];
};
static_assert(sizeof(hkCapsuleShape) == 0x40);

struct s_physics_model_sphere : public s_physics_model_primitive
{
	byte sphere_shape[0x20];
	byte transform_shape[0x60];
};
static_assert(sizeof(s_physics_model_sphere) == 0xA0);

// The construction information of the constraints.
class hkConstraintCinfo
{
public:
	hkRigidBody *m_entityA;
	hkRigidBody *m_entityB;
	void *unknown10;
	void *unknown18;
};

class hkHingeConstraintCinfo : public hkConstraintCinfo
{
public:
	hkHingeConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b, hkVector4 const &axis_a, hkVector4 const &axis_b);

private:
	hkVector4 unknown20;
	hkVector4 unknown30;
	hkVector4 unknown40;
	hkVector4 unknown50;
	hkVector4 unknown60;
};

class hkLimitedHingeConstraintCinfo : public hkConstraintCinfo
{
public:
	hkLimitedHingeConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b, hkVector4 const &axis_a, hkVector4 const &axis_b, hkVector4 const &perpendicular_a, hkVector4 const &perpendicular_b);

	void setMinAngularLimit(real angle) { m_minAngularLimit = angle; }
	void setMaxAngularLimit(real angle) { m_maxAngularLimit = angle; }
	void setMaxFrictionTorque(real torque) { m_maxFrictionTorque = torque; }

private:
	hkVector4 unknown20;
	hkVector4 unknown30;
	hkVector4 unknown40;
	hkVector4 unknown50;
	hkVector4 unknown60;
	hkVector4 unknown70;
	hkVector4 unknown80;
	real m_minAngularLimit;
	real m_maxAngularLimit;
	real m_maxFrictionTorque;
	real unknown9C;
};

class hkRagdollConstraintCinfo : public hkConstraintCinfo
{
public:
	hkRagdollConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b, hkVector4 const &plane_axis_a, hkVector4 const &plane_axis_b, hkVector4 const &twist_axis_a, hkVector4 const &twist_axis_b);

	void setTwistMinAngularLimit(real angle) { m_twistMinAngularLimit = angle; }
	void setTwistMaxAngularLimit(real angle) { m_twistMaxAngularLimit = angle; }
	void setPlaneMinAngularLimit(real angle) { m_planeMinAngularLimit = sinf(angle); }
	void setPlaneMaxAngularLimit(real angle) { m_planeMaxAngularLimit = sinf(angle); }
	void setConeMinAngularLimit(real angle) { m_coneMinAngularLimit = cosf(angle); }
	void setMaxFrictionTorque(real torque) { m_maxFrictionTorque = torque; }

private:
	hkVector4 unknown20;
	hkVector4 unknown30;
	hkVector4 unknown40;
	hkVector4 unknown50;
	hkVector4 unknown60;
	hkVector4 unknown70;
	real m_coneMinAngularLimit;
	real m_planeMinAngularLimit;
	real m_planeMaxAngularLimit;
	real m_twistMinAngularLimit;
	real m_twistMaxAngularLimit;
	real m_maxFrictionTorque;
};

class hkStiffSpringConstraintCinfo : public hkConstraintCinfo
{
public:
	hkStiffSpringConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b)
	{
		m_entityA = body_a;
		m_entityB = body_b;
		m_pivotInA = pivot_a;
		m_pivotInB = pivot_b;

		hkVector4 world_pivot_a;
		hkVector4 world_pivot_b;
		world_pivot_a.setTransformedPos(body_a->getTransform(), pivot_a);
		world_pivot_b.setTransformedPos(body_b->getTransform(), pivot_b);
		m_springLength = world_pivot_a.distanceTo3(world_pivot_b);
	}

	void setSpringLength(real length) { m_springLength = length; }

private:
	hkVector4 m_pivotInA;
	hkVector4 m_pivotInB;
	real m_springLength;
};

class hkBallAndSocketConstraintCinfo : public hkConstraintCinfo
{
public:
	hkBallAndSocketConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b)
	{
		m_entityA = body_a;
		m_entityB = body_b;
		m_pivotInA = pivot_a;
		m_pivotInB = pivot_b;
	}

private:
	hkVector4 m_pivotInA;
	hkVector4 m_pivotInB;
};

class hkPrismaticConstraintCinfo : public hkConstraintCinfo
{
public:
	hkPrismaticConstraintCinfo();

	void setInBodySpace(hkRigidBody *body_a, hkRigidBody *body_b, hkVector4 const &pivot_a, hkVector4 const &pivot_b, hkVector4 const &axis_a, hkVector4 const &axis_b, hkVector4 const &perpendicular_a, hkVector4 const &perpendicular_b);

	void setMinLinearLimit(real limit) { m_minLinearLimit = limit; }
	void setMaxLinearLimit(real limit) { m_maxLinearLimit = limit; }
	void setMaxFrictionForce(real force) { m_maxFrictionForce = force; }

private:
	hkVector4 unknown20;
	hkVector4 unknown30;
	hkVector4 unknown40;
	hkVector4 unknown50;
	hkVector4 unknown60;
	hkVector4 unknown70;
	hkVector4 unknown80;
	hkVector4 unknown90;
	real m_minLinearLimit;
	real m_maxLinearLimit;
	real m_maxFrictionForce;
	real unknownAC;
};
static_assert(sizeof(hkPrismaticConstraintCinfo) == 0xB0);

class hkAabb
{
public:
	hkVector4 m_min;
	hkVector4 m_max;
};

class hkBroadPhase
{
public:
	virtual void unknown_slot_00() = 0;
	virtual void unknown_slot_08() = 0;
	virtual void unknown_slot_10() = 0;
	virtual void unknown_slot_18() = 0;
	virtual void unknown_slot_20() = 0;
	virtual void unknown_slot_28() = 0;
	virtual void unknown_slot_30() = 0;
	virtual void unknown_slot_38() = 0;
	virtual void getAabb(hkBroadPhaseHandle const *handle, hkAabb &aabb) const = 0;
};

struct s_havok_world_broad_phase_layout : public hkWorld
{
	hkBroadPhase *getBroadPhase() const
	{
		return broad_phase;
	}

	byte unknown30[0x110 - 0x30];
	hkBroadPhase *broad_phase;
};
static_assert(offsetof(s_havok_world_broad_phase_layout, broad_phase) == 0x110);

static real const k_sweep_shape_linear_velocity_clip_fraction = 0.25f;
static real const k_sweep_shape_maximum_linear_velocity = 0.85f;
static real const k_character_sweep_shape_maximum_linear_velocity = 0.85f;	// a second constant of the same value; its name is ours
static real const k_sweep_shape_tick_rate = 30.0f;	// the name is ours: the rate of the original game, not the current one

static hkConvexSweepShape *build_sweep_shape(hkConvexShape const *convex_shape, hkRigidBody *rigid_body, real maximum_linear_velocity);

extern hkWorld *g_havok_world;
long havok_environment_shape_object_index_from_shape_key(unsigned int key);
bool is_havok_environment_rigid_body_s3d(hkRigidBody const *rigid_body);
void havok_entity_set_havok_component_rigid_body_index(hkEntity *entity, long havok_component_rigid_body_index);

c_havok_contact_point::c_havok_contact_point(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, long contact_object_index, byte surface_flags, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b) :
	m_impact_datum_index(NONE),
	m_surface_index(surface_index),
	m_global_material_type_a(global_material_type_a),
	m_global_material_type_b(global_material_type_b),
	m_contact_havok_component_index(havok_entity_get_havok_component_index(rigid_body_b)),
	m_contact_point_object_index(environment_shape_key != NONE ? havok_environment_shape_object_index_from_shape_key(environment_shape_key) : contact_object_index),
	m_instantaneous_acceleration_applied(0.0f),
	m_friction(friction),
	m_restitution(restitution),
	m_environment_shape_key(environment_shape_key),
	m_contact_point_id(contact_point_id),
	m_rigid_body_index_a((char)havok_entity_get_havok_component_rigid_body_index(rigid_body_a)),
	m_rigid_body_index_b((char)havok_entity_get_havok_component_rigid_body_index(rigid_body_b)),
	m_surface_flags(surface_flags)
{
	match_assert(THIS_FILE, 549, havok_can_modify_state());
	if (is_havok_environment_rigid_body_s3d(rigid_body_b))
	{
		m_touches_environment_s3d = TRUE;
	}
	else
	{
		m_touches_environment_s3d = FALSE;
	}
}

inline c_havok_component::c_rigid_body::~c_rigid_body()
{
	match_assert(THIS_FILE, 6474, m_rigid_body!=NULL);
	match_assert(THIS_FILE, 6475, havok_can_modify_state());
	m_rigid_body = NULL;
}

inline c_havok_component::c_constraint::c_constraint(hkConstraint *constraint, e_physics_model_constraint_type constraint_type, long constraint_type_index) :
	m_constraint_type((short)constraint_type),
	m_constraint_type_index((short)constraint_type_index),
	m_impact_datum_index(NONE),
	m_constraint(constraint)
{
}

c_havok_component::c_constraint::~c_constraint()
{
	match_assert(THIS_FILE, 1392, m_constraint!=NULL);
	match_assert(THIS_FILE, 1393, havok_can_modify_state());
	m_constraint = NULL;
}

void c_havok_component::add_rigid_body(hkRigidBody *havok_rigid_body, char const *physics_model_rigid_body_indexes, long physics_model_rigid_body_index_count, bool plays_impact_effects)
{
	match_assert(THIS_FILE, 1509, havok_rigid_body!=NULL);
	match_assert(THIS_FILE, 1510, havok_can_modify_state());

	object_datum *object = object_get(get_object_index());
	long rigid_body_index = m_havok_rigid_bodies.getSize();
	match_assert(THIS_FILE, 1515, m_havok_rigid_bodies.getSize()==0 || m_havok_rigid_bodies.getSize()+1<=m_havok_rigid_bodies.getCapacity());

	new (&m_havok_rigid_bodies.expandOne()) c_rigid_body(havok_rigid_body, physics_model_rigid_body_indexes, physics_model_rigid_body_index_count, plays_impact_effects);
	update_rigid_body_pre_simulation_state(rigid_body_index);
	havok_entity_set_havok_component_index(havok_rigid_body, object->object.havok_component_index);
	havok_entity_set_havok_component_rigid_body_index(havok_rigid_body, rigid_body_index);

	if (havok_rigid_body->motion->get_motion_type() != MOTION_FIXED && havok_rigid_body->motion->get_motion_type() != MOTION_KEYFRAMED)
	{
		SET_BIT(m_flags, _has_dynamic_rigid_bodies_bit, true);
	}
}

void c_havok_component::add_constraint(hkConstraint *constraint, e_physics_model_constraint_type constraint_type, long constraint_type_index)
{
	match_assert(THIS_FILE, 1537, constraint!=NULL);
	match_assert(THIS_FILE, 1538, havok_can_modify_state());

	hkArray<c_constraint> &constraints = m_constraints;

	constraints.expandOne() = c_constraint(constraint, constraint_type, constraint_type_index);
}

__forceinline c_havok_component::c_rigid_body::c_rigid_body(hkRigidBody *rigid_body, char const *physics_model_rigid_body_indexes, long physics_model_rigid_body_index_count, bool plays_impact_effects) :
	m_rigid_body(rigid_body),
	m_conveyor_belt_state(_conveyor_belt_state_none),
	m_flags(0),
	m_rigid_body_indexes(0)
{
	match_assert(THIS_FILE, 6452, rigid_body!=NULL);
	match_assert(THIS_FILE, 6453, havok_can_modify_state());

	m_pre_simulation_linear_velocity = *global_zero_vector3d;
	m_pre_simulation_angular_velocity = *global_zero_vector3d;
	m_pre_simulation_position = *global_origin3d;
	m_conveyor_belt_velocity[0] = m_conveyor_belt_velocity[1] = m_conveyor_belt_velocity[2] = m_conveyor_belt_velocity[3] = 0.0f;
	havok_entity_set_surface_velocity_vector(rigid_body, NULL);
	m_rigid_body_indexes.setSize(physics_model_rigid_body_index_count);
	SET_BIT(m_flags, _plays_impact_effects_bit, plays_impact_effects);

	for (long index = 0; index < physics_model_rigid_body_index_count; index++)
	{
		m_rigid_body_indexes[index] = physics_model_rigid_body_indexes[index];
	}
}

void c_havok_component::clear_rigid_bodies()
{
	match_assert(THIS_FILE, 1548, !TEST_BIT(m_flags, _connected_to_world_bit));
	match_assert(THIS_FILE, 1549, havok_can_modify_state());

	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		c_constraint *constraint = get_constraint(constraint_index);
		reinterpret_cast<hkReferencedObject *>(constraint->get_constraint())->removeReference();
		constraint->~c_constraint();
	}

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		match_assert(THIS_FILE, 1562, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);

		c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
		hkRigidBody *havok_rigid_body = rigid_body->get_rigid_body();
		havok_entity_set_havok_component_index(havok_rigid_body, NONE);
		havok_entity_set_havok_component_rigid_body_index(havok_rigid_body, NONE);
		havok_rigid_body->removeReference();
		rigid_body->~c_rigid_body();
	}

	m_flags = 0;
	m_maximum_rigid_body_size = _rigid_body_size_default;
	m_object_postion_controlling_rigid_body_index = NONE;
	m_object_postion_controlling_node_index = NONE;
	m_havok_rigid_bodies.clear();
	m_constraints.clear();

	if (m_simple_shape_phantom != NULL)
	{
		match_vassert(THIS_FILE, 1585, reinterpret_cast<hkReferencedObject *>(m_simple_shape_phantom)->getReferenceCount() == 1, "m_simple_shape_phantom->getReferenceCount()==1");
		reinterpret_cast<hkReferencedObject *>(m_simple_shape_phantom)->removeReference();
		m_simple_shape_phantom = NULL;
	}

	if (m_aabb_phantom != NULL)
	{
		match_vassert(THIS_FILE, 1593, reinterpret_cast<hkReferencedObject *>(m_aabb_phantom)->getReferenceCount() == 1, "m_aabb_phantom->getReferenceCount()==1");
		reinterpret_cast<hkReferencedObject *>(m_aabb_phantom)->removeReference();
		m_aabb_phantom = NULL;
	}
}

long c_havok_component::add_contact_point(unsigned short contact_point_id, real inverse_mass_scale, unsigned int environment_shape_key, long surface_index, long contact_point_object_index, byte contact_point_surface_flags, hkRigidBody *rigid_body_a, hkRigidBody *rigid_body_b, real friction, real restitution, c_global_material_type global_material_type_a, c_global_material_type global_material_type_b)
{
	long const k_maximum_contact_point_count = 26;
	bool room_available = m_havok_contact_points.getSize() < k_maximum_contact_point_count;
	long contact_index = NONE;
	match_assert(THIS_FILE, 1620, havok_can_modify_state());

	if (!room_available && TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())))
	{
		real lowest_normal_k = k_real_max;
		long lowest_contact_index = NONE;
		for (long index = 0; index < get_contact_point_count(); index++)
		{
			c_havok_contact_point *contact_point = get_contact_point(index);
			if (contact_point->get_normal()->k < lowest_normal_k)
			{
				lowest_contact_index = index;
				lowest_normal_k = contact_point->get_normal()->k;
			}
		}

		if (lowest_contact_index != NONE)
		{
			remove_contact_point(lowest_contact_index);
			room_available = true;
			match_assert(THIS_FILE, 1644, m_havok_contact_points.getSize()<k_maximum_contact_point_count);
		}
	}

	if (room_available)
	{
		contact_index = m_havok_contact_points.getSize();
		s_contact_point_buffer *buffer = m_havok_contact_points.expandBy(1);
		match_assert(THIS_FILE, 1654, buffer);

		new (buffer) c_havok_contact_point(contact_point_id, inverse_mass_scale, environment_shape_key, surface_index, rigid_body_a, rigid_body_b, contact_point_object_index, contact_point_surface_flags, friction, restitution, global_material_type_a, global_material_type_b);
		match_assert(THIS_FILE, 1658, get_object_index() != NONE);

		if (get_contact_point(contact_index)->is_conveyor_surface())
		{
			update_rigid_body_conveyor_belt_state(havok_entity_get_havok_component_rigid_body_index(rigid_body_a));
		}
	}

	return contact_index;
}

void c_havok_component::clear_contact_points()
{
	match_assert(THIS_FILE, 1790, havok_can_modify_state());
	m_havok_contact_points.clear();
}

long c_havok_component::calculate_heap_memory_usage(long *contact_point_memory, long *rigid_body_memory, long *constaint_memory, long *phantom_memory)
{
	match_assert(THIS_FILE, 3654, contact_point_memory!=NULL);
	match_assert(THIS_FILE, 3655, rigid_body_memory!=NULL);
	match_assert(THIS_FILE, 3656, constaint_memory!=NULL);
	match_assert(THIS_FILE, 3657, phantom_memory!=NULL);

	*contact_point_memory = get_contact_point_count() * sizeof(s_contact_point_buffer);
	*constaint_memory = m_constraints.getCapacity() * sizeof(c_constraint);
	*phantom_memory = (m_bodies_in_phantom == NULL ? 0 : m_bodies_in_phantom->getCapacity()) * sizeof(s_body_in_phantom);
	*rigid_body_memory = m_havok_rigid_bodies.getCapacity() * sizeof(c_rigid_body);

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		long physics_model_rigid_body_count = get_physics_model_rigid_body_index_count(rigid_body_index);
		if (physics_model_rigid_body_count > 4)
		{
			*rigid_body_memory += ((physics_model_rigid_body_count + 3) >> 2) * 4;
		}
	}

	return *contact_point_memory + *constaint_memory + *phantom_memory + *rigid_body_memory;
}

e_havok_group c_havok_component::calculate_physics_model_rigid_body_havok_component_group(s_physics_model_instance const *instance, e_rigid_body_size rigid_body_size, hkMotionType motion_type, long rigid_body_index)
{
	e_object_type object_type = object_get_type(get_object_index());
	e_havok_group havok_group = _havok_group_only_collide_with_environment;
	s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

	match_assert(THIS_FILE, 5357, havok_can_modify_state());

	if (motion_type == MOTION_FIXED)
	{
		switch (object_type)
		{
		case _object_type_vehicle:
			havok_group = _havok_group_vehicles;
			break;
		default:
			havok_group = _havok_group_environment;
			break;
		}
	}
	else
	{
		switch (object_type)
		{
		case _object_type_crate:
			if (rigid_body_size <= _rigid_body_size_tiny)
			{
				havok_group = _havok_group_small_crates;
			}
			else if (rigid_body_size >= _rigid_body_size_huge)
			{
				havok_group = _havok_group_super_collidable_crates;
			}
			else
			{
				havok_group = _havok_group_crates;
			}
			break;
		case _object_type_vehicle:
			if (TEST_BIT(rigid_body->flags, _rigid_body_flag_does_not_need_to_interact_with_environment_bit))
			{
				havok_group = _havok_group_vehicles_without_environment;
			}
			else
			{
				havok_group = _havok_group_vehicles;
			}
			break;
		case _object_type_biped:
		{
			biped_datum *biped = biped_get(get_object_index());
			havok_group = biped->object.damage_flags.test(_object_dead_bit) ? _havok_group_ragdoll_bipeds : _havok_group_bipeds;
			break;
		}
		case _object_type_machine:
			match_assert(THIS_FILE, 5415, motion_type!=MOTION_FIXED);

			if (motion_type == MOTION_KEYFRAMED)
			{
				havok_group = _havok_group_keyframed_machines;
			}
			else
			{
				s_physics_model_rigid_body *machine_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
				if (TEST_BIT(machine_rigid_body->flags, _rigid_body_flag_does_not_need_to_interact_with_environment_bit))
				{
					havok_group = _havok_group_machines_without_environment;
				}
				else
				{
					havok_group = _havok_group_machines;
				}
			}
			break;
		default:
			match_unreachable(THIS_FILE, 5438);
			break;
		}
	}

	return havok_group;
}

hkRigidBody *c_havok_component::build_sweep_shape(hkRigidBody *rigid_body, real maximum_linear_velocity)
{
	match_assert(THIS_FILE, 5798, havok_can_modify_state());
	match_assert(THIS_FILE, 5799, rigid_body!=NULL);

	if (get_havok_constants()->havok_enable_sweep_shapes && rigid_body->motion->get_motion_type() != MOTION_FIXED && rigid_body->motion->get_motion_type() != MOTION_KEYFRAMED)
	{
		hkShape const *shape = rigid_body->shape;
		hkShape const *sweep_shape = build_sweep_shape(shape, rigid_body, maximum_linear_velocity);

		match_assert(THIS_FILE, 5808, sweep_shape->getType()!=HK_SHAPE_UTILITY_CONVEX_SWEEP || sweep_shape->getReferenceCount()==1);

		shape->removeReference();
		rigid_body->shape = sweep_shape;

		match_assert(THIS_FILE, 5816, sweep_shape->getType()!=HK_SHAPE_UTILITY_CONVEX_SWEEP || sweep_shape->getReferenceCount()==1);

		SET_BIT(m_flags, _has_sweep_shape_bit, true);
	}

	return rigid_body;
}

hkShape const *c_havok_component::build_sweep_shape(hkShape const *shape, hkRigidBody *rigid_body, real velocity_scale)
{
	match_assert(THIS_FILE, 5847, havok_can_modify_state());
	match_assert(THIS_FILE, 5848, shape != NULL);

	real minimum_dimension;
	real mimimum_dimension_of_largest_shape;
	calculate_havok_shape_bounding_sphere_radius(shape, &minimum_dimension, &mimimum_dimension_of_largest_shape);
	real maximum_distance = 0.5f * mimimum_dimension_of_largest_shape * velocity_scale + get_havok_constants()->havok_collision_tolerance;
	real maximum_velocity = k_sweep_shape_tick_rate * maximum_distance;
	real maximum_linear_velocity = maximum_velocity;
	hkShape const *result_shape = NULL;

	if (is_havok_shape_collection(shape))
	{
		long const k_maximum_shape_collection_child_shapes = 32;
		hkShape *children[k_maximum_shape_collection_child_shapes];
		hkShapeCollection const *shape_collection = static_cast<hkShapeCollection const *>(shape);
		long child_shape_count = 0;

		for (unsigned int key = shape_collection->getFirstKey(); key != NONE; key = shape_collection->getNextKey(key))
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = shape_collection->getChildShape(key, buffer);
			if (child_shape->getType() == HK_SHAPE_BV)
			{
				match_assert(THIS_FILE, 5872, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
				children[child_shape_count] = const_cast<hkShape *>(child_shape);
			}
			else if (child_shape->getType() == HK_SHAPE_TRANSFORM)
			{
				hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
				if (is_havok_convex_shape(transform_shape->getChildShape()))
				{
					hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(transform_shape->getChildShape());
					hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
					hkTransformShape *new_transform = new hkTransformShape(convex_sweep_shape);
					new_transform->setTransform(transform_shape->getTransform());
					convex_sweep_shape->removeReference();

					match_assert(THIS_FILE, 5890, convex_sweep_shape->getReferenceCount()==1);
					match_assert(THIS_FILE, 5891, new_transform->getReferenceCount()==1);
					match_assert(THIS_FILE, 5893, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
					children[child_shape_count] = new_transform;
				}
				else
				{
					match_assert(THIS_FILE, 5898, is_havok_shape_collection(transform_shape->getChildShape()));
					hkShape const *transform_child = build_sweep_shape(transform_shape->getChildShape(), rigid_body, velocity_scale);
					hkTransformShape *new_transform = new hkTransformShape(transform_child);
					new_transform->setTransform(transform_shape->getTransform());
					match_assert(THIS_FILE, 5905, transform_child->getReferenceCount()>1);
					transform_child->removeReference();
					children[child_shape_count] = new_transform;
				}
			}
			else if (is_havok_convex_shape(child_shape))
			{
				hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(child_shape);
				hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
				match_assert(THIS_FILE, 5918, convex_sweep_shape->getReferenceCount() == 1);
				match_assert(THIS_FILE, 5920, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
				children[child_shape_count] = convex_sweep_shape;
			}
			else
			{
				match_assert(THIS_FILE, 5925, is_havok_shape_collection(child_shape));
				children[child_shape_count] = const_cast<hkShape *>(build_sweep_shape(child_shape, rigid_body, velocity_scale));
			}

			child_shape_count++;
			match_assert(THIS_FILE, 5932, child_shape_count<=k_maximum_shape_collection_child_shapes);
		}

		result_shape = new hkListShape(children, child_shape_count);
		for (long child_shape_index = 0; child_shape_index < child_shape_count; child_shape_index++)
		{
			match_assert(THIS_FILE, 5940, IN_RANGE(child_shape_count, 0, k_maximum_shape_collection_child_shapes-1));
			if (children[child_shape_index]->getType() != HK_SHAPE_BV)
			{
				match_assert(THIS_FILE, 5943, children[child_shape_index]->getReferenceCount()==2);
				children[child_shape_index]->removeReference();
			}
		}
	}
	else if (shape->getType() == HK_SHAPE_BV)
	{
		result_shape = shape;
	}
	else if (shape->getType() == HK_SHAPE_TRANSFORM)
	{
		hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
		match_assert(THIS_FILE, 5958, is_havok_convex_shape(transform_shape->getChildShape()));
		hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(transform_shape->getChildShape());
		hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
		hkTransformShape *new_transform = new hkTransformShape(convex_sweep_shape);
		new_transform->setTransform(transform_shape->getTransform());
		convex_sweep_shape->removeReference();
		match_assert(THIS_FILE, 5969, convex_sweep_shape->getReferenceCount()==1);
		match_assert(THIS_FILE, 5970, new_transform->getReferenceCount()==1);
		result_shape = new_transform;
	}
	else
	{
		match_assert(THIS_FILE, 5976, is_havok_convex_shape(shape));
		hkConvexShape const *convex_shape = static_cast<hkConvexShape const *>(shape);
		hkConvexSweepShape *convex_sweep_shape = ::build_sweep_shape(convex_shape, rigid_body, maximum_linear_velocity);
		match_assert(THIS_FILE, 5981, convex_sweep_shape->getReferenceCount() == 1);
		result_shape = convex_sweep_shape;
	}

	match_assert(THIS_FILE, 5987, result_shape != NULL);
	return result_shape;
}

static hkConvexSweepShape *build_sweep_shape(hkConvexShape const *convex_shape, hkRigidBody *rigid_body, real maximum_linear_velocity)
{
	hkConvexSweepShape *sweep_shape = new hkConvexSweepShape(convex_shape, rigid_body, 10.0f);
	hkConvexSweepShapeCinfo construction_info;
	match_assert(THIS_FILE, 5832, havok_can_modify_state());

	construction_info.m_childShape = convex_shape;
	construction_info.m_maxLinearVelocity = maximum_linear_velocity;
	construction_info.m_linearVelocityClipDiff = maximum_linear_velocity * k_sweep_shape_linear_velocity_clip_fraction;
	sweep_shape->updateFromCinfo(construction_info);
	return sweep_shape;
}

hkRigidBody *c_havok_component::build_rigid_body(hkShape const *shape, bool use_phantom_transform, bool can_use_mopps, hkVector4 const *center_of_mass, real friction, real restitution, hkMatrix3 const *inertia_tensor, real mass, long motion_type, hkTransform const *transform, long havok_group, bool does_not_collide_with_self, bool only_collide_with_environment, real linear_damping, real angular_damping)
{
	match_assert(THIS_FILE, 5683, havok_can_modify_state());
	match_assert(THIS_FILE, 5684, shape!=NULL);
	match_assert(THIS_FILE, 5685, center_of_mass!=NULL);
	match_assert(THIS_FILE, 5686, inertia_tensor!=NULL);
	match_assert(THIS_FILE, 5687, transform!=NULL);
	match_assert(THIS_FILE, 5688, mass>_valid_real_epsilon);

	does_not_collide_with_self = true;
	long system_group = does_not_collide_with_self ? DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1 : 0;
	hkRigidBodyCinfo body_info;
	hkQuaternion quaternion(transform->getRotation());
	object_datum *object = object_get(get_object_index());

	if (object->object.physics_flags.test(_object_dynamic_simulation_disabled_bit))
	{
		motion_type = MOTION_FIXED;
	}

	if (havok_group == _havok_group_dead_bipeds)
	{
		system_group = k_dead_bipeds_system_group;
	}

	match_assert(THIS_FILE, 5709, system_group<SHORT_MAX);
	quaternion.normalize();
	body_info.m_shape = shape;
	body_info.m_centerOfMass = *center_of_mass;
	body_info.m_friction = friction;
	body_info.m_restitution = restitution;
	body_info.m_inertiaTensor = *inertia_tensor;
	body_info.m_mass = mass;
	body_info.m_motionType = (char)motion_type;
	body_info.m_position = transform->getTranslation();
	body_info.m_rotation = quaternion;
	body_info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(only_collide_with_environment ? _havok_group_only_collide_with_environment : havok_group, system_group);
	body_info.m_linearDamping = linear_damping;
	body_info.m_angularDamping = angular_damping;

	if (!can_use_mopps)
	{
		match_assert(THIS_FILE, 5730, body_info.m_shape!=NULL);
		if (body_info.m_shape->getType() == HK_SHAPE_MOPP)
		{
			s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(body_info.m_shape);
			body_info.m_shape = mopp_shape->child;
			match_assert(THIS_FILE, 5738, body_info.m_shape!=NULL);
		}
	}

	if (use_phantom_transform)
	{
		match_assert(THIS_FILE, 5744, !has_phantom_transform());
		if (body_info.m_shape->getType() == HK_SHAPE_TRANSFORM)
		{
			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(body_info.m_shape);
			hkShape const *convex_child_shape = transform_shape->getChildShape();
			match_assert(THIS_FILE, 5751, shape != NULL);
			match_assert(THIS_FILE, 5752, is_havok_convex_shape(convex_child_shape));
			body_info.m_shape = convex_child_shape;

			{
				hkTransform rigid_body_transform;
				rigid_body_transform.setMul(*transform, transform_shape->getTransform());
				body_info.m_position = rigid_body_transform.getTranslation();
				new (&body_info.m_rotation) hkQuaternion(rigid_body_transform.getRotation());
				body_info.m_rotation.normalize();
			}

			{
				hkVector4 new_center_of_mass;

				SET_BIT(m_flags, _has_phantom_transform_bit, true);
				reinterpret_cast<hkTransform *>(m_phantom_transform)->setInverse(transform_shape->getTransform());
				new_center_of_mass.setTransformedPos(*reinterpret_cast<hkTransform const *>(m_phantom_transform), body_info.m_centerOfMass);
				body_info.m_centerOfMass = new_center_of_mass;
			}

#ifdef DEBUG
			{
				real_matrix4x3 phantom_transform;
				matrix4x3_from_hkTransform(&phantom_transform, reinterpret_cast<hkTransform const *>(m_phantom_transform));
				match_assert_valid_real_matrix4x3(THIS_FILE, 5780, &phantom_transform);
			}
#endif
		}
	}

	hkRigidBody *rigid_body = new hkRigidBody(body_info);
	match_assert(THIS_FILE, 5789, rigid_body!=NULL);
	return rigid_body;
}

e_rigid_body_size c_havok_component::build_physics_model_component(bool force_fixed_rigid_bodies, bool animated_nodes_are_keyframed, bool use_sweep_shape)
{
	s_physics_model_instance instance;
	e_rigid_body_size rigid_body_size_max = _rigid_body_size_default;
	object_header_datum *object_header = DATUM_GET(object_header_data, get_object_index(), object_header_datum);

	match_assert(THIS_FILE, 4708, havok_can_modify_state());

	if (!TEST_BIT(object_header->flags, _object_header_active_bit) && !(FLAG(object_header->type) & _object_mask_machine))
	{
		force_fixed_rigid_bodies = true;
	}

	if (physics_model_instance_new(&instance, get_object_index()))
	{
		c_runtime_node_to_physics_model_rigid_body_index_mapping mapping(get_object_index(), false);

		long region_count;
		char *region_permutation_indices;
		c_static_flags<MAXIMUM_NODES_PER_MODEL> nodes_currently_in_graph_bit_vector;
		match_assert(THIS_FILE, 4724, IN_RANGE(instance.physics_model->rigid_bodies.count, 0, k_maximum_rigid_bodies_per_physics_model));
		match_assert(THIS_FILE, 4725, IN_RANGE(instance.physics_model->nodes.count, 0, MAXIMUM_NODES_PER_MODEL));

		memset(&nodes_currently_in_graph_bit_vector, 0, sizeof(nodes_currently_in_graph_bit_vector));
		object_get_region_information(get_object_index(), &region_count, &region_permutation_indices, NULL, NULL);
		char rigid_body_motion_types[k_maximum_rigid_bodies_per_physics_model];
		for (long rigid_body_index = 0; rigid_body_index < instance.physics_model->rigid_bodies.count; rigid_body_index++)
		{
			s_physics_model_rigid_body *definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance.physics_model->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);
			long user_defined_motion_type = rigid_body_motion_type_to_havok_motion_type(definition_rigid_body->motion_type);
			long motion_type = force_fixed_rigid_bodies ? MOTION_FIXED : user_defined_motion_type;
			if (animated_nodes_are_keyframed && motion_type != MOTION_FIXED)
			{
				if (definition_rigid_body->node_index == NONE || !TAG_BLOCK_GET_ELEMENT(&instance.physics_model->nodes, definition_rigid_body->node_index, s_physics_model_node)->flags.test(s_physics_model_node::_does_not_animate_bit))
				{
					motion_type = MOTION_KEYFRAMED;
				}
			}

			match_assert(THIS_FILE, 4747, _tmpl_IN_RANGE<long>(rigid_body_index, 0, static_cast<long>(NUMBEROF(rigid_body_motion_types))-1));

			rigid_body_motion_types[rigid_body_index] = motion_type;
		}

		s_rigid_body_construction_template construction_templates[k_maximum_rigid_body_construction_templates];
		long construction_templates_count = 0;

		{
			e_rigid_body_size rigid_body_size = _rigid_body_size_default;
			if (build_physics_model_rigid_body_for_node(&instance, use_sweep_shape, NONE, &rigid_body_size, &nodes_currently_in_graph_bit_vector, rigid_body_motion_types, &mapping, &construction_templates[construction_templates_count]))
			{
				construction_templates_count++;
			}
			rigid_body_size_max = MAX(rigid_body_size_max, rigid_body_size);
		}

		for (long node_index = 0; node_index < instance.physics_model->nodes.count; node_index++)
		{
			if (!nodes_currently_in_graph_bit_vector.test(node_index))
			{
				e_rigid_body_size local_rigid_body_size = _rigid_body_size_default;

				match_assert(THIS_FILE, 4776, _tmpl_IN_RANGE<long>(construction_templates_count, 0, static_cast<long>(NUMBEROF(construction_templates))-1));

				if (build_physics_model_rigid_body_for_node(&instance, use_sweep_shape, node_index, &local_rigid_body_size, &nodes_currently_in_graph_bit_vector, rigid_body_motion_types, &mapping, &construction_templates[construction_templates_count]))
				{
					construction_templates_count++;
				}
				rigid_body_size_max = MAX(rigid_body_size_max, local_rigid_body_size);
			}
		}

		if (construction_templates_count > 0)
		{
			m_havok_rigid_bodies.reserveExactly(construction_templates_count);
			for (long construction_template_index = 0; construction_template_index < construction_templates_count; construction_template_index++)
			{
				add_rigid_body(construction_templates[construction_template_index].rigid_body, construction_templates[construction_template_index].rigid_body_indexes, construction_templates[construction_template_index].rigid_body_indexes_count, construction_templates[construction_template_index].plays_impact_effects);
			}
		}
		postprocess_physics_model_havok_component(&instance);
		SET_BIT(m_flags, _is_physics_model_havok_component_bit, true);
	}

	match_assert(THIS_FILE, 4814, get_rigid_body_count()==0 || rigid_body_size_max!=_rigid_body_size_default);

	return rigid_body_size_max;
}

bool c_havok_component::build_physics_model_rigid_body_for_node(s_physics_model_instance const *instance, bool use_sweep_shape, long node_index, e_rigid_body_size *rigid_body_size, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, char const *rigid_body_motion_types, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, s_rigid_body_construction_template *rigid_body_construction_template)
{
	match_assert(THIS_FILE, 4829, nodes_currently_in_graph_bit_vector!=NULL);
	match_assert(THIS_FILE, 4830, instance!=NULL);
	match_assert(THIS_FILE, 4831, rigid_body_motion_types!=NULL);
	match_assert(THIS_FILE, 4832, mapping!=NULL);
	match_assert(THIS_FILE, 4833, rigid_body_size!=NULL);
	match_assert(THIS_FILE, 4834, rigid_body_construction_template!=NULL);
	match_assert(THIS_FILE, 4835, havok_can_modify_state());

	bool result = false;
	hkShape const *shape = NULL;
	char rigid_body_indexes[k_maximum_rigid_bodies_per_physics_model];
	long rigid_body_indexes_count = 0;
	bool constrained_to_world = false;
	bool plays_impact_effects = true;
	bool has_phantom_in_shape = false;
	hkVector4 center_of_mass;
	hkMatrix3 inertia_tensor;
	real mass;

	shape = build_physics_model_rigid_body_shape(instance, rigid_body_motion_types, rigid_body_indexes, &rigid_body_indexes_count, mapping, node_index, nodes_currently_in_graph_bit_vector, &mass, &center_of_mass, &inertia_tensor, &constrained_to_world, rigid_body_size, &plays_impact_effects, &has_phantom_in_shape);
	if (shape)
	{
		match_assert(THIS_FILE, 4852, rigid_body_indexes_count>0);

		long first_rigid_body_index = rigid_body_indexes[0];

		match_assert(THIS_FILE, 4856, IN_RANGE(first_rigid_body_index, 0, instance->physics_model->rigid_bodies.count-1));

		s_physics_model_rigid_body *first_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);
		hkMotionType motion_type = (hkMotionType)(constrained_to_world ? MOTION_FIXED : rigid_body_motion_types[first_rigid_body_index]);
		e_havok_group havok_group = calculate_physics_model_rigid_body_havok_component_group(instance, *rigid_body_size, motion_type, first_rigid_body_index);
		hkTransform transform;
		hkTransform_from_matrix4x3(&transform, instance->get_node_matrix(first_rigid_body->node_index));

		hkRigidBody *rigid_body = build_rigid_body(
			shape,
			instance->physics_model->rigid_bodies.count == 1,
			motion_type == MOTION_FIXED || motion_type == MOTION_KEYFRAMED,
			&center_of_mass,
			1.0f,
			0.0f,
			&inertia_tensor,
			mass,
			motion_type,
			&transform,
			havok_group,
			TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_collisions_with_self_bit) || (FLAG(object_get_type(get_object_index())) & _object_mask_vehicle),
			TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_non_environment_collisions_bit),
			first_rigid_body->linear_damping,
			first_rigid_body->angular_damping);

		match_assert(THIS_FILE, 4882, shape->getReferenceCount()>1);
		shape->removeReference();

		if (use_sweep_shape)
		{
			rigid_body = build_sweep_shape(rigid_body, k_sweep_shape_maximum_linear_velocity);
		}

		rigid_body_construction_template->rigid_body = rigid_body;
		memcpy(rigid_body_construction_template->rigid_body_indexes, rigid_body_indexes, rigid_body_indexes_count);
		rigid_body_construction_template->rigid_body_indexes_count = rigid_body_indexes_count;
		rigid_body_construction_template->plays_impact_effects = plays_impact_effects;
		result = true;
		if (has_phantom_in_shape)
		{
			SET_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit, true);
		}
	}
	return result;
}

long c_havok_component::rigid_body_motion_type_to_havok_motion_type(long rigid_body_motion_type)
{
	long havok_motion_type = MOTION_DYNAMIC;
	switch (rigid_body_motion_type)
	{
	case _rigid_body_motion_type_sphere:
		havok_motion_type = MOTION_SPHERE_INERTIA;
		break;
	case _rigid_body_motion_type_stabilized_sphere:
		havok_motion_type = MOTION_STABILIZED_SPHERE_INERTIA;
		break;
	case _rigid_body_motion_type_box:
		havok_motion_type = MOTION_BOX_INERTIA;
		break;
	case _rigid_body_motion_type_stabilized_box:
		havok_motion_type = MOTION_STABILIZED_BOX_INERTIA;
		break;
	case _rigid_body_motion_type_keyframed:
		havok_motion_type = MOTION_KEYFRAMED;
		break;
	case _rigid_body_motion_type_fixed:
		havok_motion_type = MOTION_FIXED;
		break;
	default:
		match_unreachable(THIS_FILE, 6436);
		break;
	}
	return havok_motion_type;
}

hkShape const *c_havok_component::build_physics_model_rigid_body_shape(s_physics_model_instance const *instance, char const *rigid_body_motion_types, char *rigid_body_indexes, long *rigid_body_indexes_count, c_runtime_node_to_physics_model_rigid_body_index_mapping const *mapping, long node_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *nodes_currently_in_graph_bit_vector, real *mass, hkVector4 *center_of_mass, hkMatrix3 *inertia_tensor, bool *constrainted_to_world, e_rigid_body_size *maximum_rigid_body_size, bool *plays_impact_effects, bool *has_phantom_in_shape)
{
	match_assert(THIS_FILE, 4923, maximum_rigid_body_size!=NULL);
	match_assert(THIS_FILE, 4924, nodes_currently_in_graph_bit_vector!=NULL);
	match_assert(THIS_FILE, 4925, constrainted_to_world!=NULL);
	match_assert(THIS_FILE, 4926, center_of_mass!=NULL);
	match_assert(THIS_FILE, 4927, inertia_tensor!=NULL);
	match_assert(THIS_FILE, 4928, mass!=NULL);
	match_assert(THIS_FILE, 4929, rigid_body_indexes!=NULL);
	match_assert(THIS_FILE, 4930, rigid_body_indexes_count!=NULL);
	match_assert(THIS_FILE, 4931, plays_impact_effects!=NULL);
	match_assert(THIS_FILE, 4932, has_phantom_in_shape!=NULL);
	match_assert(THIS_FILE, 4933, havok_can_modify_state());

	c_static_flags<k_maximum_node_constraint_edges_per_physics_model> rigid_physics_model_edges_bit_vector;
	hkShape const *shape = NULL;

	*rigid_body_indexes_count = 0;
	*constrainted_to_world = false;
	*plays_impact_effects = false;

	match_assert(THIS_FILE, 4942, IN_RANGE(instance->physics_model->node_constraint_edges.count, 0, k_maximum_node_constraint_edges_per_physics_model));

	generate_rigid_edges_bit_vector(instance, &rigid_physics_model_edges_bit_vector);
	generate_rigidly_constrained_shape_list_recursive(instance, rigid_body_motion_types, &rigid_physics_model_edges_bit_vector, mapping, node_index, NONE, node_index, rigid_body_indexes, rigid_body_indexes_count, k_maximum_rigid_bodies_per_physics_model, nodes_currently_in_graph_bit_vector, constrainted_to_world);

	if (*rigid_body_indexes_count > 0)
	{
		long first_rigid_body_index = rigid_body_indexes[0];

		match_assert(THIS_FILE, 4952, IN_RANGE(first_rigid_body_index, 0, k_maximum_rigid_bodies_per_physics_model-1));

		bool const can_use_mopps = rigid_body_motion_types[first_rigid_body_index] == MOTION_FIXED || rigid_body_motion_types[first_rigid_body_index] == MOTION_KEYFRAMED;
		long rigid_bodies_with_impact_effects_disabled = 0;

		if (*rigid_body_indexes_count == 1)
		{
			s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);

			*mass = rigid_body->mass;
			*center_of_mass = *reinterpret_cast<hkVector4 const *>(rigid_body->center_of_mass);
			*inertia_tensor = *reinterpret_cast<hkMatrix3 const *>(rigid_body->inertia_tensor);
			*maximum_rigid_body_size = (e_rigid_body_size)rigid_body->rigid_body_size;
			rigid_bodies_with_impact_effects_disabled += TEST_BIT(rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);
			shape = rigid_body->shape;
			shape->addReference();
			if (TEST_BIT(rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
			{
				*has_phantom_in_shape = true;
			}
		}
		else
		{
			match_assert(THIS_FILE, 4977, *rigid_body_indexes_count>0);
			match_assert(THIS_FILE, 4978, *rigid_body_indexes_count<=k_maximum_rigid_bodies_per_physics_model);
			match_assert(THIS_FILE, 4979, instance->model->render_model.index!=NONE);

			s_physics_model_rigid_body *first_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, first_rigid_body_index, s_physics_model_rigid_body);
			render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, instance->model->render_model.index);
			hkShape const *shapes[k_maximum_rigid_bodies_per_physics_model];
			real_matrix4x3 const *first_inverse_matrix;
			if (first_rigid_body->node_index != NONE)
			{
				first_inverse_matrix = &TAG_BLOCK_GET_ELEMENT(&render_model->nodes, first_rigid_body->node_index, render_model_node)->default_inverse_matrix;
			}
			else
			{
				first_inverse_matrix = global_identity4x3;
			}

			shapes[0] = first_rigid_body->shape;
			if (!can_use_mopps && shapes[0]->getType() == HK_SHAPE_MOPP)
			{
				s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(shapes[0]);
				shapes[0] = mopp_shape->child;

				match_assert(THIS_FILE, 5004, shapes[0]!=NULL);
			}
			shapes[0]->addReference();
			if (TEST_BIT(first_rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
			{
				*has_phantom_in_shape = true;
			}

			hkArray<hkMassElement> mass_elements(*rigid_body_indexes_count);
			hkMassProperties mass_properties_result;

			mass_elements[0].m_transform.setIdentity();
			mass_elements[0].m_properties.m_volume = 0.0f;
			mass_elements[0].m_properties.m_mass = first_rigid_body->mass;
			mass_elements[0].m_properties.m_centerOfMass = *reinterpret_cast<hkVector4 const *>(first_rigid_body->center_of_mass);
			mass_elements[0].m_properties.m_inertiaTensor = *reinterpret_cast<hkMatrix3 const *>(first_rigid_body->inertia_tensor);
			*maximum_rigid_body_size = (e_rigid_body_size)first_rigid_body->rigid_body_size;
			rigid_bodies_with_impact_effects_disabled += TEST_BIT(first_rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);

			for (long shape_index = 1; shape_index < *rigid_body_indexes_count; shape_index++)
			{
				long child_rigid_body_index = rigid_body_indexes[shape_index];
				s_physics_model_rigid_body *child_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, child_rigid_body_index, s_physics_model_rigid_body);
				hkShape const *child_shape = child_rigid_body->shape;
				bool const needs_transform = first_rigid_body->node_index != child_rigid_body->node_index;
				hkTransform transform;

				if (needs_transform)
				{
					render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, child_rigid_body->node_index, render_model_node);
					real_matrix4x3 const *inverse_matrix = &node->default_inverse_matrix;
					real_matrix4x3 child_transform;
					real_matrix4x3 local_transform;

					matrix4x3_inverse(inverse_matrix, &child_transform);
					matrix4x3_multiply(first_inverse_matrix, &child_transform, &local_transform);
					hkTransform_from_matrix4x3(&transform, &local_transform);
					if (child_shape->getType() == HK_SHAPE_TRANSFORM)
					{
						hkTransformShape const *child_transform_shape = static_cast<hkTransformShape const *>(child_shape);
						transform.setMulEq(child_transform_shape->getTransform());
						child_shape = child_transform_shape->getChildShape();
					}
				}
				else
				{
					transform.setIdentity();
				}

				if (!can_use_mopps && child_shape->getType() == HK_SHAPE_MOPP)
				{
					s_havok_child_shape_layout const *mopp_shape = static_cast<s_havok_child_shape_layout const *>(child_shape);
					child_shape = mopp_shape->child;

					match_assert(THIS_FILE, 5065, child_shape!=NULL);
				}

				if (needs_transform)
				{
					hkTransformShape *transform_shape = new hkTransformShape(child_shape);
					transform_shape->setTransform(transform);
					child_shape = transform_shape;
				}
				else
				{
					child_shape->addReference();
				}

				if (TEST_BIT(child_rigid_body->runtime_flags, _rigid_body_runtime_flag_has_phantom_bit))
				{
					*has_phantom_in_shape = true;
				}

				shapes[shape_index] = child_shape;
				mass_elements[shape_index].m_transform = transform;
				mass_elements[shape_index].m_properties.m_volume = 0.0f;
				mass_elements[shape_index].m_properties.m_mass = child_rigid_body->mass;
				mass_elements[shape_index].m_properties.m_centerOfMass = *reinterpret_cast<hkVector4 const *>(child_rigid_body->center_of_mass);
				mass_elements[shape_index].m_properties.m_inertiaTensor = *reinterpret_cast<hkMatrix3 const *>(child_rigid_body->inertia_tensor);
				*maximum_rigid_body_size = MAX(*maximum_rigid_body_size, (e_rigid_body_size)child_rigid_body->rigid_body_size);
				rigid_bodies_with_impact_effects_disabled += TEST_BIT(child_rigid_body->flags, _rigid_body_flag_disable_impact_effects_bit);
			}

			hkInertiaTensorComputer::combineMassProperties(mass_elements, mass_properties_result);
			*mass = mass_properties_result.m_mass;
			*center_of_mass = mass_properties_result.m_centerOfMass;
			*inertia_tensor = mass_properties_result.m_inertiaTensor;

			shape = new hkListShape(const_cast<hkShape **>(shapes), *rigid_body_indexes_count);
			for (long shape_index = 0; shape_index < *rigid_body_indexes_count; shape_index++)
			{
				match_assert(THIS_FILE, 5105, shapes[shape_index]->getReferenceCount()>1);

				shapes[shape_index]->removeReference();
			}
		}

		*plays_impact_effects = rigid_bodies_with_impact_effects_disabled != *rigid_body_indexes_count;
	}

	return shape;
}

void c_havok_component::build_character_component(s_character_physics_definition const *physics_definition, c_character_physics_component *character_physics, e_havok_group havok_group, e_havok_group dead_havok_group, bool crouching, bool is_dead)
{
	match_assert(THIS_FILE, 5548, havok_can_modify_state());

	SET_BIT(m_flags, _automatic_conveyor_motion_disabled_bit, !is_dead);
	if (physics_definition->flags.test(s_character_physics_definition::_always_dead_character_collision_group_bit))
	{
		havok_group = _havok_group_dead_bipeds;
		dead_havok_group = _havok_group_dead_bipeds;
	}

	if (physics_definition->flags.test(s_character_physics_definition::_not_physical_bit))
	{
		m_object_postion_controlling_rigid_body_index = NONE;
	}
	else
	{
		object_header_datum *object_header = object_header_get(get_object_index());
		long motion_type = TEST_BIT(object_header->flags, _object_header_active_bit) ? MOTION_STABILIZED_BOX_INERTIA : MOTION_FIXED;
		char const rigid_body_indexes[1] = { NONE };
		real_matrix4x3 transform = *global_identity4x3;
		hkTransform havok_transform;
		hkVector4 zero_length_vector(0.0f, 0.0f, 0.0f, 0.0f);
		hkMatrix3 inertia_inv;
		hkShape const *shape;

		if (is_dead)
		{
			shape = reinterpret_cast<hkShape const *>(TAG_BLOCK_GET_ELEMENT(&physics_definition->dead_spheres, character_physics->get_mode_dead()->get_dead_size(), s_physics_model_sphere)->transform_shape);
		}
		else
		{
			shape = character_physics_definition_get_shape(physics_definition, crouching ? s_character_physics_definition::_shape_type_crouching : s_character_physics_definition::_shape_type_standing);
		}
		inertia_inv.setCols(zero_length_vector, zero_length_vector, zero_length_vector);

		SET_BIT(m_flags, _ignores_gravity_bit, !is_dead);
		SET_BIT(m_flags, _has_infinite_inertia_tensor_bit, true);
		SET_BIT(m_flags, _records_contact_points_bit, true);
		SET_BIT(m_flags, _is_one_body_object_space_component_bit, true);
		SET_BIT(m_flags, _is_sentinel_bit, character_physics->is_sentinel_mode());

		if (character_physics->is_sentinel_mode())
		{
			transform.position = *character_physics->get_mode_sentinel()->get_sentinel_physics_position();
		}
		else
		{
			object_get_origin(get_object_index(), &transform.position);
			if (TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())))
			{
				real z_offset;
				if (biped_calculate_invisible_crouched_uber_melee_z_offset(get_object_index(), &z_offset))
				{
					transform.position.z -= z_offset;
				}
			}
		}
		hkTransform_from_matrix4x3(&havok_transform, &transform);

		hkVector4 center_of_mass;
		if (shape->getType() == HK_SHAPE_CAPSULE)
		{
			hkCapsuleShape const *capsule_shape = static_cast<hkCapsuleShape const *>(shape);
			center_of_mass.setAdd4(capsule_shape->getVertex(0), capsule_shape->getVertex(1));
			center_of_mass.mul4(0.5f);
		}
		else if (shape->getType() == HK_SHAPE_TRANSFORM)
		{
			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(shape);
			match_assert(THIS_FILE, 5625, transform_shape->getChildShape()->getType()==HK_SHAPE_SPHERE);
			center_of_mass = transform_shape->getTransform().getTranslation();
		}
		else
		{
			match_assert(THIS_FILE, 5631, shape->getType()==HK_SHAPE_SPHERE);
			hkVector4_from_real_point3d(&center_of_mass, global_origin3d);
		}

		hkRigidBody *rigid_body = build_rigid_body(shape, false, false, &center_of_mass, is_dead ? 1.0f : 0.0f, 0.0f, &havok_transform.getRotation(), physics_definition->collision_mass, motion_type, &havok_transform, is_dead ? dead_havok_group : havok_group, true, false, 0.0f, 0.0f);
		if (!rigid_body->fixed)
		{
			rigid_body->motion->set_inverse_inertia_local(inertia_inv);
		}
		if (!is_sentinal())
		{
			rigid_body = build_sweep_shape(rigid_body, k_character_sweep_shape_maximum_linear_velocity);
		}
		add_rigid_body(rigid_body, rigid_body_indexes, NUMBEROF(rigid_body_indexes), true);
		m_object_postion_controlling_rigid_body_index = 0;
	}
}

void c_havok_component::build_vehicle_component()
{
	vehicle_datum *vehicle = vehicle_get(get_object_index());
	vehicle_definition *definition = (vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	bool fixed = vehicle->vehicle.flags.test(_vehicle_hovering_bit);
	match_assert(THIS_FILE, 4658, havok_can_modify_state());

	m_maximum_rigid_body_size = build_physics_model_component(fixed, false, true);
	match_assert(THIS_FILE, 4662, m_aabb_phantom==NULL);
	match_assert(THIS_FILE, 4663, m_simple_shape_phantom==NULL);

	if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		hkShape const *phantom_shape = havok_vehicle_physics_get_phantom_shape(&definition->vehicle.physics);
		real_rectangle3d aabb;

		if (phantom_shape != NULL)
		{
			hkSimpleShapePhantomCinfo info;
			real_matrix4x3 transform;
			calculate_object_transform(&transform);
			info.m_shape = phantom_shape;
			info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(_havok_group_vehicles, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
			hkTransform_from_matrix4x3(&info.m_transform, &transform);
			m_simple_shape_phantom = new hkSimpleShapePhantom(info);
		}

		if (havok_vehicle_physics_has_suspension(&definition->vehicle.physics) || !vehicle_physics_disabled(get_object_index()))
		{
			if (havok_vehicle_physics_get_phantom_aabb(&definition->vehicle.physics, &aabb))
			{
				hkAabbPhantomCinfo info;
				info.m_min.set(aabb.x0, aabb.y0, aabb.z0, 0.0f);
				info.m_max.set(aabb.x1, aabb.y1, aabb.z1, 0.0f);
				info.m_collisionFilterInfo = hkGroupFilter::calcFilterInfo(_havok_group_vehicles, DATUM_INDEX_TO_ABSOLUTE_INDEX(get_object_index()) + 1);
				m_aabb_phantom = new hkAabbPhantom(info);
			}
		}
	}
}

void c_havok_component::calculate_constraint_transforms(s_physics_model_instance const *instance, c_runtime_node_to_havok_component_rigid_body_index_mapping const *mapping, hkTransform *havok_transform_a, hkTransform *havok_transform_b, hkRigidBody **rigid_body_a, hkRigidBody **rigid_body_b, s_physics_model_constraint_bodies const *bodies)
{
	match_assert(THIS_FILE, 6217, havok_transform_a!=NULL);
	match_assert(THIS_FILE, 6218, havok_transform_b!=NULL);
	match_assert(THIS_FILE, 6219, rigid_body_a!=NULL);
	match_assert(THIS_FILE, 6220, rigid_body_b!=NULL);
	match_assert(THIS_FILE, 6221, bodies!=NULL);
	match_assert(THIS_FILE, 6222, havok_can_modify_state());

	{
		long havok_component_rigid_body_index_a = mapping->get_rigid_body_index(bodies->node_index_a);
		long havok_component_physics_model_rigid_body_index_count = get_physics_model_rigid_body_index_count(havok_component_rigid_body_index_a);
		s_physics_model_rigid_body *new_definition_rigid_body_zero = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_a, 0), s_physics_model_rigid_body);
		s_physics_model_rigid_body *new_definition_rigid_body = NULL;
		match_assert(THIS_FILE, 6230, havok_component_physics_model_rigid_body_index_count>0);

		for (long havok_component_physics_model_rigid_body_index = 0; havok_component_physics_model_rigid_body_index < havok_component_physics_model_rigid_body_index_count; havok_component_physics_model_rigid_body_index++)
		{
			new_definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_a, havok_component_physics_model_rigid_body_index), s_physics_model_rigid_body);
			match_assert(THIS_FILE, 6236, new_definition_rigid_body);
			if (new_definition_rigid_body->node_index == bodies->node_index_a)
			{
				break;
			}
		}
		match_assert(THIS_FILE, 6243, new_definition_rigid_body->node_index==bodies->node_index_a);

		if (new_definition_rigid_body_zero->node_index != bodies->node_index_a)
		{
			real_matrix4x3 local_transform;
			real_matrix4x3 transform;

			calculate_transform_between_nodes_on_rigid_body(havok_component_rigid_body_index_a, new_definition_rigid_body_zero->node_index, bodies->node_index_a, &local_transform);
			matrix4x3_multiply(&local_transform, &bodies->transform_a, &transform);
			hkTransform_from_matrix4x3(havok_transform_a, &transform);
		}
		else
		{
			hkTransform_from_matrix4x3(havok_transform_a, &bodies->transform_a);
		}
		*rigid_body_a = m_havok_rigid_bodies[havok_component_rigid_body_index_a].get_rigid_body();
	}

	long havok_component_rigid_body_index_b = bodies->node_index_b == NONE ? NONE : mapping->get_rigid_body_index(bodies->node_index_b);
	if (havok_component_rigid_body_index_b != NONE)
	{
		long havok_component_physics_model_rigid_body_index_count = get_physics_model_rigid_body_index_count(havok_component_rigid_body_index_b);
		s_physics_model_rigid_body *new_definition_rigid_body_zero = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_b, 0), s_physics_model_rigid_body);
		s_physics_model_rigid_body *new_definition_rigid_body = NULL;
		match_assert(THIS_FILE, 6270, havok_component_physics_model_rigid_body_index_count>0);

		for (long havok_component_physics_model_rigid_body_index = 0; havok_component_physics_model_rigid_body_index < havok_component_physics_model_rigid_body_index_count; havok_component_physics_model_rigid_body_index++)
		{
			new_definition_rigid_body = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->rigid_bodies, get_physics_model_rigid_body_index(havok_component_rigid_body_index_b, havok_component_physics_model_rigid_body_index), s_physics_model_rigid_body);
			if (new_definition_rigid_body->node_index == bodies->node_index_b)
			{
				break;
			}
		}
		match_assert(THIS_FILE, 6282, new_definition_rigid_body->node_index==bodies->node_index_b);

		if (new_definition_rigid_body_zero->node_index != bodies->node_index_b)
		{
			real_matrix4x3 local_transform;
			real_matrix4x3 transform;

			calculate_transform_between_nodes_on_rigid_body(havok_component_rigid_body_index_b, new_definition_rigid_body_zero->node_index, bodies->node_index_b, &local_transform);
			matrix4x3_multiply(&local_transform, &bodies->transform_b, &transform);
			hkTransform_from_matrix4x3(havok_transform_b, &transform);
		}
		else
		{
			hkTransform_from_matrix4x3(havok_transform_b, &bodies->transform_b);
		}
		*rigid_body_b = m_havok_rigid_bodies[havok_component_rigid_body_index_b].get_rigid_body();
	}
	else
	{
		match_assert(THIS_FILE, 6302, rigid_body_a!=NULL);
		havok_transform_b->setMul((*rigid_body_a)->getTransform(), *havok_transform_a);
		*rigid_body_b = g_havok_world->getFixedRigidBody();
	}
}

void c_havok_component::calculate_transform_between_nodes_on_rigid_body(long rigid_body_index, long node_index_a, long node_index_b, real_matrix4x3 *transform)
{
	object_datum *object = object_get(get_object_index());
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 6319, object_definition);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	match_assert(THIS_FILE, 6321, model_definition);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model_definition->physics_model.index);
	long rigid_body_index_a = NONE;
	long rigid_body_index_b = NONE;
	match_assert(THIS_FILE, 6326, node_index_a!=node_index_b);
	match_assert(THIS_FILE, 6327, havok_can_modify_state());

	for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index) && (rigid_body_index_a == NONE || rigid_body_index_b == NONE); index++)
	{
		long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, index);
		s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, ::s_physics_model_rigid_body);
		if (physics_model_rigid_body->node_index == node_index_a && rigid_body_index_a == NONE)
		{
			rigid_body_index_a = index;
		}
		if (physics_model_rigid_body->node_index == node_index_b && rigid_body_index_b == NONE)
		{
			rigid_body_index_b = index;
		}
	}
	match_assert(THIS_FILE, 6349, rigid_body_index_a!=NONE);
	match_assert(THIS_FILE, 6350, rigid_body_index_b!=NONE);
	match_assert(THIS_FILE, 6351, rigid_body_index_a!=rigid_body_index_b);

	{
		hkRigidBody const *rigid_body = get_rigid_body(rigid_body_index);
		hkShape const *shape = rigid_body->shape;
		match_assert(THIS_FILE, 6357, shape->getType()==HK_SHAPE_LIST);

		hkShapeCollection const *list_shape = static_cast<hkShapeCollection const *>(shape);
		if (rigid_body_index_a == 0)
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = list_shape->getChildShape(rigid_body_index_b, buffer);
			match_assert(THIS_FILE, 6366, child_shape->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
			matrix4x3_from_hkTransform(transform, &transform_shape->getTransform());
		}
		else if (rigid_body_index_b == 0)
		{
			hkShapeCollection::AllocBuffer buffer;
			hkShape const *child_shape = list_shape->getChildShape(rigid_body_index_a, buffer);
			match_assert(THIS_FILE, 6377, child_shape->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape = static_cast<hkTransformShape const *>(child_shape);
			matrix4x3_from_hkTransform(transform, &transform_shape->getTransform());
			matrix4x3_inverse(transform, transform);
		}
		else
		{
			hkShapeCollection::AllocBuffer buffer_a;
			hkShapeCollection::AllocBuffer buffer_b;
			hkTransform transform_a_inverse;
			hkTransform havok_transform;
			hkShape const *child_shape_a = list_shape->getChildShape(rigid_body_index_a, buffer_a);
			hkShape const *child_shape_b = list_shape->getChildShape(rigid_body_index_b, buffer_b);
			match_assert(THIS_FILE, 6394, child_shape_a->getType()==HK_SHAPE_TRANSFORM);
			match_assert(THIS_FILE, 6395, child_shape_b->getType()==HK_SHAPE_TRANSFORM);

			hkTransformShape const *transform_shape_a = static_cast<hkTransformShape const *>(child_shape_a);
			hkTransformShape const *transform_shape_b = static_cast<hkTransformShape const *>(child_shape_b);
			transform_a_inverse.setInverse(transform_shape_a->getTransform());
			havok_transform.setMul(transform_shape_b->getTransform(), transform_a_inverse);
			matrix4x3_from_hkTransform(transform, &havok_transform);
		}
	}
}

void c_havok_component::build_constraints(s_physics_model_instance const *instance)
{
	s_physics_model_constraint_bodies const *bodies = NULL;
	c_runtime_node_to_havok_component_rigid_body_index_mapping mapping(get_object_index());
	match_assert(THIS_FILE, 5998, instance!=NULL);
	match_assert(THIS_FILE, 5999, havok_can_modify_state());

	c_physics_model_constraint_bodies_iterator iterator(instance->model->physics_model.index);
	for (; (bodies = iterator.get()) != NULL; iterator.next())
	{
		if (!object_constraint_is_broken(get_object_index(), iterator.get_constraint_type(), iterator.get_constraint_type_index()))
		{
			match_assert(THIS_FILE, 6005, bodies->node_index_a==NONE || IN_RANGE(bodies->node_index_a, 0, MAXIMUM_NODES_PER_MODEL-1));
			match_assert(THIS_FILE, 6006, bodies->node_index_b==NONE || IN_RANGE(bodies->node_index_b, 0, MAXIMUM_NODES_PER_MODEL-1));

			if (bodies->node_index_a != NONE)
			{
				long rigid_body_index_a = mapping.get_rigid_body_index(bodies->node_index_a);
				long rigid_body_index_b = mapping.get_rigid_body_index(bodies->node_index_b);

				if (rigid_body_index_a != rigid_body_index_b &&
					rigid_body_index_a != NONE &&
					!get_rigid_body(rigid_body_index_a)->fixed &&
					(rigid_body_index_b == NONE) == (bodies->node_index_b == NONE))
				{
					s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->node_constraint_edges, bodies->node_edge_index, s_physics_model_node_constraint_edge);
					hkTransform havok_transform_a;
					hkTransform havok_transform_b;
					hkRigidBody *rigid_body_a;
					hkRigidBody *rigid_body_b;
					hkConstraint *constraint = NULL;
					real friction = 0.0f;

					calculate_constraint_transforms(instance, &mapping, &havok_transform_a, &havok_transform_b, &rigid_body_a, &rigid_body_b, bodies);

					for (long index = 0; index < edge->constraint_references.count; index++)
					{
						s_physics_model_node_constraint_edge_constraint *edge_constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, index, s_physics_model_node_constraint_edge_constraint);
						if (edge_constraint->constraint_reference.constraint_type == iterator.get_constraint_type() && edge_constraint->constraint_reference.constraint_type_index == iterator.get_constraint_type_index())
						{
							friction = edge_constraint->friction;
							break;
						}
					}

					switch (iterator.get_constraint_type())
					{
					case _physics_model_constraint_type_hinge:
					{
						hkHingeConstraintCinfo construction_info;
						short const axis_column = 2;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column));
						constraint = new hkHingeConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_limited_hinge:
					{
						s_physics_model_limited_hinge_constraint *limited_hinge = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->limited_hinge_constraints, iterator.get_constraint_type_index(), s_physics_model_limited_hinge_constraint);
						hkLimitedHingeConstraintCinfo construction_info;
						long const axis_column = 2;
						long const perpendicular_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column),
							havok_transform_a.getRotation().getColumn(perpendicular_column),
							havok_transform_b.getRotation().getColumn(perpendicular_column));
						construction_info.setMaxFrictionTorque(friction != 0.0f ? friction : limited_hinge->limit_friction);
						construction_info.setMinAngularLimit(k_degrees_to_radians * MIN(-limited_hinge->limit_min_angle, -limited_hinge->limit_max_angle));
						construction_info.setMaxAngularLimit(k_degrees_to_radians * MAX(-limited_hinge->limit_min_angle, -limited_hinge->limit_max_angle));
						constraint = new hkLimitedHingeConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_ragdoll:
					{
						s_physics_model_ragdoll_constraint *ragdoll = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->ragdoll_constraints, iterator.get_constraint_type_index(), s_physics_model_ragdoll_constraint);
						hkRagdollConstraintCinfo construction_info;
						short const plane_column = 2;
						short const twist_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(plane_column),
							havok_transform_b.getRotation().getColumn(plane_column),
							havok_transform_a.getRotation().getColumn(twist_column),
							havok_transform_b.getRotation().getColumn(twist_column));
						construction_info.setTwistMinAngularLimit(k_degrees_to_radians * MIN(ragdoll->min_twist, ragdoll->max_twist));
						construction_info.setTwistMaxAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_twist, ragdoll->max_twist));
						construction_info.setPlaneMinAngularLimit(k_degrees_to_radians * MIN(ragdoll->min_plane, ragdoll->max_plane));
						construction_info.setPlaneMaxAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_plane, ragdoll->max_plane));
						construction_info.setConeMinAngularLimit(k_degrees_to_radians * MAX(ragdoll->min_cone, ragdoll->max_cone));
						construction_info.setMaxFrictionTorque(friction != 0.0f ? friction : ragdoll->max_friction_torque);
						constraint = new hkRagdollConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_stiff_spring:
					{
						s_physics_model_stiff_spring_constraint *stiff_spring = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->stiff_spring_constraints, iterator.get_constraint_type_index(), s_physics_model_stiff_spring_constraint);
						hkStiffSpringConstraintCinfo construction_info;

						construction_info.setInBodySpace(rigid_body_a, rigid_body_b, havok_transform_a.getTranslation(), havok_transform_b.getTranslation());
						construction_info.setSpringLength(stiff_spring->spring_length);
						constraint = new hkStiffSpringConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_ball_and_socket:
					{
						hkBallAndSocketConstraintCinfo construction_info;

						construction_info.setInBodySpace(rigid_body_a, rigid_body_b, havok_transform_a.getTranslation(), havok_transform_b.getTranslation());
						constraint = new hkBallAndSocketConstraint(construction_info);
						break;
					}
					case _physics_model_constraint_type_prismatic:
					{
						s_physics_model_prismatic_constraint *prismatic = TAG_BLOCK_GET_ELEMENT(&instance->physics_model->prismatic_constraints, iterator.get_constraint_type_index(), s_physics_model_prismatic_constraint);
						hkPrismaticConstraintCinfo construction_info;
						short const axis_column = 2;
						short const perpendicular_column = 1;

						construction_info.setInBodySpace(
							rigid_body_a,
							rigid_body_b,
							havok_transform_a.getTranslation(),
							havok_transform_b.getTranslation(),
							havok_transform_a.getRotation().getColumn(axis_column),
							havok_transform_b.getRotation().getColumn(axis_column),
							havok_transform_a.getRotation().getColumn(perpendicular_column),
							havok_transform_b.getRotation().getColumn(perpendicular_column));
						construction_info.setMaxLinearLimit(prismatic->max_limit);
						construction_info.setMinLinearLimit(prismatic->min_limit);
						construction_info.setMaxFrictionForce(prismatic->max_friction_force);
						constraint = new hkPrismaticConstraint(construction_info);
						break;
					}
					default:
						match_unreachable(THIS_FILE, 6167);
						break;
					}

					match_assert(THIS_FILE, 6170, constraint!=NULL);
					add_constraint(constraint, iterator.get_constraint_type(), iterator.get_constraint_type_index());
				}
			}
		}
	}

	SET_BIT(m_flags, _is_constrained_to_world_bit, false);
	for (long constraint_index = 0; constraint_index < get_constraint_count(); constraint_index++)
	{
		match_assert(THIS_FILE, 6184, get_constraint(constraint_index)->get_constraint()->getEntityA()!=g_havok_world->getFixedRigidBody());

		if (get_constraint(constraint_index)->get_constraint()->getEntityB() == g_havok_world->getFixedRigidBody())
		{
			if (m_object_postion_controlling_rigid_body_index != NONE)
			{
				c_rigid_body *rigid_body = &m_havok_rigid_bodies[m_object_postion_controlling_rigid_body_index];
				if (rigid_body->get_rigid_body() == get_constraint(constraint_index)->get_constraint()->getEntityA())
				{
					m_object_postion_controlling_rigid_body_index = NONE;
					m_object_postion_controlling_node_index = NONE;
				}
			}
			SET_BIT(m_flags, _is_constrained_to_world_bit, true);
			break;
		}
	}
}

hkCollidable const *c_havok_component::get_rigid_body_collidable(long rigid_body_index)
{
	match_assert(THIS_FILE, 2014, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return reinterpret_cast<hkCollidable const *>(&rigid_body->get_rigid_body()->shape);
}

void c_havok_component::body_slam_object_node_matrices(c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, real z_offset)
{
	match_assert(THIS_FILE, 3681, simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3682, havok_can_modify_state());

	if (!is_one_body_object_space_component() && get_rigid_body_count() > 0)
	{
		object_datum const *object = object_get(get_object_index());
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 3689, object_definition);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		match_assert(THIS_FILE, 3691, model);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);
		c_static_flags<MAXIMUM_NODES_PER_MODEL> nodes_to_be_physically_controlled;
		long node_orientations_count = 0;
		real_orientation *node_orientations = NULL;
		bool any_nodes_body_slammed = false;

		match_assert(THIS_FILE, 3699, IN_RANGE(physics_model->nodes.count, 0, MAXIMUM_NODES_PER_MODEL));

		memset(&nodes_to_be_physically_controlled, 0, sizeof(nodes_to_be_physically_controlled));
		if (object_can_interpolate(get_object_index()))
		{
			node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(get_object_index(), object, &match_assert_return(THIS_FILE, 3705, object)->object.node_orientations, sizeof(real_orientation), &node_orientations_count);
		}

		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			long root_physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			s_physics_model_rigid_body *root_physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, root_physics_model_rigid_body_index, s_physics_model_rigid_body);
			if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
			{
				for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
				{
					long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, index);
					s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);

					match_assert(THIS_FILE, 3720, IN_RANGE(physics_model_rigid_body->node_index, 0, physics_model->nodes.count-1));

					if (physics_model_rigid_body->node_index != NONE && !get_rigid_body_is_keyframed(rigid_body_index) && !simulation_controlled_nodes_bit_vector->test(physics_model_rigid_body->node_index))
					{
						long node_index = physics_model_rigid_body->node_index;
						bool child_of_root_node = false;
						while (node_index != NONE)
						{
							s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, node_index, s_physics_model_node);
							if (node_index == root_physics_model_rigid_body->node_index)
							{
								child_of_root_node = true;
								break;
							}
							node_index = node->parent_node_index;
						}

						if (!child_of_root_node || physics_model_rigid_body->node_index == root_physics_model_rigid_body->node_index)
						{
							s_physics_model_node *node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, physics_model_rigid_body->node_index, s_physics_model_node);
							long parent_node_index = node->parent_node_index;
							real_matrix4x3 *node_matrix = object_get_node_matrix(get_object_index(), physics_model_rigid_body->node_index);
							get_rigid_body_transform(rigid_body_index, node_matrix);
							node_matrix->position.z += z_offset;
							if (physics_model_rigid_body->node_index != root_physics_model_rigid_body->node_index)
							{
								hkRigidBody const *rigid_body = get_rigid_body(rigid_body_index);
								hkShapeCollection::AllocBuffer buffer;
								real_matrix4x3 local_transform;
								hkShape const *shape = rigid_body->shape;

								match_assert(THIS_FILE, 3760, shape->getType()==HK_SHAPE_LIST);

								hkShapeCollection const *list_shape = static_cast<hkShapeCollection const *>(shape);
								hkShape const *child_shape = list_shape->getChildShape(index, buffer);

								match_assert(THIS_FILE, 3765, child_shape->getType()==HK_SHAPE_TRANSFORM);

								hkTransformShape const *transform_shape = (hkTransformShape const *)child_shape;
								matrix4x3_from_hkTransform(&local_transform, &transform_shape->getTransform());
								matrix4x3_multiply(node_matrix, &local_transform, node_matrix);
							}
							any_nodes_body_slammed = true;

							match_assert(THIS_FILE, 3776, IN_RANGE(physics_model_rigid_body->node_index, 0, MAXIMUM_NODES_PER_MODEL-1));

							simulation_controlled_nodes_bit_vector->set(physics_model_rigid_body->node_index, true);
							nodes_to_be_physically_controlled.set(physics_model_rigid_body->node_index, true);
							while (parent_node_index != NONE)
							{
								s_physics_model_node *parent_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, parent_node_index, s_physics_model_node);
								nodes_to_be_physically_controlled.set(parent_node_index, true);
								parent_node_index = parent_node->parent_node_index;
							}
						}
					}
				}
			}
		}

		if (any_nodes_body_slammed && render_model->nodes.count > 0)
		{
			body_slam_unsimulated_nodes_recursive(0, simulation_controlled_nodes_bit_vector, &nodes_to_be_physically_controlled, node_orientations, node_orientations_count);
		}
	}
}

void c_havok_component::body_slam_unsimulated_nodes_recursive(long node_index, c_static_flags<MAXIMUM_NODES_PER_MODEL> *simulation_controlled_nodes_bit_vector, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *desired_simulation_controlled_nodes_bit_vector, real_orientation *node_orientations, long node_orientations_count)
{
	object_datum *object = object_get(get_object_index());
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 3814, object_definition);
	s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
	match_assert(THIS_FILE, 3816, model);
	s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
	s_physics_model_node *physics_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, node_index, s_physics_model_node);
	render_model_definition *render_model_definition = (::render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);

	match_assert(THIS_FILE, 3821, havok_can_modify_state());
	match_assert(THIS_FILE, 3822, desired_simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3823, simulation_controlled_nodes_bit_vector!=NULL);
	match_assert(THIS_FILE, 3824, IN_RANGE(node_index, 0, physics_model->nodes.count));

	if (physics_node->parent_node_index != NONE)
	{
		if (simulation_controlled_nodes_bit_vector->test(node_index))
		{
			if (node_orientations)
			{
				real_matrix4x3 *parent_transform = object_get_node_matrix(get_object_index(), physics_node->parent_node_index);
				real_matrix4x3 *transform = object_get_node_matrix(get_object_index(), node_index);

				match_assert(THIS_FILE, 3837, IN_RANGE(node_index, 0, node_orientations_count-1));

				real_matrix4x3 inverse_parent;
				real_matrix4x3 local_transform;
				matrix4x3_inverse(parent_transform, &inverse_parent);
				matrix4x3_multiply(&inverse_parent, transform, &local_transform);
				matrix4x3_to_orientation(&local_transform, &node_orientations[node_index]);
			}
		}
		else if (desired_simulation_controlled_nodes_bit_vector->test(node_index))
		{
			struct render_model_node *render_model_node = TAG_BLOCK_GET_ELEMENT(&render_model_definition->nodes, node_index, struct render_model_node);
			real_matrix4x3 *parent_transform = object_get_node_matrix(get_object_index(), physics_node->parent_node_index);
			real_matrix4x3 *matrix = object_get_node_matrix(get_object_index(), node_index);
			matrix4x3_rotation_from_quaternion(matrix, &render_model_node->default_rotation);
			matrix->position = render_model_node->default_translation;
			matrix4x3_multiply(parent_transform, matrix, matrix);
			simulation_controlled_nodes_bit_vector->set(node_index, true);
			if (node_orientations)
			{
				match_assert(THIS_FILE, 3857, IN_RANGE(node_index, 0, node_orientations_count-1));

				node_orientations[node_index].rotation = render_model_node->default_rotation;
				node_orientations[node_index].translation = render_model_node->default_translation;
				node_orientations[node_index].scale = 1.0f;
			}
		}
	}

	long child_node_index = physics_node->first_child_node_index;
	while (child_node_index != NONE)
	{
		s_physics_model_node *child_physics_node = TAG_BLOCK_GET_ELEMENT(&physics_model->nodes, child_node_index, s_physics_model_node);
		body_slam_unsimulated_nodes_recursive(child_node_index, simulation_controlled_nodes_bit_vector, desired_simulation_controlled_nodes_bit_vector, node_orientations, node_orientations_count);
		child_node_index = child_physics_node->next_sibling_node_index;
	}
}

void c_havok_component::align_rigid_bodies_to_object_tranform(long havok_component_index)
{
	match_assert(THIS_FILE, 3882, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 3883, havok_can_modify_state());

	if (is_constrained_to_world_bit())
	{
		bool was_connected_to_world = is_connected_to_world();

		if (!game_in_editor())
		{
			error(_error_category_objects, _error_delayed, "setting the position of an object at run time that is constrained to the world (%s)",
				object_describe(get_object_index()));
		}

		if (was_connected_to_world)
		{
			disconnect_from_havok_world();
		}

		clear_rigid_bodies();
		object_compute_node_matrices(get_object_index());
		havok_component_construct_rigid_bodies(havok_component_index);

		if (was_connected_to_world)
		{
			connect_to_havok_world();
		}
	}
	else if (is_one_body_object_space_component())
	{
		real_matrix4x3 object_matrix;
		real z_offset;

		match_assert(THIS_FILE, 3914, get_rigid_body_count()==1);
		object_get_world_matrix(get_object_index(), &object_matrix);

		if (TEST_FLAG(_object_mask_biped, object_get_type(get_object_index())) &&
			biped_calculate_invisible_crouched_uber_melee_z_offset(get_object_index(), &z_offset))
		{
			object_matrix.position.z -= z_offset;
		}
		set_rigid_body_transform(0, &object_matrix);
	}
	else
	{
		real_matrix4x3 object_matrix;
		real_matrix4x3 old_object_matrix;
		real_matrix4x3 inverse_old_object_matrix;
		real_matrix4x3 transform;

		calculate_object_transform(&old_object_matrix);
		object_get_world_matrix(get_object_index(), &object_matrix);
		matrix4x3_inverse(&old_object_matrix, &inverse_old_object_matrix);
		matrix4x3_multiply(&object_matrix, &inverse_old_object_matrix, &transform);
		match_assert_valid_real_matrix4x3(THIS_FILE, 3944, &transform);

		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			real_matrix4x3 transformed_matrix;
			real_matrix4x3 matrix;

			get_rigid_body_transform(rigid_body_index, &matrix);
			match_assert_valid_real_matrix4x3(THIS_FILE, 3953, &matrix);
			matrix4x3_multiply(&transform, &matrix, &transformed_matrix);

			/* Repeated alignment accumulates error: make the axes perpendicular again. */
			if (TEST_BIT(m_flags, _matrices_dirty_bit) || game_in_editor())
			{
				real scale;
				real_vector3d component;

				normalize3d(&transformed_matrix.forward);
				normalize3d(&transformed_matrix.left);
				normalize3d(&transformed_matrix.up);

				scale = dot_product3d(&transformed_matrix.up, &transformed_matrix.forward);
				scale_vector3d(&transformed_matrix.forward, scale, &component);
				subtract_vectors3d(&transformed_matrix.up, &component, &transformed_matrix.up);
				normalize3d(&transformed_matrix.up);
				cross_product3d(&transformed_matrix.up, &transformed_matrix.forward, &transformed_matrix.left);
				normalize3d(&transformed_matrix.left);
			}
			match_assert_valid_real_matrix4x3(THIS_FILE, 3974, &transformed_matrix);
			set_rigid_body_transform(rigid_body_index, &transformed_matrix);
		}

		SET_BIT(m_flags, _matrices_dirty_bit, true);
	}
}

bool c_havok_component::calculate_object_bounding_sphere(real_point3d *bounding_sphere_center, real *bounding_sphere_radius)
{
	match_assert(THIS_FILE, 4063, bounding_sphere_center!=NULL);
	match_assert(THIS_FILE, 4064, bounding_sphere_radius!=NULL);
	match_assert(THIS_FILE, 4065, g_havok_world!=NULL);
	match_assert(THIS_FILE, 4066, havok_can_modify_state());

	bool result = false;
	if (get_rigid_body_count() > 0 && is_connected_to_world() && is_physics_model_havok_component())
	{
		object_datum *object = object_get(get_object_index());
		struct object_definition *definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		if (!TEST_BIT(definition->object.runtime_flags, _object_runtime_user_specified_bounding_sphere_bit))
		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			hkAabb object_aabb;
			for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
			{
				hkCollidable const *rigid_body_collidable = get_rigid_body_collidable(rigid_body_index);
				real maximum_bounding_sphere_pad = 0.0f;
				hkAabb aabb;
				for (long index = 0; index < get_physics_model_rigid_body_index_count(rigid_body_index); index++)
				{
					long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, index);
					s_physics_model_rigid_body *physics_model_rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, physics_model_rigid_body_index, s_physics_model_rigid_body);
					real bounding_sphere_pad = physics_model_rigid_body->bounding_sphere_pad;
					maximum_bounding_sphere_pad = MAX(maximum_bounding_sphere_pad, bounding_sphere_pad);
				}

				match_vassert(THIS_FILE, 4096, static_cast<s_havok_world_broad_phase_layout *>(g_havok_world)->getBroadPhase()!=NULL, "g_havok_world->getBroadPhase()!=NULL");

				static_cast<s_havok_world_broad_phase_layout *>(g_havok_world)->getBroadPhase()->getAabb(rigid_body_collidable, aabb);
				if (maximum_bounding_sphere_pad != 0.0f)
				{
					for (long axis = 0; axis < 3; axis++)
					{
						real &minimum = aabb.m_min(axis);
						real &maximum = aabb.m_max(axis);
						minimum -= maximum_bounding_sphere_pad;
						maximum += maximum_bounding_sphere_pad;
					}
				}

				if (rigid_body_index == 0)
				{
					object_aabb = aabb;
				}
				else
				{
					object_aabb.m_min.setMin4(object_aabb.m_min, aabb.m_min);
					object_aabb.m_max.setMax4(object_aabb.m_max, aabb.m_max);
				}
			}

			{
				hkVector4 position;
				hkVector4 half_extents;
				real one_half = 0.5f;
				position.setAdd4(object_aabb.m_min, object_aabb.m_max);
				position.mul4(one_half);
				half_extents.setSub4(object_aabb.m_max, object_aabb.m_min);
				half_extents.mul4(one_half);
				real_point3d_from_hkVector4(bounding_sphere_center, &position);
				real radius = half_extents.length3();
				*bounding_sphere_radius = radius + _valid_real_epsilon;
			}

			match_assert(THIS_FILE, 4133, *bounding_sphere_radius>=_valid_real_epsilon);

			result = true;
		}
	}

	return result;
}
