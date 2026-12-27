#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/texture_cache.h"
#include "game/game.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "math/random_math.h"
#include "memory/data_compress.h"
#include "memory/ring_buffer.h"
#include "networking/delivery/network_channel.h"
#include "networking/messages/network_message_type_collection.h"
#include "networking/messages/network_messages.h"
#include "networking/messages/network_messages_simulation_synchronous.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/replication/replication_scheduler.h"
#include "networking/session/network_observer.h"
#include "networking/transport/transport.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_view_telemetry.h"
#include "simulation/simulation_world.h"

/* ---------- constants */

#undef memset

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_view.cpp"

enum
{
	k_synchronous_client_maximum_block_milliseconds = 2000,
	k_synchronous_catchup_maximum_gamestate_block_size = 1024
};

/* ---------- types */

enum e_synchronous_catchup_item_type
{
	_synchronous_catchup_item_join = 0,
	_synchronous_catchup_item_gamestate,
	_synchronous_catchup_item_update,
	k_synchronous_catchup_item_type_count
};

struct s_synchronous_catchup_item_header
{
	short item_type;
	short item_size;
	long item_value;
};

/* ---------- globals */

char const *g_simulation_view_reason_strings[k_simulation_view_reason_count] =
{
	"none",
	"disconnected",
	"out-of-sync",
	"failed-to-join",
	"blocking",
	"catchup-fail",
	"ended",
	"mode-error",
	"player-error",
	"replication-entity",
	"replication-event",
	"replication-game-results",
	"no-longer-authority"
};

/* ---------- public code */

char const *c_simulation_view::get_view_description() const
{
	char const *description = NULL;
	csnzprintf(m_view_description, NUMBEROF(m_view_description), "v%d/m%d/%s", m_world_view_index, m_remote_machine_index, m_remote_machine_name);
	description = m_view_description;
	return description;
}

void c_simulation_view::observer_channel_waiting_on_backlog(long message_type)
{
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 459, m_observer!=NULL);
		m_observer->observer_channel_set_waiting_on_backlog(_network_observer_owner_simulation, m_observer_channel_index, message_type);
	}
}

bool c_simulation_view::get_bandwidth_events(long bandwidth_event_type_count, long *bandwidth_event_counters) const
{
	bool success = false;
	if (m_observer_channel_index != NONE)
	{
		match_assert(THIS_FILE, 475, m_observer!=NULL);
		m_observer->observer_channel_get_bandwidth_events(_network_observer_owner_simulation, m_observer_channel_index, bandwidth_event_type_count, bandwidth_event_counters);
		success = true;
	}
	return success;
}

#ifdef DEBUG
void c_simulation_view::no_longer_authority()
{
	match_assert(THIS_FILE, 524, exists());

	NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view %s is no longer the authority"));

	kill_view(_simulation_view_reason_no_longer_authority);
}
#endif

void c_simulation_view::failed_to_join()
{
	match_assert(THIS_FILE, 557, exists());
	match_assert(THIS_FILE, 558, is_client_view());
	match_assert(THIS_FILE, 559, m_world!=NULL);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s failed to join remote authority, dying", get_view_description()));

	kill_view(_simulation_view_reason_failed_to_join);
}

unsigned long c_simulation_view::get_acknowledged_player_mask() const
{
	match_assert(THIS_FILE, 978, exists());
	match_assert(THIS_FILE, 979, is_client_view());
	match_assert(THIS_FILE, 980, established());

	return m_simulation_player_acknowledged_mask;
}

void c_simulation_view::force_unacknowledge_player(long player_index)
{
	match_assert(THIS_FILE, 989, exists());
	match_assert(THIS_FILE, 990, is_client_view());
	match_assert(THIS_FILE, 991, established());
	match_assert(THIS_FILE, 995, m_world);
	match_assert(THIS_FILE, 996, !TEST_BIT(m_world->get_player_active_mask(), player_index));
	match_assert(THIS_FILE, 998, player_index>=0 && player_index<k_maximum_players);

	SET_BIT(m_simulation_player_acknowledged_mask, player_index, false);
	m_world->verify_player_activation();
}

long c_simulation_view::synchronous_client_get_acknowledged_update_number()
{
	match_assert(THIS_FILE, 1628, exists());
	match_assert(THIS_FILE, 1629, m_view_type==_simulation_view_type_synchronous_to_remote_client);

	return m_synchronous_acknowledged_update_number;
}

bool c_simulation_view::distributed_join_initiate()
{
	match_assert(THIS_FILE, 2285, is_distributed());
	match_assert(THIS_FILE, 2286, m_distributed_view);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s distributed-join initiated", get_view_description()));

	m_distributed_view->m_entity_view.start_replication();
	return true;
}

void c_simulation_view::distributed_join_terminate()
{
	match_assert(THIS_FILE, 2350, is_distributed());
	match_assert(THIS_FILE, 2351, m_distributed_view);

	if (m_distributed_view->m_entity_view.is_replicating())
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s distributed-join terminated", get_view_description()));

		m_distributed_view->m_entity_view.stop_replication();
	}
}

c_replication_control_view *c_simulation_view::get_control_view()
{
	match_assert(THIS_FILE, 2367, exists());
	match_assert(THIS_FILE, 2369, m_view_type==_simulation_view_type_distributed_to_remote_authority || m_view_type==_simulation_view_type_distributed_to_remote_client);
	match_assert(THIS_FILE, 2370, m_distributed_view);

	return &m_distributed_view->m_control_view;
}

void c_game_results_replicator::initialize(c_simulation_view *view)
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: game results replicator being initialized"));

	match_assert(THIS_FILE, 2399, view!=NULL);

	m_view = view;
	m_receiving_updates = false;
	m_sending_updates = false;
	m_fatal_error = false;
}

void c_game_results_replicator::destroy()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: game results replicator being destroyed"));

	match_assert(THIS_FILE, 2414, !m_sending_updates);
	match_assert(THIS_FILE, 2415, !m_receiving_updates);
}

void c_game_results_replicator::stop_sending_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: stopping the sending of game result updates"));

	match_assert(THIS_FILE, 2534, m_sending_updates);

	m_sending_updates = false;
}

void c_game_results_replicator::stop_receiving_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: stoping the reception of game result updates"));

	game_results_stop_updating();
	match_assert(THIS_FILE, 2565, m_receiving_updates);

	m_receiving_updates = false;
}

bool c_game_results_replicator::handle_update(long update_number, s_game_results_incremental_update const *incremental_update)
{
	bool success = false;

	if (m_receiving_updates)
	{
		if (update_number == 0 || update_number == m_update_number)
		{
			NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: handle_update: view %s handling game result incremental update %d", m_view->get_view_description(), update_number));

			game_results_apply_incremental_update(&m_game_results_incremental, incremental_update);
			game_results_set_incremental(&m_game_results_incremental);
			m_update_number = update_number + 1;
			success = true;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: handle_update: view [%s] can not handle game result incremental update, expected update [%d] but received [%d]", m_view->get_view_description(), m_update_number, update_number));

			m_fatal_error = true;
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view:game-results:handle_update: view [%s] not receiving updates", m_view->get_view_description()));
	}

	return success;
}

char const *c_simulation_view::get_death_reason_string(long death_reason)
{
	char const *reason_string = "<unknown>";
	if (death_reason >= _simulation_view_reason_none && death_reason < k_simulation_view_reason_count)
	{
		reason_string = g_simulation_view_reason_strings[death_reason];
	}
	return reason_string;
}

char const *c_simulation_view::get_type_string(long view_type)
{
	char const *type_string = "<unknown>";
	switch (view_type)
	{
	case _simulation_view_type_none:
		type_string = "none";
		break;
	case _simulation_view_type_synchronous_to_remote_authority:
		type_string = "sync-to-server";
		break;
	case _simulation_view_type_synchronous_to_remote_client:
		type_string = "sync-to-client";
		break;
	case _simulation_view_type_distributed_to_remote_authority:
		type_string = "dist-to-server";
		break;
	case _simulation_view_type_distributed_to_remote_client:
		type_string = "dist-to-client";
		break;
	}
	return type_string;
}

bool c_simulation_view::handle_player_acknowledge(unsigned long player_valid_mask, unsigned long player_in_game_mask, s_player_identifier const *player_identifiers)
{
	bool handled = false;

	match_assert(THIS_FILE, 1014, player_identifiers);
	match_assert(THIS_FILE, 1015, exists());
	match_assert(THIS_FILE, 1016, m_world!=NULL);
	match_assert(THIS_FILE, 1017, is_client_view());

	if (established())
	{
		long player_index;
		unsigned long previous_acknowledged_mask = m_simulation_player_acknowledged_mask;
		unsigned long acknowledged_mask = 0;
		for (player_index = 0; player_index < k_maximum_players; player_index++)
		{
			if (TEST_BIT(player_valid_mask, player_index) && TEST_BIT(player_in_game_mask, player_index) && m_world->player_is_in_game(player_index, &player_identifiers[player_index]))
			{
				SET_BIT(acknowledged_mask, player_index, true);
			}
		}

		if (client_in_game())
		{
			unsigned long player_active_mask = m_world->get_player_active_mask();
			if (TEST_MASK(player_active_mask, ~acknowledged_mask))
			{
				NETWORK_EVENT(_network_event_level_error, ("networking:simulation:view: view [%s] player-acknowledge exists/ingame [0x%04X]/[0x%04X]: ack [0x%04X] -> [0x%04X] unacknowledges active players (host exists/ingame/active [0x%04X]/[0x%04X]/[0x%04X]), view must die", get_view_description(), player_valid_mask, player_in_game_mask, previous_acknowledged_mask, acknowledged_mask, m_world->get_player_exists_mask(), m_world->get_player_in_game_mask(), m_world->get_player_active_mask()));
				kill_view(_simulation_view_reason_player_activation_error);
			}
		}

		m_simulation_player_acknowledged_mask = acknowledged_mask;
		m_world->verify_player_activation();

		NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: view %s player-acknowledge exists/ingame 0x%04X/0x%04X: ack %s/0x%04X -> %s/0x%04X (host exists/ingame/active 0x%04X/0x%04X/0x%04X)",
			get_view_description(),
			player_valid_mask,
			player_in_game_mask,
			client_in_game() ? "ingame" : "joining",
			previous_acknowledged_mask,
			!established() ? "dying" : (m_world->view_has_acknowledged_active_players(this) ? "ready" : "pending"),
			acknowledged_mask,
			m_world->get_player_exists_mask(),
			m_world->get_player_in_game_mask(),
			m_world->get_player_active_mask()));

		handled = true;
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:view: view %s ignoring player-acknowledge 0x%04X/0x%04X, not established (mode %d/%d remote %d/%d)", get_view_description(), player_valid_mask, player_in_game_mask, m_view_establishment_mode, m_view_establishment_identifier, m_remote_establishment_mode, m_remote_establishment_identifier));
	}

	return handled;
}

void c_simulation_view::get_statistics(s_simulation_view_statistics *statistics)
{
	memset(statistics, 0, sizeof(*statistics));
	if (is_distributed())
	{
		match_assert(THIS_FILE, 2384, m_distributed_view);
		m_distributed_view->m_entity_view.get_statistics(&statistics->entity);
		m_distributed_view->m_event_view.get_statistics(&statistics->event);
	}
}

void c_game_results_replicator::handle_view_establishment(bool simulation_established)
{
	match_assert(THIS_FILE, 2423, m_view);
	match_assert(THIS_FILE, 2424, m_view->is_distributed());

	if (simulation_established)
	{
		match_assert(THIS_FILE, 2429, !m_sending_updates);
		match_assert(THIS_FILE, 2430, !m_receiving_updates);

		if (m_view->is_client_view())
		{
			start_sending_updates();
		}
		else
		{
			start_receiving_updates();
		}
	}
	else
	{
		if (m_sending_updates)
		{
			stop_sending_updates();
		}

		if (m_receiving_updates)
		{
			stop_receiving_updates();
		}

		match_assert(THIS_FILE, 2455, !m_sending_updates);
		match_assert(THIS_FILE, 2456, !m_receiving_updates);
	}
}

void c_game_results_replicator::start_receiving_updates()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:view: starting to receive game result updates"));

	match_assert(THIS_FILE, 2545, !m_receiving_updates);

	memset(&m_game_results_incremental, 0, sizeof(m_game_results_incremental));
	m_update_number = 0;
	game_results_start_updating();
	m_receiving_updates = true;
}

void c_game_results_replicator::start_sending_updates()
{
	NETWORK_EVENT(_network_event_level_status, ("networking:simulation:view: starting to send game result updates"));

	match_assert(THIS_FILE, 2515, !m_sending_updates);

	memset(&m_game_results_incremental, 0, sizeof(m_game_results_incremental));
	m_update_timestamp = NONE;
	m_update_number = 0;
	m_sending_updates = true;
}
