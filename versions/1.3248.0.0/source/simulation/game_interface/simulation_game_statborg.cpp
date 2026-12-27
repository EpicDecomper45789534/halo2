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

bool c_simulation_game_statborg_entity_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_simulation_game_statborg_state_data const *statborg_state_data = (s_simulation_game_statborg_state_data const *)state_data;
	c_entity_update_encode_helper update;
	bool wrote_update = false;
	long const k_short_bits = SHORT_BITS;

	match_assert(THIS_FILE, 412, state_data);
	match_assert(THIS_FILE, 413, packet);

	packet->push_structure("game-engine-statborg-state", NONE, 0);
	if (update.make_room_for_update(packet, must_leave_space_bits, _simulation_game_statborg_update_first_player_bit, k_simulation_game_statborg_update_flag_count, update_mask))
	{
		for (long player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (update.write_component_header(_simulation_game_statborg_update_first_player_bit + player_index, "player-update-exists"))
			{
				for (long stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
				{
					packet->write_signed_integer("stat", statborg_state_data->player_data[player_index].stats[stat_index], k_short_bits);
				}
			}
			update.finish_component();
		}

		for (long team_index = 0; team_index < k_multiplayer_team_count; team_index++)
		{
			if (update.write_component_header(_simulation_game_statborg_update_first_team_bit + team_index, "team-update-exists"))
			{
				for (long stat_index = 0; stat_index < k_statborg_entry_total_stat_count; stat_index++)
				{
					packet->write_signed_integer("stat", statborg_state_data->team_data[team_index].stats[stat_index], k_short_bits);
				}
			}
			update.finish_component();
		}

		update.finish_update(update_mask_written);
		wrote_update = true;
	}
	packet->pop_structure("game-engine-statborg-state", NONE);

	return wrote_update;
}

inline long c_simulation_game_statborg_entity_definition::state_data_size()
{
	return sizeof(s_simulation_game_statborg_state_data);
}
