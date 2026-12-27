#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_engine.h"
#include "game/game_engine_util.h"
#include "game/materials.h"
#include "game/players.h"
#include "interface/hud.h"
#include "items/equipment.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "objects/damage_reporting.h"
#include "objects/object_constants.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_units.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"
#include "sound/game_sound.h"
#include "tag_files/tag_files.h"
#include "units/unit_action_system.h"
#include "units/unit_definitions.h"
#include "units/unit_internal.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_units.cpp"

/* the program loads this number from a variable of this file; the name is ours */
static real const k_maximum_melee_target_distance_squared = 4.0f;

/* ---------- types */

struct s_simulation_unit_creation_data
{
	s_simulation_object_creation_data object_creation;
	s_player_appearance player_appearance;
	short team_index;
};

struct s_simulation_unit_weapon_state_data
{
	long weapon_definition_index;
	short multiplayer_weapon_identifier;
	short rounds_loaded;
	short rounds_inventory;
	real age;
};

struct s_simulation_unit_state_data
{
	s_simulation_object_state_data object_state;
	short controlling_player_absolute_index;
	short controlling_simulation_actor_index;
	long parent_vehicle_entity_index;
	short parent_seat_index;
	real_vector3d desired_aiming_vector;
	s_unit_weapon_set desired_weapon_set;
	s_simulation_unit_weapon_state_data weapons[MAXIMUM_WEAPONS_PER_UNIT];
	char grenade_counts[k_unit_grenade_types_count];
	bool active_camouflage_active;
	real active_camouflage;
	real active_camouflage_regrowth_rate;
};

/* ---------- globals */

c_simulation_unit_entity_definition g_simulation_unit_entity_definition;
c_simulation_unit_enter_vehicle_event_definition g_simulation_unit_enter_vehicle_event_definition;
c_simulation_unit_exit_vehicle_event_definition g_simulation_unit_exit_vehicle_event_definition;
c_simulation_unit_board_vehicle_event_definition g_simulation_unit_board_vehicle_event_definition;
c_simulation_unit_grenade_initiate_event_definition g_simulation_unit_grenade_initiate_event_definition;
c_simulation_unit_grenade_release_event_definition g_simulation_unit_grenade_release_event_definition;
c_simulation_unit_melee_damage_event_definition g_simulation_unit_melee_damage_event_definition;
c_simulation_unit_melee_initiate_event_definition g_simulation_unit_melee_initiate_event_definition;
c_simulation_vehicle_flip_event_definition g_simulation_vehicle_flip_event_definition;
c_simulation_vehicle_trick_event_definition g_simulation_vehicle_trick_event_definition;
c_simulation_unit_pickup_event_definition g_simulation_unit_pickup_event_definition;

static real const k_weapon_age_minimum = 0.0f;
static real const k_weapon_age_maximum = 1.0f;
static real const k_active_camouflage_minimum = 0.0f;
static real const k_active_camouflage_maximum = 1.0f;
static real const k_active_camouflage_regrowth_minimum = 0.0f;
static real const k_active_camouflage_regrowth_maximum = 1.0f;
static real const k_melee_damage_scale_minimum = 0.0f;
static real const k_melee_damage_scale_maximum = 1.0f;

/* ---------- public code */

bool c_simulation_unit_entity_definition::object_required_to_join_game(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);

	return !unit->object.damage_flags.test(_object_dead_bit);
}

bool c_simulation_unit_entity_definition::promote_object_to_authority(long unit_index)
{
	unit_detach_simulation_entity(unit_index);

	return true;
}
