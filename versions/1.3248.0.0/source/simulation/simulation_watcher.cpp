#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "game/players.h"
#include "input/controllers.h"
#include "main/loading.h"
#include "networking/delivery/network_channel.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_state_procs.h"
#include "simulation/simulation.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_watcher.cpp"

/* ---------- public code */

void c_simulation_watcher::destroy_watcher()
{
	if (m_observer != NULL)
	{
		m_observer->deregister_owner(_network_observer_owner_simulation, this);
		m_observer = NULL;
	}
	m_session = NULL;
	m_world = NULL;
}

unsigned long c_simulation_watcher::get_player_in_game_mask() const
{
	return simulation_player_collection_get_in_game_mask(&m_player_collection);
}

bool c_simulation_watcher::in_online_networked_session() const
{
	bool in_online_session = false;

	if (m_session != NULL && network_session_class_is_online(m_session->session_class()))
	{
		s_network_session_membership const *membership = m_session->get_session_membership_unsafe(NULL, NULL);
		if (membership != NULL && membership->peer_count > 1)
		{
			in_online_session = true;
		}
	}

	return in_online_session;
}

bool c_simulation_watcher::get_machine_connectivity(s_machine_identifier const *machine_identifier) const
{
	bool connectivity = false;

	match_assert(THIS_FILE, 1091, machine_identifier);

	if (m_observer != NULL && get_machine_index_by_identifier(machine_identifier) != NONE)
	{
		long observer_channel_index = m_observer->observer_channel_find_by_machine_identifier(_network_observer_owner_simulation, (s_transport_unique_identifier const *)machine_identifier);
		if (observer_channel_index != NONE && m_observer->observer_channel_connected(_network_observer_owner_simulation, observer_channel_index))
		{
			connectivity = true;
		}
	}

	return connectivity;
}

simulation_player_update *c_simulation_watcher::player_update_allocate(long *player_update_count, long maximum_player_update_count, simulation_player_update *player_updates) const
{
	match_assert(THIS_FILE, 1119, player_update_count);
	match_assert(THIS_FILE, 1120, *player_update_count>=0 && *player_update_count<maximum_player_update_count);
	match_assert(THIS_FILE, 1121, player_updates);

	(*player_update_count)++;
	return &player_updates[*player_update_count - 1];
}

void c_simulation_watcher::describe_status(char *buffer, long buffer_length) const
{
	if (m_world != NULL)
	{
		real load_progress;

		if (m_world->is_local())
		{
			csstrnzcpy(buffer, "Local connection", buffer_length);
		}
		else if (main_blocking_load_in_progress(&load_progress))
		{
			csnzprintf(buffer, buffer_length, "Loading map... %3.0f%%", load_progress * 100.0f);
		}
		else if (network_life_cycle_game_is_in_progress())
		{
			if (m_session != NULL)
			{
				if (m_session->established())
				{
					char host_name[256];
					long host_observer_channel_index;
					long local_peer_index;
					long host_peer_index;
					long world_state = m_world->get_state();
					s_network_session_membership const *membership = m_session->get_session_membership(&local_peer_index, &host_peer_index);
					match_assert(THIS_FILE, 1324, membership);
					match_assert(THIS_FILE, 1325, host_peer_index>=0 && host_peer_index<membership->peer_count);

					wchar_string_to_ascii_string(membership->peers[host_peer_index].properties.peer_name, host_name, NUMBEROF(host_name));
					host_observer_channel_index = m_session->get_peer_observer_channel(host_peer_index);

					if (m_world->is_authority())
					{
						switch (world_state)
						{
						case _simulation_world_state_joining:
						{
							long join_time_elapsed;
							long join_time_to_abort;
							long join_attempt_count;
							long join_attempt_maximum;
							long join_client_establishing_count;
							long join_client_waiting_count;
							long join_client_joining_count;
							long join_client_complete_count;
							long join_client_total_count;
							long join_time_to_failure;

							m_world->get_join_status(&join_time_elapsed, &join_time_to_abort, &join_attempt_count, &join_attempt_maximum, &join_client_establishing_count, &join_client_waiting_count, &join_client_joining_count, &join_client_complete_count, &join_client_total_count, &join_time_to_failure);
							csnzprintf(buffer, buffer_length, "Waiting for clients to join...|n(est/wait/join/comp/total %d/%d/%d/%d/%d, give-up %4.1fsec)", join_client_establishing_count, join_client_waiting_count, join_client_joining_count, join_client_complete_count, join_client_total_count, ((real)join_time_to_abort) / 1000.0f);
							break;
						}
						case _simulation_world_state_active:
							csstrnzcpy(buffer, "Active gameworld authority", buffer_length);
							break;
						case _simulation_world_state_handoff:
							csnzprintf(buffer, buffer_length, "Handing off authority to new host '%s'", host_name);
							break;
						case _simulation_world_state_leaving:
							csstrnzcpy(buffer, "Gameworld authority leaving", buffer_length);
							break;
						default:
							csnzprintf(buffer, buffer_length, "Gameworld authority: state %s", c_simulation_world::get_state_string(world_state));
							break;
						}
					}
					else
					{
						switch (m_world->get_state())
						{
						case _simulation_world_state_dead:
							csstrnzcpy(buffer, "Gameworld client connection is dead", buffer_length);
							break;
						case _simulation_world_state_disconnected:
						{
							char observer_status[256];
							char session_status[1024];
							long disconnected_msec;
							long timeout_msec;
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

							if (host_observer_channel_index != NONE && m_observer->get_observer_status(
								host_observer_channel_index,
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
								csnzprintf(observer_status, NUMBEROF(observer_status), "%s: %s", channel_name, state_string);
							}
							else
							{
								csstrnzcpy(observer_status, "unavailable", NUMBEROF(observer_status));
							}

							m_world->get_disconnected_status(&disconnected_msec, &timeout_msec);
							m_session->describe_status(session_status, NUMBEROF(session_status));
							csnzprintf(buffer, buffer_length, "Gameworld client connecting to '%s'...|n(channel %s, fail in %4.1fsec)|n%s", host_name, observer_status, ((real)timeout_msec) / 1000.0f, session_status);
							break;
						}
						case _simulation_world_state_joining:
						{
							long join_time_elapsed;
							long join_attempt_count;
							long join_time_to_abort;
							long join_attempt_maximum;
							long join_client_establishing_count;
							long join_client_waiting_count;
							long join_client_joining_count;
							long join_client_complete_count;
							long join_client_total_count;
							long join_time_to_failure;

							m_world->get_join_status(&join_time_elapsed, &join_time_to_abort, &join_attempt_count, &join_attempt_maximum, &join_client_establishing_count, &join_client_waiting_count, &join_client_joining_count, &join_client_complete_count, &join_client_total_count, &join_time_to_failure);
							csnzprintf(buffer, buffer_length, "Gameworld client joining '%s'...|n(attempt %d of %d, abort %4.1fsec, fail %4.1fsec)", host_name, join_attempt_count, join_attempt_maximum, ((real)join_time_to_abort) / 1000.0f, ((real)join_time_to_failure) / 1000.0f);
							break;
						}
						case _simulation_world_state_active:
							csstrnzcpy(buffer, "Active gameworld client", buffer_length);
							break;
						case _simulation_world_state_leaving:
							csstrnzcpy(buffer, "Gameworld client leaving", buffer_length);
							break;
						default:
							csnzprintf(buffer, buffer_length, "Gameworld client: state %s", c_simulation_world::get_state_string(world_state));
							break;
						}
					}
				}
				else
				{
					m_session->describe_status(buffer, buffer_length);
				}
			}
			else
			{
				csstrnzcpy(buffer, "No network session exists", buffer_length);
			}
		}
		else
		{
			csstrnzcpy(buffer, "Life-cycle not In-Game", buffer_length);
		}
	}
	else
	{
		csstrnzcpy(buffer, "No gameworld exists", buffer_length);
	}
}

e_simulation_status c_simulation_watcher::describe_status_simple() const
{
	e_simulation_status status = _simulation_state_unknown;

	if (m_world != NULL)
	{
		if (m_world->is_local())
		{
			status = _simulation_state_local_connection;
		}
		else if (main_blocking_load_in_progress(NULL))
		{
			status = _simulation_state_loading_map;
		}
		else if (network_life_cycle_game_is_in_progress())
		{
			if (m_world->is_authority())
			{
				switch (m_world->get_state())
				{
				case _simulation_world_state_joining:
					status = _simulation_state_host_waiting_for_peers;
					break;
				case _simulation_world_state_active:
					status = _simulation_state_running;
					break;
				case _simulation_world_state_handoff:
					status = _simulation_state_host_handoff;
					break;
				case _simulation_world_state_leaving:
					status = _simulation_state_host_leaving;
					break;
				}
			}
			else
			{
				switch (m_world->get_state())
				{
				case _simulation_world_state_joining:
					status = _simulation_state_peer_simulation_joining;
					break;
				case _simulation_world_state_active:
					status = _simulation_state_running;
					break;
				case _simulation_world_state_leaving:
					status = _simulation_state_peer_leaving;
					break;
				}
			}

			if (status == _simulation_state_unknown && m_session != NULL)
			{
				switch (m_session->current_local_state())
				{
				case _network_session_state_peer_joining:
					status = _simulation_state_peer_session_joining;
					break;
				case _network_session_state_peer_join_abort:
					status = _simulation_state_peer_join_abort;
					break;
				case _network_session_state_peer_established:
					status = _simulation_state_peer_connecting;
					break;
				case _network_session_state_peer_leaving:
					status = _simulation_state_peer_leaving;
					break;
				case _network_session_state_host_established:
					status = _simulation_state_host_waiting_for_peers;
					break;
				case _network_session_state_host_disband:
					status = _simulation_state_host_leaving;
					break;
				case _network_session_state_host_handoff:
					status = _simulation_state_host_handoff;
					break;
				case _network_session_state_host_reestablish:
					status = _simulation_state_host_reestablish;
					break;
				case _network_session_state_election:
					status = _simulation_state_peer_electing_new_host;
					break;
				}
			}
		}
	}

	return status;
}

bool c_simulation_watcher::desire_channel_heartbeat(long observer_channel_index) const
{
	return true;
}

bool c_simulation_watcher::channel_is_load_bearing(long observer_channel_index) const
{
	return true;
}

bool c_simulation_watcher::attempt_channel_connection(long observer_channel_index) const
{
	return false;
}

bool c_simulation_watcher::attempt_channel_reconnection(long observer_channel_index, bool preexisting_connection) const
{
	return false;
}

void c_simulation_watcher::notify_channel_connection(long observer_channel_index, unsigned long connection_identifier, bool connected)
{
#ifdef DEBUG
	if (m_world != NULL && !connected)
	{
		c_simulation_view *view = m_world->get_view_by_observer(observer_channel_index);
		if (view != NULL)
		{
			match_assert(THIS_FILE, 2102, view->get_observer_channel()==observer_channel_index);
			match_assert(THIS_FILE, 2103, view->get_connection_identifier()!=connection_identifier);
		}
	}
#endif
}

void c_simulation_watcher::notify_channel_died(long observer_channel_index)
{
#ifdef DEBUG
	if (m_world != NULL)
	{
		c_simulation_view *view = m_world->get_view_by_observer(observer_channel_index);
		match_assert(THIS_FILE, 2126, view==NULL);
	}
#endif
}

bool c_simulation_watcher::maintain_simulation_client(long session_host_peer_index)
{
	bool success = true;

	match_assert(THIS_FILE, 2268, m_session);
	match_assert(THIS_FILE, 2269, m_session->established());

	{
		c_simulation_view *view = m_world->get_authority_view();
		if (view != NULL)
		{
			long death_reason;
			if (view->is_dead(&death_reason))
			{
				NETWORK_EVENT(_network_event_level_message, ("simulation:watcher: maintain-client: view of remote authority has died (%s)", c_simulation_view::get_death_reason_string(death_reason)));
				m_world->disconnect();
				view = NULL;
			}
			else
			{
				long machine_index = view->get_machine_index();
			}
		}
		else
		{
			m_world->disconnect();
		}
	}

	if (m_world->get_state() != _simulation_world_state_dead)
	{
		if (m_world->get_authority_view() == NULL)
		{
			long local_peer_index;
			long local_host_peer_index;
			s_network_session_membership const *membership = m_session->get_session_membership(&local_peer_index, &local_host_peer_index);

			match_assert(THIS_FILE, 2328, local_host_peer_index>=0 && local_host_peer_index<membership->peer_count);
			match_assert(THIS_FILE, 2329, local_host_peer_index!=local_peer_index);

			long observer_channel_index = m_session->get_peer_observer_channel(local_host_peer_index);
			setup_view(local_host_peer_index, &membership->peers[local_host_peer_index], observer_channel_index);
		}
	}
	else
	{
		success = false;
	}

	return success;
}

long c_simulation_watcher::get_peer_index(long observer_channel_index)
{
	return NONE;
}
