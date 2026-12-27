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
