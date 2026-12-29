/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_machines.h"
#include "game/game_allegiance.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "units/bipeds.h"

/* ---------- constants */

enum
{
	_game_team_player = 1
};

enum
{
	MAXIMUM_DOOR_ACTIVATION_OBJECTS = 16,
	MAXIMUM_ELEVATOR_OBJECTS = MAXIMUM_OBJECTS_PER_MAP
};

/* ---------- code */

void machines_initialize(void)
{
}

void machines_dispose(void)
{
}

void machines_initialize_for_new_map(void)
{
}

void machines_dispose_from_old_map(void)
{
}

void machine_place(long machine_index, struct scenario_machine_datum *scenario_machine)
{
	struct machine_datum *machine = machine_get(machine_index);

	device_add_scenario_information(machine_index, &scenario_machine->device);

	if (TEST_FLAG(scenario_machine->flags, _machine_does_not_operate_automatically_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit, TRUE);
	}

	if (TEST_FLAG(scenario_machine->flags, _machine_one_sided_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_one_sided_bit, TRUE);
	}

	if (TEST_FLAG(scenario_machine->flags, _machine_never_appears_locked_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_never_appears_locked_bit, TRUE);
	}

	if (TEST_FLAG(scenario_machine->flags, _machine_opened_by_melee_attack_bit))
	{
		SET_FLAG(machine->machine.flags, _machine_opened_by_melee_attack_bit, TRUE);
	}
}

boolean machine_new(long machine_index)
{
	struct machine_datum *machine = machine_get(machine_index);
	struct machine_definition *definition = machine_definition_get(machine->definition_index);

	SET_FLAG(machine->object.flags, _object_dynamic_lighting_recompute_bit, TRUE);
	SET_FLAG(machine->object.flags, _object_static_lighting_recompute_bit, TEST_FLAG(definition->machine.flags, _machine_is_elevator_bit));
	SET_FLAG(machine->object.flags, _object_static_lighting_raycast_sideways_bit, TEST_FLAG(definition->machine.flags, _machine_is_elevator_bit));

	return TRUE;
}

void machine_delete(long machine_index)
{
}

void machine_bumped(long machine_index, long unit_index)
{
	struct machine_datum *machine = machine_get(machine_index);
	struct machine_definition *definition = machine_definition_get(machine->definition_index);
}

void machine_try_to_open_with_damage(long machine_index)
{
	struct machine_datum *machine = machine_get(machine_index);
	struct machine_definition *definition = machine_definition_get(machine->definition_index);

	if (TEST_FLAG(machine->machine.flags, _machine_opened_by_melee_attack_bit))
	{
		device_set_actual_position(machine_index, 1.0f);
	}
}

boolean machine_update(long machine_index)
{
	struct machine_datum *machine = machine_get(machine_index);
	struct machine_definition *definition = machine_definition_get(machine->definition_index);

	if (definition->machine.type == _machine_type_gear)
	{
		machine->device.position += (1.0f - machine->device.power) * definition->device.runtime_maximum_depowered_position_velocity
			+ definition->device.runtime_maximum_powered_position_velocity * machine->device.power;

		if (machine->device.position >= 1.0f)
		{
			machine->device.position -= 1.0f;
		}

		machine->device.position_velocity = 0.0f;
		SET_FLAG(machine->device.flags, _device_position_changed_bit, TRUE);

		if (machine->device.position_group_index != NONE)
		{
			DATUM_GET(device_groups_data, machine->device.position_group_index, struct device_group_datum)->desired_value = machine->device.position;
		}
	}

	if (!TEST_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit) &&
		definition->machine.type == _machine_type_door &&
		!((game_time_get() + machine_index) & 3))
	{
		boolean open = FALSE;
		long object_indices[MAXIMUM_DOOR_ACTIVATION_OBJECTS];
		short object_count;
		short object_iterator_index;

		object_count = objects_in_sphere(FLAG(_object_class_collideable), _object_mask_biped, &machine->object.location,
			&machine->object.bounding_sphere_center,
			definition->device.automatic_activation_radius < _real_epsilon ? machine->object.bounding_sphere_radius : definition->device.automatic_activation_radius,
			object_indices, MAXIMUM_DOOR_ACTIVATION_OBJECTS);

		for (object_iterator_index = 0; object_iterator_index < object_count; object_iterator_index++)
		{
			struct unit_datum *unit = unit_get(object_indices[object_iterator_index]);
			struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
			boolean can_open = TRUE;

			if (TEST_FLAG(unit->object.damage_flags, _object_dead_bit) ||
				TEST_FLAG(unit_definition->unit.flags, _unit_cannot_open_doors_automatically_bit))
			{
				can_open = FALSE;
			}

			if (TEST_FLAG(machine->machine.flags, _machine_one_sided_bit) &&
				machine->device.position == 0.0f &&
				!game_team_is_enemy(_game_team_player, unit->object.owner_team_index))
			{
				real_vector3d vector;

				vector_from_points3d(&machine->object.bounding_sphere_center, &unit->object.bounding_sphere_center, &vector);

				if (dot_product3d(&vector, &machine->object.forward) > 0.0f)
				{
					can_open = FALSE;
				}
			}

			if (can_open)
			{
				open = TRUE;
			}
		}

		if (open)
		{
			if (machine->device.position_group_index != NONE)
			{
				device_group_set_desired_value(machine->device.position_group_index, 1.0f);
			}

			machine->machine.door_open_ticks = -3;
		}
	}

	if (definition->machine.type == _machine_type_door)
	{
		if (machine->device.position == 1.0f)
		{
			if (++machine->machine.door_open_ticks > definition->machine.runtime_door_open_ticks)
			{
				if (machine->device.position_group_index != NONE)
				{
					device_group_set_desired_value(machine->device.position_group_index, 0.0f);
				}
			}
		}
		else
		{
			machine->machine.door_open_ticks = 0;
		}
	}

	if (TEST_FLAG(definition->machine.flags, _machine_is_elevator_bit) &&
		definition->machine.elevator_node_index != NONE)
	{
		real_matrix4x3 *matrix = object_get_node_matrix(machine_index, definition->machine.elevator_node_index);
		real_vector3d delta;

		vector_from_points3d(&machine->machine.elevator_position, &matrix->position, &delta);

		if (delta.i != 0.0f || delta.j != 0.0f || delta.k != 0.0f)
		{
			long object_indices[MAXIMUM_ELEVATOR_OBJECTS];
			short object_count;
			short object_iterator_index;

			object_count = objects_in_sphere(FLAG(_object_class_collideable), _object_mask_biped, &machine->object.location,
				&machine->object.bounding_sphere_center, machine->object.bounding_sphere_radius,
				object_indices, MAXIMUM_ELEVATOR_OBJECTS);

			for (object_iterator_index = 0; object_iterator_index < object_count; object_iterator_index++)
			{
				long object_index = object_indices[object_iterator_index];
				struct biped_datum *biped = biped_get(object_index);

				if (biped->biped.elevator_object_index == machine_index)
				{
					real_point3d position;

					position.x = biped->object.position.x + delta.i;
					position.y = biped->object.position.y + delta.j;
					position.z = biped->object.position.z + delta.k;
					object_translate(object_index, &position, NULL);
				}
			}
		}

		machine->machine.elevator_position = matrix->position;
	}

	if (TEST_FLAG(machine->device.flags, _device_position_changed_bit))
	{
		object_translate(machine_index, &machine->object.position, NULL);
		SET_FLAG(machine->device.flags, _device_position_changed_bit, FALSE);
	}

	return TRUE;
}
