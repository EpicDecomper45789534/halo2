#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/random_math.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_event.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_scheduler.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_event_handler.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_event_handler.cpp"

/* ---------- public code */

void c_simulation_event_handler::destroy()
{
	match_assert(THIS_FILE, 65, m_initialized);

	m_event_manager->deregister_client(this);
	m_world = NULL;
	m_event_manager = NULL;
	m_type_collection = NULL;
	m_initialized = false;
}

void c_simulation_event_handler::initialize(c_simulation_world *world, c_replication_event_manager *event_manager, c_simulation_type_collection *type_collection, c_simulation_entity_database *entity_database)
{
	match_assert(THIS_FILE, 33, !m_initialized);
	match_assert(THIS_FILE, 34, world);
	match_assert(THIS_FILE, 35, event_manager);
	match_assert(THIS_FILE, 36, type_collection);
	match_assert(THIS_FILE, 37, entity_database);

	m_world = world;
	m_event_manager = event_manager;
	m_type_collection = type_collection;
	m_entity_database = entity_database;
	m_event_manager->register_client(this);
	m_initialized = true;
}

char const *c_simulation_event_handler::get_event_type_name(long event_type) const
{
	match_assert(THIS_FILE, 84, m_initialized);
	match_assert(THIS_FILE, 85, m_type_collection);

	return m_type_collection->get_event_type_name(event_type);
}
