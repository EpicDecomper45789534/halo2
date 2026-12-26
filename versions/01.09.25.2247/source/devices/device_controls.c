/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_controls.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\devices\\device_controls.c"

/* ---------- prototypes */

static void control_toggle(long control_index);

/* ---------- code */

void controls_initialize(void)
{
}

void controls_dispose(void)
{
}

void controls_initialize_for_new_map(void)
{
}

void controls_dispose_from_old_map(void)
{
}

void control_place(long control_index, struct scenario_control_datum *scenario_control)
{
	struct control_datum *control = control_get(control_index);
	struct control_definition *definition = control_definition_get(control->definition_index);

	device_add_scenario_information(control_index, &scenario_control->device);

	if (TEST_FLAG(scenario_control->flags, 0))
	{
		SET_FLAG(control->control.flags, 0, TRUE);
	}

	if (TEST_FLAG(scenario_control->flags, 4))
	{
		SET_FLAG(control->control.flags, 1, TRUE);
	}

	control->control.hud_override_index = scenario_control->hud_override_string_list_index - 1;
}

boolean control_new(long control_index)
{
	struct control_datum *control = control_get(control_index);
	struct control_definition *definition = control_definition_get(control->definition_index);

	return TRUE;
}

void control_delete(long control_index)
{
}

boolean control_update(long control_index)
{
	struct control_datum *control = control_get(control_index);
	struct control_definition *definition = control_definition_get(control->definition_index);

	return TRUE;
}

static void control_toggle(long control_index)
{
	struct control_datum *control = control_get(control_index);
	struct control_definition *definition = control_definition_get(control->definition_index);
	real value;

	if (control->device.position_group_index != NONE)
	{
		struct device_group_datum *group = DATUM_GET(device_groups_data, control->device.position_group_index, struct device_group_datum);

		switch (definition->control.type)
		{
		case _control_type_toggle_switch:
			value = group->desired_value > 0.5f ? 0.0f : 1.0f;
			break;
		case _control_type_on_button:
			value = 1.0f;
			break;
		case _control_type_off_button:
			value = 0.0f;
			break;
		case _control_type_call_button:
			value = definition->control.call_value;
			break;
		default:
			match_halt(THIS_FILE, 138);
			break;
		}

		if (device_group_set_desired_value(control->device.position_group_index, value))
		{
			if (value > 0.5f)
			{
				device_effect_new(control_index, definition->control.on_effect.index);
			}
			else
			{
				device_effect_new(control_index, definition->control.off_effect.index);
			}
		}
		else
		{
			device_effect_new(control_index, definition->control.deny_effect.index);
		}
	}
}

void control_touched(long control_index, long unit_index)
{
	struct control_datum *control = control_get(control_index);
	struct control_definition *definition = control_definition_get(control->definition_index);

	if (definition->control.trigger == _control_trigger_touched)
	{
		control_toggle(control_index);
	}
}

void control_destroyed(long control_index)
{
	struct control_datum *control = control_get(control_index);
	struct control_definition *definition = control_definition_get(control->definition_index);

	if (definition->control.trigger == _control_trigger_destroyed)
	{
		control_toggle(control_index);
	}
}
