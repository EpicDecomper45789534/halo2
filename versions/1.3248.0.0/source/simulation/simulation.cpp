#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "main/console.h"
#include "main/main_game.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_memory.h"
#include "networking/network_time.h"
#include "networking/replication/replication_entity_manager_view.h"
#include "networking/replication/replication_event_manager_view.h"
#include "networking/session/network_observer.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "saved_games/game_state_procs.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/simulation.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_type_collection.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_watcher.h"
#include "simulation/simulation_world.h"
#include "units/unit_control.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation.cpp"

enum e_simulation_abort_reason
{
	_simulation_abort_reason_stopped = 0,
	_simulation_abort_reason_reset_failed,
	_simulation_abort_reason_fatal_error,
	_simulation_abort_reason_lost_connection,
	_simulation_abort_reason_out_of_sync,
	_simulation_abort_reason_film_ended,
	k_simulation_abort_reason_count
};

/* ---------- types */

struct s_simulation_globals
{
	bool initialized;
	bool simulation_fatal_error;
	bool simulation_aborted;
	unsigned long simulation_aborted_timestamp;
	bool simulation_in_initial_state;
	bool simulation_reset_pending;
	bool simulation_reset_in_progress;
	bool gamestate_load_in_progress;
	c_simulation_world *world;
	c_simulation_watcher *watcher;
	c_simulation_type_collection *type_collection;
};

/* ---------- globals */

char const *g_simulation_abort_reason_strings[k_simulation_abort_reason_count] =
{
	"stopped",
	"reset-failed",
	"fatal-error",
	"lost-connection",
	"out-of-sync",
	"film-ended"
};

bool g_simulation_status_world;
bool g_simulation_status_views;
bool g_simulation_disable_replicated_aim_assist;
long g_simulation_bandwidth_eater;
bool g_simulation_entity_validate;
s_status_line g_simulation_world_status_line;
s_status_line g_simulation_view_status_lines[k_simulation_world_maximum_views];
s_status_line g_simulation_view_send_status_lines[k_simulation_world_maximum_views];

static s_simulation_globals simulation_globals;

/* ---------- public code */

bool simulation_aborted()
{
	return simulation_globals.initialized && simulation_globals.simulation_aborted;
}

/* Only game_results.cpp asks for it, the name is ours. */

c_simulation_world *simulation_get_world()
{
	match_assert(THIS_FILE, 673, simulation_globals.initialized);
	match_assert(THIS_FILE, 674, simulation_globals.world);
	match_assert(THIS_FILE, 675, simulation_globals.world->exists());

	return simulation_globals.world;
}

c_simulation_type_collection *simulation_get_type_collection()
{
	match_assert(THIS_FILE, 695, simulation_globals.initialized);
	match_assert(THIS_FILE, 696, simulation_globals.type_collection);

	return simulation_globals.type_collection;
}

bool simulation_in_progress()
{
	bool in_progress = false;

	if (simulation_globals.initialized)
	{
		in_progress = game_in_progress();
		in_progress = in_progress && game_get_active_structure_bsp_index() != NONE;
		in_progress = in_progress && !simulation_globals.simulation_aborted;

		match_assert(THIS_FILE, 945, simulation_globals.world);
		in_progress = in_progress && simulation_globals.world->get_state() == _simulation_world_state_active;
	}

	return in_progress;
}

void simulation_process_input(unsigned long user_action_mask, player_action const *user_actions)
{
	match_assert(THIS_FILE, 1001, simulation_globals.initialized);
	match_assert(THIS_FILE, 1002, simulation_globals.world);
	match_assert(THIS_FILE, 1003, game_in_progress());

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
	{
		simulation_globals.world->process_input(user_action_mask, user_actions);
	}
}

void simulation_process_actor_control(long simulation_actor_index, unit_control_data const *actor_control)
{
	match_assert(THIS_FILE, 1019, simulation_globals.initialized);
	match_assert(THIS_FILE, 1020, simulation_globals.world);
	match_assert(THIS_FILE, 1021, game_in_progress());

	if (!simulation_globals.simulation_aborted && simulation_globals.world->exists())
	{
		simulation_globals.world->process_actor_control(simulation_actor_index, actor_control);
	}
}

void simulation_notify_channel_closure(void *simulation_context)
{
	c_simulation_view *view = (c_simulation_view *)simulation_context;

	match_assert(THIS_FILE, 1425, view!=NULL);
	view->notify_closed();
}

void simulation_add_view_to_world(long view_type, s_machine_identifier const *remote_machine_identifier, long remote_machine_index, char const *remote_machine_name)
{
	c_simulation_view *view;
	c_simulation_distributed_view *distributed_view;
	long view_datum_index = network_memory_allocate_simulation_view(&view, &distributed_view);

	if (view_datum_index != NONE)
	{
		match_assert(THIS_FILE, 1445, view);
		match_assert(THIS_FILE, 1446, simulation_globals.world);

		view->initialize_view(view_datum_index, view_type, distributed_view, remote_machine_identifier, remote_machine_index, remote_machine_name);
		view->attach_to_world(simulation_globals.world);
	}
}

bool simulation_get_machine_is_host(s_machine_identifier const *machine_identifier)
{
	match_assert(THIS_FILE, 1595, simulation_globals.watcher);

	return simulation_globals.watcher->get_machine_is_host(machine_identifier);
}

bool simulation_get_machine_connectivity(s_machine_identifier const *machine_identifier)
{
	match_assert(THIS_FILE, 1603, simulation_globals.watcher);

	return simulation_globals.watcher->get_machine_connectivity(machine_identifier);
}

void simulation_debug_render()
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 2122, simulation_globals.world);
		simulation_globals.world->debug_render();
	}
}

void simulation_describe_status(char *buffer, long buffer_length)
{
	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 2136, simulation_globals.watcher);
		simulation_globals.watcher->describe_status(buffer, buffer_length);
	}
	else
	{
		csstrnzcpy(buffer, "", buffer_length);
	}
}

e_simulation_status simulation_get_status()
{
	e_simulation_status status = _simulation_state_unknown;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 2154, simulation_globals.watcher);
		status = simulation_globals.watcher->describe_status_simple();
	}

	return status;
}




c_simulation_view *simulation_get_remote_view_by_channel(long channel_index)
{
	c_simulation_view *view = NULL;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1408, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			view = simulation_globals.world->get_view_by_channel(channel_index);
		}
	}

	return view;
}
