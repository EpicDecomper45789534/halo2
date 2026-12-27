#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_event.h"
#include "networking/replication/replication_scheduler.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_entity_database.cpp"

/* ---------- public code */

void c_simulation_entity_database::destroy()
{
	match_assert(THIS_FILE, 115, m_initialized);
	match_assert(THIS_FILE, 116, m_entity_manager);

	reset();
	m_entity_manager->detach_client(this);
	m_initialized = false;
	m_world = NULL;
	m_entity_manager = NULL;
	m_type_collection = NULL;
}

char const *c_simulation_entity_database::get_entity_type_name(long entity_type) const
{
	match_assert(THIS_FILE, 210, m_initialized);
	match_assert(THIS_FILE, 211, m_type_collection);

	return m_type_collection->get_entity_type_name(entity_type);
}

void c_simulation_entity_database::rotate_entity_index(long *entity_index) const
{
	match_assert(THIS_FILE, 449, m_entity_manager);
	match_assert(THIS_FILE, 450, entity_index);

	if (*entity_index != NONE)
	{
		*entity_index = m_entity_manager->rotate_entity_index(*entity_index);
	}
}

void c_simulation_entity_database::initialize(c_simulation_world *world, c_replication_entity_manager *entity_manager, c_simulation_type_collection *type_collection)
{
	match_assert(THIS_FILE, 35, !m_initialized);
	match_assert(THIS_FILE, 36, world);
	match_assert(THIS_FILE, 37, world->exists());
	match_assert(THIS_FILE, 38, entity_manager);
	match_assert(THIS_FILE, 39, type_collection);

	m_resetting = false;
	m_world = world;
	m_entity_manager = entity_manager;
	m_type_collection = type_collection;
	entity_manager->attach_client(this);
	reset();
	m_initialized = true;
}


void c_simulation_entity_database::debug_render()
{
}
