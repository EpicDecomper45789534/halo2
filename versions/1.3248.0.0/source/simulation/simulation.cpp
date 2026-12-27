#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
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
	bool simulation_reset_in_progress;
	bool simulation_reset_pending;
	bool gamestate_load_in_progress;
	bool save_and_exit_pending;
	c_simulation_world *world;
	c_simulation_watcher *watcher;
	c_simulation_type_collection *type_collection;
};

/* ---------- prototypes */

void simulation_clear_errors();
void simulation_describe_status(char *buffer, long buffer_length);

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

void simulation_notify_gamestate_flush(long game_state_proc_flags)
{
	if (simulation_globals.initialized && !TEST_FLAG(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		match_assert(THIS_FILE, 585, simulation_globals.world);
		simulation_globals.world->notify_gamestate_flush();
	}
}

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

bool simulation_aborted()
{
	return simulation_globals.initialized && simulation_globals.simulation_aborted;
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

void simulation_fatal_error()
{
	match_assert(THIS_FILE, 1379, simulation_globals.initialized);

	NETWORK_EVENT(_network_event_level_error, ("networking:simulation:global: fatal error raised at time [%d]", game_time_get()));

	simulation_globals.simulation_fatal_error = true;
}

void simulation_clear_errors()
{
	match_assert(THIS_FILE, 1390, simulation_globals.initialized);

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:global: clearing pending errors"));

	simulation_globals.simulation_aborted = false;
	simulation_globals.simulation_fatal_error = false;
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

void simulation_remove_view_from_world(c_simulation_view *view)
{
	if (view)
	{
		if (view->exists())
		{
			if (view->get_observer_channel() != NONE)
			{
				view->detach_observer_channel();
			}

			if (view->get_world())
			{
				view->detach_from_world();
			}

			view->destroy_view();
		}

		network_memory_delete_simulation_view(view);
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

/* Only game_results.cpp asks for it, the name is ours. */
bool simulation_get_machine_bandwidth_events(s_machine_identifier const *machine_identifier, long bandwidth_event_type_count, long *bandwidth_event_counters)
{
	bool success = false;

	if (simulation_globals.initialized)
	{
		match_assert(THIS_FILE, 1666, simulation_globals.world);
		if (simulation_globals.world->exists())
		{
			c_simulation_view *view = simulation_globals.world->get_client_view_by_machine_identifier(machine_identifier);

			if (view && view->get_bandwidth_events(bandwidth_event_type_count, bandwidth_event_counters))
			{
				success = true;
			}
		}
	}

	return success;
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

void simulation_abort_immediate(e_simulation_abort_reason abort_reason);

void simulation_end(long reason)
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation: ending simulation [reason %d]", reason));
	simulation_abort_immediate(static_cast<e_simulation_abort_reason>(reason));
}

void simulation_update_dispose(struct simulation_update *update)
{
	match_assert(THIS_FILE, 1146, update);
	c_simulation_world::dispose_update(update);
}

void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_profile_section_scoped
{
public:
	explicit c_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_profile_section_scoped()
	{
		profile_exit();
	}
};

void simulation_build_machine_update(bool *machine_update_valid, simulation_machine_update *machine_update)
{
	c_profile_section_scoped profile(L"sim_build_machine_update");

	match_assert(THIS_FILE, 1159, simulation_globals.initialized);
	match_assert(THIS_FILE, 1160, simulation_globals.world);
	match_assert(THIS_FILE, 1161, simulation_globals.world->runs_simulation());
	match_assert(THIS_FILE, 1162, simulation_globals.watcher);
	match_assert(THIS_FILE, 1163, game_in_progress());
	simulation_globals.watcher->generate_machine_update(machine_update_valid, machine_update);
}

void simulation_queue_player_update(simulation_player_update const *player_update);

void simulation_build_player_updates()
{
	long player_update_count = 0;
	simulation_player_update player_updates[k_maximum_simulation_player_updates];

	match_assert(THIS_FILE, 1177, simulation_globals.initialized);
	match_assert(THIS_FILE, 1178, simulation_globals.world);
	match_assert(THIS_FILE, 1179, simulation_globals.world->runs_simulation());
	match_assert(THIS_FILE, 1180, simulation_globals.watcher);
	match_assert(THIS_FILE, 1181, game_in_progress());
	simulation_globals.watcher->generate_player_updates(&player_update_count, NUMBEROF(player_updates), player_updates);
	for (long i = 0; i < player_update_count; i++)
	{
		simulation_queue_player_update(&player_updates[i]);
	}
}

bool simulation_save_and_exit_pending()
{
	return simulation_globals.save_and_exit_pending;
}

void simulation_set_save_and_exit_pending(bool pending)
{
	simulation_globals.save_and_exit_pending = pending;
}

void players_notify_simulation_going_active();

void simulation_notify_going_active()
{
	if (game_is_campaign() && game_is_cooperative())
	{
		players_notify_simulation_going_active();
	}
}

void simulation_notify_reset_complete()
{
	if (!game_is_playback())
	{
		match_assert(THIS_FILE, 398, simulation_globals.simulation_reset_in_progress);
		if (simulation_globals.world->is_authority())
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation: not calling send_player_acknowledgements() on reset complete as we have become the authority"));
		}
		else
		{
			simulation_globals.world->send_player_acknowledgements(true);
		}
	}
	simulation_globals.simulation_reset_in_progress = false;
}

void simulation_queue_game_global_event(long event_type);
void simulation_queue_gamestates_delete_insert(c_static_flags<2048> const *gamestate_clear_data);
void simulation_gamestate_entities_build_delete_flags(c_static_flags<2048> *flags);
static void simulation_reset_immediate();

bool simulation_reset_in_progress()
{
	return simulation_globals.simulation_reset_in_progress;
}

void simulation_reset()
{
	match_assert(THIS_FILE, 355, simulation_globals.world);
	match_assert(THIS_FILE, 356, !simulation_globals.world->is_authority());

	if (simulation_globals.simulation_in_initial_state)
	{
		simulation_globals.simulation_in_initial_state = false;
	}
	else
	{
		simulation_reset_immediate();
	}
}

static void simulation_reset_immediate()
{
	match_assert(THIS_FILE, 1786, simulation_globals.initialized);
	if (simulation_globals.simulation_reset_in_progress)
	{
		NETWORK_EVENT(_network_event_level_message, ("networking:simulation: calling simulation_reset_immediate() with a simulation reset already in progress"));
	}
	simulation_globals.simulation_reset_in_progress = true;

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation: resetting simulation world"));
	match_assert(THIS_FILE, 1798, simulation_globals.world);
	simulation_globals.world->reset_world();
	if (simulation_globals.world->runs_simulation())
	{
		simulation_queue_game_global_event(4);
		c_static_flags<2048> gamestate_clear_data;
		simulation_gamestate_entities_build_delete_flags(&gamestate_clear_data);
		simulation_queue_gamestates_delete_insert(&gamestate_clear_data);
		simulation_queue_game_global_event(6);
	}
	else
	{
		simulation_globals.simulation_reset_in_progress = false;
	}
}
