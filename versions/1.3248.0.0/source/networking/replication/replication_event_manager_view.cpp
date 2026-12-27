#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_entity.h"
#include "networking/replication/replication_event.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "simulation/simulation_type_collection.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_event_manager_view.cpp"

/* ---------- types */

struct s_replication_event_request_data
{
	long entity_reference_indices[k_event_entity_reference_count];
};

/* ---------- public code */

void c_replication_event_manager_view::initialize(long view_index, c_replication_event_manager *event_manager)
{
	match_assert(THIS_FILE, 37, !m_initialized);
	m_view_index = view_index;
	m_event_manager = event_manager;
	m_packet_list = NULL;
	m_packet_list_length = 0;
	m_initialized = true;
	m_fatal_error = false;
	m_statistics.events_pending = 0;
	m_statistics.events_sent = 0;
	m_statistics.events_in_transit = 0;
}

bool c_replication_event_manager_view::has_data_to_transmit()
{
	return m_statistics.events_pending > 0;
}
