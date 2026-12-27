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

bool c_simulation_game_engine_globals_definition::build_baseline_state_data(long creation_data_size, void const *creation_data, long baseline_state_data_size, void *baseline_state_data)
{
	bool baseline_valid = false;

	match_assert(THIS_FILE, 96, creation_data_size==0);
	match_assert(THIS_FILE, 97, baseline_state_data_size==state_data_size());
	match_assert(THIS_FILE, 98, baseline_state_data);

	if (entity_type() == game_engine_globals_get_simulation_entity_type())
	{
		game_engine_globals_build_simulation_baseline(baseline_state_data_size, baseline_state_data);
		baseline_valid = true;
	}

	return baseline_valid;
}

long c_simulation_game_engine_globals_definition::creation_data_size()
{
	return 0;
}

void c_simulation_game_engine_globals_definition::creation_minimum_required_bits(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long *minimum_required_bits)
{
	match_assert(THIS_FILE, 249, minimum_required_bits);

	*minimum_required_bits = 0;
}

void c_simulation_game_engine_globals_definition::write_creation_description_to_string(s_simulation_entity const *entity, s_simulation_view_telemetry_data const *telemetry_data, long buffer_length, char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 278, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "game engine global creation: relevance=%5.3f", relevance);
}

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

bool c_simulation_game_engine_globals_definition::global_update_encode(unsigned long update_mask, unsigned long *update_mask_written, s_game_engine_state_data const *state_data, c_bitstream *packet, long must_leave_space_bits)
{
	c_entity_update_encode_helper update;
	bool wrote_update = false;

	match_assert(THIS_FILE, 510, state_data);
	match_assert(THIS_FILE, 511, packet);

	packet->push_structure("global-game-state", NONE, 0);

	if (update.make_room_for_update(packet, must_leave_space_bits, 0, k_simulation_game_engine_update_flag_count, update_mask))
	{
		if (update.write_component_header(_simulation_game_engine_update_team_mapping_bit, "team-mapping-exists"))
		{
			packet->write_integer("initial-teams", state_data->initial_teams, 8);
			packet->write_integer("valid-designators", state_data->valid_team_designators, 9);
			packet->write_integer("valid-teams", state_data->valid_teams, 8);
			packet->write_integer("active-teams", state_data->active_teams, 8);
			packet->write_integer("ever-active-teams", state_data->ever_active_teams, 8);
			packet->write_integer("initial-team-count", state_data->initial_team_count, 5);

			for (long team_designator_index = 0; team_designator_index < k_multiplayer_team_designator_count; team_designator_index++)
			{
				if (TEST_BIT(state_data->valid_team_designators, team_designator_index))
				{
					packet->write_integer("team-designator-to-team-index", state_data->team_designator_to_team_index[team_designator_index], 4);
				}
				else
				{
					match_assert(THIS_FILE, 537, state_data->team_designator_to_team_index[team_designator_index]==NONE);
				}
			}
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_update_current_state_bit, "current-state-exists"))
		{
			packet->write_integer("current-state", state_data->current_state, 2);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_update_game_finished_bit, "game-finished-exists"))
		{
			packet->write_bool("game-finished", state_data->game_finished != 0);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_update_current_round_bit, "current-round-exists"))
		{
			packet->write_integer("current-round", state_data->round_index, 5);
		}
		update.finish_component();

		if (update.write_component_header(_simulation_game_engine_update_round_timer_bit, "round-timer-exists"))
		{
			packet->write_integer("round-timer", state_data->round_timer + 1, 16);
		}
		update.finish_component();

		update.finish_update(update_mask_written);
		wrote_update = true;
	}

	packet->pop_structure("global-game-state", NONE);

	return wrote_update;
}

long c_simulation_game_engine_event_definition::event_type()
{
	return _simulation_event_type_game_engine;
}

long c_simulation_game_engine_event_definition::payload_size()
{
	return sizeof(s_game_engine_event_data);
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

void c_simulation_game_engine_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_game_engine_event_data const *event_data = (s_game_engine_event_data const *)payload;

	match_assert(THIS_FILE, 854, payload_size==sizeof(struct s_game_engine_event_data));
	match_assert(THIS_FILE, 855, payload);
	match_assert(THIS_FILE, 856, packet);

	packet->write_integer("event-type", event_data->event_type, 4);
	packet->write_integer("type", event_data->event, 6);

	packet->write_bool("audience-player-index-is-none", event_data->audience_player_index == NONE);
	if (event_data->audience_player_index != NONE)
	{
		packet->write_integer("audience-player-index", event_data->audience_player_index, 4);
	}

	packet->write_bool("cause-player-index-is-none", event_data->cause_player_index == NONE);
	if (event_data->cause_player_index != NONE)
	{
		packet->write_integer("cause-player-index", event_data->cause_player_index, 4);
	}

	packet->write_bool("cause-team-index-is-none", event_data->cause_team_index == NONE);
	if (event_data->cause_team_index != NONE)
	{
		packet->write_integer("cause-team-index", event_data->cause_team_index, 4);
	}

	packet->write_bool("effect-player-index-is-none", event_data->effect_player_index == NONE);
	if (event_data->effect_player_index != NONE)
	{
		packet->write_integer("effect-player-index", event_data->effect_player_index, 4);
	}

	packet->write_bool("effect-team-index-is-none", event_data->effect_team_index == NONE);
	if (event_data->effect_team_index != NONE)
	{
		packet->write_integer("effect-team-index", event_data->effect_team_index, 4);
	}

	packet->write_bool("event-quantity-is-zero", event_data->event_quantity == 0);
	if (event_data->event_quantity != 0)
	{
		packet->write_bool("event-quantity-is-one", event_data->event_quantity == 1);
		if (event_data->event_quantity != 1)
		{
			packet->write_integer("event-quantity", event_data->event_quantity, 32);
		}
	}

	if (event_data->event_type == _game_engine_event_type_territories)
	{
		packet->write_integer("territories", event_data->territory_index + 1, 4);
	}

	if (event_data->event == _game_engine_general_event_unused1)
	{
		byte dummy_bytes[32];
		csmemset(dummy_bytes, 0, sizeof(dummy_bytes));
		packet->write_raw_data("dummy", dummy_bytes, SIZEOF_BITS(dummy_bytes));
	}
}

bool c_simulation_game_engine_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_game_engine_event_data *event_data = (s_game_engine_event_data *)payload;

	match_assert(THIS_FILE, 927, payload_size==sizeof(struct s_game_engine_event_data));
	match_assert(THIS_FILE, 928, payload);
	match_assert(THIS_FILE, 929, packet);

	event_data->event_type = packet->read_integer("event-type", 4);
	event_data->event = packet->read_integer("type", 6);

	event_data->audience_player_index = NONE;
	if (!packet->read_bool("audience-player-index-is-none"))
	{
		event_data->audience_player_index = packet->read_integer("audience-player-index", 4);
	}

	event_data->cause_player_index = NONE;
	if (!packet->read_bool("cause-player-index-is-none"))
	{
		event_data->cause_player_index = packet->read_integer("cause-player-index", 4);
	}

	event_data->cause_team_index = NONE;
	if (!packet->read_bool("cause-team-index-is-none"))
	{
		event_data->cause_team_index = packet->read_integer("cause-team-index", 4);
	}

	event_data->effect_player_index = NONE;
	if (!packet->read_bool("effect-player-index-is-none"))
	{
		event_data->effect_player_index = packet->read_integer("effect-player-index", 4);
	}

	event_data->effect_team_index = NONE;
	if (!packet->read_bool("effect-team-index-is-none"))
	{
		event_data->effect_team_index = packet->read_integer("effect-team-index", 4);
	}

	event_data->event_quantity = 0;
	if (!packet->read_bool("event-quantity-is-zero"))
	{
		event_data->event_quantity = 1;
		if (!packet->read_bool("event-quantity-is-one"))
		{
			event_data->event_quantity = packet->read_integer("event-quantity", 32);
		}
	}

	if (event_data->event_type == _game_engine_event_type_territories)
	{
		event_data->territory_index = (short)(packet->read_integer("territories", 4) - 1);
	}
	else
	{
		event_data->territory_index = 0;
	}

	if (event_data->event == _game_engine_general_event_unused1)
	{
		byte dummy_bytes[32];
		packet->read_raw_data("dummy", dummy_bytes, SIZEOF_BITS(dummy_bytes));
	}

	return true;
}

long c_simulation_game_engine_request_boot_player_event_definition::event_type()
{
	return _simulation_event_type_game_engine_request_boot_player;
}

long c_simulation_game_engine_request_boot_player_event_definition::payload_size()
{
	return sizeof(s_game_engine_request_boot_player_event_data);
}

void c_simulation_game_engine_request_boot_player_event_definition::minimum_required_bits(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 1154, event);
	match_assert(THIS_FILE, 1155, telemetry_data);
	match_assert(THIS_FILE, 1156, out_minimum_required_bits);

	*out_minimum_required_bits = 8;
}

void c_simulation_game_engine_request_boot_player_event_definition::write_description_to_string(c_replication_outgoing_event const *event, s_simulation_view_telemetry_data const *telemetry_data, real zero_relevance_distance, long buffer_length, char *buffer)
{
	match_assert(THIS_FILE, 1178, buffer);
	match_assert(THIS_FILE, 1179, buffer_length > 0);

	csnzprintf(buffer, buffer_length, "game engine request boot player");
}

void c_simulation_game_engine_request_boot_player_event_definition::event_payload_encode(long payload_size, void const *payload, c_bitstream *packet)
{
	s_game_engine_request_boot_player_event_data const *event_data = (s_game_engine_request_boot_player_event_data const *)payload;

	match_assert(THIS_FILE, 1195, payload_size==sizeof(struct s_game_engine_request_boot_player_event_data));
	match_assert(THIS_FILE, 1196, payload);
	match_assert(THIS_FILE, 1197, packet);

	packet->write_integer("booted-player-index", event_data->booted_player_index, 4);
	packet->write_integer("booting-player-index", event_data->booting_player_index, 4);
}

bool c_simulation_game_engine_request_boot_player_event_definition::event_payload_decode(long payload_size, void *payload, c_bitstream *packet)
{
	s_game_engine_request_boot_player_event_data *event_data = (s_game_engine_request_boot_player_event_data *)payload;

	match_assert(THIS_FILE, 1214, payload_size==sizeof(struct s_game_engine_request_boot_player_event_data));
	match_assert(THIS_FILE, 1215, payload);
	match_assert(THIS_FILE, 1216, packet);

	event_data->booted_player_index = packet->read_integer("booted-player-index", 4);
	event_data->booting_player_index = packet->read_integer("booting-player-index", 4);

	return true;
}
