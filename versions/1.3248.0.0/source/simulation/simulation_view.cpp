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

c_replication_control_view *c_simulation_view::get_control_view()
{
	match_assert(THIS_FILE, 2367, exists());
	match_assert(THIS_FILE, 2369, m_view_type==_simulation_view_type_distributed_to_remote_authority || m_view_type==_simulation_view_type_distributed_to_remote_client);
	match_assert(THIS_FILE, 2370, m_distributed_view);

	return &m_distributed_view->m_control_view;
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
