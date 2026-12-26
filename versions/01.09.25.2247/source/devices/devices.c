/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_controls.h"
#include "devices/device_definitions.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "effects/effects.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_groups.h"

#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\devices\\devices.c"

/* ---------- prototypes */

static short device_group_new(real desired_value, unsigned long flags);
static void device_group_delete(short device_group_index);
static void create_initial_device_groups(void);

/* ---------- globals */

struct data_array *device_groups_data;
boolean debug_objects_devices;

/* ---------- public code */

void devices_initialize(void)
{
	device_groups_data = game_state_data_new("device groups", MAXIMUM_DEVICE_GROUPS_PER_MAP, sizeof(struct device_group_datum));

	match_assert(THIS_FILE, 72, device_groups_data);
}

void devices_dispose(void)
{
}

void devices_initialize_for_new_map(void)
{
	data_make_valid(device_groups_data);
	create_initial_device_groups();
}

void devices_dispose_from_old_map(void)
{
	data_make_invalid(device_groups_data);
}

boolean device_new(long device_index)
{
	struct device_datum *device = device_get(device_index);
	struct device_definition *definition = device_definition_get(device->definition_index);

	device->device.position_group_index = NONE;
	device->device.power_group_index = NONE;
	SET_FLAG(device->object.flags, _object_shadowless_bit, TRUE);

	return TRUE;
}

void device_delete(long device_index)
{
	struct device_datum *device = device_get(device_index);

	device_group_delete(device->device.power_group_index);
	device_group_delete(device->device.position_group_index);
}

boolean device_update(long device_index)
{
	struct device_datum *device = device_get(device_index);
	struct device_definition *definition = device_definition_get(device->definition_index);
	boolean remain_active = FALSE;

	if (device->device.power_group_index != NONE)
	{
		struct device_group_datum *power_group = DATUM_GET(device_groups_data, device->device.power_group_index, struct device_group_datum);

		if (power_group->desired_value != device->device.power || device->device.power_velocity != 0.0f)
		{
			real old_power = device->device.power;

			if (!accelerate_to_position(
				&device->device.power,
				&device->device.power_velocity,
				power_group->desired_value,
				definition->device.runtime_maximum_power_acceleration,
				definition->device.runtime_maximum_power_velocity,
				0.0f,
				1.0f,
				FALSE))
			{
				remain_active = TRUE;
			}

			if (old_power != device->device.power)
			{
				SET_FLAG(device->device.flags, _device_position_changed_bit, TRUE);
			}
		}
	}

	if (device->device.position_group_index != NONE)
	{
		struct device_group_datum *position_group = DATUM_GET(device_groups_data, device->device.position_group_index, struct device_group_datum);

		if (position_group->desired_value != device->device.position || device->device.position_velocity != 0.0f)
		{
			real maximum_position_acceleration = device->device.power * definition->device.runtime_maximum_powered_position_acceleration +
				(1.0f - device->device.power) * definition->device.runtime_maximum_depowered_position_acceleration;
			real maximum_position_velocity = device->device.power * definition->device.runtime_maximum_powered_position_velocity +
				(1.0f - device->device.power) * definition->device.runtime_maximum_depowered_position_velocity;
			boolean positive_position_velocity = device->device.position_velocity > 0.0f;

			if (device->device.delay_ticks >= definition->device.runtime_delay_ticks ||
				device->device.position != 0.0f ||
				position_group->desired_value < device->device.position)
			{
				real old_position_velocity = device->device.position_velocity;
				real old_position = device->device.position;

				if (fabs(device->device.position_velocity) > maximum_position_velocity)
				{
					device->device.position_velocity = positive_position_velocity ? maximum_position_velocity : -maximum_position_velocity;
				}

				if (accelerate_to_position(
					&device->device.position,
					&device->device.position_velocity,
					position_group->desired_value,
					maximum_position_acceleration,
					maximum_position_velocity,
					0.0f,
					1.0f,
					TEST_FLAG(definition->device.flags, _device_position_loops_bit)))
				{
					device_effect_new(device_index, positive_position_velocity ? definition->device.positive_stop_effect.index : definition->device.negative_stop_effect.index);
				}
				else
				{
					if (device->device.position_velocity != 0.0f && old_position_velocity * device->device.position_velocity <= 0.0f)
					{
						device_effect_new(device_index, device->device.position_velocity > old_position_velocity ? definition->device.positive_start_effect.index : definition->device.negative_start_effect.index);
					}
					remain_active = TRUE;
				}

				if (old_position != device->device.position)
				{
					SET_FLAG(device->device.flags, _device_position_changed_bit, TRUE);
				}
			}
			else
			{
				device->device.delay_ticks += 1;

				if (device->device.delay_ticks == 1)
				{
					device_effect_new(device_index, definition->device.delay_effect.index);
				}
			}
		}
		else
		{
			device->device.delay_ticks = 0;
		}
	}

	return remain_active;
}

void device_export_function_values(long device_index)
{
	struct device_datum *device = device_get(device_index);
	struct device_definition *definition = device_definition_get(device->definition_index);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		short function_mode = definition->device.function_modes[function_index];

		if (function_mode != _device_function_none)
		{
			real value = 0.0f;

			switch (function_mode)
			{
			case _device_function_power:
				value = device->device.power;
				break;
			case _device_function_change_in_power:
				if (device->device.power_velocity != 0.0f)
				{
					value = fabs(device->device.power_velocity) / definition->device.runtime_maximum_power_velocity;
				}
				break;
			case _device_function_position:
				value = device->device.position;
				break;
			case _device_function_change_in_position:
				if (device->device.position_velocity != 0.0f)
				{
					value = fabs(device->device.position_velocity) / definition->device.runtime_maximum_powered_position_velocity;
				}
				break;
			case _device_function_locked:
				if (device->device.power == 0.0f)
				{
					value = 1.0f;
				}

				if (device->object.type == _object_type_machine && device->device.position_group_index != NONE)
				{
					struct machine_datum *machine = machine_get(device_index);
					struct device_group_datum *position_group = DATUM_GET(device_groups_data, machine->device.position_group_index, struct device_group_datum);

					if (TEST_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit) ||
						TEST_FLAG(machine->machine.flags, _machine_one_sided_bit))
					{
						value = 1.0f;
					}

					if (TEST_FLAG(position_group->flags, _device_group_can_change_only_once_bit) &&
						TEST_FLAG(position_group->flags, _device_group_changed_once_bit))
					{
						value = 1.0f;
					}

					if (machine->device.position == 1.0f ||
						TEST_FLAG(machine->machine.flags, _machine_never_appears_locked_bit))
					{
						value = 0.0f;
					}
				}
				break;
			case _device_function_delay:
				value = (definition->device.runtime_delay_ticks <= 0.0f || device->device.delay_ticks == definition->device.runtime_delay_ticks) ?
					0.0f : device->device.delay_ticks / definition->device.runtime_delay_ticks;
				break;
			}

			device->object.incoming_function_values[function_index] = value;
		}
	}
}

void device_preprocess_node_orientations(long device_index, real_orientation *node_orientations)
{
	struct device_datum *device = device_get(device_index);
	struct device_definition *definition = device_definition_get(device->definition_index);
	struct animation_graph *graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->object.animation_graph.index);

	if (graph->device_animations.count)
	{
		struct animation_graph_device_animations *device_animations = TAG_BLOCK_GET_ELEMENT(&graph->device_animations, 0, struct animation_graph_device_animations);

		if (device_animations)
		{
			if (device_animations->animations.count > _device_animation_position)
			{
				short animation_index = ((short *)device_animations->animations.address)[_device_animation_position];

				if (animation_index != NONE)
				{
					struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation);
					real position = TEST_FLAG(device->device.flags, _device_position_reversed_bit) ? 1.0f - device->device.position : device->device.position;
					real frame_index = TEST_FLAG(definition->device.flags, _device_position_loops_bit) ? animation->frame_count * position : (animation->frame_count - 1) * position;

					if (TEST_FLAG(definition->device.flags, _device_position_animation_not_interpolated_bit))
					{
						overlay_animation_apply(animation, (short)frame_index, node_orientations);
					}
					else
					{
						overlay_animation_apply_continuous(animation, frame_index, node_orientations);
					}
				}
			}

			if (device_animations->animations.count > _device_animation_power)
			{
				short animation_index = ((short *)device_animations->animations.address)[_device_animation_power];

				if (animation_index != NONE)
				{
					struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation);

					overlay_animation_apply_continuous(animation, animation->frame_count * device->device.power, node_orientations);
				}
			}
		}
	}
}

real device_get_position(long device_index)
{
	if (device_index != NONE)
	{
		struct device_datum *device = device_get(device_index);

		return device->device.position;
	}

	return 0.0f;
}

real device_get_power(long device_index)
{
	if (device_index != NONE)
	{
		struct device_datum *device = device_get(device_index);

		return device->device.power;
	}

	return 0.0f;
}

void device_set_never_appears_locked(long device_index, boolean never_appears_locked)
{
	if (device_index != NONE)
	{
		struct machine_datum *machine = machine_try_and_get(device_index);

		if (machine)
		{
			SET_FLAG(machine->machine.flags, _machine_never_appears_locked_bit, never_appears_locked);
		}
	}
}

void device_group_set_actual_value(short group_index, real value)
{
	struct object_iterator iterator;
	struct device_datum *device;
	struct device_group_datum *device_group;

	value = PIN(value, 0.0f, 1.0f);
	device_group = DATUM_GET(device_groups_data, group_index, struct device_group_datum);
	device_group->desired_value = value;

	object_iterator_new(&iterator, _object_mask_device, 0);
	while ((device = (struct device_datum *)object_iterator_next(&iterator)) != NULL)
	{
		if (device->device.power_group_index == group_index)
		{
			SET_FLAG(device->device.flags, _device_position_changed_bit, TRUE);
			device->device.power = value;
			device->device.power_velocity = 0.0f;
		}

		if (device->device.position_group_index == group_index)
		{
			SET_FLAG(device->device.flags, _device_position_changed_bit, TRUE);
			device->device.position = value;
			device->device.position_velocity = 0.0f;
		}
	}
}

void device_one_sided_set(long device_index, boolean one_sided)
{
	struct machine_datum *machine = machine_try_and_get(device_index);

	if (machine)
	{
		SET_FLAG(machine->machine.flags, _machine_one_sided_bit, one_sided);
	}
}

void device_operates_automatically_set(long device_index, boolean operates_automatically)
{
	struct machine_datum *machine = machine_try_and_get(device_index);

	if (machine)
	{
		SET_FLAG(machine->machine.flags, _machine_does_not_operate_automatically_bit, !operates_automatically);
	}
}

void device_group_change_only_once_more_set(long device_group_index, boolean change_only_once)
{
	if (device_group_index != NONE)
	{
		struct device_group_datum *device_group = DATUM_GET(device_groups_data, device_group_index, struct device_group_datum);

		SET_FLAG(device_group->flags, _device_group_can_change_only_once_bit, change_only_once);
		SET_FLAG(device_group->flags, _device_group_changed_once_bit, FALSE);
	}
}

real device_group_get_value(short group_index)
{
	struct device_group_datum *device_group = DATUM_GET(device_groups_data, group_index, struct device_group_datum);

	return device_group->desired_value;
}

void device_touched(long device_index, long unit_index)
{
	struct device_datum *device = device_get(device_index);

	switch (device->object.type)
	{
	case _object_type_machine:
		machine_bumped(device_index, unit_index);
		break;
	case _object_type_control:
		control_touched(device_index, unit_index);
		break;
	}
}

boolean device_can_change_position(long device_index)
{
	struct device_datum *device = device_get(device_index);
	boolean can_change_position = FALSE;

	if (device->device.position_group_index != NONE)
	{
		struct device_group_datum *position_group = DATUM_GET(device_groups_data, device->device.position_group_index, struct device_group_datum);
		struct device_group_datum *power_group = DATUM_GET(device_groups_data, device->device.power_group_index, struct device_group_datum);

		can_change_position = TRUE;

		if (TEST_FLAG(position_group->flags, _device_group_can_change_only_once_bit) &&
			TEST_FLAG(position_group->flags, _device_group_changed_once_bit))
		{
			can_change_position = FALSE;
		}

		if (TEST_FLAG(device->device.flags, _device_not_usable_bit))
		{
			can_change_position = FALSE;
		}

		if (power_group->desired_value != 1.0f)
		{
			can_change_position = FALSE;
		}
	}

	return can_change_position;
}

void device_effect_new(long device_index, long effect_index)
{
	if (effect_index != NONE)
	{
		struct device_datum *device = device_get(device_index);

		switch (tag_get_group_tag(effect_index))
		{
		case 'effe':
			effect_new_from_object(effect_index, device_index, device_index, NONE, device->device.position, device->device.power, NULL, NULL);
			break;
		case 'snd!':
			object_impulse_sound_new(device_index, effect_index, NONE, global_origin3d, global_forward3d, 1.0f);
			break;
		default:
			match_halt(THIS_FILE, 761);
		}
	}
}

static short device_group_new(real desired_value, unsigned long flags)
{
	short group_index = (short)datum_new(device_groups_data);

	if (group_index != NONE)
	{
		struct device_group_datum *device_group = DATUM_GET(device_groups_data, group_index, struct device_group_datum);

		device_group->desired_value = desired_value;
		device_group->flags = (word)flags;
	}
	else
	{
		match_vassert(THIS_FILE, 785, FALSE, "no more free device groups");
	}

	return group_index;
}

static void device_group_delete(short device_group_index)
{
	if (device_group_index != NONE)
	{
		struct device_group_datum *device_group = DATUM_GET(device_groups_data, device_group_index, struct device_group_datum);

		if (TEST_FLAG(device_group->flags, _device_group_runtime_bit))
		{
			datum_delete(device_groups_data, device_group_index);
		}
	}
}

static void create_initial_device_groups(void)
{
	struct scenario *scenario = global_scenario_get();
	short group_index;

	for (group_index = 0; group_index < scenario->device_groups.count; group_index++)
	{
		struct scenario_device_group *scenario_group = TAG_BLOCK_GET_ELEMENT(&scenario->device_groups, group_index, struct scenario_device_group);
		unsigned long flags = 0;
		short new_group_index;

		if (TEST_FLAG(scenario_group->flags, _scenario_device_group_can_change_only_once_bit))
		{
			SET_FLAG(flags, _device_group_can_change_only_once_bit, TRUE);
		}

		new_group_index = device_group_new(scenario_group->initial_value, flags);
		match_assert(THIS_FILE, 825, new_group_index==group_index);
	}
}

void device_render_debug(long device_index)
{
#ifdef DEBUG
	struct device_datum *device = device_get(device_index);

	if (debug_objects_devices)
	{
		char string[512];
		real_point3d text_point;

		csstrcpy(string, "");
		sprintf(string + csstrlen(string), "power %.2f/vel %.2f", device->device.power, device->device.power_velocity);

		if (device->device.power_group_index != NONE)
		{
			struct device_group_datum *power_group = DATUM_GET(device_groups_data, device->device.power_group_index, struct device_group_datum);

			sprintf(string + csstrlen(string), " (group %d desired %.2f)", DATUM_INDEX_TO_ABSOLUTE_INDEX(device->device.power_group_index), power_group->desired_value);
		}

		sprintf(string + csstrlen(string), "|nposition %.2f/vel %.2f", device->device.position, device->device.position_velocity);

		if (device->device.position_group_index != NONE)
		{
			struct device_group_datum *position_group = DATUM_GET(device_groups_data, device->device.position_group_index, struct device_group_datum);

			sprintf(string + csstrlen(string), " (group %d desired %.2f)", DATUM_INDEX_TO_ABSOLUTE_INDEX(device->device.position_group_index), position_group->desired_value);
		}

		object_get_origin(device_index, &text_point);
		point_from_line3d(&text_point, global_up3d, 0.4f, &text_point);
		render_debug_string_at_point(FALSE, &text_point, string, global_real_argb_white);
	}
#endif
}

boolean device_group_set_desired_value(short group_index, real desired_value)
{
	boolean success = FALSE;

	desired_value = PIN(desired_value, 0.0f, 1.0f);

	if (group_index != NONE)
	{
		struct device_group_datum *device_group = DATUM_GET(device_groups_data, group_index, struct device_group_datum);

		if (device_group->desired_value != desired_value &&
			(!TEST_FLAG(device_group->flags, _device_group_can_change_only_once_bit) || !TEST_FLAG(device_group->flags, _device_group_changed_once_bit)))
		{
			SET_FLAG(device_group->flags, _device_group_changed_once_bit, TRUE);
			device_group->desired_value = desired_value;
			success = TRUE;
		}
	}

	if (success)
	{
		struct object_iterator iterator;
		struct device_datum *device;

		object_iterator_new(&iterator, _object_mask_device, 0);
		while ((device = (struct device_datum *)object_iterator_next(&iterator)) != NULL)
		{
			struct device_definition *definition = device_definition_get(device->definition_index);

			if (device->device.power_group_index == group_index)
			{
				device_effect_new(iterator.index, desired_value > 0.0f ? definition->device.repowered_effect.index : definition->device.depowered_effect.index);
			}
		}
	}

	return success;
}

void device_set_actual_position(long device_index, real desired_value)
{
	if (device_index != NONE)
	{
		struct device_datum *device = device_get(device_index);

		if (device->device.position_group_index != NONE)
		{
			device_group_set_actual_value(device->device.position_group_index, desired_value);
		}
	}
}

void device_add_scenario_information(long device_index, struct scenario_device_datum *scenario_device)
{
	struct device_datum *device = device_get(device_index);
	struct device_definition *definition = device_definition_get(device->definition_index);
	struct device_group_datum *power_group;
	struct device_group_datum *position_group;

	device->device.power_group_index = scenario_device->power_group_index == NONE ?
		device_group_new(TEST_FLAG(scenario_device->flags, _scenario_device_initially_off_bit) ? 0.0f : 1.0f, FLAG(_device_group_runtime_bit)) :
		scenario_device->power_group_index;
	device->device.position_group_index = scenario_device->position_group_index == NONE ?
		device_group_new(TEST_FLAG(scenario_device->flags, _scenario_device_initially_open_bit) ? 1.0f : 0.0f,
			TEST_FLAG(scenario_device->flags, _scenario_device_changes_only_once_bit) ? FLAG(_device_group_runtime_bit)|FLAG(_device_group_can_change_only_once_bit) : FLAG(_device_group_runtime_bit)) :
		scenario_device->position_group_index;

	device->device.power = DATUM_GET(device_groups_data, device->device.power_group_index, struct device_group_datum)->desired_value;
	device->device.position = DATUM_GET(device_groups_data, device->device.position_group_index, struct device_group_datum)->desired_value;

	power_group = DATUM_GET(device_groups_data, device->device.power_group_index, struct device_group_datum);
	position_group = DATUM_GET(device_groups_data, device->device.position_group_index, struct device_group_datum);

	if (TEST_FLAG(scenario_device->flags, _scenario_device_position_reversed_bit))
	{
		SET_FLAG(device->device.flags, _device_position_reversed_bit, TRUE);
	}

	if (TEST_FLAG(scenario_device->flags, _scenario_device_not_usable_bit))
	{
		SET_FLAG(device->device.flags, _device_not_usable_bit, TRUE);
	}
}

boolean device_frontfacing(long device_index, real_point3d const *point, real_vector3d const *vector)
{
	struct control_datum *control = control_try_and_get(device_index);
	boolean frontfacing = TRUE;

	if (control)
	{
		struct object_marker marker;

		if (!TEST_FLAG(control->control.flags, 0) &&
			object_get_marker_by_name(device_index, "front", &marker, 1) == 1 &&
			dot_product3d(&marker.matrix.forward, vector) > 0.0f)
		{
			frontfacing = FALSE;
		}
	}

	return frontfacing;
}

boolean device_set_desired_position(long device_index, real desired_value)
{
	if (device_index != NONE)
	{
		struct device_datum *device = device_get(device_index);

		if (device->device.position_group_index != NONE)
		{
			return device_group_set_desired_value(device->device.position_group_index, desired_value);
		}
	}

	return FALSE;
}

void device_set_power(long device_index, real power)
{
	if (device_index != NONE)
	{
		struct device_datum *device = device_get(device_index);

		SET_FLAG(device->device.flags, _device_position_changed_bit, TRUE);
		device->device.power = power;
		device_group_set_desired_value(device->device.power_group_index, power);
	}
}
