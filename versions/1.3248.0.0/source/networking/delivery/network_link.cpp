#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/online/voice_xbox.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_endpoint_winsock.h"

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\delivery\\network_link.cpp"

/* ---------- public code */

void c_network_link::destroy_link()
{
	m_incoming_queue.destroy_queue();
	m_outgoing_queue.destroy_queue();
	destroy_all_channels();
	destroy_endpoints();
	m_out_of_band_consumer = NULL;
	m_initialized = false;
}

void c_network_link::destroy_endpoints()
{
	for (long packet_mode = 0; packet_mode < k_network_packet_mode_count; packet_mode++)
	{
		if (m_endpoints[packet_mode] != NULL)
		{
			transport_endpoint_delete(m_endpoints[packet_mode]);
			m_endpoints[packet_mode] = NULL;
		}
	}

	m_endpoints_created = false;
}

char const *c_network_link::get_packet_mode_string(
	long packet_mode)
{
	char const *mode_string = "<unknown>";

	switch (packet_mode)
	{
	case _network_packet_mode_channel:
		mode_string = "channel";
		break;
	case _network_packet_mode_loopback_client:
		mode_string = "loopback-client";
		break;
	case _network_packet_mode_loopback_server:
		mode_string = "loopback-server";
		break;
	case _network_packet_mode_out_of_band:
		mode_string = "out-of-band";
		break;
	}

	return mode_string;
}

unsigned long c_network_link::generate_channel_identifier()
{
	unsigned long identifier = m_next_channel_identifier;
	m_next_channel_identifier++;
	if (m_next_channel_identifier == (unsigned long)NONE)
	{
		m_next_channel_identifier++;
	}
	return identifier;
}

bool c_network_link::remove_channel(
	long channel_index)
{
	bool removed = false;

	for (long i = 0; i < m_channel_count; i++)
	{
		if (m_channels[i].channel_index == channel_index)
		{
			m_channel_count--;
			removed = true;
			if (i < m_channel_count)
			{
				m_channels[i] = m_channels[m_channel_count];
			}
			break;
		}
	}

	return removed;
}

void c_network_link::destroy_all_channels()
{
	for (long i = 0; i < m_channel_count; i++)
	{
		c_network_channel *channel = network_channel_get(m_channels[i].channel_index);
		channel->close(_network_channel_reason_link_destroyed);
	}
	m_channel_count = 0;
}

void c_network_link::process_all_channels()
{
	for (long i = 0; i < m_channel_count; i++)
	{
		c_network_channel *channel = network_channel_get(m_channels[i].channel_index);
		channel->idle();
		if (m_channels[i].destination_unreachable)
		{
			channel->notify_destination_unreachable();
			m_channels[i].destination_unreachable = false;
		}
	}

	if (m_simulation_parameters.enabled)
	{
		unsigned long current_timestamp = network_time_get();
		c_network_simulation_queue::update_simulation_state(&m_simulation_parameters, &m_simulation_state, current_timestamp);
		send_pending_simulated_packets(current_timestamp);
	}
}

void c_network_link::send_pending_simulated_packets(
	unsigned long current_timestamp)
{
	byte send_packet_buffer[k_network_link_maximum_encoded_packet_size];
	long send_packet_length;
	long send_packet_mode;
	transport_address send_packet_address;

	while (m_outgoing_queue.dequeue_packet(current_timestamp, false, &send_packet_mode, &send_packet_address, &send_packet_length, send_packet_buffer, sizeof(send_packet_buffer)))
	{
		send_data_immediate(send_packet_mode, &send_packet_address, send_packet_length, send_packet_buffer);
	}
}
