#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_scheduler.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_entity_manager_view.cpp"

enum
{
	k_entity_description_buffer_length = 1024,
	k_network_heap_description_buffer_length = 1024,
	k_replication_entity_packet_code_bits = 3,
	k_short_bits = 16,
};

enum e_replication_entity_packet_code
{
	_replication_entity_packet_code_done = 0,
	_replication_entity_packet_code_creation,
	_replication_entity_packet_code_deletion,
	_replication_entity_packet_code_bulk_creation,
	_replication_entity_packet_code_bulk_deletion,
	_replication_entity_packet_code_update,
	k_replication_entity_packet_code_count,
};

/* ---------- types */

struct s_replication_entity_request_data
{
	long entity_count;
	long entity_indices[k_replication_entity_manager_maximum_collection_size];
	long entity_types[k_replication_entity_manager_maximum_collection_size];
	unsigned long entity_update_masks[k_replication_entity_manager_maximum_collection_size];
};

/* ---------- public code */

bool c_replication_entity_manager_view::has_data_to_transmit()
{
	bool has_data = false;
	if (m_replicating)
	{
		has_data |= (m_statistics.updates_pending != 0);
		has_data |= (m_statistics.creations_pending != 0);
		has_data |= (m_statistics.deletions_pending != 0);
	}
	return has_data;
}

long c_replication_entity_manager_view::pending_creations_iterate(long entity_index) const
{
	long absolute_index = (entity_index == NONE) ? 0 : (ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity_index) + 1);
	entity_index = NONE;

	while (absolute_index < k_replication_entity_table_length)
	{
		if (m_entity_data[absolute_index].state == _replication_entity_view_state_ready ||
			m_entity_data[absolute_index].state == _replication_entity_view_state_replicating)
		{
			entity_index = m_entity_data[absolute_index].entity_index;
			break;
		}
		absolute_index++;
	}

	return entity_index;
}
