#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle/life_cycle_manager.h"
#include "life_cycle/life_cycle_handler_between_game.h"
#include "life_cycle/life_cycle_handler_in_game.h"
#include "life_cycle/life_cycle_handler_joining.h"
#include "networking/logic/life_cycle/life_cycle_handler_matchmaking.h"
#include "networking/logic/life_cycle/life_cycle_handler_none.h"
#include "networking/logic/life_cycle/life_cycle_handler_post_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_pre_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_game.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\network_life_cycle.cpp"

/* ---------- types */

struct s_network_life_cycle_globals
{
	bool initialized;
	c_life_cycle_state_manager state_manager;
	c_life_cycle_state_handler_none state_handler_none;
	c_life_cycle_state_handler_pre_game state_handler_pre_game;
	c_life_cycle_state_handler_start_game state_handler_start_game;
	c_life_cycle_state_handler_in_game state_handler_in_game;
	c_life_cycle_state_handler_post_game state_handler_post_game;
	c_life_cycle_state_handler_joining state_handler_joining;
	c_life_cycle_state_handler_matchmaking state_handler_matchmaking;
	c_life_cycle_state_handler_between_game state_handler_between_game;
};

static_assert(sizeof(c_life_cycle_state_manager) == 0x80);
static_assert(sizeof(c_life_cycle_state_handler_joining) == 0x1438);
static_assert(sizeof(c_life_cycle_state_handler_matchmaking) == 0x330);

/* ---------- globals */

static s_network_life_cycle_globals life_cycle_globals;

/* ---------- prototypes */

bool network_life_cycle_create_local_squad(
	long squad_session_class,
	bool server_hosted,
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *key,
	wchar_t const *session_name);

/* ---------- code */

bool network_life_cycle_create_offline_squad()
{
	return network_life_cycle_create_local_squad(_network_session_class_offline, false, NULL, NULL, NULL);
}

void network_life_cycle_join_invited_session(
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key,
	s_transport_secure_address const *host_address,
	long local_player_count,
	s_player_identifier const *local_players,
	wchar_t const *const *local_player_names,
	bool from_message)
{
	network_session_class_set_active(_network_session_class_xbox_live, true);
	life_cycle_globals.state_handler_joining.join_session(true, session_id, session_key, host_address, NULL, local_player_count, local_players, local_player_names, from_message);
}

void network_life_cycle_join_session(
	s_transport_secure_identifier const *session_id,
	s_transport_secure_key const *session_key,
	s_transport_secure_address const *host_address,
	s_network_squad_status_data const *squad_status,
	long local_player_count,
	s_player_identifier const *local_players,
	wchar_t const *const *local_player_names)
{
	network_session_class_set_active(_network_session_class_xbox_live, true);
	life_cycle_globals.state_handler_joining.join_session(false, session_id, session_key, host_address, squad_status, local_player_count, local_players, local_player_names, false);
}

e_life_cycle_state network_life_cycle_get_state();

bool network_life_cycle_game_is_in_progress()
{
	bool game_in_progress = false;
	if (network_life_cycle_get_state() == _life_cycle_state_in_game)
	{
		game_in_progress = true;
	}

	return game_in_progress;
}

void network_life_cycle_update()
{
	if (life_cycle_globals.initialized)
	{
		life_cycle_globals.state_manager.update();
		life_cycle_globals.state_handler_matchmaking.update_matchmaker();
	}
}

bool network_life_cycle_initiate_matchmaking()
{
	match_assert(THIS_FILE, 358, life_cycle_globals.initialized);
	return life_cycle_globals.state_handler_matchmaking.begin();
}

void network_life_cycle_abort_matchmaking()
{
	match_assert(THIS_FILE, 365, life_cycle_globals.initialized);
	life_cycle_globals.state_handler_matchmaking.abort();
}

long network_life_cycle_get_matchmaking_status()
{
	match_assert(THIS_FILE, 372, life_cycle_globals.initialized);
	return life_cycle_globals.state_handler_matchmaking.get_status();
}

bool network_life_cycle_matchmaking_in_progress()
{
	match_assert(THIS_FILE, 379, life_cycle_globals.initialized);
	return life_cycle_globals.state_handler_matchmaking.in_progress();
}

bool network_life_cycle_matchmaking_failed()
{
	match_assert(THIS_FILE, 386, life_cycle_globals.initialized);
	return life_cycle_globals.state_handler_matchmaking.failed();
}

bool network_life_cycle_matchmaking_aborted()
{
	match_assert(THIS_FILE, 393, life_cycle_globals.initialized);
	return life_cycle_globals.state_handler_matchmaking.aborted();
}

bool network_life_cycle_matchmaking_succeeded()
{
	match_assert(THIS_FILE, 400, life_cycle_globals.initialized);
	return life_cycle_globals.state_handler_matchmaking.succeeded();
}

bool network_life_cycle_initialize(
	c_network_message_gateway *message_gateway,
	c_network_observer *observer,
	c_network_session_manager *session_manager,
	c_network_session *squad_session_one,
	c_network_session *squad_session_two)
{
	match_assert(THIS_FILE, 72, !life_cycle_globals.initialized);
	match_assert(THIS_FILE, 73, squad_session_one && squad_session_two);

	life_cycle_globals.state_manager.initialize(
		message_gateway,
		observer,
		session_manager,
		squad_session_one,
		squad_session_two);
	life_cycle_globals.state_handler_none.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_pre_game.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_start_game.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_in_game.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_post_game.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_joining.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_matchmaking.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.state_handler_between_game.initialize(&life_cycle_globals.state_manager);
	life_cycle_globals.initialized = true;

	return life_cycle_globals.initialized;
}

void network_life_cycle_dispose()
{
	life_cycle_globals.state_handler_none.dispose();
	life_cycle_globals.state_handler_pre_game.dispose();
	life_cycle_globals.state_handler_start_game.dispose();
	life_cycle_globals.state_handler_in_game.dispose();
	life_cycle_globals.state_handler_post_game.dispose();
	life_cycle_globals.state_handler_joining.dispose();
	life_cycle_globals.state_handler_matchmaking.dispose();
	life_cycle_globals.state_handler_between_game.dispose();
	life_cycle_globals.state_manager.dispose();
	life_cycle_globals.initialized = false;
}

void network_life_cycle_join_game(
	s_network_squad_status_data const *squad_status,
	long local_player_count,
	s_player_identifier const *local_players,
	wchar_t const *const *local_player_names)
{
	network_session_class_set_active(network_session_class_is_online(squad_status->session_class) ? _network_session_class_xbox_live : _network_session_class_system_link, true);
	life_cycle_globals.state_handler_joining.join_game(squad_status, local_player_count, local_players, local_player_names);
}

bool network_life_cycle_is_join_in_progress()
{
	bool result = false;

	if (life_cycle_globals.initialized &&
		life_cycle_globals.state_manager.get_current_state() == _life_cycle_state_joining)
	{
		result = true;
	}

	return result;
}

void network_life_cycle_join_abort()
{
	if (network_life_cycle_is_join_in_progress())
	{
		life_cycle_globals.state_handler_joining.join_abort();
	}
}

e_life_cycle_state network_life_cycle_get_state()
{
	e_life_cycle_state life_cycle_state = _life_cycle_state_none;

	if (life_cycle_globals.initialized)
	{
		life_cycle_state = life_cycle_globals.state_manager.get_current_state();
	}

	return life_cycle_state;
}

bool network_life_cycle_in_squad_session(c_network_session **session)
{
	bool in_squad_session = false;

	if (life_cycle_globals.initialized)
	{
		c_network_session *squad_session = life_cycle_globals.state_manager.get_active_squad_session();
		if (!squad_session->disconnected())
		{
			if (session != NULL)
			{
				*session = squad_session;
			}
			in_squad_session = true;
		}
	}

	return in_squad_session;
}

bool network_life_cycle_in_game_session(c_network_session **session)
{
	return network_life_cycle_in_squad_session(session);
}

bool network_life_cycle_in_session(c_network_session **session)
{
	bool in_session = false;

	switch (network_life_cycle_get_state())
	{
	case _life_cycle_state_pre_game:
	case _life_cycle_state_start_game:
	case _life_cycle_state_in_game:
	case _life_cycle_state_post_game:
	case _life_cycle_state_joining:
	case _life_cycle_state_between_game:
		in_session = network_life_cycle_in_squad_session(session);
		break;
	}

	return in_session;
}

bool network_life_cycle_get_observer(c_network_observer **observer)
{
	bool success = false;

	if (life_cycle_globals.initialized)
	{
		match_assert(THIS_FILE, 620, observer);
		*observer = life_cycle_globals.state_manager.get_observer();
		success = true;
	}

	return success;
}

e_life_cycle_join_result network_life_cycle_join_result()
{
	return life_cycle_globals.state_handler_joining.get_join_result();
}
