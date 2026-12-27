#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_handler_in_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_joining.h"
#include "networking/logic/life_cycle/life_cycle_handler_matchmaking.h"
#include "networking/logic/life_cycle/life_cycle_handler_none.h"
#include "networking/logic/life_cycle/life_cycle_handler_post_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_pre_game.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_game.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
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
};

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
