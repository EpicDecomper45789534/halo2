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

#undef memcpy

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

void c_life_cycle_state_handler_joining::cleanup()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		m_join_result = _life_cycle_join_result_generic_error;
	}
	if (m_query_session_qos_index != NONE)
	{
		transport_qos_delete(m_query_session_qos_index);
		m_query_session_qos_index = NONE;
	}
	if (!target_squad_session->disconnected() && !target_squad_session->leaving_session())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:lifecycle:joining: cleanup(): leaving target squad"));
		target_squad_session->leave_session(false);
	}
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

void c_life_cycle_state_handler_joining::join_abort()
{
	if (m_join_result == _life_cycle_join_result_in_progress)
	{
		c_life_cycle_state_manager *manager = get_manager();
		c_network_session *active_squad_session = manager->get_active_squad_session();
		if (active_squad_session->disconnected() || active_squad_session->is_leader())
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: aborting join"));
			m_join_aborted = true;
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 372, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 373, !active_squad_session->disconnected());

	if (m_join_aborted)
	{
		if (active_squad_session->is_leader())
		{
			if (active_squad_session->session_mode() != _network_session_mode_idle)
			{
				request_migration_abort();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: join aborted"));
				m_join_result = _life_cycle_join_result_aborted;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:logic:join: join aborted but not the leader"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
	}
	else
	{
		switch (active_squad_session->session_mode())
		{
		case _network_session_mode_migration_start:
			update_migration_start();
			break;
		case _network_session_mode_migration_joining:
			update_migration_joining();
			break;
		case _network_session_mode_migration_waiting:
			update_migration_waiting();
			break;
		case _network_session_mode_migration_disbanding:
			update_migration_disbanding();
			break;
		default:
			if (!active_squad_session->is_leader())
			{
				if (active_squad_session->session_mode() == _network_session_mode_idle)
				{
					NETWORK_EVENT(_network_event_level_warning, ("networking:logic:join: join aborted, going back to idle"));
					m_join_result = _life_cycle_join_result_aborted;
				}
				else
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"networking:logic:join: join failed, active squad non-leader in non-migration mode %d",
						active_squad_session->session_mode()));
					m_join_result = _life_cycle_join_result_generic_error;
				}
			}
			else if (!m_migration_started)
			{
				request_migration_start();
			}
			else
			{
				NETWORK_EVENT(_network_event_level_warning, ("networking:logic:join: join failed, migration attempt failed"));
				m_join_result = _life_cycle_join_result_generic_error;
			}
			break;
		}
	}
}

void c_life_cycle_state_handler_joining::request_migration_abort()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 444, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 445, !active_squad_session->disconnected());
	match_assert(THIS_FILE, 446, active_squad_session->is_leader());

	if (active_squad_session->session_mode() != _network_session_mode_idle)
	{
		if (m_last_migration_abort_request_time == 0 ||
			network_time_since(m_last_migration_abort_request_time) > g_network_configuration.life_cycle.joining.request_migration_abort_retry_interval_msec)
		{
			active_squad_session->leader_request_mode_transition(_network_session_mode_idle);
			m_last_migration_abort_request_time = network_time_get();
		}
	}
}

void c_life_cycle_state_handler_joining::request_migration_start()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 465, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 466, !active_squad_session->disconnected());
	match_assert(THIS_FILE, 467, active_squad_session->is_leader());

	if (m_remote_join_data_valid &&
		active_squad_session->remote_session_join_data_valid(&m_remote_join_data))
	{
		if (active_squad_session->session_mode() != _network_session_mode_migration_start)
		{
			if (m_last_migration_start_request_time == 0 ||
				network_time_since(m_last_migration_start_request_time) > g_network_configuration.life_cycle.joining.request_migration_start_retry_interval_msec)
			{
				active_squad_session->leader_request_parameters_set_remote_join_data(&m_remote_join_data);
				active_squad_session->leader_request_mode_transition(_network_session_mode_migration_start);
				m_last_migration_start_request_time = network_time_get();
			}
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:logic:join: can not initiate migration, remote data is not valid"));
		m_join_result = _life_cycle_join_result_generic_error;
	}
}

void c_life_cycle_state_handler_joining::update_migration_start()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();

	match_assert(THIS_FILE, 495, active_squad_session->session_mode()==_network_session_mode_migration_start);
	match_assert(THIS_FILE, 496, m_join_result==_life_cycle_join_result_in_progress);
	match_assert(THIS_FILE, 497, !active_squad_session->disconnected());

	m_migration_started = true;

	if (active_squad_session->is_host())
	{
		if (active_squad_session->get_remote_session_join_data(&m_remote_join_data))
		{
			m_remote_join_data_valid = true;
			if (initiate_join(true, true))
			{
				active_squad_session->session_mode_transition(_network_session_mode_migration_joining);
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:logic:join: squad join attempt failed, unable to get remote join data"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration_joining()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	match_assert(THIS_FILE, 526, active_squad_session->session_mode()==_network_session_mode_migration_joining);

	m_migration_started = true;

	if (active_squad_session->is_host())
	{
		if (target_squad_session->disconnected())
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:logic:join: migration to remote session failed, join to not complete successfully"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
		else if (target_squad_session->established())
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: target session is established, waiting for peers to join"));
			active_squad_session->session_mode_transition(_network_session_mode_migration_waiting);
			m_migration_wait_start_time = network_time_get();
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration_waiting()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	m_migration_started = true;
	if (active_squad_session->session_mode() == _network_session_mode_migration_waiting)
	{
		if (active_squad_session->is_host())
		{
			if (!target_squad_session->established())
			{
				NETWORK_EVENT(_network_event_level_warning, ("networking:logic:join: joing to remote session failed while waiting"));
				m_join_result = _life_cycle_join_result_generic_error;
			}
			else
			{
				bool all_present = target_squad_session->all_players_are_present(active_squad_session);
				if (all_present)
				{
					NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: everyone made it, disbanding active session"));
					active_squad_session->session_mode_transition(_network_session_mode_migration_disbanding);
					m_migration_disband_start_time = network_time_get();
				}
				else if (network_time_since(m_migration_wait_start_time) > g_network_configuration.life_cycle.joining.network_session_migration_wait_timeout_msec)
				{
					NETWORK_EVENT(_network_event_level_warning, ("networking:logic:join: migration wait timeout reached, aborting migration"));
					m_join_result = _life_cycle_join_result_generic_error;
				}
			}
		}
		else if (target_squad_session->disconnected() &&
			active_squad_session->established() &&
			active_squad_session->get_remote_session_join_data(&m_remote_join_data))
		{
			long local_peer_index;
			s_network_session_membership const *membership = active_squad_session->get_session_membership(&local_peer_index, NULL);
			m_local_player_count = 0;
			for (long player_index = 0; player_index < k_maximum_players; player_index++)
			{
				if (TEST_BIT(membership->player_valid_flags, player_index))
				{
					s_network_session_player const *player = &membership->players[player_index];
					if (player->peer_index == local_peer_index)
					{
						memcpy(&m_local_players[m_local_player_count], &player->player_identifier, sizeof(s_player_identifier));
						m_local_player_count++;
					}
				}
			}
			m_remote_join_data_valid = true;
			initiate_join(false, false);
		}
	}
}

void c_life_cycle_state_handler_joining::update_migration_disbanding()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *active_squad_session = manager->get_active_squad_session();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	match_assert(THIS_FILE, 645, active_squad_session->session_mode()==_network_session_mode_migration_disbanding);

	m_migration_started = true;

	if (target_squad_session->established())
	{
		if (active_squad_session->is_host())
		{
			s_network_session_membership const *membership = active_squad_session->get_session_membership(NULL, NULL);
			bool timeout = network_time_since(m_migration_disband_start_time) > g_network_configuration.life_cycle.joining.network_session_migration_disband_timeout_msec;
			if (membership->peer_count == 1 || timeout)
			{
				if (timeout)
				{
					NETWORK_EVENT(_network_event_level_warning, (
						"networking:logic:join: migration disband timeout reached, forcing a switch (peer count=%d)",
						membership->peer_count));
				}
				m_join_complete = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:logic:join: join successfull, switching to target"));
			m_join_complete = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:logic:join: lost target session while disbanding"));
		m_join_result = _life_cycle_join_result_generic_error;
	}
}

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

void c_life_cycle_state_handler_joining::update_squadless_join_completion()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *target_squad_session = manager->get_target_squad_session();

	match_assert(THIS_FILE, 704, m_squadless_join_initiated);
	match_assert(THIS_FILE, 705, m_join_result==_life_cycle_join_result_in_progress);

	if (!target_squad_session->joining_session())
	{
		if (!target_squad_session->disconnected())
		{
			if (target_squad_session->established())
			{
				m_join_complete = true;
			}
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:logic:join: squadless join to remote squad failed"));
			m_join_result = _life_cycle_join_result_generic_error;
		}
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
