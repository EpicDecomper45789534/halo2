#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_util.h"
#include "game/players.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_event.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_view_telemetry.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_globals.cpp"

/* ---------- globals */

c_simulation_game_engine_event_definition g_simulation_game_engine_event_definition;
c_simulation_game_engine_request_boot_player_event_definition g_simulation_game_engine_request_boot_player_event_definition;

/* ---------- public code */

long c_simulation_game_engine_globals_definition::global_update_minimum_required_bits(s_entity_update_data const *update_data)
{
	unsigned long update_mask = update_data->update_mask;
	long minimum_required_bits = LONG_MAX;

	if (TEST_BIT(update_mask, _simulation_game_engine_update_team_mapping_bit))
	{
		long required_bits = 74;
		minimum_required_bits = MIN(minimum_required_bits, required_bits);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_current_state_bit))
	{
		long current_state_bits = 7;
		minimum_required_bits = MIN(minimum_required_bits, current_state_bits);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_game_finished_bit))
	{
		long game_finished_bits = 6;
		minimum_required_bits = MIN(minimum_required_bits, game_finished_bits);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_current_round_bit))
	{
		long current_round_bits = 10;
		minimum_required_bits = MIN(minimum_required_bits, current_round_bits);
	}

	if (TEST_BIT(update_mask, _simulation_game_engine_update_round_timer_bit))
	{
		long round_timer_bits = 21;
		minimum_required_bits = MIN(minimum_required_bits, round_timer_bits);
	}

	if (minimum_required_bits == LONG_MAX)
	{
		minimum_required_bits = 0;
	}

	return minimum_required_bits;
}

void c_simulation_game_engine_globals_definition::global_update_write_description_to_string(s_entity_update_data const *update_data, long buffer_length, char *buffer)
{
	unsigned long update_mask = update_data->update_mask;

	csstrnzcpy(buffer, "", buffer_length);

	if (update_mask & _simulation_game_engine_update_team_mapping_bit)
	{
		csstrnzcat(buffer, "team-mapping:", buffer_length);
	}

	if (update_mask & _simulation_game_engine_update_current_state_bit)
	{
		csstrnzcat(buffer, "current-state:", buffer_length);
	}

	if (update_mask & _simulation_game_engine_update_game_finished_bit)
	{
		csstrnzcat(buffer, "game-finished:", buffer_length);
	}

	if (update_mask & _simulation_game_engine_update_current_round_bit)
	{
		csstrnzcat(buffer, "current-round:", buffer_length);
	}

	if (update_mask & _simulation_game_engine_update_round_timer_bit)
	{
		csstrnzcat(buffer, "round-timer:", buffer_length);
	}
}

void c_simulation_game_engine_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	s_game_engine_event_data const *event_data = (s_game_engine_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 728, sizeof(*event_data)==event->get_payload_size());

	long required_bits = ((event_data->audience_player_index != NONE) ? 4 : 0) + 12
		+ ((event_data->cause_player_index != NONE) ? 4 : 0) + 1
		+ ((event_data->cause_team_index != NONE) ? 4 : 0) + 1
		+ ((event_data->effect_player_index != NONE) ? 4 : 0) + 1
		+ ((event_data->effect_team_index != NONE) ? 4 : 0) + 1
		+ ((event_data->event_quantity != 0) ? ((event_data->event_quantity != 1) ? 32 : 0) + 1 : 0);

	/* an original bug: this tests event in place of event_type, so the territory index of a territories event is not counted */
	if (event_data->event == _game_engine_event_type_territories)
	{
		required_bits += 4;
	}

	if (event_data->event == _game_engine_general_event_unused1)
	{
		required_bits += 32 * CHAR_BITS;
	}

	*minimum_required_bits = required_bits;
}

void c_simulation_game_engine_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	csnzprintf(buffer, buffer_length, "game engine");
}

void c_simulation_game_engine_request_boot_player_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1121, event);
	match_assert(THIS_FILE, 1122, telemetry_data);
	match_assert(THIS_FILE, 1123, out_minimum_required_bits);

	*out_minimum_required_bits = 8;
}

void c_simulation_game_engine_request_boot_player_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	match_assert(THIS_FILE, 1145, buffer);
	match_assert(THIS_FILE, 1146, buffer_length > 0);

	csnzprintf(buffer, buffer_length, "game engine request boot player");
}
