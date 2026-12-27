#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "effects/effects.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_encoding.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_items.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_weapons.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_weapons.cpp"

enum
{
	k_multiplayer_weapon_state_flag_count = 4
};

/* ---------- types */

struct s_simulation_weapon_creation_data
{
	s_simulation_item_creation_data item_creation;
};

struct s_simulation_weapon_state_data
{
	s_simulation_item_state_data item_state;
	byte multiplayer_state_flags;
	short multiplayer_weapon_identifier;
	short rounds_loaded;
	short rounds_inventory;
	real age;
};

/* ---------- globals */

c_simulation_weapon_entity_definition g_simulation_weapon_entity_definition;
c_simulation_weapon_fire_event_definition g_simulation_weapon_fire_event_definition;
c_simulation_weapon_reload_event_definition g_simulation_weapon_reload_event_definition;
c_simulation_weapon_pickup_event_definition g_simulation_weapon_pickup_event_definition;
c_simulation_weapon_put_away_event_definition g_simulation_weapon_put_away_event_definition;
c_simulation_weapon_drop_event_definition g_simulation_weapon_drop_event_definition;
c_simulation_weapon_effect_event_definition g_simulation_weapon_effect_event_definition;

static real const k_weapon_update_age_min = 0.0f;
static real const k_weapon_update_age_max = 1.0f;

/* ---------- public code */

unsigned long c_simulation_weapon_entity_definition::initial_update_mask()
{
	return c_simulation_item_entity_definition::initial_update_mask() |
		FLAG(_simulation_weapon_update_ammo_bit) |
		FLAG(_simulation_weapon_update_multiplayer_state_bit) |
		FLAG(_simulation_weapon_update_multiplayer_weapon_identifier_bit);
}

void c_simulation_weapon_entity_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits;

	c_simulation_item_entity_definition::update_minimum_required_bits(entity, update_data, &required_bits);
	required_bits += 3;

	if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_state_bit))
	{
		long multiplayer_state_required_bits = 18;
		required_bits = MIN(required_bits, multiplayer_state_required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_multiplayer_weapon_identifier_bit))
	{
		long multiplayer_weapon_identifier_required_bits = 19;
		required_bits = MIN(required_bits, multiplayer_weapon_identifier_required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_weapon_update_ammo_bit))
	{
		long ammo_required_bits = 40;
		required_bits = MIN(required_bits, ammo_required_bits);
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_weapon_fire_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	s_simulation_weapon_fire_event_data const *simulation_weapon_fire_event_data = (s_simulation_weapon_fire_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 922, event);
	match_assert(THIS_FILE, 921, out_minimum_required_bits);

	*out_minimum_required_bits = 6;
	*out_minimum_required_bits += simulation_definition_index_bits();
	if (simulation_weapon_fire_event_data->projectile_impact_valid)
	{
		*out_minimum_required_bits += 44;
	}
	if (simulation_weapon_fire_event_data->tracked_projectile_data_valid)
	{
		*out_minimum_required_bits += 19;
	}
}

void c_simulation_weapon_reload_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1384, event);
	match_assert(THIS_FILE, 1385, out_minimum_required_bits);

	*out_minimum_required_bits = 0;
}

void c_simulation_weapon_drop_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1576, event);
	match_assert(THIS_FILE, 1577, out_minimum_required_bits);

	*out_minimum_required_bits = 4;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

void c_simulation_weapon_put_away_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1826, event);
	match_assert(THIS_FILE, 1827, out_minimum_required_bits);

	*out_minimum_required_bits = 4;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

void c_simulation_weapon_pickup_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2078, event);
	match_assert(THIS_FILE, 2079, out_minimum_required_bits);

	*out_minimum_required_bits = 14;
}

void c_simulation_weapon_effect_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 2387, event);
	match_assert(THIS_FILE, 2388, out_minimum_required_bits);

	*out_minimum_required_bits = 37;
}
