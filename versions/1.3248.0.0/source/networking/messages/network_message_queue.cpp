#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/bitstream.h"
#include "memory/crc.h"
#include "memory/sliding_window.h"
#include "network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_message_queue.cpp"

enum
{
	k_network_message_queue_maximum_fragment_size_bytes = 32,
	k_network_message_queue_maximum_fragment_size_bits = 256,
	k_network_message_queue_minimum_bits = 2,
	k_network_message_queue_sequence_number_bits = 10,
	k_network_message_queue_sequence_number_compressed_bits = 4,
};

/* ---------- public code */

void c_network_message_queue::allocate(char const *name, c_network_message_type_collection const *message_types)
{
	match_assert(THIS_FILE, 38, !m_allocated);
	match_assert(THIS_FILE, 39, message_types);

	reset();

	m_allocated = true;
	m_channel_name = name;
	m_message_types = message_types;
}

void c_network_message_queue::deallocate()
{
	reset();

	match_assert(THIS_FILE, 61, m_allocated);

	m_allocated = false;
	m_channel_name = NULL;
}

bool c_network_message_queue::has_data_to_transmit(bool *data_requires_acknowledgement) const
{
	bool fragments_to_transmit = false;

	if (!m_outgoing_window.empty())
	{
		for (long sequence_number = m_outgoing_window.oldest_sequence_number();
			sequence_number <= m_outgoing_window.newest_sequence_number();
			sequence_number++)
		{
			s_outgoing_fragment_record const *fragment = get_outgoing_fragment(sequence_number);
			match_assert(THIS_FILE, 161, fragment);

			if (TEST_BIT(fragment->flags, _outgoing_fragment_requires_transmission_bit))
			{
				fragments_to_transmit = true;
				break;
			}
		}
	}

	if (fragments_to_transmit)
	{
		*data_requires_acknowledgement = true;
	}

	return fragments_to_transmit;
}

long c_network_message_queue::space_required_bits(long packet_size_bits, long packet_remaining_bits)
{
	return k_network_message_queue_minimum_bits;
}

/* no string or assertion names this function */
bool c_network_message_queue::read_fragment_sequence_number(
	c_bitstream *packet,
	long last_encoded_sequence_number,
	long *sequence_number,
	long *read_result) const
{
	bool fragment_exists = true;
	bool bit0 = packet->read_bool("bit0");
	bool bit1 = packet->read_bool("bit1");

	if (!bit0 && !bit1)
	{
		*sequence_number = NONE;
		fragment_exists = false;
	}
	else if (!bit0 && bit1)
	{
		long sequence_identifier = packet->read_integer("sequence", k_network_message_queue_sequence_number_bits);
		if (!packet->read_only_for_consistency())
		{
			long leading_sequence_identifier = m_incoming_window.newest_sequence_number() & MASK(k_network_message_queue_sequence_number_bits);
			long incoming_sequence_offset = sequence_identifier - leading_sequence_identifier;

			if (incoming_sequence_offset > (1 << (k_network_message_queue_sequence_number_bits - 1)))
			{
				incoming_sequence_offset -= (1 << k_network_message_queue_sequence_number_bits);
			}
			else if (incoming_sequence_offset <= -(1 << (k_network_message_queue_sequence_number_bits - 1)))
			{
				incoming_sequence_offset += (1 << k_network_message_queue_sequence_number_bits);
			}

			*sequence_number = m_incoming_window.newest_sequence_number() + incoming_sequence_offset;

			if (*sequence_number - m_incoming_window.newest_sequence_number() > (k_network_message_queue_window_size * 3) / 4 ||
				m_incoming_window.trailing_edge() - *sequence_number > (k_network_message_queue_window_size * 3) / 4)
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:messages:queue: '%s' sequence number far outside window (id %d, current window #%d-#%d -> decoded #%d)",
					get_name(),
					sequence_identifier,
					m_incoming_window.newest_sequence_number(),
					m_incoming_window.trailing_edge(),
					*sequence_number));

				*read_result = _network_read_result_discard;
			}
		}
	}
	else if (bit0 && !bit1)
	{
		long compressed_sequence_number = packet->read_integer("sequence", k_network_message_queue_sequence_number_compressed_bits);
		if (!packet->read_only_for_consistency())
		{
			if (last_encoded_sequence_number != NONE)
			{
				*sequence_number = last_encoded_sequence_number + compressed_sequence_number + 1;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:messages:queue: [%s] received compressed sequence number for first fragment",
					get_name()));

				*read_result = _network_read_result_corrupt;
			}
		}
	}
	else if (bit0 && bit1)
	{
		if (!packet->read_only_for_consistency())
		{
			if (last_encoded_sequence_number != NONE)
			{
				*sequence_number = last_encoded_sequence_number + 1;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:messages:queue: [%s] received following sequence number for first fragment",
					get_name()));

				*read_result = _network_read_result_corrupt;
			}
		}
	}

	return fragment_exists;
}

void c_network_message_queue::notify_packet_acknowledged(long outgoing_packet_sequence_number)
{
	match_unreachable(THIS_FILE, 591);
}

void c_network_message_queue::get_connection_status(
	long *in_sequence_number,
	long *in_trailing_edge,
	long *in_window_size,
	long *in_payload_bytes,
	long *out_sequence_number,
	long *out_trailing_edge,
	long *out_window_size,
	long *out_payload_bytes) const
{
	match_assert(THIS_FILE, 1092, in_sequence_number);
	match_assert(THIS_FILE, 1093, in_trailing_edge);
	match_assert(THIS_FILE, 1094, in_window_size);
	match_assert(THIS_FILE, 1095, in_payload_bytes);
	match_assert(THIS_FILE, 1096, out_sequence_number);
	match_assert(THIS_FILE, 1097, out_trailing_edge);
	match_assert(THIS_FILE, 1098, out_window_size);
	match_assert(THIS_FILE, 1099, out_payload_bytes);

	*in_sequence_number = 0;
	*in_trailing_edge = 0;
	*in_window_size = 0;
	*in_payload_bytes = 0;
	*out_sequence_number = 0;
	*out_trailing_edge = 0;
	*out_window_size = 0;
	*out_payload_bytes = 0;

	if (allocated())
	{
		*in_sequence_number = m_incoming_window.newest_sequence_number();
		*in_trailing_edge = m_incoming_window.trailing_edge();
		*in_window_size = m_incoming_window.current_size();
		*in_payload_bytes = m_incoming_payload_bytes;
		*out_sequence_number = m_outgoing_window.newest_sequence_number();
		*out_trailing_edge = m_outgoing_window.trailing_edge();
		*out_window_size = m_outgoing_window.current_size();
		*out_payload_bytes = m_outgoing_payload_bytes;
	}
}

long c_network_message_queue::get_space_available() const
{
	long fragments_available = k_network_message_queue_window_size - m_outgoing_window.current_size();
	return fragments_available * k_network_message_queue_maximum_fragment_size_bytes;
}

bool c_network_message_queue::has_messages() const
{
	return !m_outgoing_window.empty() || !m_incoming_window.empty();
}

bool c_network_message_queue::has_outgoing_messages() const
{
	return !m_outgoing_window.empty();
}

void c_network_message_queue::generate_outgoing_message_summary() const
{
	if (!m_outgoing_window.empty())
	{
		long fragment_sequence_number = m_outgoing_window.oldest_sequence_number();
		long processed_last_window_fragment = 0;
		s_outgoing_fragment_record const *fragment = get_outgoing_fragment(fragment_sequence_number);

		match_assert(THIS_FILE, 1161, fragment);

		long outgoing_message_fragment_count = 0;
		long outgoing_message_fragment_size_bits = 0;
		s_outgoing_message_description outgoing_message_description = fragment->message_description;

		while (!processed_last_window_fragment)
		{
			bool processed_last_message_fragment = false;

			match_assert(THIS_FILE, 1171, fragment->message_description.message_number==outgoing_message_description.message_number);

			outgoing_message_fragment_count++;
			outgoing_message_fragment_size_bits += fragment->fragment_size_bits;

			processed_last_window_fragment = (fragment_sequence_number == m_outgoing_window.newest_sequence_number());
			if (!processed_last_window_fragment)
			{
				fragment_sequence_number++;
				fragment = get_outgoing_fragment(fragment_sequence_number);
				if (fragment->message_description.message_number != outgoing_message_description.message_number)
				{
					processed_last_message_fragment = true;
				}
			}
			else
			{
				processed_last_message_fragment = true;
			}

			if (processed_last_message_fragment)
			{
				long total_message_fragment_count =
					(outgoing_message_description.message_encoded_size_bits + k_network_message_queue_maximum_fragment_size_bits - 1) /
					k_network_message_queue_maximum_fragment_size_bits;

				match_assert(THIS_FILE, 1141, total_message_fragment_count<=k_network_message_queue_window_size);

				NETWORK_EVENT(_network_event_level_message, (
					"networking:messages:queue: '%s' sending #%d %s (%.3fs ago, raw-%d-byte/enc-%d-bit/frag-%d) [still-in-flight: %d-bit/frag-%d]",
					m_channel_name,
					outgoing_message_description.message_number,
					m_message_types->get_message_type_name(outgoing_message_description.message_type),
					((real)network_time_since(outgoing_message_description.timestamp)) / 1000.0f,
					outgoing_message_description.message_raw_size_bytes,
					outgoing_message_description.message_encoded_size_bits,
					total_message_fragment_count,
					outgoing_message_fragment_size_bits,
					outgoing_message_fragment_count));

				outgoing_message_fragment_count = 0;
				outgoing_message_fragment_size_bits = 0;
				outgoing_message_description = fragment->message_description;
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:messages:queue: '%s' outgoing message queue is empty",
			m_channel_name));
	}
}

c_network_message_queue::s_outgoing_fragment_record const *c_network_message_queue::get_outgoing_fragment(long sequence_number) const
{
	long fragment_storage_index = m_outgoing_window.get_storage_index(sequence_number);
	s_outgoing_fragment_record const *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1236, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_outgoing_fragments[fragment_storage_index];
	}

	return fragment;
}

c_network_message_queue::s_outgoing_fragment_record *c_network_message_queue::get_outgoing_fragment(long sequence_number)
{
	long fragment_storage_index = m_outgoing_window.get_storage_index(sequence_number);
	s_outgoing_fragment_record *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1251, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_outgoing_fragments[fragment_storage_index];
	}

	return fragment;
}

c_network_message_queue::s_incoming_fragment_record *c_network_message_queue::get_incoming_fragment(long sequence_number)
{
	long fragment_storage_index = m_incoming_window.get_storage_index(sequence_number);
	s_incoming_fragment_record *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1267, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_incoming_fragments[fragment_storage_index];
	}

	return fragment;
}

c_network_message_queue::s_incoming_fragment_record const *c_network_message_queue::get_incoming_fragment(long sequence_number) const
{
	long fragment_storage_index = m_incoming_window.get_storage_index(sequence_number);
	s_incoming_fragment_record const *fragment = NULL;

	if (fragment_storage_index != NONE)
	{
		match_assert(THIS_FILE, 1282, fragment_storage_index>=0 && fragment_storage_index<k_network_message_queue_window_size);
		fragment = &m_incoming_fragments[fragment_storage_index];
	}

	return fragment;
}

char const *c_network_message_queue::get_client_name() const
{
	return "message-queue";
}

bool c_network_message_queue::connection_lost(long *channel_closure_reason) const
{
	bool lost = false;
	if (m_allocated && m_connection_lost)
	{
		lost = true;
		if (channel_closure_reason != NULL)
		{
			*channel_closure_reason = _network_channel_reason_message_queue_overflowed;
		}
	}
	return lost;
}
