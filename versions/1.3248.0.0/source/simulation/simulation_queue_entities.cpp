#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_time.h"
#include "../memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "simulation/simulation.h"
#include "simulation/simulation_queue.h"
#include "simulation/simulation_world.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/simulation_entity_definition.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_type_collection.h"

#undef memcpy
#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_queue_entities.cpp"

#define QUEUE_ALLOCATION_ERROR(args) \
	do \
	{ \
		if (game_time_initialized() && (game_time_get_paused() || game_time_get_speed() == 0.0f)) \
		{ \
			NETWORK_EVENT(_network_event_level_warning, args); \
		} \
		else \
		{ \
			NETWORK_EVENT(_network_event_level_critical, args); \
		} \
	} while (0)

bool simulation_gamestate_index_valid(long gamestate_index);
void simulation_gamestate_index_decode(c_bitstream *bitstream, long *gamestate_index_out);
void simulation_gamestate_index_encode(c_bitstream *bitstream, long gamestate_index);

void simulation_queue_entity_creation_enqueue(s_simulation_queue_element *simulation_queue_element)
{
	c_simulation_world *world = simulation_get_world();
	match_assert(THIS_FILE, 151, simulation_queue_element->type == _simulation_queue_element_type_entity_creation);
	world->simulation_queue_enqueue(simulation_queue_element);
}

void simulation_queue_entity_update_enqueue(s_simulation_queue_element *simulation_queue_element)
{
	c_simulation_world *world = simulation_get_world();
	match_assert(THIS_FILE, 320, simulation_queue_element->type == _simulation_queue_element_type_entity_update);
	world->simulation_queue_enqueue(simulation_queue_element);
}

void simulation_queue_entity_header_encode(c_bitstream *bitstream, long entity_type, long gamestate_index)
{
	match_assert(THIS_FILE, 601, bitstream);
	match_assert(THIS_FILE, 602, gamestate_index != NONE);
	bitstream->write_integer("entity-type", entity_type, k_simulation_entity_type_bits);
	simulation_gamestate_index_encode(bitstream, gamestate_index);
}

bool simulation_queue_entity_header_decode(c_bitstream *bitstream, long *entity_type, long *gamestate_index)
{
	match_assert(THIS_FILE, 617, bitstream);
	match_assert(THIS_FILE, 618, entity_type);
	match_assert(THIS_FILE, 619, gamestate_index);

	*entity_type = bitstream->read_integer("entity-type", k_simulation_entity_type_bits);
	simulation_gamestate_index_decode(bitstream, gamestate_index);
	if (!VALID_INDEX(*entity_type, k_simulation_entity_type_count))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: decoded an out of range entity type %d", *entity_type));
		return false;
	}
	if (*gamestate_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: decoded a bad gamestate index %d", *gamestate_index));
		return false;
	}
	if (bitstream->error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: header decode failed with bitstream error"));
		return false;
	}
	return true;
}

void simulation_queue_entity_promotion_apply(s_simulation_queue_element const *element)
{
	match_assert(THIS_FILE, 546, element);
	match_assert(THIS_FILE, 547, element->type == _simulation_queue_element_type_entity_promotion);
	if (!game_is_distributed())
		return;

	long entity_type = NONE;
	long gamestate_index = NONE;
	c_bitstream packet(element->data, element->data_size);
	packet.begin_reading();
	if (!simulation_queue_entity_header_decode(&packet, &entity_type, &gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to decode entity promotion header"));
	}
	else if (!simulation_gamestate_index_valid(gamestate_index))
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:queue:entities: can't promote gamestate 0x%08X (type %d) as the gamestate is no longer valid", gamestate_index, entity_type));
	}
	else
	{
		c_simulation_entity_definition *definition = simulation_get_type_collection()->get_entity_definition(entity_type);
		if (!definition->promote_entity_to_authority(gamestate_index))
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue:entities: failed to promote game entity type %d 0x%08X", entity_type, gamestate_index));
			game_is_playback();
		}
	}
	packet.finish_reading();
}

void simulation_queue_entity_deletion_insert(s_simulation_entity const *entity, bool force_cleanup)
{
	byte buffer[512];
	c_bitstream packet(buffer, sizeof(buffer));
	match_assert(THIS_FILE, 376, entity);
	match_assert(THIS_FILE, 377, game_is_distributed());
	match_assert(THIS_FILE, 378, !game_is_playback());
	match_assert(THIS_FILE, 379, entity->entity_index != NONE);
	match_assert(THIS_FILE, 380, entity->gamestate_index != NONE);
	match_assert(THIS_FILE, 381, simulation_gamestate_index_valid(entity->gamestate_index));

	packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_queue_entity_header_encode(&packet, entity->entity_type, entity->gamestate_index);
	packet.write_bool("force-cleanup", force_cleanup);
	packet.finish_writing(NULL);
	long size = packet.get_space_used_in_bytes();
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to encode deletion for type %d", entity->entity_type));
	}
	else
	{
		c_simulation_world *world = simulation_get_world();
		s_simulation_queue_element *element = NULL;
		world->simulation_queue_allocate(_simulation_queue_element_type_entity_deletion, size, &element);
		if (!element)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for entity %d/%d (deletion)", entity->entity_type, size));
		}
		else
		{
			memcpy(element->data, buffer, size);
			world->simulation_queue_enqueue(element);
		}
	}
}

void simulation_queue_entity_promotion_insert(s_simulation_entity const *entity)
{
	byte buffer[512];
	c_bitstream packet(buffer, sizeof(buffer));
	match_assert(THIS_FILE, 496, entity);
	match_assert(THIS_FILE, 497, game_is_distributed());
	match_assert(THIS_FILE, 498, !game_is_playback());
	match_assert(THIS_FILE, 499, simulation_gamestate_index_valid(entity->gamestate_index));

	packet.begin_writing(1, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
	simulation_queue_entity_header_encode(&packet, entity->entity_type, entity->gamestate_index);
	packet.finish_writing(NULL);
	long size = packet.get_space_used_in_bytes();
	if (packet.error_occurred())
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:queue: failed to encode promotion for entity type %d", entity->entity_type));
	}
	else
	{
		c_simulation_world *world = simulation_get_world();
		s_simulation_queue_element *element = NULL;
		world->simulation_queue_allocate(_simulation_queue_element_type_entity_promotion, size, &element);
		if (!element)
		{
			QUEUE_ALLOCATION_ERROR(("networking:simulation:queue: failed to allocate element for entity %d/%d (promotion)", entity->entity_type, size));
		}
		else
		{
			memcpy(element->data, buffer, size);
			world->simulation_queue_enqueue(element);
		}
	}
}
