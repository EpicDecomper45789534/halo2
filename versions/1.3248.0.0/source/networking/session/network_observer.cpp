#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h"
#include "math/real_math.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_queue.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_connect.h"
#include "networking/network_configuration.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_statistics.h"
#include "networking/network_time.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

#include <float.h>

/* ---------- constants */

static real const k_network_observer_unlimited_packet_rate = -1.0f;

enum
{
	k_network_channel_minimum_payload_bytes = 48
};

enum e_stream_growth_result
{
	_stream_growth_result_success = 0,
	_stream_growth_result_failed,
	_stream_growth_result_congested,
	k_stream_growth_result_count
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_observer.cpp"

/* ---------- globals */

char const *g_owner_type_strings[k_network_observer_owner_count] =
{
	"squad one",
	"squad two",
	"simulation",
};

char const *g_observer_state_strings[k_observer_state_count] =
{
	"none",
	"dead",
	"idle",
	"securing",
	"waiting",
	"ready",
	"connecting",
	"connected",
	"reconnecting",
	"disconnected",
};

char const *g_observer_brief_state_strings[k_observer_state_count] =
{
	"none",
	"dead",
	"idle",
	"secr",
	"wait",
	"-rdy",
	"c/ng",
	"c/ed",
	"reco",
	"disc",
};

char const *g_expansion_state_strings[k_observer_stream_expansion_state_count] =
{
	"cautious",
	"open",
	"growing",
	"accepted",
};

char const *g_observer_brief_expansion_state_strings[k_observer_stream_expansion_state_count + 1] =
{
	"caut",
	"open",
	"grow",
	"acce",
	NULL,
};

/* ---------- code */

void c_network_observer::register_owner(
	e_network_observer_owner owner_type,
	c_network_channel_owner *owner)
{
	match_assert(THIS_FILE, 179, owner);
	match_assert(THIS_FILE, 180, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 183, m_owners[owner_type].owner==NULL);

	m_owners[owner_type].owner = owner;
	m_owners[owner_type].secure_key_slot = NONE;
	m_owners[owner_type].address_platform = NONE;
}

void c_network_observer::set_owner_secure_key(
	e_network_observer_owner owner_type,
	long secure_key_slot,
	long address_platform,
	s_transport_secure_identifier const *key_id,
	s_transport_secure_key const *key)
{
	match_assert(THIS_FILE, 200, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 202, m_owners[owner_type].owner!=NULL);

	if (secure_key_slot != NONE)
	{
		match_assert(THIS_FILE, 205, address_platform!=NONE);
		match_assert(THIS_FILE, 206, key_id!=NULL);
		match_assert(THIS_FILE, 207, key!=NULL);

		m_owners[owner_type].secure_key_slot = secure_key_slot;
		m_owners[owner_type].address_platform = address_platform;
		m_owners[owner_type].key_id = *key_id;
		m_owners[owner_type].key = *key;
	}
	else
	{
		match_assert(THIS_FILE, 216, address_platform==NONE);
		match_assert(THIS_FILE, 217, key_id==NULL);
		match_assert(THIS_FILE, 218, key==NULL);

		m_owners[owner_type].secure_key_slot = NONE;
	}
}

long c_network_observer::observer_channel_get_network_channel(
	e_network_observer_owner owner_type,
	long observer_index) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	return observer->network_channel_index;
}

void c_network_observer::observer_channel_set_remote_host_name(
	e_network_observer_owner owner_type,
	long observer_index,
	char const *remote_host_name)
{
	s_channel_observer *observer = get_observer(owner_type, observer_index);
	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		channel->set_remote_host_name(remote_host_name);
	}
}

bool c_network_observer::observer_channel_currently_alive(
	e_network_observer_owner owner_type,
	long observer_index) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	bool channel_alive = false;

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (channel->connected())
		{
			long time_since_sequenced_activity = network_time_since(channel->last_activity_time(_network_channel_activity_send_sequenced, NULL));
			long time_since_acknowledgement = network_time_since(channel->last_activity_time(_network_channel_activity_receive_acknowledgement, NULL));
			if (time_since_sequenced_activity < m_configuration->connection_alive_send_timeout &&
				time_since_acknowledgement >= m_configuration->connection_alive_receive_timeout)
			{
				channel_alive = false;
			}
			else
			{
				channel_alive = true;
			}
		}
	}

	return channel_alive;
}

bool c_network_observer::observer_channel_get_last_receive_activity(
	e_network_observer_owner owner_type,
	long observer_index,
	unsigned long *last_receive_activity) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	bool found_activity = false;

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (!channel->closed())
		{
			if (last_receive_activity != NULL)
			{
				*last_receive_activity = channel->last_activity_time(_network_channel_activity_receive, NULL);
			}
			found_activity = true;
		}
	}

	return found_activity;
}

void c_network_observer::observer_channel_initiate_connection(
	e_network_observer_owner owner_type,
	long observer_index)
{
	s_channel_observer *observer = get_observer(owner_type, observer_index);

	if (observer->network_channel_index != NONE)
	{
		if (observer->state == _observer_state_dead)
		{
			change_observer_state(observer_index, _observer_state_idle);
			observer->connection_attempts = 0;
		}

		SET_BIT(observer->flags, _observer_initiate_connection_bit, true);
		update_observer_secure_state(observer_index);
		update_observer_connection_state(observer_index);
		update_observer_connection_initiation(observer_index);
	}
}

void c_network_observer::update_observer_secure_state(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none)
	{
		switch (observer->state)
		{
		case _observer_state_dead:
		case _observer_state_idle:
			match_assert(THIS_FILE, 1858, !transport_address_valid(&observer->secure_connection_address));
			break;
		case _observer_state_securing:
			{
				long secure_status = get_secure_connection_status(observer_index);
				if (secure_status == _transport_secure_connection_established)
				{
					change_observer_state(observer_index, _observer_state_waiting);
				}
				else if (secure_status == _transport_secure_connection_connecting)
				{
				}
				else
				{
					discard_secure_connection(observer_index, true, _network_channel_reason_none);
					change_observer_state(observer_index, _observer_state_idle);
					observer->connection_attempts += 1;
				}
			}
			break;
		default:
			if (get_secure_connection_status(observer_index) == _transport_secure_connection_established)
			{
			}
			else
			{
				if (transport_address_valid(&observer->secure_connection_address))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"observer: secure connection '%s' lost to key slot #%d [%s]",
						transport_address_get_string(&observer->secure_connection_address),
						observer->secure_connection_key_slot,
						transport_secure_identifier_get_string(&observer->secure_connection_identifier)));
				}
				discard_secure_connection(observer_index, true, _network_channel_reason_observer_security_lost);
				change_observer_state(observer_index, _observer_state_idle);
				observer->connection_attempts = 0;
			}
			break;
		}
	}
}

void c_network_observer::update_observer_connection_state(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none)
	{
		c_network_channel *channel = NULL;
		if (observer->network_channel_index != NONE)
		{
			channel = network_channel_get(observer->network_channel_index);

			switch (observer->state)
			{
			case _observer_state_dead:
			case _observer_state_idle:
			case _observer_state_securing:
			case _observer_state_waiting:
			case _observer_state_connect_ready:
			case _observer_state_disconnected:
				match_assert(THIS_FILE, 1943, channel->closed());
				break;
			case _observer_state_connecting:
			case _observer_state_reconnecting:
				if (channel->connected())
				{
					change_observer_state(observer_index, _observer_state_connected);
				}
				else if (channel->closed())
				{
					bool fatal_failure = false;
					switch (channel->closure_reason())
					{
					case _network_channel_reason_link_destroyed:
					case _network_channel_reason_link_refused_listening:
					case _network_channel_reason_connect_refuse:
						fatal_failure = true;
						break;
					case _network_channel_reason_destination_unreachable:
						discard_secure_connection(observer_index, true, _network_channel_reason_none);
						change_observer_state(observer_index, _observer_state_idle);
						observer->connection_attempts = 0;
						break;
					}

					if (fatal_failure)
					{
						discard_secure_connection(observer_index, true, _network_channel_reason_observer_fatal_refusal);
						change_observer_state(observer_index, _observer_state_dead);
					}
					else if (observer->state == _observer_state_connecting)
					{
						change_observer_state(observer_index, _observer_state_connect_ready);
						observer->connection_attempts += 1;
					}
					else
					{
						change_observer_state(observer_index, _observer_state_disconnected);
						observer->connection_attempts += 1;
					}
				}
				break;
			case _observer_state_connected:
				if (!channel->connected())
				{
					if (!channel->closed())
					{
						change_observer_state(observer_index, _observer_state_reconnecting);
					}
					else
					{
						change_observer_state(observer_index, _observer_state_disconnected);
						observer->connection_attempts = 0;
					}
				}
				break;
			default:
				match_unreachable(THIS_FILE, 2015);
			}
		}
		else
		{
			discard_secure_connection(observer_index, true, _network_channel_reason_none);
			change_observer_state(observer_index, _observer_state_dead);
		}

		match_assert(THIS_FILE, 2026, (observer->state==_observer_state_connected)==(channel && channel->connected()));

		if (TEST_BIT(observer->flags, _observer_owners_connected_bit))
		{
			match_assert(THIS_FILE, 2034, observer->owner_connection_identifier!=NONE);
			if (channel == NULL || !channel->connected() || channel->get_identifier() != observer->owner_connection_identifier)
			{
				for (long owner_index = 0; owner_index < k_network_observer_owner_count; owner_index++)
				{
					if (TEST_BIT(observer->owner_flags, owner_index))
					{
						c_network_channel_owner *owner = m_owners[owner_index].owner;
						match_assert(THIS_FILE, 2048, owner!=NULL);
						owner->notify_channel_connection(observer_index, observer->owner_connection_identifier, false);
					}
				}

				SET_BIT(observer->flags, _observer_owners_connected_bit, false);
				observer->owner_connection_identifier = NONE;
			}
		}

		if (!TEST_BIT(observer->flags, _observer_owners_connected_bit) && observer->state == _observer_state_connected)
		{
			match_assert(THIS_FILE, 2064, channel);
			match_assert(THIS_FILE, 2065, channel->connected());

			observer->last_inactive_timestamp = network_time_get();
			observer->received_bytes_statistics.reset();
			observer->packet_round_trip_statistics.reset();
			observer->transmitted_bytes_statistics.reset();
			observer->acknowledged_bytes_statistics.reset();
			observer->packet_loss_statistics.reset();
			observer->packet_warning_statistics.reset();
			observer->target_bandwidth_bps = NONE;
			observer->target_packet_rate = k_network_observer_unlimited_packet_rate;
			observer->target_packet_window_bytes = NONE;
			observer->last_packet_slot_timestamp = network_time_get() - 1000;
			observer->last_packet_slot_absolute_time = network_absolute_time_get() - network_absolute_time_get_rate();

			SET_BIT(observer->flags, _observer_ever_connected_bit, true);
			SET_BIT(observer->flags, _observer_owners_connected_bit, true);
			observer->owner_connection_identifier = channel->get_identifier();

			for (long owner_type = 0; owner_type < k_network_observer_owner_count; owner_type++)
			{
				if (TEST_BIT(observer->owner_flags, owner_type))
				{
					c_network_channel_owner *owner = m_owners[owner_type].owner;
					match_assert(THIS_FILE, 2103, owner!=NULL);
					owner->notify_channel_connection(observer_index, observer->owner_connection_identifier, true);
				}
			}
		}

		match_assert(THIS_FILE, 2111, TEST_BIT(observer->flags, _observer_owners_connected_bit)==(observer->state==_observer_state_connected));
		match_assert(THIS_FILE, 2112, TEST_BIT(observer->flags, _observer_owners_connected_bit)==(observer->owner_connection_identifier!=NONE));
	}
}

void c_network_observer::change_observer_state(
	long observer_index,
	long new_state)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 2125, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 2126, observer->state!=_observer_state_none);
	match_assert(THIS_FILE, 2127, new_state!=_observer_state_none);

	if (observer->state != new_state)
	{
		observer->state = new_state;
		observer->state_entry_timestamp = network_time_get();

		if (observer->state < _observer_state_securing)
		{
			match_assert(THIS_FILE, 2139, !transport_address_valid(&observer->secure_connection_address));
		}

		if (observer->state == _observer_state_dead)
		{
			for (long owner_type = 0; owner_type < k_network_observer_owner_count; owner_type++)
			{
				if (TEST_BIT(observer->owner_flags, owner_type))
				{
					c_network_channel_owner *owner = m_owners[owner_type].owner;
					match_assert(THIS_FILE, 2155, owner!=NULL);
					owner->notify_channel_died(observer_index);
				}
			}
		}
	}
}

bool c_network_observer::update_undesired_connection_timers(
	long observer_index,
	long channel_closure_reason)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	match_assert(THIS_FILE, 2344, observer->state!=_observer_state_none);

	bool channel_is_empty = true;
	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (channel->connected())
		{
			if (channel->get_message_space_available() < channel->get_message_space_maximum_size_bytes())
			{
				channel_is_empty = false;
			}
			else
			{
				channel->close(channel_closure_reason);
			}
		}
	}

	if (observer->undesired_connection_timestamp == 0)
	{
		observer->undesired_connection_timestamp = network_time_get();
	}
	long undesireable_time_msec = network_time_since(observer->undesired_connection_timestamp);
	bool timers_expired = (undesireable_time_msec > g_network_configuration.observer.maximum_undesired_connection_timeout_msec);

	if (channel_is_empty)
	{
		if (observer->undesired_connection_empty_timestamp == 0)
		{
			observer->undesired_connection_empty_timestamp = network_time_get();
		}
		long undesriable_empty_time_msec = network_time_since(observer->undesired_connection_empty_timestamp);
		timers_expired = (timers_expired || undesriable_empty_time_msec > g_network_configuration.observer.minimum_undesired_connection_timeout_msec);
	}
	else
	{
		observer->undesired_connection_empty_timestamp = 0;
	}

	timers_expired = timers_expired || !transport_address_valid(&observer->secure_connection_address);

	return timers_expired;
}

void c_network_observer::clear_undesired_connection_timers(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	match_assert(THIS_FILE, 2430, observer->state!=_observer_state_none);

	observer->undesired_connection_timestamp = 0;
	observer->undesired_connection_empty_timestamp = 0;
}

void c_network_observer::update_observer_connection_initiation(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	if (observer->state != _observer_state_none && observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);

		if (observer->state == _observer_state_dead)
		{
			if (network_time_since(observer->state_entry_timestamp) >= m_configuration->death_recovery_time)
			{
				change_observer_state(observer_index, _observer_state_idle);
				observer->connection_attempts = 0;
				observer->secure_connection_discarded_owner_mask = 0;
				observer->secure_connection_owner = NONE;
				discard_secure_connection(observer_index, false, _network_channel_reason_none);
				update_observer_secure_state(observer_index);
				update_observer_connection_state(observer_index);
				update_observer_connection_initiation(observer_index);
			}
		}

		if (observer->state == _observer_state_waiting && TEST_BIT(observer->flags, _observer_initiate_connection_bit))
		{
			change_observer_state(observer_index, _observer_state_connect_ready);
			observer->connection_attempts = 0;
		}

		if (observer->state == _observer_state_idle ||
			observer->state == _observer_state_connect_ready ||
			observer->state == _observer_state_disconnected)
		{
			bool desire_connection = false;
			bool try_to_connect = false;
			long maximum_attempts;
			long const *attempt_times;

			if (observer->state == _observer_state_idle)
			{
				maximum_attempts = m_configuration->secure_connect_attempts;
				attempt_times = m_configuration->secure_connect_intervals;
			}
			else if (!TEST_BIT(observer->flags, _observer_ever_connected_bit))
			{
				maximum_attempts = m_configuration->connect_attempts;
				attempt_times = m_configuration->connect_intervals;
			}
			else
			{
				maximum_attempts = m_configuration->non_simulation_reconnect_attempts;
				attempt_times = m_configuration->non_simulation_reconnect_intervals;
			}

			if (observer->connection_attempts == 0 && !TEST_BIT(observer->flags, _observer_ever_connected_bit))
			{
				desire_connection = true;
			}
			else
			{
				for (long owner_type = 0; owner_type < k_network_observer_owner_count; owner_type++)
				{
					if (TEST_BIT(observer->owner_flags, owner_type))
					{
						c_network_channel_owner *owner = m_owners[owner_type].owner;
						match_assert(THIS_FILE, 2521, owner!=NULL);
						if (owner->attempt_channel_reconnection(observer_index, TEST_BIT(observer->flags, _observer_ever_connected_bit)))
						{
							desire_connection = true;
						}
					}
				}
			}

			if (!desire_connection)
			{
				if (update_undesired_connection_timers(observer_index, _network_channel_reason_none))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"observer: killing observer '%s' after undesirable times %dmsec/%dmsec",
						get_name(observer_index),
						observer->undesired_connection_empty_timestamp != 0 ? network_time_since(observer->undesired_connection_empty_timestamp) : 0,
						observer->undesired_connection_timestamp != 0 ? network_time_since(observer->undesired_connection_timestamp) : 0));
					discard_secure_connection(observer_index, false, _network_channel_reason_none);
					change_observer_state(observer_index, _observer_state_dead);
				}
			}
			else
			{
				clear_undesired_connection_timers(observer_index);

				if (network_globals.disable_timeout && TEST_BIT(observer->flags, _observer_ever_connected_bit))
				{
					observer->connection_attempts = MIN(observer->connection_attempts, maximum_attempts - 1);
				}

				if (observer->connection_attempts >= 0 && observer->connection_attempts < maximum_attempts)
				{
					long connection_interval = attempt_times[observer->connection_attempts];
					try_to_connect = network_time_since(observer->state_entry_timestamp) >= connection_interval;
				}
				else
				{
					discard_secure_connection(observer_index, false, _network_channel_reason_none);
					change_observer_state(observer_index, _observer_state_dead);
				}
			}

			if (try_to_connect)
			{
				if (observer->state == _observer_state_idle)
				{
					if (acquire_secure_connection(observer_index))
					{
						change_observer_state(observer_index, _observer_state_securing);
					}
					else
					{
						change_observer_state(observer_index, _observer_state_dead);
					}
				}
				else
				{
					channel->open(&observer->secure_connection_address, true);
					if (observer->state == _observer_state_connect_ready)
					{
						change_observer_state(observer_index, _observer_state_connecting);
					}
					else
					{
						change_observer_state(observer_index, _observer_state_reconnecting);
					}
				}
			}
		}
	}
}

bool c_network_observer::observer_channel_secure_connection_established(
	e_network_observer_owner owner_type,
	long observer_index) const
{
	long secure_status = get_secure_connection_status(observer_index);
	return secure_status == _transport_secure_connection_established;
}

bool c_network_observer::acquire_secure_connection(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	bool success = false;

	match_assert(THIS_FILE, 3205, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 3206, observer->state>_observer_state_none && observer->state<k_observer_state_count);

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		match_assert(THIS_FILE, 3216, channel->closed());
	}

	switch (get_secure_connection_status(observer_index))
	{
	case _transport_secure_connection_connecting:
	case _transport_secure_connection_established:
		success = true;
		break;
	default:
		discard_secure_connection(observer_index, false, _network_channel_reason_none);
		break;
	}

	if (!success)
	{
		for (long current_owner_index = 0; current_owner_index < k_network_observer_owner_count; current_owner_index++)
		{
			if (TEST_BIT(observer->owner_flags, current_owner_index) &&
				!TEST_BIT(observer->secure_connection_discarded_owner_mask, current_owner_index))
			{
				if (build_secure_connection(
					(e_network_observer_owner)current_owner_index,
					&observer->remote_secure_address,
					&observer->secure_connection_key_slot,
					&observer->secure_connection_identifier,
					&observer->secure_connection_key,
					&observer->secure_connection_address))
				{
					observer->secure_connection_owner = current_owner_index;
					success = true;
					break;
				}
			}
		}
	}

	return success;
}

bool c_network_observer::build_secure_connection(
	e_network_observer_owner owner_type,
	s_transport_secure_address const *remote_secure_address,
	long *secure_connection_key_slot,
	s_transport_secure_identifier *secure_connection_identifier,
	s_transport_secure_key *secure_connection_key,
	transport_address *secure_connection_address) const
{
	bool use_new_security_key = false;

	match_assert(THIS_FILE, 3278, owner_type>=0 && owner_type<k_network_observer_owner_count);
	match_assert(THIS_FILE, 3279, secure_connection_key_slot);
	match_assert(THIS_FILE, 3280, secure_connection_identifier);
	match_assert(THIS_FILE, 3281, secure_connection_key);
	match_assert(THIS_FILE, 3282, secure_connection_address);

	if (m_owners[owner_type].owner != NULL && m_owners[owner_type].secure_key_slot != NONE)
	{
		transport_address remote_usable_address;
		if (transport_secure_address_decode(
			m_owners[owner_type].secure_key_slot,
			m_owners[owner_type].address_platform,
			remote_secure_address,
			k_network_port_channel,
			&remote_usable_address))
		{
			match_assert(THIS_FILE, 3298, transport_address_valid(&remote_usable_address));

			if (transport_secure_connection_initiate(&remote_usable_address))
			{
				*secure_connection_address = remote_usable_address;
				*secure_connection_key_slot = m_owners[owner_type].secure_key_slot;
				*secure_connection_identifier = m_owners[owner_type].key_id;
				*secure_connection_key = m_owners[owner_type].key;
				use_new_security_key = true;
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"observer: unable to initiate secure connection to [%s] over [%s] for owner %d with slot %d platform %d",
					transport_secure_address_get_string(remote_secure_address),
					transport_address_get_string(&remote_usable_address),
					owner_type,
					m_owners[owner_type].secure_key_slot,
					m_owners[owner_type].address_platform));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"observer: unable to decode address [%s] for owner %d with slot %d platform %d",
				transport_secure_address_get_string(remote_secure_address),
				owner_type,
				m_owners[owner_type].secure_key_slot,
				m_owners[owner_type].address_platform));
		}
	}

	if (use_new_security_key)
	{
		match_assert(THIS_FILE, 3325, transport_address_valid(secure_connection_address));
	}
	else
	{
		csmemset(secure_connection_address, 0, sizeof(transport_address));
	}

	return use_new_security_key;
}

void c_network_observer::discard_secure_connection(
	long observer_index,
	bool connection_failed,
	long channel_closure_reason)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 3343, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 3344, observer->state>_observer_state_none && observer->state<k_observer_state_count);

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (!channel->closed())
		{
			match_assert(THIS_FILE, 3355, channel_closure_reason!=_network_channel_reason_none);
			channel->close(channel_closure_reason);
		}
	}

	if (transport_address_valid(&observer->secure_connection_address))
	{
		m_message_gateway->send_pending_messages_to_address(&observer->secure_connection_address);

		if (connection_failed &&
			observer->secure_connection_owner >= 0 &&
			observer->secure_connection_owner < k_network_observer_owner_count)
		{
			SET_BIT(observer->secure_connection_discarded_owner_mask, observer->secure_connection_owner, true);
		}

		transport_secure_connection_terminate(&observer->secure_connection_address);
		csmemset(&observer->secure_connection_address, 0, sizeof(observer->secure_connection_address));
	}
}

long c_network_observer::get_secure_connection_status(
	long observer_index) const
{
	s_channel_observer const *observer = &m_channel_observers[observer_index];
	long secure_connection_status = _transport_secure_connection_none;

	match_assert(THIS_FILE, 3389, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 3390, observer->state!=_observer_state_none);

	if (transport_address_valid(&observer->secure_connection_address))
	{
		secure_connection_status = transport_secure_connection_status(&observer->secure_connection_address);
	}

	return secure_connection_status;
}

char const *c_network_observer::get_expansion_state_string(
	long expansion_state)
{
	char const *state_string = "<unknown>";
	if (expansion_state >= 0 && expansion_state < k_observer_stream_expansion_state_count)
	{
		state_string = g_expansion_state_strings[expansion_state];
	}
	return state_string;
}

bool c_network_observer::get_observer_status(
	long observer_index,
	char const **channel_name,
	char const **state_string,
	char const **brief_state_string,
	real *target_packet_rate,
	long *target_bandwidth_bps,
	long *target_packet_window_bytes,
	real *packets_received_per_second,
	real *incoming_bandwidth_bps,
	real *packets_transmitted_per_second,
	real *outgoing_bandwidth_bps,
	long *outgoing_window_size_packets,
	long *outgoing_window_size_bytes,
	long *flood_window_size,
	real *flood_window_aperture_seconds,
	real *flood_window_loss_percentage,
	real *flood_window_latency_average_msec,
	real *flood_window_warning_fraction,
	char const **expansion_state_string,
	long *known_good_rtt,
	long *known_good_rtt_blocking_events,
	long *current_rtt,
	long *current_transmission_bps,
	long *current_throughput_bps,
	bool *throttled,
	long *throttle_restore_bps,
	long *throttle_restore_window_size,
	real *throttle_restore_packet_rate,
	long *throttle_cookie_count,
	bool *growing,
	bool *growth_baseline_valid,
	long *growth_baseline_bps,
	long *growth_baseline_window_size,
	real *growth_baseline_packet_rate,
	long *growth_baseline_rtt,
	long *growth_baseline_throughput_bps)
{
	bool observer_valid = false;

	match_assert(THIS_FILE, 3858, channel_name);
	match_assert(THIS_FILE, 3859, state_string);
	match_assert(THIS_FILE, 3860, brief_state_string);
	match_assert(THIS_FILE, 3861, target_packet_rate);
	match_assert(THIS_FILE, 3862, target_bandwidth_bps);
	match_assert(THIS_FILE, 3863, target_packet_window_bytes);
	match_assert(THIS_FILE, 3864, packets_received_per_second);
	match_assert(THIS_FILE, 3865, incoming_bandwidth_bps);
	match_assert(THIS_FILE, 3866, packets_transmitted_per_second);
	match_assert(THIS_FILE, 3867, outgoing_bandwidth_bps);
	match_assert(THIS_FILE, 3868, outgoing_window_size_packets);
	match_assert(THIS_FILE, 3869, outgoing_window_size_bytes);
	match_assert(THIS_FILE, 3870, flood_window_size);
	match_assert(THIS_FILE, 3871, flood_window_aperture_seconds);
	match_assert(THIS_FILE, 3872, flood_window_loss_percentage);
	match_assert(THIS_FILE, 3873, flood_window_latency_average_msec);
	match_assert(THIS_FILE, 3874, flood_window_warning_fraction);
	match_assert(THIS_FILE, 3875, expansion_state_string);
	match_assert(THIS_FILE, 3876, known_good_rtt);
	match_assert(THIS_FILE, 3877, known_good_rtt_blocking_events);
	match_assert(THIS_FILE, 3878, current_rtt);
	match_assert(THIS_FILE, 3879, current_transmission_bps);
	match_assert(THIS_FILE, 3880, current_throughput_bps);
	match_assert(THIS_FILE, 3881, throttled);
	match_assert(THIS_FILE, 3882, throttle_restore_bps);
	match_assert(THIS_FILE, 3883, throttle_restore_window_size);
	match_assert(THIS_FILE, 3884, throttle_restore_packet_rate);
	match_assert(THIS_FILE, 3885, throttle_cookie_count);
	match_assert(THIS_FILE, 3886, growing);
	match_assert(THIS_FILE, 3887, growth_baseline_valid);
	match_assert(THIS_FILE, 3888, growth_baseline_bps);
	match_assert(THIS_FILE, 3889, growth_baseline_window_size);
	match_assert(THIS_FILE, 3890, growth_baseline_packet_rate);
	match_assert(THIS_FILE, 3891, growth_baseline_rtt);
	match_assert(THIS_FILE, 3892, growth_baseline_throughput_bps);

	if (observer_index >= 0 && observer_index < k_network_maximum_observers)
	{
		s_channel_observer *observer = &m_channel_observers[observer_index];
		if (observer->state != _observer_state_none)
		{
			c_network_channel *channel = network_channel_get(observer->network_channel_index);
			match_assert(THIS_FILE, 3902, observer->state>=0 && observer->state<k_observer_state_count);

			*channel_name = channel->get_name();
			*state_string = g_observer_state_strings[observer->state];
			*brief_state_string = g_observer_brief_state_strings[observer->state];

			if (observer->stream.active)
			{
				*target_packet_rate = observer->stream.current_packet_rate;
				*target_bandwidth_bps = observer->stream.current_bandwidth_bps;
				*target_packet_window_bytes = observer->stream.current_window_size_bytes;
			}
			else
			{
				*target_packet_rate = observer->target_packet_rate;
				*target_bandwidth_bps = observer->target_bandwidth_bps;
				*target_packet_window_bytes = observer->target_packet_window_bytes;
			}

			*packets_transmitted_per_second = observer->transmitted_bytes_statistics.average_events_per_second();
			*outgoing_bandwidth_bps = observer->transmitted_bytes_statistics.average_values_per_second() * 8.0f;
			*outgoing_window_size_packets = channel->get_connection_window_size_packets();
			*outgoing_window_size_bytes = channel->get_connection_window_size_bytes();

			*packets_received_per_second = observer->received_bytes_statistics.average_events_per_second();
			*incoming_bandwidth_bps = observer->received_bytes_statistics.average_values_per_second() * 8.0f;

			*flood_window_size = observer->packet_loss_statistics.window_size();
			*flood_window_aperture_seconds = (real)observer->packet_loss_statistics.window_aperture_msec() / 1000.0f;
			*flood_window_loss_percentage = observer->packet_loss_statistics.average_values_in_window() * 100.0f;
			*flood_window_latency_average_msec = observer->packet_round_trip_statistics.average_values_in_window();
			*flood_window_warning_fraction = observer->packet_warning_statistics.average_values_in_window();

			*expansion_state_string = "";
			*known_good_rtt = 0;
			*known_good_rtt_blocking_events = 0;
			*current_rtt = 0;
			*current_throughput_bps = 0;
			*current_transmission_bps = 0;
			*throttled = false;
			*throttle_restore_bps = 0;
			*throttle_cookie_count = 0;
			*growing = false;
			*growth_baseline_valid = false;
			*growth_baseline_bps = 0;
			*growth_baseline_rtt = 0;
			*growth_baseline_throughput_bps = 0;

			if (observer->stream.active)
			{
				match_assert(THIS_FILE, 3951, observer->stream.expansion_state>=0 && observer->stream.expansion_state<k_observer_stream_expansion_state_count);

				*expansion_state_string = g_observer_brief_expansion_state_strings[observer->stream.expansion_state];
				*known_good_rtt = observer->stream.known_good_rtt;
				*known_good_rtt_blocking_events = observer->stream.known_good_rtt_blocking_events;
				*current_rtt = observer->stream.current_rtt;
				*current_transmission_bps = stream_get_current_transmission_bps(observer_index);
				*current_throughput_bps = stream_get_current_throughput_bps(observer_index);

				if (observer->stream.throttled)
				{
					*throttled = true;
					*throttle_restore_bps = observer->stream.throttle_restore_bps;
					*throttle_restore_window_size = observer->stream.throttle_restore_window_size;
					*throttle_restore_packet_rate = observer->stream.throttle_restore_packet_rate;
				}
				*throttle_cookie_count = observer->stream.throttle_cookie_count;

				if (observer->stream.expansion_state == _observer_stream_expansion_state_growing ||
					observer->stream.expansion_state == _observer_stream_expansion_state_accepted)
				{
					*growing = true;
				}

				if (observer->stream.growth_baseline_valid)
				{
					*growth_baseline_valid = true;
					*growth_baseline_bps = observer->stream.growth_baseline_bps;
					*growth_baseline_window_size = observer->stream.growth_baseline_window_size;
					*growth_baseline_packet_rate = observer->stream.growth_baseline_packet_rate;
					*growth_baseline_rtt = observer->stream.growth_baseline_rtt;
					*growth_baseline_throughput_bps = observer->stream.growth_baseline_throughput_bps;
				}
			}

			observer_valid = true;
		}
	}

	return observer_valid;
}

bool c_network_observer::format_observer_status(
	long observer_index,
	char *buffer,
	long buffer_size)
{
	bool observer_status_formatted = false;
	csstrnzcpy(buffer, "", buffer_size);

	char const *channel_name;
	char const *state_string;
	char const *brief_state_string;
	real target_packet_rate;
	long target_bandwidth_bps;
	long target_packet_window_bytes;
	real packets_received_per_second;
	real incoming_bandwidth_bps;
	real packets_transmitted_per_second;
	real outgoing_bandwidth_bps;
	long outgoing_window_size_packets;
	long outgoing_window_size_bytes;
	long packet_window_size;
	real packet_window_aperture_seconds;
	real packet_window_loss_percentage;
	real packet_window_latency_average_msec;
	real packet_window_warning_fraction;
	char const *expansion_state_string;
	long known_good_rtt_msec;
	long known_good_rtt_blocking_events;
	long current_rtt_msec;
	long current_transmission_bps;
	long current_throughput_bps;
	bool throttled;
	long throttle_restore_bps;
	long throttle_restore_window_size;
	real throttle_restore_packet_rate;
	long throttle_cookie_count;
	bool growing;
	bool growth_baseline_valid;
	long growth_baseline_bps;
	long growth_baseline_window_size;
	real growth_baseline_packet_rate;
	long growth_baseline_rtt;
	long growth_baseline_throughput_bps;

	if (get_observer_status(
		observer_index,
		&channel_name,
		&state_string,
		&brief_state_string,
		&target_packet_rate,
		&target_bandwidth_bps,
		&target_packet_window_bytes,
		&packets_received_per_second,
		&incoming_bandwidth_bps,
		&packets_transmitted_per_second,
		&outgoing_bandwidth_bps,
		&outgoing_window_size_packets,
		&outgoing_window_size_bytes,
		&packet_window_size,
		&packet_window_aperture_seconds,
		&packet_window_loss_percentage,
		&packet_window_latency_average_msec,
		&packet_window_warning_fraction,
		&expansion_state_string,
		&known_good_rtt_msec,
		&known_good_rtt_blocking_events,
		&current_rtt_msec,
		&current_transmission_bps,
		&current_throughput_bps,
		&throttled,
		&throttle_restore_bps,
		&throttle_restore_window_size,
		&throttle_restore_packet_rate,
		&throttle_cookie_count,
		&growing,
		&growth_baseline_valid,
		&growth_baseline_bps,
		&growth_baseline_window_size,
		&growth_baseline_packet_rate,
		&growth_baseline_rtt,
		&growth_baseline_throughput_bps))
	{
		csnzappendf(
			buffer,
			buffer_size,
			"%s %s: %.0fms/%.1f%% rx%.1f/%.1fkb tx%.1f/%.1fkb/%d",
			brief_state_string,
			channel_name,
			packet_window_latency_average_msec,
			packet_window_loss_percentage,
			packets_received_per_second,
			incoming_bandwidth_bps / 1024.0f,
			packets_transmitted_per_second,
			outgoing_bandwidth_bps / 1024.0f,
			outgoing_window_size_bytes);

		if (target_packet_rate >= 0.0f || target_bandwidth_bps != NONE || target_packet_window_bytes != NONE)
		{
			csnzappendf(
				buffer,
				buffer_size,
				" d%.1f/%.0fkb/%d",
				target_packet_rate,
				(real)target_bandwidth_bps / 1024.0f,
				target_packet_window_bytes);
		}

		if (expansion_state_string != NULL && expansion_state_string[0] != '\0')
		{
			csnzappendf(
				buffer,
				buffer_size,
				" %s/rtt%d[%d/%d]/tp%.1f/c%d",
				expansion_state_string,
				current_rtt_msec,
				known_good_rtt_msec,
				known_good_rtt_blocking_events,
				(real)current_throughput_bps / 1024.0f,
				throttle_cookie_count);

			if (throttled)
			{
				csnzappendf(
					buffer,
					buffer_size,
					" thr%.1f/%.1fkb/%dw",
					throttle_restore_packet_rate,
					(real)throttle_restore_bps / 1024.0f,
					throttle_restore_window_size);
			}

			if (growing || growth_baseline_valid)
			{
				csnzappendf(
					buffer,
					buffer_size,
					" %c-%.1f/%.1fkb/%dw/rtt%3d/tp%4.1f",
					growing ? 'G' : 'B',
					growth_baseline_packet_rate,
					(real)growth_baseline_bps / 1024.0f,
					growth_baseline_window_size,
					growth_baseline_rtt,
					(real)growth_baseline_throughput_bps / 1024.0f);
			}
		}

		observer_status_formatted = true;
	}

	return observer_status_formatted;
}

char const *c_network_observer::get_name(
	long observer_index) const
{
	s_channel_observer const *observer = &m_channel_observers[observer_index];

	match_assert(THIS_FILE, 4084, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4085, observer->state!=_observer_state_none);

	c_network_channel *channel = network_channel_get(observer->network_channel_index);
	return channel->get_name();
}

long c_network_observer::stream_get_current_throughput_bps(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	long period_throughput_bps = 0;

	match_assert(THIS_FILE, 4767, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4768, observer->stream.active);

	long period_msec = network_time_since(m_stream_period_start_timestamp);
	if (period_msec > 0)
	{
		period_throughput_bps = (observer->stream.period_throughput_bytes * 8 * 1000) / period_msec;
	}

	return period_throughput_bps;
}

long c_network_observer::stream_get_current_transmission_bps(
	long observer_index)
{
	s_channel_observer *observer = &m_channel_observers[observer_index];
	long period_transmission_bps = 0;

	match_assert(THIS_FILE, 4787, observer_index>=0 && observer_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4788, observer->stream.active);

	long period_msec = network_time_since(m_stream_period_start_timestamp);
	if (period_msec > 0)
	{
		period_transmission_bps = (observer->stream.period_transmission_bytes * 8 * 1000) / period_msec;
	}

	return period_transmission_bps;
}

#ifndef TAG_BUILD
/* Nobody calls these in the game; the names are ours. */
#endif

long c_network_observer::observer_channel_request(
	e_network_observer_owner owner_type,
	s_transport_secure_address const *remote_secure_address)
{
	match_assert(THIS_FILE, 392, owner_type>=0 && owner_type<k_network_observer_owner_count);
	return allocate_observer(owner_type, remote_secure_address);
}

bool c_network_observer::owns_network_channel(
	long channel_index) const
{
	long observer_index = find_observer_by_channel(channel_index);
	return observer_index != NONE;
}

void c_network_observer::observer_channel_reset(
	e_network_observer_owner owner_type,
	long observer_index)
{
	s_channel_observer *observer = get_observer(owner_type, observer_index);

	if (observer->network_channel_index != NONE)
	{
		c_network_channel *channel = network_channel_get(observer->network_channel_index);
		if (!channel->closed())
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:connect: closing channel '%s' due to observer reset",
				channel->get_name()));
			channel->close(_network_channel_reason_observer_reset);
		}
	}
}

void c_network_observer::output_channel_state(
	long channel_index)
{
	long observer_index = find_observer_by_channel(channel_index);
	if (observer_index != NONE)
	{
		char status_string[1024];
		if (format_observer_status(observer_index, status_string, sizeof(status_string)))
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:observer:status: observer #%d %s",
				observer_index,
				status_string));
		}
	}
}

long c_network_observer::packet_window_get_ideal_size(
	long rtt_msec,
	long bandwidth_bps,
	real packet_rate,
	long *out_packet_count,
	long *out_packet_size) const
{
	match_assert(THIS_FILE, 3178, bandwidth_bps>0);
	match_assert(THIS_FILE, 3179, packet_rate>0.0f);

	long packet_count = real_to_long_chop((real)rtt_msec * packet_rate / 1000.0f) + 1;
	long packet_size = (bandwidth_bps * rtt_msec) / (packet_count * 8000);
	long window_size = MAX((packet_count + 1) * packet_size, m_configuration->packet_window_minimum_bytes);

	if (out_packet_count != NULL)
	{
		*out_packet_count = packet_count;
	}

	if (out_packet_size != NULL)
	{
		*out_packet_size = packet_size;
	}

	return window_size;
}

bool stream_expansion_compare_candidates(
	long candidate1_index,
	long candidate2_index,
	void const *context)
{
	real const *candidate_desires = (real const *)context;

	match_assert(THIS_FILE, 4098, candidate_desires);
	match_assert(THIS_FILE, 4099, candidate1_index>=0 && candidate1_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4100, candidate2_index>=0 && candidate2_index<k_network_maximum_observers);
	match_assert(THIS_FILE, 4101, candidate1_index!=candidate2_index);

	return candidate_desires[candidate1_index] < candidate_desires[candidate2_index];
}

void c_network_observer::observer_channel_get_secure_address(
	e_network_observer_owner owner_type,
	long observer_index,
	s_transport_secure_address *secure_address) const
{
	s_channel_observer const *observer = get_observer(owner_type, observer_index);
	match_assert(THIS_FILE, 405, secure_address);
	*secure_address = observer->remote_secure_address;
}
