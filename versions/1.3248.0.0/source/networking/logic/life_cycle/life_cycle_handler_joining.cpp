#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle_manager.h"
#include "game/game.h"
#include "interface/user_interface_guide.h"
#include "networking/locator/network_locator_search.h"
#include "life_cycle_handler_joining.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_session.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_joining.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_joining::initialize(c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_joining,
		requires_squad_session);
	m_join_result = _life_cycle_join_result_generic_error;
	m_find_online_friend_task_index = NONE;
	m_query_session_qos_index = NONE;
	m_remote_join_data_valid = false;
	m_find_session_in_progress = false;
	m_joining_via_invite = false;
	m_session_search_started = false;
	m_join_complete = false;
	m_last_migration_start_request_time = 0;
	m_migration_started = false;
	m_squadless_join_initiated = false;
	m_join_aborted = false;
	m_last_migration_abort_request_time = 0;
}

void c_life_cycle_state_handler_joining::dispose()
{
	cleanup();
	c_life_cycle_state_handler::dispose();
}

/* the invitation knows only the virtual couch: look for the game that its players are in */

void c_life_cycle_state_handler_joining::update_squadless_join_initiation()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 687, active_squad_session->disconnected());
	match_assert(THIS_FILE, 688, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 689, !m_squadless_join_initiated);
	match_assert(THIS_FILE, 690, m_remote_join_data_valid);

	if (initiate_join(false, true))
	{
		m_squadless_join_initiated = true;
	}
}

void c_life_cycle_state_handler_joining::update_squadless_join()
{
	if (m_join_aborted)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: join aborted"));
		m_join_result = _life_cycle_join_result_aborted;
	}
	else if (!m_remote_join_data_valid)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: join failed, no longer part of squad session"));
		m_join_result = _life_cycle_join_result_aborted;
	}
	else
	{
		if (!m_squadless_join_initiated)
		{
			update_squadless_join_initiation();
		}
		if (m_squadless_join_initiated)
		{
			update_squadless_join_completion();
		}
	}
}

void c_life_cycle_state_handler_joining::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 899, entry_data_size==0);
	match_assert(THIS_FILE, 900, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_migration_wait_start_time = 0;
	m_migration_disband_start_time = 0;
	m_join_result = _life_cycle_join_result_in_progress;
	match_assert(THIS_FILE, 908, m_query_session_qos_index==NONE);
	NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: enter join state"));
}

void c_life_cycle_state_handler_joining::exit(c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
	NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: exit join state to '%s'", to->get_state_string()));
	cleanup();
}
