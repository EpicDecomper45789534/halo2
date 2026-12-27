#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "simulation/game_interface/simulation_game_engine_king.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_king.cpp"

/* ---------- globals */

c_simulation_king_engine_globals_definition g_simulation_king_engine_globals_definition;

/* ---------- public code */

void c_simulation_king_engine_globals_definition::update_minimum_required_bits(s_simulation_entity const *entity, s_entity_update_data const *update_data, long *minimum_required_bits)
{
	unsigned long update_mask = update_data->update_mask;
	long required_bits = global_update_minimum_required_bits(update_data) + (k_simulation_king_update_flag_count - k_simulation_game_engine_update_flag_count);

	if (TEST_BIT(update_mask, _simulation_king_update_hill_index_bit))
	{
		long hill_id_bits = 11;
		required_bits = MIN(hill_id_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_king_update_players_in_hill_bit))
	{
		long players_in_hill_bits = 23;
		required_bits = MIN(players_in_hill_bits, required_bits);
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_king_engine_globals_definition::write_update_description_to_string(s_simulation_entity const *entity, s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char global_update_description[1024];

	match_assert(THIS_FILE, 135, buffer);

	global_update_write_description_to_string(update_data, sizeof(global_update_description), global_update_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "king update: %s relevance=%5.3f: period=%d", global_update_description, relevance, update_period);
}
