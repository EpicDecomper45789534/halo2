#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/game_interface/simulation_game_engine_ctf.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_ctf.cpp"

/* ---------- globals */

c_simulation_ctf_engine_globals_definition g_simulation_ctf_engine_globals_definition;

/* ---------- public code */

void c_simulation_ctf_engine_globals_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char global_update_description[1024];

	match_assert(THIS_FILE, 170, buffer);

	global_update_write_description_to_string(update_data, sizeof(global_update_description), global_update_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "ctf update: %s relevance=%5.3f: period=%d", global_update_description, relevance, update_period);
}
