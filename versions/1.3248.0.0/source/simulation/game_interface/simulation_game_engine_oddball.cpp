#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/game_interface/simulation_game_engine_oddball.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_oddball.cpp"

/* ---------- globals */

c_simulation_oddball_engine_globals_definition g_simulation_oddball_engine_globals_definition;

/* ---------- public code */

bool c_simulation_oddball_engine_globals_definition::entity_update_decode(bool initial_update, unsigned long *update_mask, long state_data_size, void *state_data, c_bitstream *packet)
{
	s_oddball_engine_state_data *oddball_state_data = (s_oddball_engine_state_data *)state_data;
	unsigned long update_mask_read = 0;
	bool success = true;

	match_assert(THIS_FILE, 144, update_mask);
	match_assert(THIS_FILE, 145, state_data_size==sizeof(struct s_oddball_engine_state_data));
	match_assert(THIS_FILE, 146, state_data);

	packet->push_structure("oddball-game-state", NONE, 0);
	success = global_update_decode(&update_mask_read, &oddball_state_data->global_state, packet);
	packet->pop_structure("oddball-game-state", NONE);

	success = success && update_mask_read != 0;
	*update_mask = update_mask_read;

	return success;
}
