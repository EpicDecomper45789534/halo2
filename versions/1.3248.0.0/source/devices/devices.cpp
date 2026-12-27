#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cseries/allocation.h"
#include "devices/device_controls.h"
#include "devices/device_definitions.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "effects/effects.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage_owner.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "render/render_debug.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\devices\\devices.cpp"

enum
{
	MAXIMUM_DEVICE_GROUPS_PER_SCENARIO = 128,
	MAXIMUM_DEVICE_GROUPS_PER_MAP = 1024,
	MAXIMUM_EDITOR_DEVICE_GROUPS = 5 * MAXIMUM_DEVICE_GROUPS_PER_MAP
};

static real const k_device_position_epsilon = 0.000001f;

/* ---------- prototypes */

long device_group_new(real desired_value, unsigned long flags);

/* ---------- globals */

bool debug_objects_devices;
s_data_array *device_groups_data;
bool device_groups_non_gamestate;

/* ---------- code */

void devices_initialize(void)
{
	if (game_in_editor())
	{
		device_groups_data = data_new("device groups", MAXIMUM_EDITOR_DEVICE_GROUPS, sizeof(device_group_datum), 0, THIS_FILE, 98, g_normal_allocation);
		device_groups_non_gamestate = true;
	}
	else
	{
		device_groups_data = data_new("device groups", MAXIMUM_DEVICE_GROUPS_PER_MAP, sizeof(device_group_datum), 0, THIS_FILE, 103, g_gamestate_allocation);
		device_groups_non_gamestate = false;
	}

	match_assert(THIS_FILE, 106, device_groups_data);
}

void devices_dispose(void)
{
	if (device_groups_non_gamestate)
	{
		if (device_groups_data != NULL)
		{
			data_dispose(device_groups_data, THIS_FILE, 118);
			device_groups_data = NULL;
		}
		device_groups_non_gamestate = false;
	}
}

void device_groups_reset(void)
{
	c_data_iterator<device_group_datum> device_group_iterator;
	device_group_iterator.begin(device_groups_data);
	while (device_group_iterator.next())
	{
		device_group_set_actual_value(device_group_iterator.get_index(), device_group_iterator.get_datum()->initial_value);
		SET_BIT(device_group_iterator.get_datum()->flags, _device_group_changed_once_bit, false);
	}
}

void device_group_set_actual_value(long group_index, real value);

real device_group_get_value(long group_index)
{
	device_group_datum const *device_group = device_group_get(group_index);

	return device_group->desired_value;
}

void device_touched(long device_index, long unit_index)
{
	device_datum const *device = device_get(device_index);

	switch (device->object.object_identifier.get_type())
	{
	case _object_type_control:
		control_touched(device_index, unit_index);
		break;
	}
}

long device_group_new(real desired_value, unsigned long flags)
{
	long group_index = datum_new(device_groups_data);

	if (group_index != NONE)
	{
		device_group_datum *device_group = device_group_get(group_index);

		device_group->desired_value = desired_value;
		device_group->initial_value = desired_value;
		device_group->flags = (word)flags;
	}
	else
	{
		match_vassert(THIS_FILE, 1167, false, "no more free device groups");
	}

	return group_index;
}
