#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "models/model_definitions.h"
#include "networking/network_event.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_entities.cpp"

/* ---------- public code */

void simulation_entity_update(long entity_index, long object_index, unsigned long flags)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		if (entity_database->entity_is_local(entity_index))
		{
			entity_database->entity_update(entity_index, flags, false);
		}
	}
}

/* Sends the update also to views that would skip it. The name is a guess. */
void simulation_entity_force_update(long entity_index, long object_index, unsigned long flags)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		if (entity_database->entity_is_local(entity_index))
		{
			entity_database->entity_update(entity_index, flags, true);
		}
	}
}

char const *simulation_entity_type_get_name(long entity_type)
{
	char const *entity_type_name = NULL;
	c_simulation_world *world = simulation_get_world();
	c_simulation_entity_database *entity_database = world->get_entity_database();

	entity_type_name = entity_database->get_entity_type_name(entity_type);

	return entity_type_name;
}

long simulation_entity_type_from_game_engine()
{
	return game_engine_globals_get_simulation_entity_type();
}
