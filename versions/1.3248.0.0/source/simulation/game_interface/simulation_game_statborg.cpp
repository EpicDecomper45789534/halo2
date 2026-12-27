#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_statborg.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_statborg.cpp"

/* ---------- globals */

c_simulation_game_statborg_entity_definition g_simulation_game_statborg_entity_definition;

/* ---------- public code */

void c_simulation_game_statborg_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 154, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "statborg creation: relevance=%5.3f", relevance);
}

void c_simulation_game_statborg_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 207, buffer);

	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "statborg update: relevance=%5.3f:period=%d", relevance, update_period);
}
