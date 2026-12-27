#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/sliding_window.h"
#include "networking/delivery/network_connection.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_time.h"

#include <stdlib.h>

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\delivery\\network_connection.cpp"

/* ---------- public code */

void c_network_connection::deallocate()
{
	match_assert(THIS_FILE, 47, m_allocated);

	m_allocated = false;
	m_channel_name = NULL;
}

long c_network_connection::space_required_bits(
	long packet_size_bits,
	long packet_remaining_bits)
{
	long space_required = 0;

	retire_incoming_packets();

	space_required += 1;
	space_required += 8;
	space_required += 7;

	if (m_incoming_window.initialized())
	{
		if (m_incoming_window.empty())
		{
			space_required += 2;
		}
		else if (m_incoming_window.current_size() <= 9)
		{
			space_required += 2;
			space_required += 8;
		}
		else
		{
			space_required += 3;
			space_required += 7;
			space_required += m_incoming_window.current_size() - 1;
		}
	}
	else
	{
		space_required += 3;
	}

	return space_required;
}

void c_network_connection::notify_packet_acknowledged(
	long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 584);
}

void c_network_connection::notify_packet_retired(
	long outgoing_packet_sequence_number,
	bool delivered)
{
	match_unreachable(THIS_FILE, 593);
}

char const *c_network_connection::get_packet_event_string(
	long packet_event)
{
	char const *event_string = "<unknown>";

	switch (packet_event)
	{
	case _network_packet_event_none:
		event_string = "none";
		break;
	case _network_packet_event_retired_acknowledged:
		event_string = "retired-ack";
		break;
	case _network_packet_event_retired:
		event_string = "retired";
		break;
	case _network_packet_event_lost:
		event_string = "lost";
		break;
	case _network_packet_event_acknowledged:
		event_string = "acknowledged";
		break;
	case _network_packet_event_acknowledged_after_lost:
		event_string = "ack-after-lost";
		break;
	case _network_packet_event_discarded:
		event_string = "discarded";
		break;
	}

	return event_string;
}
