#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/static_arrays.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/online/voice_observer.h"
#include "networking/online/voice_queue.h"
#include "networking/online/voice_routing.h"
#include "networking/online/voice_xbox.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\online\\voice_queue.cpp"

/* the flags of a peer voice stream */
enum
{
	_peer_voice_stream_for_repeater_bit = 0
};

/* ---------- types */

#pragma pack(push, 1)
struct s_repeated_voice_packet_header
{
	byte flags;
	word destination_peer_mask;
};
#pragma pack(pop)

struct s_player_voice_stream_header
{
	byte player_index;
	byte packet_count;
};

struct s_peer_voice_stream_header
{
	byte flags;
	byte player_stream_count;
};

/* ---------- public code */

c_player_voice_queue::c_player_voice_queue()
{
	m_initialized = false;
}

void c_player_voice_queue::initialize(long player_index)
{
	match_assert(THIS_FILE, 45, !m_initialized);
	match_assert(THIS_FILE, 46, voice_player_index_valid(player_index));

	m_player_index = player_index;
	m_initialized = true;
	clear_voice_packet_queue();
}

void c_player_voice_queue::dispose()
{
	if (m_initialized)
	{
		m_initialized = false;
	}
}

bool c_player_voice_queue::has_packets_to_transmit(long destination_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 152, voice_peer_index_valid(destination_peer_index));

	if (m_initialized)
	{
		result = TEST_BIT(m_pending_peer_mask, destination_peer_index);
	}

	return result;
}

long c_player_voice_queue::get_peer_packet_count(long destination_peer_index)
{
	long result = 0;

	match_assert(THIS_FILE, 166, voice_peer_index_valid(destination_peer_index));

	if (m_initialized)
	{
		result = m_peer_packet_queue_count[destination_peer_index];
	}

	return result;
}

long c_player_voice_queue::get_player_voice_stream_size(long destination_peer_index, bool for_repeater)
{
	long result = 0;

	match_assert(THIS_FILE, 182, voice_peer_index_valid(destination_peer_index));

	if (m_initialized)
	{
		long peer_packet_count = get_peer_packet_count(destination_peer_index);
		long voice_packet_size = for_repeater ?
			sizeof(s_repeated_voice_packet_header) + k_voice_packet_size :
			sizeof(s_voice_packet_header) + k_voice_packet_size;
		result = peer_packet_count * voice_packet_size + sizeof(s_player_voice_stream_header);
	}

	return result;
}

void c_player_voice_queue::diagnostics(char *buffer, long size)
{
	if (m_initialized)
	{
		c_static_string<32> string;
		string.print("%i : %i|n", m_player_index, m_packet_count);
		csstrnzcat(buffer, string.get_string(), size);
	}
}

void c_player_voice_queue::compact_voice_packet_queue(word remaining_packets_mask)
{
	long open_packet_index = 0;

	match_assert(THIS_FILE, 538, m_initialized);

	for (long packet_index = 0; packet_index < m_packet_count; packet_index++)
	{
		match_assert(THIS_FILE, 548, open_packet_index <= packet_index);

		if (TEST_BIT(remaining_packets_mask, packet_index))
		{
			if (packet_index != open_packet_index)
			{
				m_packets[open_packet_index] = m_packets[packet_index];
			}
			open_packet_index++;
		}
	}

	match_assert(THIS_FILE, 563, m_packet_count != open_packet_index);

	m_packet_count = open_packet_index;
}

void c_player_voice_queue::rebuild_pending_peer_mask()
{
	match_assert(THIS_FILE, 573, m_initialized);

	m_pending_peer_mask = 0;
	for (long packet_index = 0; packet_index < m_packet_count; packet_index++)
	{
		m_pending_peer_mask |= m_packets[packet_index].pending_peer_mask;
	}
}

c_voice_queue::c_voice_queue()
{
	m_initialized = false;
}

void c_voice_queue::initialize()
{
	match_assert(THIS_FILE, 598, !m_initialized);

	for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
	{
		m_player_voice_queues[player_index].initialize(player_index);
	}

	m_initialized = true;
}

void c_voice_queue::dispose()
{
	if (m_initialized)
	{
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			m_player_voice_queues[player_index].dispose();
		}

		m_initialized = false;
	}
}

bool c_voice_queue::has_packets_to_transmit(long destination_peer_index)
{
	bool result = false;

	match_assert(THIS_FILE, 678, voice_peer_index_valid(destination_peer_index));

	if (m_initialized)
	{
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			result = m_player_voice_queues[player_index].has_packets_to_transmit(destination_peer_index);
			if (result)
			{
				break;
			}
		}
	}

	return result;
}

long c_voice_queue::get_peer_voice_stream_size(long destination_peer_index)
{
	long result = 0;

	match_assert(THIS_FILE, 703, voice_peer_index_valid(destination_peer_index));

	if (m_initialized && has_packets_to_transmit(destination_peer_index))
	{
		bool for_repeater = voice_get_repeater_peer_index() == destination_peer_index;
		result = sizeof(s_peer_voice_stream_header);

		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			if (m_player_voice_queues[player_index].has_packets_to_transmit(destination_peer_index))
			{
				result += m_player_voice_queues[player_index].get_player_voice_stream_size(destination_peer_index, for_repeater);
			}
		}
	}

	return result;
}

void c_voice_queue::diagnostics(char *buffer, long size)
{
	if (m_initialized)
	{
		csstrnzcat(buffer, "|n", size);
		for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
		{
			m_player_voice_queues[player_index].diagnostics(buffer, size);
		}
	}
}

long c_voice_queue::get_queued_voice_packet_count(long destination_peer_index)
{
	long result = 0;

	match_assert(THIS_FILE, 954, m_initialized);

	for (long player_index = 0; player_index < k_maximum_voice_players; player_index++)
	{
		result += m_player_voice_queues[player_index].get_peer_packet_count(destination_peer_index);
	}

	return result;
}
