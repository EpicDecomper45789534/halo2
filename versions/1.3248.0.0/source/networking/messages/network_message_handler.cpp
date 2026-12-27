#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/player_control.h"
#include "networking/delivery/network_channel.h"
#include "networking/delivery/network_link.h"
#include "networking/logic/network_broadcast_search.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_message_handler.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_connect.h"
#include "networking/messages/network_messages_session_protocol.h"
#include "networking/messages/network_messages_simulation_synchronous.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_security.h"
#include "simulation/simulation.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\messages\\network_message_handler.cpp"

/* ---------- public code */

bool c_network_message_handler::initialize_handler(
	c_network_link *link,
	c_network_message_type_collection const *message_types,
	c_network_message_gateway *message_gateway)
{
	match_assert(THIS_FILE, 50, !m_initialized);
	match_assert(THIS_FILE, 51, link);
	match_assert(THIS_FILE, 52, message_types);
	match_assert(THIS_FILE, 53, message_gateway);

	m_link = link;
	m_message_types = message_types;
	m_message_gateway = message_gateway;
	m_message_gateway->attach_handler(this);
	m_observer = NULL;
	m_session_manager = NULL;
	m_initialized = true;

	return m_initialized;
}

void c_network_message_handler::register_session_manager(
	c_network_session_manager *session_manager)
{
	match_assert(THIS_FILE, 77, m_initialized);
	match_assert(THIS_FILE, 79, session_manager);
	match_assert(THIS_FILE, 80, m_session_manager==NULL);

	m_session_manager = session_manager;
}

void c_network_message_handler::register_observer(
	c_network_observer *observer)
{
	match_assert(THIS_FILE, 90, m_initialized);
	match_assert(THIS_FILE, 91, observer);
	match_assert(THIS_FILE, 94, m_observer==NULL);

	m_observer = observer;
}

void c_network_message_handler::destroy_handler()
{
	if (m_initialized)
	{
		if (m_message_gateway != NULL)
		{
			m_message_gateway->attach_handler(NULL);
			m_message_gateway = NULL;
		}
		m_session_manager = NULL;
		m_message_types = NULL;
		m_link = NULL;
		m_initialized = false;
	}
}

void c_network_message_handler::handle_ping(
	transport_address const *incoming_address,
	s_network_message_ping const *message)
{
	NETWORK_EVENT(_network_event_level_message, (
		"test:ping: ping #%d received from '%s' at local %dms",
		message->unique_identifier,
		transport_address_get_string(incoming_address),
		network_time_get_exact()));

	s_network_message_pong reply;
	reply.unique_identifier = message->unique_identifier;
	reply.origin_timestamp = message->origin_timestamp;
	reply.qos_response = _network_qos_response_accept;
	m_message_gateway->send_message_directed(
		incoming_address,
		_network_message_pong,
		sizeof(s_network_message_pong),
		&reply);
}

void c_network_message_handler::handle_pong(
	transport_address const *incoming_address,
	s_network_message_pong const *message)
{
	NETWORK_EVENT(_network_event_level_message, (
		"test:ping: ping #%d returned from '%s' at local %dms (latency %dms)",
		message->unique_identifier,
		transport_address_get_string(incoming_address),
		network_time_get_exact(),
		network_time_since(message->origin_timestamp)));
}

void c_network_message_handler::handle_join_refuse(
	transport_address const *incoming_address,
	s_network_message_join_refuse const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->waiting_for_host_connection(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:messages:join-refuse: host-connection received join refusal (%s) type %d/%s from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			message->join_refuse_reason,
			network_message_join_refuse_get_reason_string(message->join_refuse_reason),
			transport_address_get_string(incoming_address)));
		session->host_connection_refused(incoming_address);
	}
	else if (session != NULL && session->join_abort_in_progress(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:messages:join-refuse: join-abort received join refusal (%s) type %d/%s from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			message->join_refuse_reason,
			network_message_join_refuse_get_reason_string(message->join_refuse_reason),
			transport_address_get_string(incoming_address)));
		session->join_abort_successful(incoming_address);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:join-refuse: can't handle join refusal (%s) type %d/%s from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			message->join_refuse_reason,
			network_message_join_refuse_get_reason_string(message->join_refuse_reason),
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_leave_session(
	transport_address const *incoming_address,
	s_network_message_leave_session const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->is_host())
		{
			if (session->handle_leave_request(incoming_address))
			{
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:messages:leave-session: can't handle leave-session request (%s) from '%s'",
					transport_secure_identifier_get_string(&message->session_id),
					transport_address_get_string(incoming_address)));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:leave-session: ignoring leave-session from '%s' (not hosting)",
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:leave-session: ignoring leave-session from '%s' (session not found)",
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_session_disband(
	transport_address const *incoming_address,
	s_network_message_session_disband const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_session_disband(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:session-disband: session (%s) failed to handle session-disband from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:session-disband: ignoring message from '%s' (no %s session)",
			transport_address_get_string(incoming_address),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_session_boot(
	transport_address const *incoming_address,
	s_network_message_session_boot const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_session_boot(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:session-boot: session (%s) failed to handle session-boot from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:session-boot: ignoring session-boot from '%s' (no %s session)",
			transport_address_get_string(incoming_address),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_peer_handoff(
	long channel_index,
	s_network_message_peer_handoff const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->established() && session->is_host())
	{
		if (session->handle_peer_handoff(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:peer-handoff: session failed to handle peer-handoff (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:peer-handoff: channel '%s' ignoring peer-handoff (%s) (we are not the host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_host_transition(
	long channel_index,
	s_network_message_host_transition const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_host_transition(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:host-transition: session failed to handle host-transition (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:host-transition: channel '%s' ignoring host-transition (%s) (channel is not authoritative)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_host_reestablish(
	transport_address const *incoming_address,
	s_network_message_host_reestablish const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_host_reestablish(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:host-reestablish: session failed to handle host-reestablish from '%s'",
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:host-reestablish: ignoring host-reestablish from '%s' (can not find session)",
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_host_decline(
	long channel_index,
	s_network_message_host_decline const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_host_decline(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:host-decline: session failed to handle host-decline (%s)",
				transport_secure_identifier_get_string(&message->session_id)));
		}
	}
	else
	{
		c_network_channel *incoming_channel = network_channel_get(channel_index);
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:host-decline: channel '%s' ignoring host-decline (%s) (can not find session)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_peer_reestablish(
	long channel_index,
	s_network_message_peer_reestablish const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_peer_reestablish(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:peer-reestablish: session failed to handle peer-reestablish (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:peer-reestablish: channel '%s' ignoring peer-reestablish (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_election_refuse(
	transport_address const *incoming_address,
	s_network_message_election_refuse const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_election_refuse(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:election-refuse: failed to handle host election-refuse (%s %s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				network_message_election_refuse_get_reason_string(message->refuse_reason),
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:election-refuse: session doesn't exist to handle host election-refuse (%s %s) from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			network_message_election_refuse_get_reason_string(message->refuse_reason),
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_time_synchronize(
	transport_address const *incoming_address,
	s_network_message_time_synchronize const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL)
	{
		if (session->handle_time_synchronize(incoming_address, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:time-synchronize: session failed to handle time-synchronize (%s %d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->synchronization_stage,
				transport_address_get_string(incoming_address)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:time-synchronize: session doesn't exist to handle time-synchronize (%s %d) from '%s'",
			transport_secure_identifier_get_string(&message->session_id),
			message->synchronization_stage,
			transport_address_get_string(incoming_address)));
	}
}

void c_network_message_handler::handle_membership_update(
	long channel_index,
	s_network_message_membership_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_membership_update(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:membership-update: failed to handle authoritative membership-update (%s update %d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->update_number,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:membership-update: channel '%s' ignoring membership-update (channel is not authoritative)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_virtual_couch_update(
	long channel_index,
	s_network_message_virtual_couch_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_virtual_couch_update(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:virtual-couch-update: failed to handle authoritative virtual-couch-update (%s update %d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->update_number,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:virtual-couch-update: channel '%s' ignoring virtual-couch-update (channel is not authoritative)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_virtual_couch_request(
	long channel_index,
	s_network_message_virtual_couch_request const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_virtual_couch_request(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:virtual-couch-request: failed to handle virtual-couch-request (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:virtual-couch-request: channel '%s' ignoring virtual-couch-request (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_vote_update(
	long channel_index,
	s_network_message_vote_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_vote_update(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:vote-update: session failed to handle vote-update (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:vote-update: channel '%s' ignoring vote-update (%s) (channel not authoritative)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_peer_properties(
	long channel_index,
	s_network_message_peer_properties const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_peer_properties(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:peer-properties: session failed to handle peer-properties (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:peer-properties: channel '%s' ignoring peer-properties (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_delegate_leadership(
	long channel_index,
	s_network_message_delegate_leadership const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_delegate_leadership(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:delegate-leadership: session failed to handle delegate-leadership (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:delegate-leadership: channel '%s' ignoring delegate-leadership (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_boot_machine(
	long channel_index,
	s_network_message_boot_machine const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_boot_machine(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:boot-machine: session failed to handle boot-machine (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:boot-machine: channel '%s' ignoring boot-machine (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_player_add(
	long channel_index,
	s_network_message_player_add const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_player_add(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:player-add: session failed to handle player-add (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:player-add: channel '%s' ignoring player-add (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_player_refuse(
	long channel_index,
	s_network_message_player_refuse const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_player_refuse(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:player-refuse: session failed to handle player-refuse (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:player-refuse: channel '%s' ignoring player-refuse (%s) (channel not authoritative)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_player_remove(
	long channel_index,
	s_network_message_player_remove const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_player_remove(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:player-remove: session failed to handle player-remove (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:player-remove: channel '%s' ignoring player-remove (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_player_properties(
	long channel_index,
	s_network_message_player_properties const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_player_properties(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:player-properties: session failed to handle player-properties (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:player-properties: channel '%s' ignoring player-properties (%s) (not host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_parameters_update(
	long channel_index,
	s_network_message_parameters_update const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_parameters_update(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:parameters-update: session failed to handle authoritative parameters-update (%s update %d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->update_number,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:parameters-update: channel '%s' ignoring parameters-update (channel is not authoritative)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_parameters_request(
	long channel_index,
	s_network_message_parameters_request const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_parameters_request(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:parameters-request: session failed to handle parameters-request (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:parameters-request: channel '%s' ignoring parameters-request (we are not the host)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_countdown_timer(
	long channel_index,
	s_network_message_countdown_timer const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->is_host())
	{
		if (session->handle_countdown_timer(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:countdown-timer: session failed to handle countdown-timer request (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:countdown-timer: channel '%s' ignoring countdown-timer request (we are not the host)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_mode_acknowledge(
	long channel_index,
	s_network_message_mode_acknowledge const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->established() && session->is_host())
	{
		if (session->handle_mode_acknowledge(channel_index, message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:mode-acknowledge: session failed to handle mode-acknowledge (%s) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:mode-acknowledge: channel '%s' ignoring mode-acknowledge (%s) (we are not the host)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id)));
	}
}

void c_network_message_handler::handle_view_establishment(
	long channel_index,
	s_network_message_view_establishment const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (view != NULL)
	{
		if (view->handle_remote_establishment(message->establishment_mode, message->establishment_identifier))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:view-establishment: simulation view failed to handle view-establishment (%d/%d) over channel '%s'",
				message->establishment_mode,
				message->establishment_identifier,
				incoming_channel->get_name()));
		}
	}
	else if (message->establishment_identifier != NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:view-establishment: discarding ESTABLISHED view-establishment (%d/%d) over channel '%s' with no simulation view",
			message->establishment_mode,
			message->establishment_identifier,
			incoming_channel->get_name()));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:messages:view-establishment: discarding non-established view-establishment (%d/%d) over channel '%s' with no simulation view",
			message->establishment_mode,
			message->establishment_identifier,
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_connect_request(
	transport_address const *incoming_address,
	s_network_message_connect_request const *message)
{
	m_observer->handle_connect_request(incoming_address, message);
}

void c_network_message_handler::handle_connect_refuse(
	long channel_index,
	s_network_message_connect_refuse const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	if (!incoming_channel->closed() && !incoming_channel->connected())
	{
		if (incoming_channel->get_identifier() == message->remote_channel_identifier)
		{
			switch (message->connect_refuse_reason)
			{
			case _network_connect_refuse_reason_none:
			case _network_connect_refuse_reason_invalid_channel_flags:
			case _network_connect_refuse_reason_old_identifier:
			case _network_connect_refuse_reason_too_many_channels:
			case _network_connect_refuse_reason_session_failed_to_add:
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:channel:connect: '%s' connection refusal was fatal (%s)",
					incoming_channel->get_name(),
					network_message_connect_refuse_get_reason_string(message->connect_refuse_reason)));
				incoming_channel->close(_network_channel_reason_connect_refuse);
				break;
			}
			case _network_connect_refuse_reason_unknown_stranger:
			case _network_connect_refuse_reason_security_failed:
			case _network_connect_refuse_reason_invalid_topology:
			{
				NETWORK_EVENT(_network_event_level_message, (
					"networking:channel:connect: '%s' connection temporarily refused (%s)",
					incoming_channel->get_name(),
					network_message_connect_refuse_get_reason_string(message->connect_refuse_reason)));
				break;
			}
			default:
				match_unreachable(THIS_FILE, 1892);
				break;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:channel:connect: '%s' ignoring connect refusal (refused identifier %d != identifier %d)",
				incoming_channel->get_name(),
				message->remote_channel_identifier,
				incoming_channel->get_identifier()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:channel:connect: '%s' ignoring connect refusal (%s)",
			incoming_channel->get_name(),
			incoming_channel->closed() ? "already closed" : "currently connected"));
	}
}

void c_network_message_handler::handle_connect_closed(
	long channel_index,
	s_network_message_connect_closed const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	if (!incoming_channel->closed())
	{
		if (incoming_channel->get_identifier() == message->remote_channel_identifier)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:channel:connect: '%s' remotely closed (reason #%d: '%s')",
				incoming_channel->get_name(),
				message->closure_reason,
				c_network_channel::get_closure_reason_string(message->closure_reason)));
			incoming_channel->close(_network_channel_reason_remote_closure);
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:channel:connect: '%s' ignoring remote closure (closed identifier %d != identifier %d)",
				incoming_channel->get_name(),
				message->remote_channel_identifier,
				incoming_channel->get_identifier()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:channel:connect: '%s' ignoring remote closure (already closed)",
			incoming_channel->get_name()));
	}
}

void c_network_message_handler::handle_text_chat(
	long channel_index,
	s_network_message_text_chat const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->header.session_id);
	if (session != NULL)
	{
		session->handle_text_chat(message);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:messages:text chat: received text chat message for invalid session"));
	}
}

void c_network_message_handler::handle_test(
	long channel_index,
	s_network_message_test const *message)
{
	network_test_messages_handle_message(channel_index, message->in_sequence, message->identifier);
}

void c_network_message_handler::handle_leave_acknowledge(
	transport_address const *incoming_address,
	s_network_message_leave_acknowledge const *message)
{
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->leaving_session())
	{
		session->handle_leave_acknowledgement(incoming_address);
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:leave-acknowledge: ignoring leave-session acknowledement (%s) from '%s' as we are not leaving (state=%s)",
			transport_secure_identifier_get_string(&message->session_id),
			transport_address_get_string(incoming_address),
			session == NULL ? "no-session" : session->get_state_string()));
	}
}

void c_network_message_handler::handle_host_handoff(
	long channel_index,
	s_network_message_host_handoff const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_network_session *session = m_session_manager->get_session(&message->session_id);
	if (session != NULL && session->channel_is_authoritative(channel_index))
	{
		if (session->handle_host_handoff(message))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:host-handoff: session failed to handle host-handoff (%s to #%d) from '%s'",
				transport_secure_identifier_get_string(&message->session_id),
				message->new_host_peer_index,
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:host-handoff: channel '%s' ignoring host-handoff (%s to #%d) (channel is not authoritative)",
			incoming_channel->get_name(),
			transport_secure_identifier_get_string(&message->session_id),
			message->new_host_peer_index));
	}
}

#pragma inline_depth(0)
void c_network_message_handler::handle_distributed_game_results(
	long channel_index,
	s_network_message_distributed_game_results const *message)
{
	c_network_channel *incoming_channel = network_channel_get(channel_index);
	c_simulation_view *view = simulation_get_remote_view_by_channel(channel_index);
	if (view != NULL && view->view_type() == _simulation_view_type_distributed_to_remote_authority)
	{
		if (view->handle_distributed_game_results(message->establishment_identifier, message->update_number, &message->incremental_update))
		{
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:messages:game-results-update: failed to handle game results update over channel '%s'",
				incoming_channel->get_name()));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:messages:game-results-update: received game-results-update over channel '%s' when not viewing remote authority",
			incoming_channel->get_name()));
	}
}
#pragma inline_depth()
