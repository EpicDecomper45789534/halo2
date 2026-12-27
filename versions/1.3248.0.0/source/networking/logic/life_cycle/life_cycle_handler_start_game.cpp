#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle_manager.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/players.h"
#include "math/random_math.h"
#include "memory/static_arrays.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_game.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_start_game.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_start_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_start_game,
		requires_squad_session);
}

void c_life_cycle_state_handler_start_game::dispose()
{
	c_life_cycle_state_handler::dispose();
}

bool c_life_cycle_state_handler_start_game::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending() && squad_session->established())
	{
		if (squad_session->session_mode() == _network_session_mode_in_game)
		{
			manager->request_state_change(_life_cycle_state_in_game, 0, NULL);
		}
		else if (squad_session->session_mode() == _network_session_mode_setup)
		{
			bool start_game = true;
			start_game = start_game && squad_session->is_host();
			start_game = start_game && setup_initial_participants(squad_session);
			start_game = start_game && check_host(squad_session, &m_require_random_delegation, &m_attempted_delegation);
			if (start_game)
			{
				squad_session->host_parameters_stop_countdown_timer();
				squad_session->session_mode_transition(_network_session_mode_in_game);
				handled = true;
			}
		}
		else
		{
			manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
		}
	}

	return handled;
}

void c_life_cycle_state_handler_start_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}

bool c_life_cycle_state_handler_start_game::check_host(
	c_network_session *session,
	bool *require_random_delegation,
	bool *attempted_delegation)
{
	bool start_game = false;
	match_assert(THIS_FILE, 150, require_random_delegation!=NULL);
	match_assert(THIS_FILE, 151, attempted_delegation!=NULL);
	if (session->is_host())
	{
		bool allow_host_delegation = true;
		if (!network_bandwidth_get_online_network_environment())
		{
			allow_host_delegation = false;
		}
		if (session->is_dedicated())
		{
			allow_host_delegation = false;
		}
		if (network_globals.skip_host_delegation)
		{
			allow_host_delegation = false;
		}
		if (allow_host_delegation)
		{
			if (session->delegating_host())
			{
				start_game = false;
			}
			else if (!session->host_established())
			{
				start_game = false;
			}
			else if (*attempted_delegation)
			{
				start_game = true;
			}
			else
			{
				bool require_random_peer = *require_random_delegation;
				*require_random_delegation = false;
				*attempted_delegation = true;
				if (session->host_delegate_host(NONE, require_random_peer))
				{
					NETWORK_EVENT(_network_event_level_message, ("logic:session: attempting to delegated host"));
					start_game = false;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_error, ("logic:session: failed to delegate host"));
					start_game = true;
				}
			}
		}
		else
		{
			start_game = true;
		}
	}
	else
	{
		*attempted_delegation = false;
		start_game = false;
	}

	return start_game;
}
