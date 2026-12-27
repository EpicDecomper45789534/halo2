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
