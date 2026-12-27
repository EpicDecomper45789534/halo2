#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_turrets.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_turrets.cpp"

/* ---------- types */

struct s_simulation_turret_creation_data
{
	s_simulation_object_creation_data object_creation;
	long parent_entity_index;
};

struct s_simulation_turret_state_data
{
	s_simulation_object_state_data object_state;
};

/* ---------- globals */

c_simulation_turret_entity_definition g_simulation_turret_entity_definition;

/* ---------- public code */

bool c_simulation_turret_entity_definition::handle_delete_object(long turret_index)
{
	bool detached = false;
	object_datum *turret = object_get(turret_index);

	if (turret->object.parent_object_index != NONE)
	{
		object_detach_simulation_entity(turret_index, turret->object.simulation_entity_index);
		detached = true;
	}

	return detached;
}
