#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/ring_buffer.h"
#include "networking/delivery/network_simulation.h"
#include "networking/network_event.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"

void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);

#undef memset

/* ---------- constants */

enum
{
	k_kilo = 1024,
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\delivery\\network_simulation.cpp"

/* ---------- public code */

void c_network_simulation_queue::destroy_queue()
{
	if (m_payload.attached())
	{
		m_payload.detach();
	}
	if (m_packet_storage != NULL)
	{
		debug_free(m_packet_storage, THIS_FILE, 52);
		m_packet_storage = NULL;
	}
	if (m_payload_storage != NULL)
	{
		debug_free(m_payload_storage, THIS_FILE, 58);
		m_payload_storage = NULL;
	}
}

void c_network_simulation_queue::update_simulation_state(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 267, parameters);
	match_assert(THIS_FILE, 268, state);

	if (parameters->enabled)
	{
		if (state->m_latency_spiking && network_time_difference_msec(current_timestamp, state->m_latency_spike_end_timestamp) <= 0)
		{
			state->m_latency_spiking = false;
		}
		if (state->m_loss_spiking && network_time_difference_msec(current_timestamp, state->m_loss_spike_end_timestamp) <= 0)
		{
			state->m_loss_spiking = false;
		}

		if (network_time_difference_msec(state->m_last_spike_check_timestamp, current_timestamp) >= 1000)
		{
			if (!state->m_latency_spiking && parameters->latency_spike_duration_msec > 0)
			{
				if (_real_random(
						get_local_random_seed_address(),
						NULL,
						THIS_FILE,
						290) < (real)parameters->latency_spike_chance_ppt / 1000.0f)
				{
					state->m_latency_spiking = true;
					state->m_latency_spike_end_timestamp = current_timestamp + parameters->latency_spike_duration_msec;
				}
			}
			if (!state->m_loss_spiking && parameters->loss_spike_duration_msec > 0)
			{
				if (_real_random(
						get_local_random_seed_address(),
						NULL,
						THIS_FILE,
						298) < (real)parameters->loss_spike_chance_ppt / 1000.0f)
				{
					state->m_loss_spiking = true;
					state->m_loss_spike_end_timestamp = current_timestamp + parameters->loss_spike_duration_msec;
				}
			}
			state->m_last_spike_check_timestamp = current_timestamp;
		}

		if (parameters->latency_variation_period_msec > 0 &&
			network_time_difference_msec(state->m_latency_variation_period_timestamp, current_timestamp) >= parameters->latency_variation_period_msec)
		{
			state->m_latency_variation_period_timestamp += parameters->latency_variation_period_msec;
		}
	}
}

void c_network_simulation_queue::start_latency_spike(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 325, parameters);
	match_assert(THIS_FILE, 326, state);

	state->m_latency_spiking = true;
	state->m_latency_spike_end_timestamp = current_timestamp + parameters->latency_spike_duration_msec;
	state->m_last_spike_check_timestamp = current_timestamp;
}

void c_network_simulation_queue::start_loss_spike(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp)
{
	match_assert(THIS_FILE, 341, parameters);
	match_assert(THIS_FILE, 342, state);

	state->m_loss_spiking = true;
	state->m_loss_spike_end_timestamp = current_timestamp + parameters->loss_spike_duration_msec;
	state->m_last_spike_check_timestamp = current_timestamp;
}

long c_network_simulation_queue::full_percentage() const
{
	long packet_percentage = (100 * m_packets.count()) / m_packets.size();
	long payload_percentage = (100 * m_payload.current_size()) / m_payload.size();

	return MAX(packet_percentage, payload_percentage);
}

bool c_network_simulation_queue::could_add_packet(
	long packet_data_length) const
{
	return !m_packets.full() && m_payload.can_add_block(packet_data_length);
}

bool c_network_simulation_queue::dequeue_packet(
	unsigned long current_timestamp,
	bool force_dequeue,
	long *packet_mode,
	transport_address *address,
	long *packet_data_length,
	byte *packet_buffer,
	long packet_buffer_size)
{
	bool packet_dequeued = false;

	match_assert(THIS_FILE, 424, address);
	match_assert(THIS_FILE, 425, packet_data_length);
	match_assert(THIS_FILE, 426, packet_buffer);

	if (!m_packets.empty())
	{
		long first_packet_index = m_packets.first_element();
		long packet_count = m_packets.count();
		long packet_num;
		for (packet_num = 0; packet_num < packet_count; packet_num++)
		{
			long packet_index = (first_packet_index + packet_num) % m_packets.size();
			s_network_simulated_packet *packet = &m_packet_storage[packet_index];
			match_assert(THIS_FILE, 439, packet_index>=0 && packet_index<k_network_simulation_maximum_packets);
			if (!TEST_BIT(packet->packet_flags, _network_simulated_packet_delivered_bit))
			{
				long time_to_delivery = network_time_difference_msec(current_timestamp, packet->delivery_timestamp);
				if (force_dequeue || time_to_delivery <= 0)
				{
					match_assert(THIS_FILE, 448, packet_buffer_size>=packet->payload_length);
					*packet_mode = packet->packet_mode;
					*address = packet->address;
					*packet_data_length = packet->payload_length;
					m_payload.retrieve_block(packet->payload_block_index, packet->payload_length, packet_buffer);
					SET_FLAG(packet->packet_flags, _network_simulated_packet_delivered_bit, true);
					packet_dequeued = true;
					break;
				}
			}
		}

		while (!m_packets.empty())
		{
			long packet_index = m_packets.first_element();
			match_assert(THIS_FILE, 468, packet_index>=0 && packet_index<k_network_simulation_maximum_packets);
			if (TEST_BIT(m_packet_storage[packet_index].packet_flags, _network_simulated_packet_delivered_bit))
			{
				m_payload.remove_block(m_packet_storage[packet_index].payload_length, NULL);
				m_packets.remove_element();
			}
			else
			{
				break;
			}
		}
	}

	return packet_dequeued;
}

bool c_network_simulation_queue::initialize_queue()
{
	bool success = true;

	m_packet_storage = (s_network_simulated_packet *)debug_malloc(
		k_network_simulation_maximum_packets * sizeof(s_network_simulated_packet),
		0,
		THIS_FILE,
		25,
		NULL,
		NULL,
		NULL);
	success = success && m_packet_storage != NULL;

	m_payload_storage = (byte *)debug_malloc(
		static_cast<size_t>(k_network_simulation_payload_buffer_size),
		0,
		THIS_FILE,
		28,
		NULL,
		NULL,
		NULL);
	success = success && m_payload_storage != NULL;

	if (success)
	{
		m_payload.set_enforcement(true);
		m_payload.attach(k_network_simulation_payload_buffer_size, m_payload_storage);
	}

	return success;
}

void c_network_simulation_queue::reset_simulation_state(
	s_network_simulation_parameters const *parameters,
	c_network_simulation_state *state,
	unsigned long current_timestamp)
{
	memset(state, 0, sizeof(c_network_simulation_state));
	state->m_latency_variation_period_timestamp = current_timestamp;
	state->m_latency_spike_end_timestamp = current_timestamp;
	state->m_loss_spike_end_timestamp = current_timestamp;
	state->m_last_spike_check_timestamp = current_timestamp;
	state->m_total_latency_min_msec = 9999;
	state->m_bandwidth_incoming_stats.initialize(5000);
	state->m_bandwidth_outgoing_stats.initialize(5000);
	state->m_last_bandwidth_incoming_timestamp = current_timestamp;
	state->m_last_bandwidth_outgoing_timestamp = current_timestamp;
}
