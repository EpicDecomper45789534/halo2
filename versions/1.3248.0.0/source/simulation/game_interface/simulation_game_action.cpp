#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/behavior.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/players.h"
#include "items/item_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "objects/damage.h"
#include "objects/damage_effect_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/collisions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_damage.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "simulation/game_interface/simulation_game_units.h"
#include "simulation/game_interface/simulation_game_weapons.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "units/unit_internal.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_action.cpp"

static bool const k_simulation_object_interpolation_enabled = true;

/* ---------- prototypes */

bool simulation_query_predictive_control(long object_index, long query_type, long *out_player_index);
void simulation_action_object_create_build_entity_types(long object_index, bool top_level, long maximum_entity_count, long *out_entity_count, long *out_entity_types, long *out_entity_object_indices);

/* ---------- globals */

static real const k_orientation_interpolation_threshold = 0.0001f;
static real const k_position_delta_scale = 0.45f;
static real const k_orientation_interpolation_scale = 0.35f;
static real const k_position_delta_snap = 0.05f;

/* ---------- code */

bool simulation_query_object_placement(object_placement_data const *placement_data)
{
	bool place_object;

	if (placement_data->definition_index == NONE)
	{
		place_object = false;
	}
	else if (game_is_predicted())
	{
		long entity_type = simulation_entity_type_from_object_creation(placement_data->definition_index, true);
		place_object = entity_type == NONE;
	}
	else
	{
		place_object = true;
	}

	return place_object;
}

bool simulation_query_object_is_predicted(long object_index)
{
	bool predicted = false;

	if (game_is_predicted())
	{
		object_datum *object = object_get(object_index);
		predicted = object->object.simulation_entity_index != NONE;
	}

	return predicted;
}

bool simulation_query_predictive_control(long object_index, long query_type, long *out_player_index)
{
	long player_index = NONE;

	if (game_is_distributed())
	{
		object_datum *object = object_get(object_index);

		if (FLAG(object->object.object_identifier.get_type()) & _object_mask_unit)
		{
			unit_datum *unit = (unit_datum *)object;
			player_index = unit->unit.player_index;

			switch (query_type)
			{
			case _simulation_query_control_motion:
				if (player_index == NONE && unit->unit.motion_control_unit_index != NONE)
				{
					unit_datum *motion_control_unit = unit_get(unit->unit.motion_control_unit_index);
					player_index = motion_control_unit->unit.player_index;
				}
				break;

			case _simulation_query_control_weapon:
				if (player_index == NONE && unit->unit.weapon_control_unit_index != NONE)
				{
					unit_datum *weapon_control_unit = unit_get(unit->unit.weapon_control_unit_index);
					player_index = weapon_control_unit->unit.player_index;
				}
				break;
			}
		}
	}

	if (out_player_index)
	{
		*out_player_index = player_index;
	}

	return player_index != NONE;
}

void simulation_action_object_create_build_entity_types(long object_index, bool top_level, long maximum_entity_count, long *out_entity_count, long *out_entity_types, long *out_entity_object_indices)
{
	object_datum *object = object_get(object_index);
	object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);

	if (!TEST_BIT(object_header->flags, _object_header_being_deleted_bit) && object->object.simulation_entity_index == NONE)
	{
		long entity_type = simulation_entity_type_from_object_creation(object->definition_index, top_level);
		if (entity_type != NONE && VALID_INDEX(*out_entity_count, maximum_entity_count))
		{
			out_entity_types[*out_entity_count] = entity_type;
			out_entity_object_indices[*out_entity_count] = object_index;
			(*out_entity_count)++;

			long child_object_index = object->object.first_child_object_index;
			while (child_object_index != NONE)
			{
				object_datum *child_object = object_get(child_object_index);
				if (child_object->object.flags.test(_object_created_with_parent_bit))
				{
					simulation_action_object_create_build_entity_types(child_object_index, false, maximum_entity_count, out_entity_count, out_entity_types, out_entity_object_indices);
				}
				child_object_index = child_object->object.next_object_index;
			}
		}
	}
}

void simulation_action_object_update(long object_index, unsigned long flags);

/* The name is a guess: only the callee differs from simulation_action_object_update. */

void simulation_action_weapon_state_update(long weapon_index)
{
	if (game_is_distributed() && game_is_server())
	{
		long owner_unit_index = weapon_get_owner_unit_index(weapon_index);
		long owner_unit_inventory_index = weapon_get_owner_unit_inventory_index(weapon_index);

		if (owner_unit_index != NONE && owner_unit_inventory_index >= 0 && owner_unit_inventory_index < k_maximum_weapons_per_unit)
		{
			simulation_action_object_update(owner_unit_index, FLAG(_simulation_unit_update_first_weapon_state_bit + owner_unit_inventory_index));
		}
	}
}

void simulation_action_pickup_equipment(long unit_index, long equipment_index)
{
	if (unit_index != NONE && equipment_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			event_data.definition_index = equipment_index;
			event_data.pickup_type = _simulation_unit_pickup_type_grenade;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_pickup_powerup(long unit_index, long equipment_index)
{
	if (unit_index != NONE && equipment_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			event_data.definition_index = equipment_index;
			event_data.pickup_type = _simulation_unit_pickup_type_powerup;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_pickup_weapon(long unit_index, long weapon_definition_index)
{
	if (unit_index != NONE && weapon_definition_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			event_data.definition_index = weapon_definition_index;
			event_data.pickup_type = _simulation_unit_pickup_type_weapon;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_teleporter_blocked(long unit_index)
{
	if (unit_index != NONE)
	{
		unit_datum *unit = unit_get(unit_index);
		if (unit->unit.player_index != NONE)
		{
			long reference_object_index = unit_index;
			s_simulation_unit_pickup_event_data event_data = { 0 };

			event_data.definition_index = NONE;
			event_data.pickup_type = _simulation_unit_pickup_type_teleporter_blocked;

			simulation_event_generate_exclusive(_simulation_event_type_unit_pickup, 1, &reference_object_index, unit->unit.player_index, sizeof(event_data), &event_data, g_network_configuration.simulation.events[_simulation_event_type_unit_pickup].cancel_timer_milliseconds);
		}
	}
}

void simulation_action_apply_predicted_object(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	long update_result = simulation_evaluate_position_update(object_index, _position_update_context_predicted, position, forward, up, translational_velocity, angular_velocity);
	simulation_apply_position_update(object_index, _position_update_context_predicted, update_result, position, forward, up, translational_velocity, angular_velocity);
}
