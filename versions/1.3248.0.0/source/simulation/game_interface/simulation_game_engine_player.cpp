#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_engine.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_engine_player.cpp"

/* ---------- globals */

static real const k_speed_multiplier_minimum = 0.0f;
static real const k_speed_multiplier_maximum = 2.0f;

c_simulation_game_engine_player_entity_definition g_simulation_game_engine_player_entity_definition;

/* ---------- public code */

void c_simulation_game_engine_player_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 176, minimum_required_bits);

	*minimum_required_bits = 5;
}

void c_simulation_game_engine_player_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 204, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "player creation: relevance=%5.3f", relevance);
}

void c_simulation_game_engine_player_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 362, buffer);

	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "player update: relevance=%5.3f: period=%d", relevance, update_period);
}

void c_simulation_game_engine_player_entity_definition::entity_creation_encode(
	long creation_data_size,
	void const *creation_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet)
{
	s_simulation_game_engine_player_creation_data const *player_creation_data = (s_simulation_game_engine_player_creation_data const *)creation_data;

	match_assert(THIS_FILE, 400, creation_data_size==sizeof(struct s_simulation_game_engine_player_creation_data));
	match_assert(THIS_FILE, 401, creation_data);
	match_assert(THIS_FILE, 402, packet);

	packet->push_structure("player-create", NONE, 0);
	packet->write_integer("absolute-player-index", player_creation_data->absolute_player_index, 5);
	packet->pop_structure("player-create", NONE);
}

bool c_simulation_game_engine_player_entity_definition::entity_creation_decode(
	long creation_data_size,
	void *creation_data,
	c_bitstream *packet)
{
	s_simulation_game_engine_player_creation_data *player_creation_data = (s_simulation_game_engine_player_creation_data *)creation_data;

	match_assert(THIS_FILE, 424, creation_data_size==sizeof(struct s_simulation_game_engine_player_creation_data));
	match_assert(THIS_FILE, 425, creation_data);
	match_assert(THIS_FILE, 426, packet);

	packet->push_structure("player-create", NONE, 0);
	player_creation_data->absolute_player_index = (short)packet->read_integer("absolute-player-index", 5);
	packet->pop_structure("player-create", NONE);

	bool success = player_creation_data->absolute_player_index >= 0 && player_creation_data->absolute_player_index < k_maximum_multiplayer_players;

	return success;
}

bool c_simulation_game_engine_player_entity_definition::build_baseline_state_data(
	long creation_data_size,
	void const *creation_data,
	long baseline_state_data_size,
	void *baseline_state_data)
{
	s_simulation_game_engine_player_creation_data const *player_creation_data = (s_simulation_game_engine_player_creation_data const *)creation_data;
	bool baseline_valid = true;

	match_assert(THIS_FILE, 524, baseline_state_data_size==state_data_size());
	match_assert(THIS_FILE, 525, baseline_state_data);
	match_assert(THIS_FILE, 526, player_creation_data->absolute_player_index>=0 && player_creation_data->absolute_player_index<k_maximum_multiplayer_players);

	game_engine_globals_build_player_baseline(player_creation_data->absolute_player_index, baseline_state_data_size, baseline_state_data);

	return baseline_valid;
}

bool c_simulation_game_engine_player_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	match_assert(THIS_FILE, 938, creation_data_a);
	match_assert(THIS_FILE, 939, creation_data_b);
	match_assert(THIS_FILE, 940, creation_data_size == sizeof(s_simulation_game_engine_player_creation_data));

	return true;
}

unsigned long c_simulation_game_engine_player_entity_definition::initial_update_mask()
{
	return 0;
}

bool c_simulation_game_engine_player_entity_definition::entity_replication_required_for_view_activation(
	s_simulation_entity const *entity)
{
	return true;
}

bool c_simulation_game_engine_player_entity_definition::entity_attached_to_object(
	s_simulation_entity const *entity)
{
	return false;
}

bool c_simulation_game_engine_player_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}
