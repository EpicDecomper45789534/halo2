#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/sector.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "game/game.h"
#include "game/game_portals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "sound/game_sound.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "visibility/visibility_portal_activation.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\devices\\device_machines.cpp"

enum
{
	MAXIMUM_OBJECTS_OPENING_MACHINE = 16,
	MACHINE_DOOR_OPEN_TICKS_DELAY = -3
};

/* ---------- prototypes */

void machine_update_havok_rigid_bodies(long machine_index, bool teleport);
static bool machine_definition_is_elevator(machine_definition *machine_definition);

/* ---------- globals */

bool debug_objects_machines = false;

/* ---------- code */

bool machine_compute_function_value(long machine_index, string_id function, real *value, bool *active)
{
	bool valid = false;
	machine_datum const *machine = machine_get(machine_index);

	if (machine->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, machine->object.havok_component_index, c_havok_component);

		match_assert(THIS_FILE, 498, active!=NULL);

		if (havok_component->compute_function_value(function, value, active))
		{
			valid = true;
		}
	}

	return valid;
}

void machine_update_havok_rigid_bodies(long machine_index, bool teleport);

bool object_is_elevator(long object_index)
{
	bool is_elevator = false;

	if (object_index != NONE)
	{
		machine_datum const *machine = machine_try_and_get(object_index);

		if (machine != NULL)
		{
			machine_definition *machine_definition = machine_definition_get(machine->definition_index);

			is_elevator = machine_definition_is_elevator(machine_definition);
		}
	}

	return is_elevator;
}

static bool machine_definition_is_elevator(struct machine_definition *machine_definition)
{
	bool is_elevator = false;

	match_assert(THIS_FILE, 626, machine_definition);

	if (TEST_FLAG(machine_definition->machine.flags, _machine_is_elevator_bit) && machine_definition->machine.elevator_node_index != NONE)
	{
		is_elevator = true;
	}

	return is_elevator;
}

short machine_pathfinding_policy(long machine_definition_index, s_scenario_machine *machine_placement)
{
	short result = _pathfinding_policy_none;

	if (machine_definition_index != NONE)
	{
		machine_definition const *machine_definition = machine_definition_get(machine_definition_index);

		match_assert(THIS_FILE, 669, machine_definition);

		switch (machine_definition->machine.pathfinding_policy)
		{
		case _machine_pathfinding_policy_discs:
			result = _pathfinding_policy_dynamic;
			break;
		case _machine_pathfinding_policy_sectors:
			result = _pathfinding_policy_static;
			break;
		case _machine_pathfinding_policy_cut_out:
			result = _pathfinding_policy_cut_out;
			break;
		default:
			result = _pathfinding_policy_none;
			break;
		}
	}

	return result;
}
