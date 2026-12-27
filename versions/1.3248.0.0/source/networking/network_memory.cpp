#include "mcc/vista.h"

/*
NETWORK_MEMORY.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "game/game.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/ring_buffer.h"
#include "memory/rockall_heap.h"
#include "memory/sliding_window.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_text_chat_manager.h"
#include "simulation/simulation_actors.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_event_handler.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"

#undef memset
#undef memcpy

/* ---------- constants */

enum
{
	k_network_maximum_channels = 16,
	k_network_maximum_simulation_views = 16,
	k_network_connection_window_size = 128,
	k_network_simulation_queue_size = 1024,
	k_network_heap_statistics_period = 1000,
#ifndef _XBOX
	k_network_heap_large_size = 0x100000,
	k_network_heap_small_size = 0x10000,
#endif
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_memory.cpp"

/* ---------- types */

struct s_network_memory_status
{
	long allocation_count;
	long total_size_bytes;
	c_network_time_statistics allocations;
};

struct s_network_base_memory_globals
{
	c_network_link link;
	c_network_message_type_collection message_types;
	c_network_message_gateway message_gateway;
	c_network_message_handler message_handler;
	c_network_observer observer;
	c_network_session_manager session_manager;
	c_network_text_chat_manager text_chat_manager;
	c_network_session sessions[k_network_maximum_sessions];
	c_simulation_world simulation_world;
	c_simulation_watcher simulation_watcher;
	c_simulation_type_collection simulation_type_collection;
};

struct s_network_shared_memory_globals
{
	long current_configuration;
	long physical_memory_size;
	void *physical_memory_low_address;
	void *physical_memory_high_address;
	long maximum_channel_count;
	c_network_channel *channels;
	c_network_connection *connections;
	c_network_message_queue *message_queues;
	long maximum_simulation_view_count;
	bool distributed_simulation_available;
	c_simulation_distributed_world *simulation_distributed_world;
	s_data_array *simulation_view_data_array;
	s_data_array *simulation_distributed_view_data_array;
	long heap_size;
	c_fixed_memory_rockall_heap *heap;
	void *heap_buffer;
	s_network_memory_status total_status;
	s_network_memory_status block_status[k_network_memory_block_count];
};

/* ---------- prototypes */

void network_memory_track_physical_allocation(long allocation_size, void *allocation_base);

/* ---------- globals */

char const *k_network_memory_block_names[k_network_memory_block_count] =
{
	"message-outgoing",
	"message-incoming",
	"replication-entity-status",
	"replication-entity-update",
	"replication-entity-packet",
	"replication-event-header",
	"replication-event-payload",
	"replication-event-record",
	"replication-event-payload",
	"replication-control-motion",
	"replication-control-prediction",
	"simulation-synchronous-client",
	"simulation-entity-creation",
	"simulation-entity-state",
	"simulation-event",
	"logic-session-array",
	"logic-unsuitable-session-array",
	"join-request"
};

s_network_base_memory_globals network_base_memory_globals;
s_network_shared_memory_globals network_shared_memory_globals;

/* ---------- code */

#ifdef DEBUG

#define TRACK_NEW(line) new (THIS_FILE, line, 0)
#define TRACK_DELETE(line, pointer) track_delete_internal(THIS_FILE, line, pointer)
#else
#define TRACK_NEW(line) new
#define TRACK_DELETE(line, pointer) delete pointer
#endif

void network_memory_track_physical_allocation(
	long allocation_size,
	void *allocation_base)
{
	void *allocation_end = offset_pointer(allocation_base, allocation_size);

	match_assert(THIS_FILE, 696, allocation_size>0);
	match_assert(THIS_FILE, 697, allocation_base!=NULL);

	if (network_shared_memory_globals.physical_memory_size == 0)
	{
		network_shared_memory_globals.physical_memory_low_address = allocation_base;
		network_shared_memory_globals.physical_memory_high_address = allocation_end;
	}
	else
	{
		network_shared_memory_globals.physical_memory_low_address = (network_shared_memory_globals.physical_memory_low_address > allocation_base) ? allocation_base : network_shared_memory_globals.physical_memory_low_address;
		network_shared_memory_globals.physical_memory_high_address = (network_shared_memory_globals.physical_memory_high_address > allocation_end) ? network_shared_memory_globals.physical_memory_high_address : allocation_end;
	}

	network_shared_memory_globals.physical_memory_size += allocation_size;
}

void network_memory_get_address_range(
	void **low_address,
	void **high_address)
{
	match_assert(THIS_FILE, 726, low_address);
	match_assert(THIS_FILE, 727, high_address);

	*low_address = network_shared_memory_globals.physical_memory_low_address;
	*high_address = network_shared_memory_globals.physical_memory_high_address;
}

c_simulation_distributed_world *network_allocate_simulation_distributed_world(
	void)
{
	match_assert(THIS_FILE, 996, network_shared_memory_globals.simulation_distributed_world!=NULL);

	return network_shared_memory_globals.simulation_distributed_world;
}

void network_memory_delete_simulation_view(
	c_simulation_view *view)
{
	c_simulation_distributed_view *distributed_view = view->get_distributed_view();

	match_assert(THIS_FILE, 1011, view);
	match_assert(THIS_FILE, 1044, !view->exists());

	long view_datum_index = view->view_datum_index();
	match_assert(THIS_FILE, 1048, view_datum_index!=NONE);

	view->~c_simulation_view();
	datum_delete(network_shared_memory_globals.simulation_view_data_array, view_datum_index);

	if (distributed_view != NULL)
	{
		match_assert(THIS_FILE, 1059, network_shared_memory_globals.distributed_simulation_available);
		match_assert(THIS_FILE, 1060, network_shared_memory_globals.simulation_distributed_view_data_array);
		match_assert(THIS_FILE, 1061, distributed_view==DATUM_GET(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index, c_simulation_distributed_view));

		distributed_view->~c_simulation_distributed_view();
		datum_delete(network_shared_memory_globals.simulation_distributed_view_data_array, view_datum_index);
	}
}

bool network_memory_base_initialize(
	c_network_link **link,
	c_network_message_type_collection **message_types,
	c_network_message_gateway **message_gateway,
	c_network_message_handler **message_handler,
	c_network_observer **observer,
	c_network_session **sessions,
	c_network_session_manager **session_manager,
	c_network_text_chat_manager **text_chat_manager)
{
	match_assert(THIS_FILE, 170, link);
	match_assert(THIS_FILE, 171, message_types);
	match_assert(THIS_FILE, 172, message_gateway);
	match_assert(THIS_FILE, 173, message_handler);
	match_assert(THIS_FILE, 174, observer);
	match_assert(THIS_FILE, 175, sessions);

	*link = &network_base_memory_globals.link;
	*message_types = &network_base_memory_globals.message_types;
	*message_gateway = &network_base_memory_globals.message_gateway;
	*message_handler = &network_base_memory_globals.message_handler;
	*observer = &network_base_memory_globals.observer;
	*sessions = network_base_memory_globals.sessions;
	*session_manager = &network_base_memory_globals.session_manager;
	*text_chat_manager = &network_base_memory_globals.text_chat_manager;

	return true;
}

void network_memory_base_dispose(
	void)
{
}

bool network_memory_simulation_initialize(
	c_simulation_world **world,
	c_simulation_watcher **watcher,
	c_simulation_type_collection **type_collection)
{
	match_assert(THIS_FILE, 206, world);
	match_assert(THIS_FILE, 207, watcher);
	match_assert(THIS_FILE, 208, type_collection);

	*world = &network_base_memory_globals.simulation_world;
	*watcher = &network_base_memory_globals.simulation_watcher;
	*type_collection = &network_base_memory_globals.simulation_type_collection;

	return true;
}

long network_memory_get_size(
	void)
{
	return network_shared_memory_globals.physical_memory_size;
}

long network_channel_new(
	char const *name,
	unsigned long flags)
{
	long new_channel_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long channel_index = 0; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			if (!network_shared_memory_globals.channels[channel_index].allocated())
			{
				if (network_shared_memory_globals.channels[channel_index].allocate(
					channel_index,
					flags,
					name,
					&network_base_memory_globals.link,
					&network_base_memory_globals.message_gateway,
					&network_base_memory_globals.message_handler,
					&g_network_configuration.delivery.channel))
				{
					NETWORK_EVENT(_network_event_level_message, ("channel: allocated new channel '%s' (flags 0x%08X)", name, flags));
					new_channel_index = channel_index;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("channel: failed to allocate [%s], out of channels! (flags 0x%08X)", name, flags));
				}
				break;
			}
		}
	}

	return new_channel_index;
}

void network_channel_delete(
	long channel_index)
{
	match_assert(THIS_FILE, 777, network_initialized());
	match_assert(THIS_FILE, 778, channel_index>=0 && channel_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 779, network_shared_memory_globals.channels[channel_index].allocated());

	NETWORK_EVENT(_network_event_level_message, ("channel: deleted '%s'", network_shared_memory_globals.channels[channel_index].get_name()));

	network_shared_memory_globals.channels[channel_index].deallocate();
}

c_network_channel *network_channel_get(
	long channel_index)
{
	match_assert(THIS_FILE, 792, network_initialized());
	match_assert(THIS_FILE, 793, channel_index>=0 && channel_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 794, network_shared_memory_globals.channels[channel_index].allocated());

	return &network_shared_memory_globals.channels[channel_index];
}

long network_channel_iterate(
	long previous_channel_index)
{
	long result_channel_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long channel_index = previous_channel_index + 1; channel_index < network_shared_memory_globals.maximum_channel_count; channel_index++)
		{
			if (network_shared_memory_globals.channels[channel_index].allocated())
			{
				result_channel_index = channel_index;
				break;
			}
		}
	}

	return result_channel_index;
}

long network_connection_new(
	char const *channel_name)
{
	long new_connection_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long connection_index = 0; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			if (!network_shared_memory_globals.connections[connection_index].allocated())
			{
				network_shared_memory_globals.connections[connection_index].allocate(channel_name);
				new_connection_index = connection_index;
				break;
			}
		}
	}

	return new_connection_index;
}

void network_connection_delete(
	long connection_index)
{
	match_assert(THIS_FILE, 869, network_initialized());
	match_assert(THIS_FILE, 870, connection_index>=0 && connection_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 871, network_shared_memory_globals.connections[connection_index].allocated());

	network_shared_memory_globals.connections[connection_index].deallocate();
}

c_network_connection *network_connection_get(
	long connection_index)
{
	match_assert(THIS_FILE, 882, network_initialized());
	match_assert(THIS_FILE, 883, connection_index>=0 && connection_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 884, network_shared_memory_globals.connections[connection_index].allocated());

	return &network_shared_memory_globals.connections[connection_index];
}

long network_connection_iterate(
	long previous_connection_index)
{
	long next_connection_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long connection_index = previous_connection_index + 1; connection_index < network_shared_memory_globals.maximum_channel_count; connection_index++)
		{
			if (network_shared_memory_globals.connections[connection_index].allocated())
			{
				next_connection_index = connection_index;
				break;
			}
		}
	}

	return next_connection_index;
}

long network_message_queue_new(
	char const *channel_name)
{
	long new_message_queue_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long message_queue_index = 0; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			if (!network_shared_memory_globals.message_queues[message_queue_index].allocated())
			{
				network_shared_memory_globals.message_queues[message_queue_index].allocate(channel_name, &network_base_memory_globals.message_types);
				new_message_queue_index = message_queue_index;
				break;
			}
		}
	}

	return new_message_queue_index;
}

void network_message_queue_delete(
	long message_queue_index)
{
	match_assert(THIS_FILE, 946, network_initialized());
	match_assert(THIS_FILE, 947, message_queue_index>=0 && message_queue_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 948, network_shared_memory_globals.message_queues[message_queue_index].allocated());

	network_shared_memory_globals.message_queues[message_queue_index].deallocate();
}

c_network_message_queue *network_message_queue_get(
	long message_queue_index)
{
	match_assert(THIS_FILE, 959, network_initialized());
	match_assert(THIS_FILE, 960, message_queue_index>=0 && message_queue_index<network_shared_memory_globals.maximum_channel_count);
	match_assert(THIS_FILE, 961, network_shared_memory_globals.message_queues[message_queue_index].allocated());

	return &network_shared_memory_globals.message_queues[message_queue_index];
}

long network_message_queue_iterate(
	long previous_message_queue_index)
{
	long next_message_queue_index = NONE;

	if (network_initialized() && network_shared_memory_globals.maximum_channel_count > 0)
	{
		for (long message_queue_index = previous_message_queue_index + 1; message_queue_index < network_shared_memory_globals.maximum_channel_count; message_queue_index++)
		{
			if (network_shared_memory_globals.message_queues[message_queue_index].allocated())
			{
				next_message_queue_index = message_queue_index;
				break;
			}
		}
	}

	return next_message_queue_index;
}

c_network_channel *network_channel_try_get(long channel_index)
{
	if (network_initialized() && channel_index >= 0 && channel_index < network_shared_memory_globals.maximum_channel_count &&
		network_shared_memory_globals.channels[channel_index].allocated())
	{
		return &network_shared_memory_globals.channels[channel_index];
	}
	return NULL;
}
