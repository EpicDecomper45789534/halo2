#include "mcc/vista.h"

/*
NETWORK_CHANNEL.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_connection.h"
#include "networking/delivery/network_link.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "../messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/network_configuration.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport_address.h"

#undef memset

/* ---------- constants */

enum
{
	k_network_channel_filler_size_maximum_bytes = 1536,
	k_network_channel_filler_size_bits = 14,
	k_network_message_space_maximum_size_bytes = 0x4000,
};

/* iterator_next numbers the base clients from 0 and the simulation clients from 0 with this bit set */
enum
{
	_client_designator_simulation_client_bit = 31,
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\delivery\\network_channel.cpp"

/* ---------- public code */

bool c_network_channel::valid_channel_flags(
	unsigned long flags)
{
	bool valid = VALID_BITS(flags, k_network_channel_flags_count);

	valid = valid && (!TEST_BIT(flags, _network_channel_transmit_only_bit) || !TEST_BIT(flags, _network_channel_receive_only_bit));
	valid = valid && (!TEST_BIT(flags, _network_channel_loopback_server_bit) || !TEST_BIT(flags, _network_channel_loopback_client_bit));

	if (TEST_BIT(flags, _network_channel_voice_only_bit))
	{
		valid = valid && !TEST_BIT(flags, _network_channel_delivery_notification_bit);
	}

	if (!TEST_BIT(flags, _network_channel_delivery_notification_bit))
	{
		valid = valid && !TEST_BIT(flags, _network_channel_reliable_messages_bit);
		valid = valid && !TEST_BIT(flags, _network_channel_simulation_bit);
	}

	if (!TEST_BIT(flags, _network_channel_reliable_messages_bit))
	{
		valid = valid && !TEST_BIT(flags, _network_channel_simulation_bit);
	}

	return valid;
}

long c_network_channel::get_message_space_available() const
{
	long space_available = 0;
	if (connected() && TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit))
	{
		c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
		space_available = message_queue->get_space_available();
	}
	return space_available;
}

char const *c_network_channel::get_state_string(
	long state)
{
	char const *state_string = "<unknown>";
	switch (state)
	{
	case _network_channel_state_none:
		state_string = "none";
		break;
	case _network_channel_state_empty:
		state_string = "empty";
		break;
	case _network_channel_state_closed:
		state_string = "closed";
		break;
	case _network_channel_state_connecting:
		state_string = "connecting";
		break;
	case _network_channel_state_established:
		state_string = "established";
		break;
	case _network_channel_state_connected:
		state_string = "connected";
		break;
	}
	return state_string;
}

char const *c_network_channel::get_closure_reason_string(
	long closure_reason)
{
	char const *reason_string = "<unknown>";
	switch (closure_reason)
	{
	case _network_channel_reason_none:
		reason_string = "no-reason-given";
		break;
	case _network_channel_reason_link_destroyed:
		reason_string = "link-destroyed";
		break;
	case _network_channel_reason_link_refused_listening:
		reason_string = "link-refused-listen";
		break;
	case _network_channel_reason_channel_deleted:
		reason_string = "channel-deleted";
		break;
	case _network_channel_reason_connect_request_timeout:
		reason_string = "connect-timeout";
		break;
	case _network_channel_reason_connect_refuse:
		reason_string = "connect-refused";
		break;
	case _network_channel_reason_connect_reinitiated:
		reason_string = "connect-reinitiate";
		break;
	case _network_channel_reason_establish_timeout:
		reason_string = "establish-timeout";
		break;
	case _network_channel_reason_address_change:
		reason_string = "address-change";
		break;
	case _network_channel_reason_destination_unreachable:
		reason_string = "destination-unreachable";
		break;
	case _network_channel_reason_remote_closure:
		reason_string = "remote-closure";
		break;
	case _network_channel_reason_connection_overflowed:
		reason_string = "connection-overflow";
		break;
	case _network_channel_reason_message_queue_overflowed:
		reason_string = "message-overflow";
		break;
	case _network_channel_reason_observer_security_lost:
		reason_string = "security-lost";
		break;
	case _network_channel_reason_observer_owners_released:
		reason_string = "observer-released";
		break;
	case _network_channel_reason_observer_fatal_refusal:
		reason_string = "observer-refused";
		break;
	case _network_channel_reason_observer_timeout:
		reason_string = "observer-timeout";
		break;
	case _network_channel_reason_observer_reset:
		reason_string = "observer-reset";
		break;
	}
	return reason_string;
}

void c_network_channel::deallocate()
{
	if (!closed())
	{
		close(_network_channel_reason_channel_deleted);
	}

	match_assert(THIS_FILE, 653, m_simulation_interface==NULL);
	m_observer_interface = NULL;

	if (m_message_queue_index != NONE)
	{
		network_message_queue_delete(m_message_queue_index);
		m_message_queue_index = NONE;
	}
	if (m_connection_index != NONE)
	{
		network_connection_delete(m_connection_index);
		m_connection_index = NONE;
	}

	m_channel_state = _network_channel_state_none;
}

void c_network_channel::attach_simulation(
	c_network_channel_simulation_interface *simulation_interface)
{
	match_assert(THIS_FILE, 679, simulation_interface);
	match_assert(THIS_FILE, 680, m_simulation_interface==NULL);
	match_assert(THIS_FILE, 681, !closed());
	m_simulation_interface = simulation_interface;
}

void c_network_channel::detach_simulation(
	c_network_channel_simulation_interface *simulation_interface)
{
	match_assert(THIS_FILE, 692, simulation_interface);
	match_assert(THIS_FILE, 693, m_simulation_interface==simulation_interface);
	match_assert(THIS_FILE, 694, !closed());
	m_simulation_interface = NULL;
}

void c_network_channel::attach_observer(
	c_network_channel_observer_interface *observer)
{
	match_assert(THIS_FILE, 705, observer);
	match_assert(THIS_FILE, 706, m_observer_interface==NULL);
	m_observer_interface = observer;
}

void c_network_channel::detach_observer(
	c_network_channel_observer_interface *observer)
{
	match_assert(THIS_FILE, 717, observer);
	match_assert(THIS_FILE, 718, m_observer_interface==observer);

	NETWORK_EVENT(_network_event_level_warning, ("networking:channel: '%s' being orphaned by observer", get_name()));

	m_observer_interface = NULL;
}

void c_network_channel::generate_outgoing_message_summary()
{
	match_assert(THIS_FILE, 1208, has_reliable_messaging());

	c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
	message_queue->generate_outgoing_message_summary();
}

void c_network_channel::send_message(
	long message_type,
	long message_size,
	void const *message_payload)
{
	match_assert(THIS_FILE, 1226, has_reliable_messaging());

	c_network_message_queue *message_queue = network_message_queue_get(m_message_queue_index);
	message_queue->send_message(message_type, message_size, message_payload);
}

void c_network_channel::notify_destination_unreachable()
{
	if (!closed())
	{
		NETWORK_EVENT(_network_event_level_status, ("networking:channel: '%s' destination unreachable", get_name()));

		close(_network_channel_reason_destination_unreachable);
	}
}

char const *c_network_channel::get_name() const
{
	return m_channel_name;
}

void c_network_channel::set_remote_host_name(
	char const *remote_host_name)
{
	match_assert(THIS_FILE, 1679, remote_host_name);

	if (strcmp_debug(remote_host_name, m_channel_name) != 0)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:channel: '%s' renamed to '%s'", get_name(), remote_host_name));

		csstrnzcpy(m_channel_name, remote_host_name, sizeof(m_channel_name));
	}
}

void c_network_channel::register_base_client(
	unsigned long flags,
	c_network_channel_client *client)
{
	match_assert(THIS_FILE, 1804, allocated());
	match_assert(THIS_FILE, 1805, m_client_count<k_network_channel_maximum_base_clients);
	match_assert(THIS_FILE, 1806, m_simulation_interface==NULL);

	s_network_channel_client_info *client_info = &m_clients[m_client_count];
	client_info->flags = flags;
	client_info->client = client;

	match_assert(THIS_FILE, 1814, VALID_BITS(client_info->flags, k_network_channel_client_flags_count));
	match_assert(THIS_FILE, 1815, TEST_BIT(client_info->flags, _network_channel_client_base_client_bit));
	match_assert(THIS_FILE, 1816, !TEST_BIT(client_info->flags, _network_channel_client_simulation_client_bit));

	m_client_count++;
}

void c_network_channel::iterator_begin(
	s_client_iterator *iterator,
	unsigned long client_flags) const
{
	match_assert(THIS_FILE, 1829, iterator);

	iterator->required_client_flags = client_flags;
	iterator->client_designator = NONE;
	iterator->client_index = NONE;
	iterator->client_flags = 0;
	iterator->client = NULL;
}

bool c_network_channel::iterator_next(
	s_client_iterator *iterator) const
{
	s_network_channel_client_info const *current_client = NULL;
	long client_designator = iterator->client_designator;
	long client_index = iterator->client_index;

	match_assert(THIS_FILE, 1829, iterator);

	while (true)
	{
		current_client = NULL;
		bool advanced = false;

		if (client_designator == NONE)
		{
			client_designator = 0;
			client_index = 0;
			advanced = true;
		}

		if (current_client == NULL && !TEST_BIT(client_designator, _client_designator_simulation_client_bit))
		{
			long base_client_index = client_designator & ~FLAG(_client_designator_simulation_client_bit);
			if (!advanced)
			{
				base_client_index++;
				advanced = true;
				client_designator = base_client_index & ~FLAG(_client_designator_simulation_client_bit);
				client_index = base_client_index;
			}

			if (base_client_index >= 0 && base_client_index < m_client_count)
			{
				current_client = &m_clients[base_client_index];
			}
			else
			{
				client_designator = FLAG(_client_designator_simulation_client_bit);
				client_index = m_client_count;
				advanced = true;
			}
		}

		if (current_client == NULL && TEST_BIT(client_designator, _client_designator_simulation_client_bit))
		{
			s_network_channel_client_info const *simulation_clients = NULL;
			long simulation_client_count = 0;
			long simulation_client_index = client_designator & ~FLAG(_client_designator_simulation_client_bit);

			if (!advanced)
			{
				simulation_client_index++;
				advanced = true;
				client_designator = (simulation_client_index & ~FLAG(_client_designator_simulation_client_bit)) | FLAG(_client_designator_simulation_client_bit);
				client_index = simulation_client_index + m_client_count;
			}

			if (m_simulation_interface != NULL)
			{
				simulation_client_count = m_simulation_interface->get_clients(&simulation_clients);
			}

			if (simulation_client_index >= 0 && simulation_client_index < simulation_client_count)
			{
				current_client = &simulation_clients[simulation_client_index];
			}
			else
			{
				client_designator = NONE;
				client_index = NONE;
				advanced = true;
			}
		}

		match_assert(THIS_FILE, 1932, advanced);
		match_assert(THIS_FILE, 1933, current_client!=NULL || (client_designator==NONE && client_index==NONE));

		if (client_designator == NONE)
		{
			match_assert(THIS_FILE, 1938, client_index==NONE);
			match_assert(THIS_FILE, 1939, current_client==NULL);
			break;
		}

		match_assert(THIS_FILE, 1945, current_client!=NULL);
		match_assert(THIS_FILE, 1946, client_index>=0 && client_index<k_network_channel_maximum_clients);

		if ((current_client->flags & iterator->required_client_flags) == iterator->required_client_flags)
		{
			break;
		}
	}

	iterator->client_designator = client_designator;
	iterator->client_index = client_index;

	if (iterator->client_designator == NONE)
	{
		iterator->client = NULL;
		iterator->client_flags = 0;
	}
	else
	{
		match_assert(THIS_FILE, 1970, current_client!=NULL);
		match_assert(THIS_FILE, 1971, current_client->client!=NULL);
		match_assert(THIS_FILE, 1972, (current_client->flags&iterator->required_client_flags)==iterator->required_client_flags);

		iterator->client = current_client->client;
		iterator->client_flags = current_client->flags;
	}

	return iterator->client_designator != NONE;
}

void c_network_channel_simulation_interface::initialize(
	bool simulation_is_authority,
	void *simulation_context,
	void (*closure_callback)(void *),
	long client_count,
	unsigned long const *client_flags,
	c_network_channel_client **clients)
{
	match_assert(THIS_FILE, 1992, !m_initialized);
	m_initialized = true;
	m_simulation_is_authority = simulation_is_authority;

	match_assert(THIS_FILE, 1996, simulation_context);
	match_assert(THIS_FILE, 1997, closure_callback);
	m_simulation_context = simulation_context;
	m_simulation_closure_callback = closure_callback;

	match_assert(THIS_FILE, 2001, client_count>=0 && client_count<=k_network_channel_maximum_simulation_clients);
	m_simulation_client_count = client_count;

	if (m_simulation_client_count > 0)
	{
		match_assert(THIS_FILE, 2007, client_flags);
		match_assert(THIS_FILE, 2008, clients);

		for (long client_index = 0; client_index < client_count; client_index++)
		{
			s_network_channel_client_info *client_info = &m_simulation_clients[client_index];
			client_info->flags = client_flags[client_index];
			client_info->client = clients[client_index];

			match_assert(THIS_FILE, 2018, VALID_BITS(client_info->flags, k_network_channel_client_flags_count));
			match_assert(THIS_FILE, 2019, !TEST_BIT(client_info->flags, _network_channel_client_base_client_bit));
			match_assert(THIS_FILE, 2020, TEST_BIT(client_info->flags, _network_channel_client_simulation_client_bit));
			match_assert(THIS_FILE, 2021, client_info->client!=NULL);
		}
	}

	m_established = false;
}

void c_network_channel_simulation_interface::dispose()
{
	match_assert(THIS_FILE, 2034, m_initialized);
	m_initialized = false;
}

void c_network_channel_simulation_interface::set_established(
	bool established)
{
	match_assert(THIS_FILE, 2044, m_initialized);
	m_established = established;
}

bool c_network_channel_simulation_interface::established() const
{
	match_assert(THIS_FILE, 2054, m_initialized);
	return m_established;
}

__declspec(noinline) bool c_network_channel_simulation_interface::data_expected() const
{
	match_assert(THIS_FILE, 2064, m_initialized);
	return m_established;
}

bool c_network_channel_simulation_interface::is_authority() const
{
	match_assert(THIS_FILE, 2073, m_initialized);
	return m_simulation_is_authority;
}

void c_network_channel_simulation_interface::notify_closed() const
{
	match_assert(THIS_FILE, 2082, m_initialized);
	match_assert(THIS_FILE, 2083, m_simulation_context!=NULL);
	match_assert(THIS_FILE, 2084, m_simulation_closure_callback!=NULL);
	m_simulation_closure_callback(m_simulation_context);
}

long c_network_channel_simulation_interface::get_clients(
	s_network_channel_client_info const **clients)
{
	match_assert(THIS_FILE, 2095, m_initialized);
	match_assert(THIS_FILE, 2096, clients);
	*clients = m_simulation_clients;
	return m_simulation_client_count;
}

bool c_network_channel_simulation_gatekeeper::write_to_packet(
	long packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	long reserved_space_bits,
	long must_leave_space_bits)
{
	match_assert(THIS_FILE, 2150, reserved_space_bits>=1);
	match_assert(THIS_FILE, 2151, encrypted_packet_portion);
	match_assert(THIS_FILE, 2152, encrypted_packet_portion->get_space_left_in_bits()>=1);

	encrypted_packet_portion->write_bool("simulation-data", m_write_simulation_data_available);

	match_assert(THIS_FILE, 2156, !encrypted_packet_portion->overflowed());

	return false;
}

long c_network_channel_simulation_gatekeeper::read_from_packet(
	long *packet_sequence_number,
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion)
{
	long read_result = _network_read_result_ok;

	match_assert(THIS_FILE, 2172, encrypted_packet_portion);

	bool simulation_data_exists = encrypted_packet_portion->read_bool("simulation-data");
	if (simulation_data_exists != m_read_simulation_data_expected)
	{
		NETWORK_EVENT(_network_event_level_verbose, (
			"networking:channel: gatekeeper prematurely stopped reading (%s)",
			simulation_data_exists ? "can't handle simulation data" : "no simulation data exists"));
		read_result = _network_read_result_premature_stop;
	}

	return read_result;
}

bool c_network_channel::allocate(
	long channel_index,
	unsigned long flags,
	char const *remote_address_string,
	c_network_link *link,
	c_network_message_gateway *gateway,
	c_network_message_handler *message_handler,
	s_channel_configuration const *configuration)
{
	bool success = true;

	match_assert(THIS_FILE, 88, valid_channel_flags(flags));
	match_assert(THIS_FILE, 89, link);
	match_assert(THIS_FILE, 90, gateway);
	match_assert(THIS_FILE, 91, message_handler);
	match_assert(THIS_FILE, 92, configuration);
	match_assert(THIS_FILE, 93, m_channel_state==_network_channel_state_none);
	match_assert(THIS_FILE, 96, !TEST_BIT(flags, _network_channel_loopback_server_bit));
	match_assert(THIS_FILE, 97, !TEST_BIT(flags, _network_channel_loopback_client_bit));

	m_channel_state = _network_channel_state_empty;
	m_channel_closure_reason = _network_channel_reason_none;
	memset(&m_channel_closure_address, 0, sizeof(m_channel_closure_address));
	m_channel_index = channel_index;
	m_channel_flags = flags;
	m_channel_identifier = NONE;
	m_remote_channel_identifier = NONE;
	m_link = link;
	m_gateway = gateway;
	m_message_handler = message_handler;
	m_configuration = configuration;

	match_assert(THIS_FILE, 112, network_channel_get(m_channel_index)==this);

	m_client_count = 0;
	memset(m_clients, 0, sizeof(m_clients));
	m_simulation_interface = NULL;
	m_observer_interface = NULL;

	csstrnzcpy(m_channel_name, remote_address_string == NULL ? "unknown" : remote_address_string, sizeof(m_channel_name));

	if (success && TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit))
	{
		m_connection_index = network_connection_new(get_name());
		if (m_connection_index != NONE)
		{
			unsigned long client_flags =
				FLAG(_network_channel_client_base_client_bit) |
				FLAG(_network_channel_client_can_lose_connection_bit) |
				FLAG(_network_channel_client_data_may_be_delayed_safely_bit);
			register_base_client(client_flags, network_connection_get(m_connection_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:channel: [%s] failed to allocate components, out of connections", get_name()));
			success = false;
		}
	}

	if (success && TEST_BIT(m_channel_flags, _network_channel_reliable_messages_bit))
	{
		m_message_queue_index = network_message_queue_new(get_name());
		if (m_message_queue_index != NONE)
		{
			unsigned long client_flags =
				FLAG(_network_channel_client_base_client_bit) |
				FLAG(_network_channel_client_wants_retired_events_bit) |
				FLAG(_network_channel_client_can_lose_connection_bit);
			register_base_client(client_flags, network_message_queue_get(m_message_queue_index));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:channel: [%s] failed to allocate components, out of message queues", get_name()));
			success = false;
		}
	}

	if (success && TEST_BIT(m_channel_flags, _network_channel_simulation_bit))
	{
		unsigned long client_flags = FLAG(_network_channel_client_base_client_bit);
		register_base_client(client_flags, &m_simulation_gatekeeper);
	}

	if (!success)
	{
		deallocate();
	}

	return success;
}

void c_network_channel::send_packet(
	c_bitstream *encrypted_packet_portion,
	c_bitstream *cleartext_packet_portion,
	bool sequenced_packet,
	bool force_fill_packet,
	long voice_data_size,
	void *voice_data,
	long *out_bytes_on_wire,
	long *out_bytes_game_data,
	long *out_bytes_voice_data)
{
	long packet_sequence_number = NONE;
	bool send_packet = true;
	bool clients_desired_more_data = false;
	long bytes_transmitted_on_wire = 0;
	long bytes_transmitted_game = 0;
	long bytes_transmitted_voice = 0;
	long bits_utilised_game = 0;

	match_assert(THIS_FILE, 991, encrypted_packet_portion);
	match_assert(THIS_FILE, 992, cleartext_packet_portion);
	match_assert(THIS_FILE, 993, !sequenced_packet || TEST_BIT(m_channel_flags, _network_channel_delivery_notification_bit));

	if (sequenced_packet)
	{
		c_network_connection *connection = network_connection_get(m_connection_index);
		packet_sequence_number = connection->generate_sequence_number(network_time_get());
		send_packet = packet_sequence_number != NONE;
	}

	if (send_packet)
	{
		long space_required_bits_total = 0;

		encrypted_packet_portion->begin_writing(8, network_globals.bitstream_debug_mode, network_globals.enable_bitstream_structure_capture);
		encrypted_packet_portion->push_structure("channel", NONE, 0);
		cleartext_packet_portion->begin_writing(8, 0, false);
		match_assert(THIS_FILE, 1016, cleartext_packet_portion->get_space_used_in_bits()==0);

		long total_bits_available = encrypted_packet_portion->get_space_left_in_bits();

		unsigned long required_client_flags;
		if (m_simulation_interface != NULL && m_simulation_interface->data_expected())
		{
			required_client_flags = 0;
			m_simulation_gatekeeper.set_write_simulation_data_available(true);
		}
		else
		{
			required_client_flags = FLAG(_network_channel_client_base_client_bit);
			m_simulation_gatekeeper.set_write_simulation_data_available(false);
		}

		s_client_iterator iterator;
		iterator_begin(&iterator, required_client_flags);

		long space_required_bits_per_client[k_network_channel_maximum_clients];
		memset(space_required_bits_per_client, 0, sizeof(space_required_bits_per_client));

		while (iterator_next(&iterator))
		{
			long client_bits = iterator.client->space_required_bits(total_bits_available, total_bits_available - space_required_bits_total);

			match_assert(THIS_FILE, 1043, iterator.client_index>=0 && iterator.client_index<k_network_channel_maximum_clients);
			match_assert(THIS_FILE, 1044, space_required_bits_per_client[iterator.client_index]==0);

			space_required_bits_per_client[iterator.client_index] = client_bits;
			space_required_bits_total += client_bits;
		}

		space_required_bits_total++;
		if (space_required_bits_total > total_bits_available)
		{
			/* the name of the channel is missing */
			NETWORK_EVENT(_network_event_level_error, (
				"networking:channel: [%s] send_packet: packet is too small [%d bits] to contain minimum client size [%d bits]!",
				total_bits_available,
				space_required_bits_total));
			send_packet = false;
		}

		if (send_packet)
		{
			iterator_begin(&iterator, required_client_flags);
			while (iterator_next(&iterator))
			{
				long initial_space_remaining = encrypted_packet_portion->get_space_left_in_bits();
				match_assert(THIS_FILE, 1073, iterator.client_index>=0 && iterator.client_index<k_network_channel_maximum_clients);

				long client_reserved_bits = space_required_bits_per_client[iterator.client_index];
				match_assert(THIS_FILE, 1077, initial_space_remaining >= client_reserved_bits);

				space_required_bits_total -= client_reserved_bits;
				match_assert(THIS_FILE, 1081, space_required_bits_total>=0);

				if (iterator.client->write_to_packet(
					packet_sequence_number,
					encrypted_packet_portion,
					cleartext_packet_portion,
					client_reserved_bits,
					space_required_bits_total))
				{
					clients_desired_more_data = true;
				}

				if (encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits() < space_required_bits_total)
				{
					unsigned long bits_written = initial_space_remaining - (encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits());
					NETWORK_EVENT(_network_event_level_critical, (
						"networking:channel:send_packet: client '%s' overflowed by writing %d bits (min-request %d, left %d < %d)",
						iterator.client->get_client_name(),
						bits_written,
						client_reserved_bits,
						encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits(),
						space_required_bits_total));
					send_packet = false;
					break;
				}
			}
		}

		if (send_packet)
		{
			bits_utilised_game = encrypted_packet_portion->get_space_used_in_bits() + cleartext_packet_portion->get_space_used_in_bits();

			match_assert(THIS_FILE, 1115, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits()>=1);

			long filler_size_bits;
			if (force_fill_packet && encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits() > 1 + k_network_channel_filler_size_bits)
			{
				filler_size_bits = encrypted_packet_portion->get_space_left_in_bits() - cleartext_packet_portion->get_space_used_in_bits() - (1 + k_network_channel_filler_size_bits);
				long filler_size_bytes = (filler_size_bits + CHAR_BITS - 1) / CHAR_BITS;

				match_assert(THIS_FILE, 1125, filler_size_bits>0);
				match_assert(THIS_FILE, 1126, filler_size_bytes>0 && filler_size_bytes<=k_network_channel_filler_size_maximum_bytes);

				encrypted_packet_portion->write_bool("filler-exists", true);
				encrypted_packet_portion->write_integer("filler-size-bits", (unsigned long)filler_size_bits, k_network_channel_filler_size_bits);

				byte filler[k_network_channel_filler_size_maximum_bytes];
				memset(filler, 0, filler_size_bytes);
				encrypted_packet_portion->write_raw_data("filler", filler, filler_size_bits);

				match_assert(THIS_FILE, 1134, encrypted_packet_portion->get_space_left_in_bits()-cleartext_packet_portion->get_space_used_in_bits()==0);
			}
			else
			{
				encrypted_packet_portion->write_bool("filler-exists", false);
			}

			match_assert(THIS_FILE, 1141, !encrypted_packet_portion->overflowed());
		}
	}

	if (send_packet)
	{
		encrypted_packet_portion->pop_structure("channel", NONE);
		encrypted_packet_portion->finish_writing(NULL);
		cleartext_packet_portion->finish_writing(NULL);

		if (encrypted_packet_portion->begin_consistency_check() && cleartext_packet_portion->begin_consistency_check())
		{
			receive_packet(encrypted_packet_portion, cleartext_packet_portion, 0, true);
		}

		m_link->send_channel(encrypted_packet_portion, cleartext_packet_portion, voice_data_size, (byte const *)voice_data, m_channel_index, &bytes_transmitted_on_wire);

		if (bytes_transmitted_on_wire > 0)
		{
			long encrypted_size_bytes = 0;
			long cleartext_size_bytes = 0;
			encrypted_packet_portion->get_data(&encrypted_size_bytes);
			cleartext_packet_portion->get_data(&cleartext_size_bytes);
			bytes_transmitted_game = encrypted_size_bytes + cleartext_size_bytes;
			bytes_transmitted_voice = voice_data_size;
		}

		if ((network_globals.print_packets) && (g_network_status_filter_name[0] == '\0' || csstristr(get_name(), g_network_status_filter_name) != NULL))
		{
			encrypted_packet_portion->dump_structure();
			cleartext_packet_portion->dump_structure();
		}

		if (packet_sequence_number != NONE)
		{
			c_network_connection *connection = network_connection_get(m_connection_index);
			connection->notify_packet_sent(packet_sequence_number, bytes_transmitted_on_wire);
		}

		if (m_observer_interface != NULL)
		{
			m_observer_interface->notify_channel_packet_sent(m_channel_index, bytes_transmitted_on_wire, clients_desired_more_data);
		}
	}

	if (out_bytes_on_wire != NULL)
	{
		*out_bytes_on_wire = bytes_transmitted_on_wire;
	}
	if (out_bytes_game_data != NULL)
	{
		*out_bytes_game_data = bytes_transmitted_game;
	}
	if (out_bytes_voice_data != NULL)
	{
		*out_bytes_voice_data = bytes_transmitted_voice;
	}
}

void c_network_channel_simulation_gatekeeper::notify_packet_acknowledged(
	long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 2193);
}

void c_network_channel_simulation_gatekeeper::notify_packet_retired(
	long outgoing_packet_sequence_number,
	bool delivered)
{
	match_unreachable(THIS_FILE, 2201);
}
