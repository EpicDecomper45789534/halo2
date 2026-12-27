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
