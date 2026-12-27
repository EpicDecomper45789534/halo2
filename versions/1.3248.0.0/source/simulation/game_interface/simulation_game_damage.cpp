#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "networking/network_event.h"
#include "networking/network_utilities.h"
#include "networking/replication/replication_entity.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "simulation/game_interface/simulation_game_damage.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_events.h"
#include "simulation/game_interface/simulation_game_internal.h"
#include "simulation/game_interface/simulation_game_objects.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_event_definition.h"
#include "simulation/simulation_priority.h"
#include "tag_files/tag_group_tags.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\game_interface\\simulation_game_damage.cpp"

enum
{
	k_breakable_surface_group_surface_count = 32
};

/* ---------- globals */

c_simulation_damage_aftermath_event_definition g_simulation_damage_aftermath_event_definition;
c_simulation_damage_section_response_event_definition g_simulation_damage_section_response_event_definition;
c_simulation_breakable_surface_damage_event_definition g_simulation_breakable_surface_damage_event_definition;
c_simulation_breakable_surface_group_entity_definition g_simulation_breakable_surface_group_entity_definition;

/* ---------- public code */

long c_simulation_damage_aftermath_event_definition::payload_size()
{
	return sizeof(s_simulation_damage_aftermath_event_data);
}

void c_simulation_damage_aftermath_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 150, event);
	match_assert(THIS_FILE, 151, out_minimum_required_bits);

	*out_minimum_required_bits = 64;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_damage_aftermath_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 192, event);
	match_assert(THIS_FILE, 193, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_damage_aftermath_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "damage aftermath: relevance=%5.3f", relevance);
}

void c_simulation_damage_aftermath_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet, bool unknown)
{
	s_simulation_damage_aftermath_event_data const *damage_aftermath_data = (s_simulation_damage_aftermath_event_data const *)payload;

	match_assert(THIS_FILE, 223, payload_size==sizeof(struct s_simulation_damage_aftermath_event_data));
	match_assert(THIS_FILE, 224, payload);
	match_assert(THIS_FILE, 225, packet);

	simulation_definition_index_encode_raw("damage-definition-index", packet, &damage_aftermath_data->damage_definition_index);
	packet->write_integer("damage-owner-player-index", damage_aftermath_data->damage_owner_player_absolute_index + 1, 5);
	packet->write_bool("direction-valid", damage_aftermath_data->direction_valid);
	if (damage_aftermath_data->direction_valid)
	{
		packet->write_unit_vector("direction", &damage_aftermath_data->direction);
	}
	packet->write_quantized_real("scale", damage_aftermath_data->scale, k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum, 5, false);
	packet->write_quantized_real("shake-scale", damage_aftermath_data->shake_scale, k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum, 5, false);
	packet->write_bool("shield-depleted-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_shield_depleted_bit));
	packet->write_bool("area-of-effect-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_area_of_effect_bit));
	packet->write_bool("any-damage-dealt-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_any_damage_dealt_bit));
	packet->write_bool("damaged-by-friendly-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_damaged_by_friendly_bit));
	packet->write_bool("silent-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_silent_bit));
	packet->write_bool("killed-instantly-flag", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_killed_instantly_bit));
	packet->write_bool("outside-aoe-dmg-range", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_outside_aoe_damage_range_bit));
	packet->write_bool("lethal-headshot-bit", TEST_BIT(damage_aftermath_data->result_flags, _object_damage_aftermath_headshot_bit));
	packet->write_quantized_real("body-damage", damage_aftermath_data->body_damage, k_damage_aftermath_body_damage_minimum, k_damage_aftermath_body_damage_maximum, 7, false);
	packet->write_quantized_real("shield-damage", damage_aftermath_data->shield_damage, k_damage_aftermath_shield_damage_minimum, k_damage_aftermath_shield_damage_maximum, 6, false);
	packet->write_integer("body-part", damage_aftermath_data->body_part + 1, 4);
	packet->write_integer("node-index", damage_aftermath_data->node_index + 1, 8);
	packet->write_integer("ping-type", damage_aftermath_data->ping_type, 3);
	packet->write_integer("damage-reporting-info", damage_aftermath_data->damage_reporting_info, 8);
}

bool c_simulation_damage_aftermath_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet, bool unknown)
{
	s_simulation_damage_aftermath_event_data *damage_aftermath_data = (s_simulation_damage_aftermath_event_data *)payload;

	match_assert(THIS_FILE, 328, payload_size==sizeof(struct s_simulation_damage_aftermath_event_data));
	match_assert(THIS_FILE, 329, payload);
	match_assert(THIS_FILE, 330, packet);

	simulation_definition_index_decode_raw("damage-definition-index", packet, &damage_aftermath_data->damage_definition_index);
	damage_aftermath_data->damage_owner_player_absolute_index = (short)(packet->read_integer("damage-owner-player-index", 5) - 1);
	damage_aftermath_data->flags = 0;
	damage_aftermath_data->direction_valid = packet->read_bool("direction-valid");
	if (damage_aftermath_data->direction_valid)
	{
		packet->read_unit_vector("direction", &damage_aftermath_data->direction);
	}
	else
	{
		damage_aftermath_data->direction = *global_zero_vector3d;
	}
	damage_aftermath_data->scale = packet->read_quantized_real("scale", k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum, 5, false);
	damage_aftermath_data->shake_scale = packet->read_quantized_real("shake-scale", k_damage_aftermath_scale_minimum, k_damage_aftermath_scale_maximum, 5, false);
	damage_aftermath_data->result_flags = 0;
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_shield_depleted_bit, packet->read_bool("shield-depleted-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_area_of_effect_bit, packet->read_bool("area-of-effect-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_any_damage_dealt_bit, packet->read_bool("any-damage-dealt-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_damaged_by_friendly_bit, packet->read_bool("damaged-by-friendly-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_silent_bit, packet->read_bool("silent-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_killed_instantly_bit, packet->read_bool("killed-instantly-flag"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_outside_aoe_damage_range_bit, packet->read_bool("outside-aoe-dmg-range"));
	SET_FLAG(damage_aftermath_data->result_flags, _object_damage_aftermath_headshot_bit, packet->read_bool("lethal-headshot-bit"));
	damage_aftermath_data->body_damage = packet->read_quantized_real("body-damage", k_damage_aftermath_body_damage_minimum, k_damage_aftermath_body_damage_maximum, 7, false);
	damage_aftermath_data->shield_damage = packet->read_quantized_real("shield-damage", k_damage_aftermath_shield_damage_minimum, k_damage_aftermath_shield_damage_maximum, 6, false);
	damage_aftermath_data->body_part = (short)(packet->read_integer("body-part", 4) - 1);
	damage_aftermath_data->node_index = (short)(packet->read_integer("node-index", 8) - 1);
	damage_aftermath_data->ping_type = packet->read_integer("ping-type", 3);
	damage_aftermath_data->damage_reporting_info = (byte)packet->read_integer("damage-reporting-info", 8);

	return true;
}

long c_simulation_damage_section_response_event_definition::payload_size()
{
	return sizeof(s_simulation_damage_section_response_data);
}

void c_simulation_damage_section_response_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 629, event);
	match_assert(THIS_FILE, 630, out_minimum_required_bits);

	*out_minimum_required_bits = 9;
}

real c_simulation_damage_section_response_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 647, event);
	match_assert(THIS_FILE, 648, telemetry_data);

	relevance = simulation_calculate_event_relevance(this, event, zero_relevance_distance, telemetry_data, NULL);

	return relevance;
}

void c_simulation_damage_section_response_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	real relevance = calculate_relevance(event, telemetry_data, zero_relevance_distance);

	csnzprintf(buffer, buffer_length, "damage section response: relevance=%5.3f", relevance);
}

void c_simulation_damage_section_response_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet, bool unknown)
{
	s_simulation_damage_section_response_data const *simulation_damage_section_response_data = (s_simulation_damage_section_response_data const *)payload;

	match_assert(THIS_FILE, 696, payload_size==sizeof(struct s_simulation_damage_section_response_data));
	match_assert(THIS_FILE, 697, payload);
	match_assert(THIS_FILE, 698, packet);

	packet->write_integer("damage-section-index", simulation_damage_section_response_data->damage_section_index, 4);
	packet->write_integer("response-index", simulation_damage_section_response_data->response_index, 4);
	packet->write_integer("damage-section-response-type", simulation_damage_section_response_data->response_type, 1);
}

bool c_simulation_damage_section_response_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet, bool unknown)
{
	s_simulation_damage_section_response_data *simulation_damage_section_response_data = (s_simulation_damage_section_response_data *)payload;

	match_assert(THIS_FILE, 715, payload_size==sizeof(struct s_simulation_damage_section_response_data));
	match_assert(THIS_FILE, 716, payload);
	match_assert(THIS_FILE, 717, packet);

	simulation_damage_section_response_data->damage_section_index = packet->read_integer("damage-section-index", 4);
	simulation_damage_section_response_data->response_index = packet->read_integer("response-index", 4);
	simulation_damage_section_response_data->response_type = packet->read_integer("damage-section-response-type", 1);

	return true;
}

long c_simulation_breakable_surface_damage_event_definition::payload_size()
{
	return sizeof(s_simulation_breakable_surface_damage_event_data);
}

void c_simulation_breakable_surface_damage_event_definition::minimum_required_bits(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *out_minimum_required_bits)
{
	match_assert(THIS_FILE, 895, event);
	match_assert(THIS_FILE, 896, out_minimum_required_bits);

	*out_minimum_required_bits = 151;
	*out_minimum_required_bits += simulation_definition_index_bits();
}

real c_simulation_breakable_surface_damage_event_definition::calculate_relevance(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance)
{
	return 0.0f;
}

void c_simulation_breakable_surface_damage_event_definition::write_description_to_string(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data,
	real zero_relevance_distance,
	long buffer_length,
	char *buffer)
{
	match_assert(THIS_FILE, 947, event);
	match_assert(THIS_FILE, 948, telemetry_data);
	match_assert(THIS_FILE, 949, buffer_length > 0);
	match_assert(THIS_FILE, 950, buffer);

	csnzprintf(buffer, buffer_length, "damage section response");
}

void c_simulation_breakable_surface_damage_event_definition::event_payload_encode(
	long payload_size,
	void const *payload,
	c_bitstream *packet, bool unknown)
{
	s_simulation_breakable_surface_damage_event_data const *simulation_breakable_surface_damage_event_data = (s_simulation_breakable_surface_damage_event_data const *)payload;

	match_assert(THIS_FILE, 965, payload_size==sizeof(struct s_simulation_breakable_surface_damage_event_data));
	match_assert(THIS_FILE, 966, payload);
	match_assert(THIS_FILE, 967, packet);

	packet->write_integer("instanced-geometry-instance-index", simulation_breakable_surface_damage_event_data->instanced_geometry_instance_index + 1, 10);
	packet->write_integer("breakable-surface-index", simulation_breakable_surface_damage_event_data->breakable_surface_index + 1, 8);
	packet->write_integer("seed-surface-index", simulation_breakable_surface_damage_event_data->seed_surface_index + 1, 17);
	packet->write_raw_data("location", &simulation_breakable_surface_damage_event_data->location, SIZEOF_BITS(simulation_breakable_surface_damage_event_data->location));
	packet->write_bool("default-direction", simulation_breakable_surface_damage_event_data->default_direction);
	if (!simulation_breakable_surface_damage_event_data->default_direction)
	{
		packet->write_unit_vector("direction", &simulation_breakable_surface_damage_event_data->direction);
	}
	simulation_write_quantized_position(packet, &simulation_breakable_surface_damage_event_data->epicenter, 13, false);
	simulation_definition_index_encode("damage-definition-index", packet, simulation_breakable_surface_damage_event_data->damage_definition_index);
}

bool c_simulation_breakable_surface_damage_event_definition::event_payload_decode(
	long payload_size,
	void *payload,
	c_bitstream *packet, bool unknown)
{
	s_simulation_breakable_surface_damage_event_data *simulation_breakable_surface_damage_event_data = (s_simulation_breakable_surface_damage_event_data *)payload;

	match_assert(THIS_FILE, 998, payload_size==sizeof(struct s_simulation_breakable_surface_damage_event_data));
	match_assert(THIS_FILE, 999, payload);
	match_assert(THIS_FILE, 1000, packet);

	simulation_breakable_surface_damage_event_data->instanced_geometry_instance_index = packet->read_integer("instanced-geometry-instance-index", 10) - 1;
	simulation_breakable_surface_damage_event_data->breakable_surface_index = packet->read_integer("breakable-surface-index", 8) - 1;
	simulation_breakable_surface_damage_event_data->seed_surface_index = packet->read_integer("seed-surface-index", 17) - 1;
	packet->read_raw_data("location", &simulation_breakable_surface_damage_event_data->location, SIZEOF_BITS(simulation_breakable_surface_damage_event_data->location));
	simulation_breakable_surface_damage_event_data->default_direction = packet->read_bool("default-direction");
	if (!simulation_breakable_surface_damage_event_data->default_direction)
	{
		packet->read_unit_vector("direction", &simulation_breakable_surface_damage_event_data->direction);
	}
	else
	{
		simulation_breakable_surface_damage_event_data->direction = *global_up3d;
	}
	simulation_read_quantized_position(packet, &simulation_breakable_surface_damage_event_data->epicenter, 13);
	simulation_breakable_surface_damage_event_data->damage_definition_index = simulation_definition_index_decode("damage-definition-index", packet);

	return true;
}

long c_simulation_breakable_surface_group_entity_definition::state_data_size()
{
	return sizeof(s_simulation_breakable_surface_group_state_data);
}

long c_simulation_breakable_surface_group_entity_definition::creation_data_size()
{
	return sizeof(s_simulation_breakable_surface_group_creation_data);
}

void c_simulation_breakable_surface_group_entity_definition::creation_minimum_required_bits(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 1153, minimum_required_bits);

	*minimum_required_bits = 16;
}

void c_simulation_breakable_surface_group_entity_definition::write_creation_description_to_string(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;

	match_assert(THIS_FILE, 1185, buffer);

	simulation_calculate_entity_creation_priority(entity, telemetry_data, &relevance);
	csnzprintf(buffer, buffer_length, "breakable surface group creation: relevance=%5.3f", relevance);
}

void c_simulation_breakable_surface_group_entity_definition::update_minimum_required_bits(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long *minimum_required_bits)
{
	match_assert(THIS_FILE, 1199, update_data);
	match_assert(THIS_FILE, 1200, minimum_required_bits);

	*minimum_required_bits = 33;
}

void c_simulation_breakable_surface_group_entity_definition::entity_creation_encode(
	long creation_data_size,
	void const *creation_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet)
{
	s_simulation_breakable_surface_group_creation_data const *breakable_surface_creation_data = (s_simulation_breakable_surface_group_creation_data const *)creation_data;

	match_assert(THIS_FILE, 1257, creation_data_size==sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1258, creation_data);

	packet->push_structure("breakable-surface-group-creation", NONE, 0);
	packet->write_raw_data("group_index", &breakable_surface_creation_data->group_index, SIZEOF_BITS(breakable_surface_creation_data->group_index));
	packet->pop_structure("breakable-surface-group-creation", NONE);
}

bool c_simulation_breakable_surface_group_entity_definition::entity_creation_decode(
	long creation_data_size,
	void *creation_data,
	c_bitstream *packet)
{
	bool decode_success = false;
	s_simulation_breakable_surface_group_creation_data *breakable_surface_creation_data = (s_simulation_breakable_surface_group_creation_data *)creation_data;

	match_assert(THIS_FILE, 1278, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1279, creation_data);

	packet->push_structure("breakable-surface-group-creation", NONE, 0);
	packet->read_raw_data("group_index", &breakable_surface_creation_data->group_index, SIZEOF_BITS(breakable_surface_creation_data->group_index));
	packet->pop_structure("breakable-surface-group-creation", NONE);

	decode_success = !packet->overflowed();
	decode_success = decode_success && breakable_surface_creation_data->group_index != NONE;

	return decode_success;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_update_encode(
	bool initial_update,
	unsigned long update_mask,
	unsigned long *update_mask_written,
	long state_data_size,
	void const *state_data,
	s_simulation_view_telemetry_data const *telemetry_data,
	c_bitstream *packet,
	long must_leave_space_bits)
{
	s_simulation_breakable_surface_group_state_data const *breakable_surface_state_data = (s_simulation_breakable_surface_group_state_data const *)state_data;
	bool wrote_update = false;
	c_entity_update_encode_helper update;

	match_assert(THIS_FILE, 1308, update_mask != 0);
	match_assert(THIS_FILE, 1309, state_data_size==sizeof(struct s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1310, state_data);
	match_assert(THIS_FILE, 1311, update_mask_written);
	match_assert(THIS_FILE, 1312, (*update_mask_written & MASK(k_simulation_breakable_surface_group_update_flag_count))==0);

	packet->push_structure("breakable-surface-group-update", NONE, 0);
	if (update.make_room_for_update(packet, must_leave_space_bits, _simulation_breakable_surface_group_update_bit, k_simulation_breakable_surface_group_update_flag_count, update_mask))
	{
		if (update.write_component_header(_simulation_breakable_surface_group_update_bit, "surface-group-update-exists"))
		{
			packet->write_raw_data("flags", &breakable_surface_state_data->flags, SIZEOF_BITS(breakable_surface_state_data->flags));
		}
		update.finish_component();

		update.finish_update(update_mask_written);
		wrote_update = true;
	}
	packet->pop_structure("breakable-surface-group-update", NONE);

	return wrote_update;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_state_lossy_compare(
	void *state_data_a,
	void *state_data_b,
	long state_data_size)
{
	match_assert(THIS_FILE, 1367, state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_creation_lossy_compare(
	void *creation_data_a,
	void *creation_data_b,
	long creation_data_size)
{
	match_assert(THIS_FILE, 1379, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));

	return true;
}

long c_simulation_damage_aftermath_event_definition::event_type()
{
	return _simulation_event_type_damage_aftermath;
}

char const *c_simulation_damage_aftermath_event_definition::event_type_name()
{
	return "damage-aftermath";
}

long c_simulation_damage_aftermath_event_definition::number_of_entity_references()
{
	return 2;
}

bool c_simulation_damage_aftermath_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_damage_aftermath_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

long c_simulation_damage_section_response_event_definition::event_type()
{
	return _simulation_event_type_damage_section_response;
}

char const *c_simulation_damage_section_response_event_definition::event_type_name()
{
	return "damage-section-response";
}

long c_simulation_damage_section_response_event_definition::number_of_entity_references()
{
	return 1;
}

bool c_simulation_damage_section_response_event_definition::reference_delays_entity_deletion()
{
	return true;
}

bool c_simulation_damage_section_response_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

long c_simulation_breakable_surface_damage_event_definition::event_type()
{
	return _simulation_event_type_breakable_surface_damage;
}

char const *c_simulation_breakable_surface_damage_event_definition::event_type_name()
{
	return "breakable-surface-damage";
}

long c_simulation_breakable_surface_damage_event_definition::number_of_entity_references()
{
	return 0;
}

bool c_simulation_breakable_surface_damage_event_definition::reference_delays_entity_deletion()
{
	return false;
}

bool c_simulation_breakable_surface_damage_event_definition::event_can_be_transmitted(
	c_replication_outgoing_event const *event,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

char const *c_simulation_breakable_surface_group_entity_definition::entity_type_name()
{
	return "breakable-surface-group";
}

long c_simulation_breakable_surface_group_entity_definition::update_flag_count()
{
	return k_simulation_breakable_surface_group_update_flag_count;
}

unsigned long c_simulation_breakable_surface_group_entity_definition::initial_update_mask()
{
	return MASK(k_simulation_breakable_surface_group_update_flag_count);
}

bool c_simulation_breakable_surface_group_entity_definition::entity_replication_required_for_view_activation(
	s_simulation_entity const *entity)
{
	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_attached_to_object(
	s_simulation_entity const *entity)
{
	return false;
}

bool c_simulation_breakable_surface_group_entity_definition::entity_can_be_created(
	s_simulation_entity const *entity,
	s_simulation_view_telemetry_data const *telemetry_data)
{
	return true;
}

long c_simulation_breakable_surface_group_entity_definition::entity_type()
{
	return _simulation_entity_type_breakable_surface_group;
}

void c_simulation_breakable_surface_group_entity_definition::write_update_description_to_string(
	s_simulation_entity const *entity,
	s_entity_update_data const *update_data,
	long buffer_length,
	char *buffer)
{
	real relevance = 0.0f;
	long update_period = 0;

	match_assert(THIS_FILE, 1237, entity);
	match_assert(THIS_FILE, 1238, entity->state_data_size==sizeof(struct s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1239, buffer);

	simulation_calculate_entity_update_priority(entity, update_data, &relevance, &update_period);
	csnzprintf(buffer, buffer_length, "breakable surface group update:relevance=%5.3f: period=%d", relevance, update_period);
}

long simulation_gamestate_entity_get_object_index(long gamestate_index);
void simulation_gamestate_entity_set_object_index(long gamestate_index, long object_index);

bool c_simulation_breakable_surface_group_entity_definition::entity_update_decode(
	bool initial_update,
	unsigned long *update_mask,
	long state_data_size,
	void *state_data,
	c_bitstream *packet)
{
	s_simulation_breakable_surface_group_state_data *breakable_surface_state_data = (s_simulation_breakable_surface_group_state_data *)state_data;

	match_assert(THIS_FILE, 1343, update_mask);
	match_assert(THIS_FILE, 1344, state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1345, state_data);
	match_assert(THIS_FILE, 1346, packet);
	match_assert(THIS_FILE, 1347, (*update_mask & MASK(k_simulation_breakable_surface_group_update_flag_count))==0);

	packet->push_structure("breakable-surface-group-update", NONE, 0);

	if (packet->read_bool("surface-group-update-exists"))
	{
		packet->read_raw_data("flags", &breakable_surface_state_data->flags, SIZEOF_BITS(breakable_surface_state_data->flags));
		SET_FLAG(*update_mask, _simulation_breakable_surface_group_update_bit, true);
	}

	packet->pop_structure("breakable-surface-group-update", NONE);

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::build_baseline_state_data(
	long creation_data_size,
	void const *creation_data,
	long baseline_state_data_size,
	void *baseline_state_data)
{
	match_assert(THIS_FILE, 1413, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1414, baseline_state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1415, baseline_state_data);

#pragma push_macro("memset")
#undef memset
	memset(baseline_state_data, 0, sizeof(s_simulation_breakable_surface_group_state_data));
#pragma pop_macro("memset")

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::build_updated_state_data(
	s_simulation_entity const *entity,
	unsigned long *update_mask,
	long update_state_data_size,
	void *update_state_data)
{
	s_simulation_breakable_surface_group_state_data *breakable_surface_state_data = (s_simulation_breakable_surface_group_state_data *)update_state_data;
	long group_index = NONE;

	match_assert(THIS_FILE, 1431, entity);
	match_assert(THIS_FILE, 1432, update_state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1433, update_state_data);
	match_assert(THIS_FILE, 1434, update_mask);
	match_assert(THIS_FILE, 1435, *update_mask);

	if (TEST_BIT(*update_mask, _simulation_breakable_surface_group_update_bit))
	{
		unsigned long old_flags = breakable_surface_state_data->flags;

		match_assert(THIS_FILE, 1441, entity->gamestate_index != NONE);
		group_index = simulation_gamestate_entity_get_object_index(entity->gamestate_index);
		for (long group_surface_index = 0; group_surface_index < k_breakable_surface_group_surface_count; group_surface_index++)
		{
			long surface_index = breakable_surface_local_index_from_group_index_and_offset(group_index, group_surface_index);
			long instanced_geometry_instance_index = NONE;
			long breakable_surface_index = NONE;
			bool indicies_valid = breakable_surface_get_indicies(surface_index, &instanced_geometry_instance_index, &breakable_surface_index);

			if (indicies_valid)
			{
				bool surface_extant = breakable_surface_extant(instanced_geometry_instance_index, breakable_surface_index);

				if (!surface_extant)
					breakable_surface_state_data->flags |= (1UL << group_surface_index);
				else
					breakable_surface_state_data->flags &= ~(1UL << group_surface_index);
			}
		}

		if (old_flags != breakable_surface_state_data->flags)
		{
			SET_FLAG(*update_mask, _simulation_breakable_surface_group_update_bit, true);
		}
	}

	return true;
}

void c_simulation_breakable_surface_group_entity_definition::rotate_entity_indices(
	s_simulation_entity const *entity)
{
}

void c_simulation_breakable_surface_group_entity_definition::build_creation_data(
	long gamestate_index,
	long creation_data_size,
	void *creation_data)
{
	s_simulation_breakable_surface_group_creation_data *breakable_surface_creation_data = (s_simulation_breakable_surface_group_creation_data *)creation_data;

	match_assert(THIS_FILE, 1393, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1394, creation_data);
	match_assert(THIS_FILE, 1395, gamestate_index != NONE);

	breakable_surface_creation_data->group_index = (short)simulation_gamestate_entity_get_object_index(gamestate_index);
	if (breakable_surface_creation_data->group_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:damage:breakable-surfaces: failed to get group index for gamestate 0x%08X (build-creation-data)", gamestate_index));
	}
}

bool c_simulation_breakable_surface_group_entity_definition::create_game_entity(
	long gamestate_index,
	long creation_data_size,
	void const *creation_data,
	unsigned long initial_update_mask,
	long initial_state_data_size,
	void const *initial_state_data)
{
	s_simulation_breakable_surface_group_creation_data const *breakable_surface_creation_data = (s_simulation_breakable_surface_group_creation_data const *)creation_data;
	bool success = true;

	match_assert(THIS_FILE, 1511, creation_data_size == sizeof(s_simulation_breakable_surface_group_creation_data));
	match_assert(THIS_FILE, 1512, gamestate_index != NONE);
	match_assert(THIS_FILE, 1513, breakable_surface_creation_data->group_index != NONE);
	match_assert(THIS_FILE, 1514, simulation_gamestate_entity_get_object_index(gamestate_index) == NONE);

	simulation_gamestate_entity_set_object_index(gamestate_index, breakable_surface_creation_data->group_index);
	if (initial_update_mask != 0)
	{
		success = success && update_game_entity(gamestate_index, initial_update_mask, initial_state_data_size, initial_state_data);
	}

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::update_game_entity(
	long gamestate_index,
	unsigned long update_mask,
	long update_state_data_size,
	void const *update_state_data)
{
	s_simulation_breakable_surface_group_state_data const *breakable_surface_state_data = (s_simulation_breakable_surface_group_state_data const *)update_state_data;

	match_assert(THIS_FILE, 1535, update_mask != 0);
	match_assert(THIS_FILE, 1536, update_state_data_size == sizeof(s_simulation_breakable_surface_group_state_data));
	match_assert(THIS_FILE, 1537, update_state_data);
	match_assert(THIS_FILE, 1538, gamestate_index != NONE);

	if (!check_gameworld_attachment(gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:damage: breakable surface gamestate not attached to surface 0x%08X", gamestate_index));
		return true;
	}

	long group_index = simulation_gamestate_entity_get_object_index(gamestate_index);
	if (group_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:damage: breakable-surface: failed to get group index for gamestate 0x%08X", gamestate_index));
		return true;
	}

	for (long group_surface_index = 0; group_surface_index < k_breakable_surface_group_surface_count; group_surface_index++)
	{
		if (TEST_BIT(breakable_surface_state_data->flags, group_surface_index))
		{
			long local_surface_index = breakable_surface_local_index_from_group_index_and_offset(group_index, group_surface_index);
			long instanced_geometry_instance_index = NONE;
			long breakable_surface_index = NONE;
			bool indicies_valid = breakable_surface_get_indicies(local_surface_index, &instanced_geometry_instance_index, &breakable_surface_index);

			if (!indicies_valid)
			{
				NETWORK_EVENT(_network_event_level_warning, ("simulation:entity: breakable surface has bad indicies local index 0x%08X, group index 0x%08X", local_surface_index, group_index));
			}
			else
			{
				bool surface_extant = breakable_surface_extant(instanced_geometry_instance_index, breakable_surface_index);

				if (surface_extant)
				{
					breakable_surface_flags_set(instanced_geometry_instance_index, breakable_surface_index, false);
				}
			}
		}
	}

	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::check_gameworld_attachment(long gamestate_index)
{
	if (simulation_gamestate_entity_get_object_index(gamestate_index) == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:damage: gamestate not attached properly to surface 0x%08X", gamestate_index));
		return false;
	}
	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::delete_game_entity(long gamestate_index)
{
	match_assert(THIS_FILE, 1598, gamestate_index != NONE);

	if (!check_gameworld_attachment(gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:damage: failed deletion for breakable surface gamestate 0x%08X", gamestate_index));
		return false;
	}
	return true;
}

bool c_simulation_breakable_surface_group_entity_definition::promote_entity_to_authority(long gamestate_index)
{
	match_assert(THIS_FILE, 1620, gamestate_index != NONE);

	if (!check_gameworld_attachment(gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:entity: entity not attached properly for promotion gamestate 0x%08X", gamestate_index));
		return false;
	}

	long group_index = simulation_gamestate_entity_get_object_index(gamestate_index);
	match_assert(THIS_FILE, 1631, game_is_multiplayer());
	if (breakable_surface_group_get_entity_index(group_index) != NONE)
	{
		breakable_surface_group_set_entity_index(group_index, NONE);
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:entity: entity index collision during breakable surface promotion group index 0x%08X, gamestate 0x%08X", group_index, gamestate_index));
	}

	breakable_surface_group_set_entity_index(group_index, gamestate_index);
	return true;
}
