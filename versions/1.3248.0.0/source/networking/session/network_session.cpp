#include "mcc/vista.h"

/*
NETWORK_SESSION.CPP
*/

/* ---------- headers */

#include <math.h>
#include <new>

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/system_headers.h"
#include "game/game.h"
#include "game/game_engine_util.h"
#include "game/game_options.h"
#include "game/multiplayer_game_hopper.h"
#include "game/players.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/map_manager.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "networking/logic/network_leaderboard.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/messages/network_message_gateway.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_session_protocol.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_helpers.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/session/network_text_chat_manager.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_address.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "tag_files/tag_files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_session.cpp"

/* ---------- macros */

#define INVALID_BITS(flags, count) (!VALID_BITS(flags, count))

/* ---------- types */

class c_network_election_decision_manipulator : public s_network_election_decision
{
public:
	static c_network_election_decision_manipulator *create(s_network_election_decision *decision);
	static c_network_election_decision_manipulator const *create(s_network_election_decision const *decision);
	bool is_agreeing_peer(s_transport_secure_address const *secure_address) const;
	bool is_connected_peer(s_transport_secure_address const *secure_address) const;
	long find_peer(s_transport_secure_address const *secure_address) const;
	long find_or_add_peer(s_transport_secure_address const *secure_address);
	long add_peer(s_transport_secure_address const *secure_address);
	long add_connected_peer(s_transport_secure_address const *secure_address);
	long add_agreeing_peer(s_transport_secure_address const *secure_address);
	void remove_connected_peer(s_transport_secure_address const *secure_address);
	void remove_agreeing_peer(s_transport_secure_address const *secure_address);
	long get_connected_peer_count() const;
	long get_agreeing_peer_count() const;

private:
	static void *operator new(size_t size, s_network_election_decision *decision);
};

/* ---------- prototypes */

/* xlive.dll, imported by ordinal */
extern "C" unsigned long __stdcall XUserGetXUID(unsigned long user_index, unsigned __int64 *xuid);
extern "C" unsigned long __stdcall XUserMuteListQuery(unsigned long user_index, unsigned __int64 xuid, int *muted);

/* ---------- globals */

static char const *k_network_session_type_strings[k_network_session_type_count] =
{
	"none",
	"squad",
};

static char const *k_network_session_state_strings[k_network_session_state_count] =
{
	"none",
	"peer-joining",
	"peer-join-abort",
	"peer-established",
	"peer-leaving",
	"host-established",
	"host-disband",
	"host-handoff",
	"host-reestablish",
	"election",
	"dead",
};

static char const *k_network_session_class_strings[k_network_session_class_count] =
{
	"offline",
	"system-link",
	"xbox-live",
};

static char const *k_network_session_mode_strings[k_network_session_mode_count] =
{
	"none",
	"idle",
	"setup",
	"ready",
	"in-game",
	"post-game",
	"migration-start",
	"migration-joining",
	"migration-waiting",
	"migration-disbanding",
};

static char const *k_network_session_death_reason_strings[k_network_session_death_reason_count] =
{
	"none",
	"booted",
};

static char const *k_network_session_status_strings[k_network_session_type_count] =
{
	"network_id0",
	"network_id1",
};

/* ---------- code */

/* the couch stays with its host while that machine has a player who may play with others, and goes to the first such machine otherwise */

void c_network_session::session_mode_transition_handle_removed_peers()
{
	if (established() && is_host() && m_local_pending_mode_transition)
	{
		bool still_pending = false;
		for (long peer_index = 0; peer_index < m_session_membership.peer_count; peer_index++)
		{
			s_local_session_peer *local_peer = get_local_peer(peer_index);
			if (local_peer->mode_transition_pending)
			{
				still_pending = true;
				break;
			}
		}

		if (!still_pending)
		{
			session_mode_transition_complete();
		}

		verify_local_state();
	}
}

s_transport_secure_identifier const *c_network_session::get_session_id() const
{
	s_transport_secure_identifier const *session_id = NULL;

	if (!disconnected() && m_secure_key_active)
	{
		session_id = &m_session_id;
	}

	return session_id;
}

bool c_network_session::get_secure_key(
	s_transport_secure_identifier *session_id,
	s_transport_secure_key *session_key,
	long *key_slot,
	long *key_platform) const
{
	bool key_active = false;

	if (!disconnected() && m_secure_key_active)
	{
		if (session_id != NULL)
		{
			*session_id = m_session_id;
		}
		if (session_key != NULL)
		{
			*session_key = m_session_key;
		}
		if (key_slot != NULL)
		{
			*key_slot = m_managed_session_index;
		}
		if (key_platform != NULL)
		{
			*key_platform = m_secure_key_platform;
		}
		key_active = true;
	}

	return key_active;
}

bool c_network_session::address_is_remote_peer(
	transport_address const *incoming_address) const
{
	bool is_remote_peer = false;
	long peer_index = get_peer_from_incoming_address(incoming_address);

	if (peer_index != NONE && peer_index != m_local_peer_index)
	{
		is_remote_peer = true;
	}

	return is_remote_peer;
}

bool c_network_session::observing_channel(long observer_channel_index) const
{
	long peer_index = get_peer_from_observer_channel(observer_channel_index);
	return peer_index != NONE;
}

e_network_game_start_mode c_network_session::get_start_mode() const
{
	e_network_game_start_mode start_mode = _network_game_start_mode_none;

	if (established())
	{
		start_mode = m_session_parameters.start_mode;
	}

	return start_mode;
}

bool c_network_session::get_end_game() const
{
	bool end_game = false;

	if (established())
	{
		end_game = m_session_parameters.end_game;
	}

	return end_game;
}

unsigned __int64 c_network_session::get_game_instance() const
{
	unsigned __int64 game_instance = 0xFFFFFFFFFFFFFFFFULL;

	if (established())
	{
		game_instance = m_session_parameters.game.game_instance;
	}

	return game_instance;
}

dword c_network_session::get_random_seed() const
{
	dword random_seed = 0xFFFFFFFF;

	if (established())
	{
		random_seed = m_session_parameters.game.random_seed;
	}

	return random_seed;
}

long c_network_session::get_simulation_protocol() const
{
	long simulation_protocol = NONE;

	if (established())
	{
		simulation_protocol = m_session_parameters.game.simulation_protocol;
	}

	return simulation_protocol;
}

s_game_variant const *c_network_session::get_game_variant() const
{
	return established() ? &m_session_parameters.game.next_game[0].variant : NULL;
}

s_network_ui_state const *c_network_session::get_ui_state() const
{
	s_network_ui_state const *ui_state = NULL;

	if (established())
	{
		ui_state = &m_session_parameters.ui_state;
	}

	return ui_state;
}

bool c_network_session::countdown_timer_is_locked() const
{
	bool countdown_locked = false;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		countdown_locked = m_session_parameters.countdown_timer_locked;
	}

	return countdown_locked;
}

e_network_game_countdown_delayed_reason c_network_session::get_countdown_delayed_reason() const
{
	e_network_game_countdown_delayed_reason delayed_reason = _network_game_countdown_delayed_reason_none;

	if (established() && m_session_parameters.countdown_timer_active)
	{
		delayed_reason = m_session_parameters.countdown_delayed_reason;
	}

	return delayed_reason;
}

e_language c_network_session::get_language() const
{
	e_language language = get_current_language();

	if (established())
	{
		language = m_session_parameters.language;
	}

	return language;
}

long c_network_session::get_privacy_mode() const
{
	long privacy_mode = _network_game_privacy_open;

	if (established())
	{
		privacy_mode = m_session_parameters.privacy_mode;
	}

	return privacy_mode;
}

long c_network_session::get_maximum_peer_count() const
{
	long maximum_peer_count = k_network_maximum_machines_per_session;

	if (established())
	{
		maximum_peer_count = m_session_parameters.maximum_peer_count;
	}

	return maximum_peer_count;
}

long c_network_session::get_maximum_player_count() const
{
	long maximum_player_count = k_network_maximum_players_per_session;

	if (established())
	{
		maximum_player_count = m_session_parameters.maximum_player_count;
	}

	return maximum_player_count;
}

s_transport_secure_identifier const *c_network_session::get_gateway_session() const
{
	s_transport_secure_identifier const *gateway_session_id = NULL;

	if (established() && m_session_parameters.gateway_session_exists)
	{
		gateway_session_id = &m_session_parameters.gateway_session_id;
	}

	return gateway_session_id;
}

bool c_network_session::host_parameters_stop_countdown_timer()
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host stopping coutdown timer",
			transport_secure_identifier_to_string(&m_session_id)));

		apply_countdown_timer(m_session_membership.leader_peer_index, false, 0, false, _network_game_countdown_delayed_reason_none, NULL);
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] round id change denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

s_network_session_vote_state const *c_network_session::get_vote_state() const
{
	return &m_vote_state;
}

bool c_network_session::host_parameters_set_game_instance(unsigned __int64 game_instance)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying game instance change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.game.game_instance = game_instance;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] game instance change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_clear_end_game()
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host clearing the end game flag",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.end_game = false;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] clearing of end game flag denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::host_parameters_set_random_seed(dword random_seed)
{
	bool result = false;

	if (established() && is_host())
	{
		NETWORK_EVENT(_network_event_level_status, (
			"networking:session:parameters: [%s] local host applying random seed change",
			transport_secure_identifier_to_string(&m_session_id)));

		m_session_parameters.game.random_seed = random_seed;
		m_session_parameters.update_number++;
		result = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] random seed change request denied (not host)",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return result;
}

bool c_network_session::waiting_for_initial_update() const
{
	return m_session_membership.update_number == NONE || m_session_parameters.update_number == NONE;
}

void c_network_session::handle_leave_acknowledgement(transport_address const *incoming_address)
{
	if (current_local_state() == _network_session_state_peer_leaving)
	{
		long peer_index = get_peer_from_incoming_address(incoming_address);
		if (peer_index == m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:membership: [%s] leave-acknowledgement received, leave is now complete",
				transport_secure_identifier_to_string(&m_session_id)));

			disconnect();
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, (
				"networking:session:membership: [%s] leave-acknowledgement received from invalid source '%s' (peer [%s] != host [%s])",
				transport_secure_identifier_to_string(&m_session_id),
				transport_address_get_string(incoming_address),
				get_peer_description(peer_index),
				get_peer_description(m_session_host_peer_index)));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] leave-acknowledgement received but not trying to leave (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}
}

bool c_network_session::handle_countdown_timer(
	long channel_index,
	s_network_message_countdown_timer const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			NETWORK_EVENT(_network_event_level_status, (
				"networking:session:parameters: [%s] countdown-timer handled from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			apply_countdown_timer(
				peer_index,
				message->countdown_running,
				message->countdown_timer,
				false,
				message->delayed_reason,
				message->delayed_reason == _network_game_countdown_delayed_reason_player ? &message->responsible_identifier : NULL);
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:parameters: [%s] countdown-timer request received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, (
			"networking:session:parameters: [%s] countdown-timer request received but not host, can't set countdown timer (state %s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_session_disband(
	transport_address const *incoming_address,
	s_network_message_session_disband const *message)
{
	bool handled_message = false;

	if (host_exists_at_incoming_address(incoming_address))
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] session-disband received from host",
			transport_secure_identifier_to_string(&m_session_id)));

		if (waiting_for_host_connection(incoming_address))
		{
			host_connection_refused(incoming_address);
		}
		else
		{
			handle_disconnection();
		}
		handled_message = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:protocol: [%s] session-disband received from a source '%s' other than the host",
			transport_secure_identifier_to_string(&m_session_id),
			transport_address_get_string(incoming_address)));
	}

	return handled_message;
}

bool c_network_session::handle_peer_handoff(
	long channel_index,
	s_network_message_peer_handoff const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_host_handoff && m_local_state_data.host_handoff.handoff_initiated)
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index && peer_index != m_session_host_peer_index)
		{
			if (message->new_host_peer_index >= 0 &&
				message->new_host_peer_index < m_session_membership.peer_count &&
				message->new_host_peer_index == m_local_state_data.host_handoff.handoff_peer_index)
			{
				if (transport_secure_address_compare(
						&message->new_host_address,
						&m_session_membership.peers[message->new_host_peer_index].secure_address))
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:session:protocol: [%s] peer-handoff peer [%s] reply received",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index)));

					SET_BIT(m_local_state_data.host_handoff.handoff_initiate_acknowledged_peer_mask, peer_index, true);
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, (
						"networking:session:protocol: [%s] peer-handoff peer [%s] reply-peer [%s] address mismatch",
						transport_secure_identifier_to_string(&m_session_id),
						get_peer_description(peer_index),
						get_peer_description(message->new_host_peer_index)));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, (
					"networking:session:protocol: [%s] peer-handoff peer [%s] invalid reply-peer [#%d] (range [0,%d-1] expected [#%d])",
					transport_secure_identifier_to_string(&m_session_id),
					get_peer_description(peer_index),
					message->new_host_peer_index,
					m_session_membership.peer_count,
					m_local_state_data.host_handoff.handoff_peer_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:protocol: [%s] peer-handoff invalid peer [#%d] (range [0,%d-1] us [%s] host [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.peer_count,
				get_peer_description(m_local_peer_index),
				m_session_host_peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:protocol: [%s] peer-handoff received but not in host-handoff state (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_peer_reestablish(
	long channel_index,
	s_network_message_peer_reestablish const *message)
{
	bool handled_message = false;

	if (m_local_state == _network_session_state_host_reestablish)
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);

		if (peer_index != NONE && peer_index != m_local_peer_index && peer_index != m_session_host_peer_index)
		{
			NETWORK_EVENT(_network_event_level_message, (
				"networking:session:protocol: [%s] peer-reestablish received from peer [%s]",
				transport_secure_identifier_to_string(&m_session_id),
				get_peer_description(peer_index)));

			SET_BIT(m_local_state_data.host_reestablish.reestablish_acknowledged_peer_mask, peer_index, true);
			m_local_peer_state[peer_index].peer_needs_reestablishment = false;
			handled_message = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:protocol: [%s] peer-reestablish received from invalid peer [#%d] (range [0,%d-1] us [#%d] host [#%d])",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index,
				m_session_membership.peer_count,
				m_local_peer_index,
				m_session_host_peer_index));
		}
	}
	else if (is_host())
	{
		NETWORK_EVENT(_network_event_level_message, (
			"networking:session:protocol: [%s] peer-reestablish received but not in host-reestablish state (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:protocol: [%s] peer-reestablish received but we are not host (%s)",
			transport_secure_identifier_to_string(&m_session_id),
			get_state_string()));
	}

	return handled_message;
}

bool c_network_session::handle_player_remove(
	long channel_index,
	s_network_message_player_remove const *message)
{
	bool handled_message = false;

	if (established() && is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index != m_local_peer_index)
		{
			if (message->user_index >= 0 && message->user_index < k_number_of_users)
			{
				long player_index = m_session_membership.peers[peer_index].user_player_indices[message->user_index];
				if (player_index != NONE)
				{
					NETWORK_EVENT(_network_event_level_message, (
						"networking:session:membership: [%s] player-remove accepted for peer/user/player [#%d]/[#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index,
						player_index));

					session_membership_remove_player_authoritative(player_index);
					handled_message = true;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"networking:session:membership: [%s] player-remove received but no player associated with peer/user [#%d]/[#%d]",
						transport_secure_identifier_to_string(&m_session_id),
						peer_index,
						message->user_index));
				}
			}
			else
			{
				NETWORK_EVENT(_network_event_level_error, (
					"networking:session:membership: [%s] player-remove received for invalid user_index [#%d]",
					transport_secure_identifier_to_string(&m_session_id),
					message->user_index));
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, (
				"networking:session:membership: [%s] player-remove received from invalid peer [#%d]",
				transport_secure_identifier_to_string(&m_session_id),
				peer_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, (
			"networking:session:membership: [%s] player-remove received but not host, can't remove players",
			transport_secure_identifier_to_string(&m_session_id)));
	}

	return handled_message;
}

bool c_network_session::desire_channel_heartbeat(long observer_index) const
{
	bool desire_heartbeat = false;

	if (established())
	{
		long peer_index = get_peer_from_observer_channel(observer_index);
		if (peer_index == m_session_host_peer_index)
		{
			desire_heartbeat = true;
		}
		else if (m_local_peer_index == m_session_host_peer_index && peer_index != NONE)
		{
			desire_heartbeat = true;
		}
	}

	return desire_heartbeat;
}

bool c_network_session::attempt_channel_reconnection(long observer_index, bool ever_connected) const
{
	long peer_index = get_peer_from_observer_channel(observer_index);
	bool attempt_reconnection = false;

	if (peer_index != NONE)
	{
		s_network_session_peer const *peer = NULL;
		if (established())
		{
			peer = get_peer(peer_index);
		}

		if (is_host() && !ever_connected && (peer == NULL || peer->player_count == 0))
		{
			attempt_reconnection = false;
		}
		else if (leaving_session() && !is_host())
		{
			attempt_reconnection = false;
		}
		else
		{
			attempt_reconnection = true;
		}
	}

	return attempt_reconnection;
}

bool c_network_session::channel_is_authoritative(long channel_index)
{
	bool channel_authoritative = false;

	if ((established() || peer_joining()) && !is_host())
	{
		long observer_channel_index = m_observer->observer_channel_find_by_network_channel(observer_owner(), channel_index);
		long peer_index = get_peer_from_observer_channel(observer_channel_index);
		if (peer_index != NONE && peer_index == m_session_host_peer_index)
		{
			channel_authoritative = true;
		}
	}

	return channel_authoritative;
}

char const *c_network_session::get_type_string(long session_type)
{
	char const *type_string = "<unknown>";

	if (session_type >= 0 && session_type < k_network_session_type_count)
	{
		type_string = k_network_session_type_strings[session_type];
	}

	return type_string;
}

long c_network_session::get_peer_from_observer_channel(long observer_channel_index) const
{
	long result = NONE;

	if (observer_channel_index != NONE)
	{
		for (long peer_index = 0; peer_index < k_network_maximum_machines_per_session; peer_index++)
		{
			if (m_local_peer_state[peer_index].peer_valid &&
				m_local_peer_state[peer_index].observer_channel_index == observer_channel_index)
			{
				result = peer_index;
				break;
			}
		}
	}

	return result;
}

bool c_network_session::peer_is_member(s_transport_secure_address const *secure_address) const
{
	return get_peer_from_secure_address(secure_address) != NONE;
}

long c_network_session::get_peer_index_of_player(long player_index) const
{
	long peer_index = NONE;

	if (TEST_BIT(m_session_membership.player_valid_flags, player_index))
	{
		peer_index = get_player(player_index)->peer_index;
	}

	return peer_index;
}

/* NONE when several players share the machine */

/* the team with the fewest players when two or more teams have some, otherwise the first empty one */

bool c_network_session::session_key_create(long secure_key_platform, long session_class)
{
	s_transport_secure_identifier secure_identifier;
	s_transport_secure_key secure_key;
	bool use_live = (session_class == _network_session_class_xbox_live);
	bool success = false;

	session_key_discard();

	if (transport_secure_key_create(m_managed_session_index, secure_key_platform, use_live))
	{
		if (transport_secure_key_get(m_managed_session_index, &secure_identifier, &secure_key))
		{
			session_key_store(secure_key_platform, &secure_identifier, &secure_key);
			success = true;
		}
	}

	return success;
}

bool c_network_session::session_key_register(
	long secure_key_platform,
	long session_class,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key)
{
	bool use_live = network_session_class_is_online(session_class);
	bool success = false;

	session_key_discard();

	if (transport_secure_key_register(m_managed_session_index, secure_key_platform, use_live, false, false, session_id, session_key))
	{
		session_key_store(secure_key_platform, session_id, session_key);
		success = true;
	}

	return success;
}

/* The members of s_game_variant from game_engine_flags up to game_engine_variant: they are copied as one block, so they are a structure of their own in the original. */
struct s_game_variant_settings
{
	byte data[offsetof(s_game_variant, game_engine_variant) - offsetof(s_game_variant, game_engine_flags)];
};

/* the original copies the parts of a variant one by one here, and the flags twice */

e_network_session_death_reason c_network_session::death_reason() const
{
	e_network_session_death_reason result = _network_session_death_reason_none;

	if (m_local_state == _network_session_state_dead)
	{
		result = m_local_state_data.dead.death_reason;
	}

	return result;
}

void c_network_session::send_text_chat_to_server(
	s_network_text_chat_message *message)
{
	message->destinations = 0;
	send_text_chat_to_peer(m_session_host_peer_index, message, true, true);
}

s_ballot_match_names const *c_network_session::get_pending_custom_match() const
{
	return m_text_chat_manager != NULL ? m_text_chat_manager->get_pending_custom_match() : NULL;
}

bool c_network_session::get_passed_ballot(
	e_ballot_type *ballot_type,
	long *boot_player_index,
	s_ballot_custom_match const **custom_match) const
{
	return m_text_chat_manager != NULL ? m_text_chat_manager->get_passed_ballot(ballot_type, boot_player_index, custom_match) : false;
}

s_network_session_player_reservation const *c_network_session::iterate_player_reservations(
	s_network_session_player_reservation const *previous_reservation) const
{
	s_network_session_player_reservation const *reservation = m_player_reservations;
	s_network_session_player_reservation const *reservation_end = reservation + NUMBEROF(m_player_reservations);

	if (previous_reservation != NULL)
	{
		reservation = previous_reservation + 1;
	}

	while (reservation < reservation_end)
	{
		if (reservation->reservation_valid)
		{
			break;
		}
		reservation++;
	}

	if (reservation == reservation_end)
	{
		reservation = NULL;
	}

	return reservation;
}

long c_network_session::can_accept_join_request(
	s_network_session_join_request const *join_request) const
{
	long refuse_reason = _network_join_refuse_reason_none;

	if (!is_host())
	{
		refuse_reason = _network_join_refuse_reason_session_not_joinable;
	}
	if (refuse_reason == _network_join_refuse_reason_none && !join_allowed_by_privacy())
	{
		refuse_reason = _network_join_refuse_reason_session_privacy;
	}
	if (refuse_reason == _network_join_refuse_reason_none && membership_is_locked())
	{
		refuse_reason = _network_join_refuse_reason_session_not_joinable;
	}
	if (refuse_reason == _network_join_refuse_reason_none && !peer_is_member(&join_request->joining_machine_address))
	{
		if (session_is_full(1, join_request->joining_player_count) ||
			!player_space_is_available(join_request->joining_player_count, join_request->create_player_reservations, join_request->joining_player_ids))
		{
			refuse_reason = _network_join_refuse_reason_session_full;
		}
	}

	return refuse_reason;
}
