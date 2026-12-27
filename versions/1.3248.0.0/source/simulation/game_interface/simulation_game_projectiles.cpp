#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/materials.h"
#include "game/players.h"
#include "items/projectiles.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_priority.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_projectiles.cpp"

/* ---------- types */

struct s_simulation_projectile_creation_data
{
	s_simulation_object_creation_data object_creation;
	long owner_player_absolute_index;
	long target_entity_index;
	long target_entity_model_target_index;
	bool tracer;
	bool disable_deceleration;
};

struct s_simulation_projectile_state_data
{
	s_simulation_object_state_data object_state;
	bool at_rest;
};

/* ---------- globals */

c_simulation_projectile_entity_definition g_simulation_projectile_entity_definition;
c_simulation_projectile_attached_event_definition g_simulation_projectile_attached_event_definition;
c_simulation_projectile_effect_event_definition g_simulation_projectile_effect_event_definition;
c_simulation_projectile_impact_effect_event_definition g_simulation_projectile_impact_effect_event_definition;
c_simulation_projectile_object_impact_effect_event_definition g_simulation_projectile_object_impact_effect_event_definition;

static real const k_projectile_impact_effect_material_effect_min = 0.0f;
static real const k_projectile_impact_effect_material_effect_max = 1.0f;

/* ---------- public code */

long c_simulation_projectile_entity_definition::state_data_size()
{
	return sizeof(s_simulation_projectile_state_data);
}

bool c_simulation_projectile_entity_definition::handle_delete_object(long projectile_index)
{
	projectile_hide(projectile_index);

	return false;
}

bool c_simulation_projectile_entity_definition::get_object_interpolation_data(
	long state_data_size,
	void const *state_data,
	s_simulation_object_interploation_data *object_interpolation_data_out)
{
	s_simulation_projectile_state_data const *projectile_state_data = (s_simulation_projectile_state_data const *)state_data;

	match_assert(THIS_FILE, 406, state_data_size==sizeof(struct s_simulation_projectile_state_data));
	match_assert(THIS_FILE, 407, object_interpolation_data_out);

	*object_interpolation_data_out = projectile_state_data->object_state.interpolation_data;

	return true;
}

void c_simulation_projectile_entity_definition::set_object_interpolation_data(
	long state_data_size,
	void *state_data,
	s_simulation_object_interploation_data const *object_interpolation_data)
{
	s_simulation_projectile_state_data *projectile_state_data = (s_simulation_projectile_state_data *)state_data;

	match_assert(THIS_FILE, 421, state_data_size==sizeof(struct s_simulation_projectile_state_data));
	match_assert(THIS_FILE, 422, object_interpolation_data);

	projectile_state_data->object_state.interpolation_data = *object_interpolation_data;
}

void c_simulation_projectile_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 525, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "projectile creation: relevance=%5.3f", relevance);
}

void c_simulation_projectile_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;
	char object_description[1024];

	match_assert(THIS_FILE, 799, buffer);

	object_write_update_description_to_string(entity, update_data, sizeof(object_description), object_description);
	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "projectile update:%s relevance=%5.3f:period=%d", object_description, relevance, update_period);
}

void c_simulation_projectile_attached_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 899, out_minimum_required_bits);

	*out_minimum_required_bits = 111;
}

real c_simulation_projectile_attached_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1002, event);
	match_assert(THIS_FILE, 1003, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_projectile_effect_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	s_simulation_projectile_effect_event_data const *projectile_effect_data = (s_simulation_projectile_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1139, out_minimum_required_bits);

	*out_minimum_required_bits = 53;
	*out_minimum_required_bits += simulation_definition_index_bits();
	if (TEST_BIT(projectile_effect_data->projectile_effect_flags, _simulation_projectile_effect_material_response_bit))
	{
		*out_minimum_required_bits += 29;
	}
}

real c_simulation_projectile_effect_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;
	s_simulation_projectile_effect_event_data const *projectile_effect_data = (s_simulation_projectile_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1170, event);
	match_assert(THIS_FILE, 1171, telemetry_data);

	relevance = simulation_calculate_position_relevance(&projectile_effect_data->position, zero_relevance_distance, telemetry_data);

	return relevance;
}

void c_simulation_projectile_impact_effect_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	s_simulation_projectile_impact_effect_event_data const *projectile_impact_effect_data = (s_simulation_projectile_impact_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1510, event);
	match_assert(THIS_FILE, 1511, out_minimum_required_bits);

	*out_minimum_required_bits = 68;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_projectile_impact_effect_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;
	s_simulation_projectile_impact_effect_event_data const *projectile_impact_effect_data = (s_simulation_projectile_impact_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1440, event);
	match_assert(THIS_FILE, 1441, telemetry_data);

	relevance = simulation_calculate_position_relevance(&projectile_impact_effect_data->collision_point, zero_relevance_distance, telemetry_data);

	return relevance;
}

void c_simulation_projectile_object_impact_effect_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	s_simulation_projectile_object_impact_effect_event_data const *projectile_object_impact_effect_data = (s_simulation_projectile_object_impact_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1761, event);
	match_assert(THIS_FILE, 1762, telemetry_data);
	match_assert(THIS_FILE, 1763, out_minimum_required_bits);

	*out_minimum_required_bits = 76;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_projectile_object_impact_effect_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;
	s_simulation_projectile_object_impact_effect_event_data const *projectile_object_impact_effect_data = (s_simulation_projectile_object_impact_effect_event_data const *)event->get_payload_data();

	match_assert(THIS_FILE, 1682, event);
	match_assert(THIS_FILE, 1683, telemetry_data);

	relevance = simulation_calculate_position_relevance(&projectile_object_impact_effect_data->impact_effect_event_data.collision_point, zero_relevance_distance, telemetry_data);

	return relevance;
}
