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
#include "networking/messages/network_message_queue.h"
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
