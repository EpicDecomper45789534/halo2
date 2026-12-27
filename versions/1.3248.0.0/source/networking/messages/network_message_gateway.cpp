#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_link.h"
#include "network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_message_gateway.cpp"

/* ---------- public code */

bool c_network_message_gateway::initialize_gateway(
	c_network_link *link,
	c_network_message_type_collection const *message_types)
{
	bool success = true;

	match_assert(THIS_FILE, 38, link);
	match_assert(THIS_FILE, 39, message_types);

	m_link = link;
	m_link->attach_out_of_band(this);
	m_message_types = message_types;
	m_message_types->check_message_types();
	m_message_handler = NULL;
	m_outgoing_packet_pending = false;
	m_initialized = true;

	return success;
}

void c_network_message_gateway::attach_handler(
	c_network_message_handler *message_handler)
{
	m_message_handler = message_handler;
}

void c_network_message_gateway::destroy_gateway()
{
	if (m_initialized)
	{
		if (m_link != NULL)
		{
			m_link->attach_out_of_band(NULL);
			m_link = NULL;
		}
		m_message_handler = NULL;
		m_message_types = NULL;
		m_initialized = false;
	}
}

void c_network_message_gateway::send_pending_messages_to_address(
	transport_address const *outgoing_address)
{
	match_assert(THIS_FILE, 388, m_initialized);

	if (m_outgoing_packet_pending &&
		transport_address_equivalent(&m_outgoing_packet_address, outgoing_address, false))
	{
		send_all_pending_messages();
	}
}

unsigned long c_network_message_gateway::get_last_receive_time() const
{
	return m_last_receive_time;
}
