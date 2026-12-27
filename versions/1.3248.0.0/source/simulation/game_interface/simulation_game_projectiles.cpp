#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/materials.h"
#include "game/players.h"
#include "items/projectiles.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_projectiles.cpp"

/* ---------- types */

struct s_simulation_projectile_creation_data
{
	s_simulation_object_creation_data object_creation;
	long owner_player_absolute_index;
	long target_entity_index;
	long target_entity_model_target_index;
	bool tracer;
	bool disable_deceleration;
};

struct s_simulation_projectile_state_data
{
	s_simulation_object_state_data object_state;
	bool at_rest;
};

/* ---------- globals */

c_simulation_projectile_entity_definition g_simulation_projectile_entity_definition;
c_simulation_projectile_attached_event_definition g_simulation_projectile_attached_event_definition;
c_simulation_projectile_effect_event_definition g_simulation_projectile_effect_event_definition;
c_simulation_projectile_impact_effect_event_definition g_simulation_projectile_impact_effect_event_definition;
c_simulation_projectile_object_impact_effect_event_definition g_simulation_projectile_object_impact_effect_event_definition;

static real const k_projectile_impact_effect_material_effect_min = 0.0f;
static real const k_projectile_impact_effect_material_effect_max = 1.0f;

/* ---------- public code */

bool c_simulation_projectile_entity_definition::handle_delete_object(long projectile_index)
{
	projectile_hide(projectile_index);

	return false;
}
