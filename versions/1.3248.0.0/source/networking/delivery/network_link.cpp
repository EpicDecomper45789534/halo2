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

void c_network_link::attach_out_of_band(
	c_network_out_of_band_consumer *consumer)
{
	match_assert(THIS_FILE, 118, m_initialized);
	m_out_of_band_consumer = consumer;
}

void c_network_link::get_simulation_parameters(
	s_network_simulation_parameters *parameters) const
{
	match_assert(THIS_FILE, 270, parameters);
	*parameters = m_simulation_parameters;
}

void c_network_link::get_link_status(
	unsigned __int64 *packets_transmitted,
	real *packets_transmitted_per_second,
	real *bytes_transmitted_per_second,
	unsigned __int64 *packets_received,
	real *packets_received_per_second,
	real *bytes_received_per_second,
	real *current_upstream_bits_per_second,
	real *current_downstream_bits_per_second)
{
	match_assert(THIS_FILE, 323, packets_transmitted);
	match_assert(THIS_FILE, 324, packets_transmitted_per_second);
	match_assert(THIS_FILE, 325, bytes_transmitted_per_second);
	match_assert(THIS_FILE, 326, packets_received);
	match_assert(THIS_FILE, 327, packets_received_per_second);
	match_assert(THIS_FILE, 328, bytes_received_per_second);
	match_assert(THIS_FILE, 329, current_upstream_bits_per_second);
	match_assert(THIS_FILE, 330, current_downstream_bits_per_second);

	*packets_transmitted = m_packets_transmitted.total_events();
	*packets_transmitted_per_second = m_packets_transmitted.average_events_per_second();
	*bytes_transmitted_per_second = m_packets_transmitted.average_values_per_second();
	*packets_received = m_packets_received.total_events();
	*packets_received_per_second = m_packets_received.average_events_per_second();
	*bytes_received_per_second = m_packets_received.average_values_per_second();
	*current_upstream_bits_per_second = m_upstream_bandwidth.average_values_per_second() * 8.0f;
	*current_downstream_bits_per_second = m_downstream_bandwidth.average_values_per_second() * 8.0f;
}

bool c_network_link::add_channel(
	long channel_index,
	unsigned long channel_identifier,
	transport_address const *address)
{
	c_network_channel *channel = network_channel_get(channel_index);
	bool success = false;
	long matched_channel_index;

	match_assert(THIS_FILE, 369, address);
	match_assert(THIS_FILE, 370, transport_address_valid(address));

	if (channel->is_loopback_client())
	{
		matched_channel_index = get_associated_channel(_network_packet_mode_loopback_client, address);
	}
	else if (channel->is_loopback_server())
	{
		matched_channel_index = get_associated_channel(_network_packet_mode_loopback_server, address);
	}
	else
	{
		matched_channel_index = get_associated_channel(_network_packet_mode_channel, address);
	}

	if (matched_channel_index == channel_index)
	{
		success = true;
	}
	else
	{
		if (matched_channel_index != NONE)
		{
			c_network_channel *existing_channel = network_channel_get(matched_channel_index);
			long identifier_delta = channel->get_identifier() - existing_channel->get_identifier();
			if (identifier_delta != 0)
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:link: add_channel collision on '%s': new channel 0x%08x (identifier %d) replacing old channel 0x%08x (identifier %d)",
					transport_address_get_string(address),
					channel_index,
					channel->get_identifier(),
					matched_channel_index,
					existing_channel->get_identifier()));
				network_channel_delete(matched_channel_index);
				matched_channel_index = NONE;
			}
		}

		if (matched_channel_index == NONE)
		{
			if (m_channel_count < k_network_link_maximum_channels)
			{
				m_channels[m_channel_count].channel_index = channel_index;
				m_channels[m_channel_count].channel_identifier = channel_identifier;
				m_channels[m_channel_count].destination_unreachable = false;
				m_channels[m_channel_count].remote_address = *address;
				m_channel_count++;
				success = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:link: add_channel overflowed k_network_link_maximum_channels (%d)", k_network_link_maximum_channels));
			}
		}
	}

	return success;
}

__declspec(noinline) long c_network_link::get_associated_link_channel_index(
	long packet_mode,
	transport_address const *address) const
{
	long link_channel_index = NONE;
	long i;

	match_assert(THIS_FILE, 472, address);

	for (i = 0; i < m_channel_count; i++)
	{
		if (transport_address_equivalent(address, &m_channels[i].remote_address, false))
		{
			c_network_channel *channel = network_channel_get(m_channels[i].channel_index);
			bool mode_matches;

			switch (packet_mode)
			{
			case _network_packet_mode_loopback_client:
				mode_matches = channel->is_loopback_client();
				break;
			case _network_packet_mode_loopback_server:
				mode_matches = channel->is_loopback_server();
				break;
			default:
				mode_matches = true;
				break;
			}

			if (mode_matches)
			{
				link_channel_index = i;
				break;
			}
		}
	}

	return link_channel_index;
}

bool c_network_link::adjust_packet_size(
	bool out_of_band,
	long voice_data_length,
	long *game_data_length) const
{
	bool success = true;

	match_assert(THIS_FILE, 694, game_data_length);
	match_assert(THIS_FILE, 695, voice_data_length>0 || *game_data_length>0);

	if (out_of_band)
	{
		long maximum_payload = transport_get_packet_maximum_payload(_transport_type_udp);

		match_assert(THIS_FILE, 702, voice_data_length==0);
		match_assert(THIS_FILE, 703, (maximum_payload%8)==0);

		if (*game_data_length > 8)
		{
			*game_data_length -= *game_data_length % 8;
		}

		if (*game_data_length > maximum_payload)
		{
			*game_data_length = maximum_payload;
		}
	}
	else
	{
		long maximum_payload = transport_get_packet_maximum_payload(_transport_type_vdp);
		long maximum_game_data_length = maximum_payload - (voice_data_length + 2);
		maximum_game_data_length -= maximum_game_data_length % 8;

		if (maximum_game_data_length >= 0)
		{
			if (*game_data_length > 8)
			{
				*game_data_length -= *game_data_length % 8;
			}

			if (*game_data_length > maximum_game_data_length)
			{
				*game_data_length = maximum_game_data_length;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:link: requested in-channel VDP packet (%d bytes voice, %d bytes data) exceeds maximum payload (%d bytes), impossible to send",
				voice_data_length,
				*game_data_length,
				maximum_payload));
			success = false;
		}
	}

	return success;
}

bool c_network_link::read_packet_internal(
	s_link_packet *packet)
{
	bool simulated_packets = false;
	bool data_received = false;
	long source_packet_mode;
	long data_length;
	byte data_buffer[k_network_link_maximum_encoded_packet_size];
	transport_address source_address;

	match_assert(THIS_FILE, 967, packet);

	if (m_simulation_parameters.enabled)
	{
		data_received = m_incoming_queue.dequeue_packet(network_time_get(), false, &source_packet_mode, &source_address, &data_length, data_buffer, sizeof(data_buffer));
		simulated_packets = true;
	}

	if (!data_received)
	{
		for (long packet_mode = 0; packet_mode < k_network_packet_mode_count; packet_mode++)
		{
			bool allow_direct_reception;
			if (packet_mode == _network_packet_mode_loopback_server)
			{
				allow_direct_reception = true;
			}
			else
			{
				allow_direct_reception = !simulated_packets;
			}
			if (allow_direct_reception && read_data_immediate(packet_mode, &source_address, &data_length, data_buffer, sizeof(data_buffer)))
			{
				source_packet_mode = packet_mode;
				data_received = true;
				break;
			}
		}
	}

	if (data_received)
	{
		packet->packet_mode = source_packet_mode;
		packet->address = source_address;
		data_received = decode_packet(data_length, data_buffer, packet);
	}

	return data_received;
}

bool c_network_link::read_data_immediate(
	long packet_mode,
	transport_address *address,
	long *packet_data_length,
	byte *packet_buffer,
	long packet_buffer_size)
{
	bool packet_received = false;

	match_assert(THIS_FILE, 1351, packet_mode>=0 && packet_mode<k_network_packet_mode_count);
	match_assert(THIS_FILE, 1352, address);
	match_assert(THIS_FILE, 1353, packet_data_length);
	match_assert(THIS_FILE, 1354, packet_buffer);
	match_assert(THIS_FILE, 1355, packet_buffer_size>0);

	if (m_endpoints[packet_mode] != NULL)
	{
		long bytes_read = transport_endpoint_read_from(m_endpoints[packet_mode], packet_buffer, packet_buffer_size, address);

		if (bytes_read > 0)
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:link:receive: received %d-byte packet on mode %s from '%s'",
				bytes_read,
				get_packet_mode_string(packet_mode),
				transport_address_get_string(address)));

			if (transport_address_valid(address))
			{
				*packet_data_length = bytes_read;
				packet_received = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_verbose, (
					"networking:link:receive: read_data_immediate: read %d-byte packet on mode %s from invalid address '%s'",
					bytes_read,
					get_packet_mode_string(packet_mode),
					transport_address_get_string(address)));
			}
		}
		else if (bytes_read < 0 && bytes_read != _transport_readwrite_error_would_block)
		{
			NETWORK_EVENT(_network_event_level_verbose, (
				"networking:link:receive: read_data_immediate: transport error #%d reading on packet mode %s",
				bytes_read,
				get_packet_mode_string(packet_mode)));
		}
	}

	return packet_received;
}

long c_network_link::get_associated_channel(
	long packet_mode,
	transport_address const *address) const
{
	long channel_index = NONE;
	long link_channel_index = get_associated_link_channel_index(packet_mode, address);

	if (link_channel_index != NONE)
	{
		match_assert(THIS_FILE, 522, link_channel_index>=0 && link_channel_index<m_channel_count);
		channel_index = m_channels[link_channel_index].channel_index;
	}

	return channel_index;
}

void c_network_link::process_packet_internal(
	s_link_packet const *packet)
{
	match_assert(THIS_FILE, 1144, packet);

	long packet_size_on_wire = compute_size_on_wire(packet);

	if (!transport_address_is_loopback(&packet->address))
	{
		m_packets_received.add_event(packet->game_data_length + packet->cleartext_game_data_length);
		m_downstream_bandwidth.add_event(packet_size_on_wire);
	}

	switch (packet->packet_mode)
	{
	case _network_packet_mode_out_of_band:
	{
		c_bitstream game_data((byte *)packet->game_data_buffer, packet->game_data_length);
		if (m_out_of_band_consumer != NULL)
		{
			m_out_of_band_consumer->receive_out_of_band_packet(&packet->address, &game_data);
		}
		break;
	}
	case _network_packet_mode_channel:
	case _network_packet_mode_loopback_client:
	case _network_packet_mode_loopback_server:
	{
		long channel_index = get_associated_channel(packet->packet_mode, &packet->address);
		if (channel_index != NONE)
		{
			c_network_channel *channel = network_channel_get(channel_index);
			if (packet->game_data_length > 0)
			{
				c_bitstream game_data((byte *)packet->game_data_buffer, packet->game_data_length);
				if (packet->cleartext_game_data_length > 0)
				{
					c_bitstream cleartext_game_data((byte *)packet->cleartext_game_data_buffer, packet->cleartext_game_data_length);
					channel->receive_packet(&game_data, &cleartext_game_data, packet_size_on_wire, false);
				}
				else
				{
					channel->receive_packet(&game_data, NULL, packet_size_on_wire, false);
				}
			}
			if (packet->voice_data_length > 0)
			{
				network_process_voice_data(packet->voice_data_buffer, packet->voice_data_length);
				channel->update_activity(_network_channel_activity_receive_voice);
			}
		}
		break;
	}
	default:
		match_unreachable(THIS_FILE, 1203);
		break;
	}
}

void c_network_link::reset_simulation_state()
{
	c_network_simulation_queue::reset_simulation_state(&m_simulation_parameters, &m_simulation_state, network_time_get());
}

void c_network_link::start_latency_spike()
{
	c_network_simulation_queue::start_latency_spike(&m_simulation_parameters, &m_simulation_state, network_time_get());
}

void c_network_link::start_loss_spike()
{
	c_network_simulation_queue::start_loss_spike(&m_simulation_parameters, &m_simulation_state, network_time_get());
}
