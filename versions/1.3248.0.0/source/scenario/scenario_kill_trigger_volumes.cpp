#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "scenario/scenario_kill_trigger_volumes.h"
#include "tag_files/tag_groups.h"

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\scenario\\scenario_kill_trigger_volumes.cpp"

/* ---------- types */

struct s_scenario_kill_trigger_volumes_state
{
	long inactive_volumes_bit_vector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO)];
	bool map_initialized;
};

/* ---------- globals */

static s_scenario_kill_trigger_volumes_state *g_scenario_kill_trigger_volumes_state;

/* ---------- public code */

void scenario_kill_trigger_volumes_initialize(void)
{
	match_assert(THIS_FILE, 29, g_scenario_kill_trigger_volumes_state==NULL);

	g_scenario_kill_trigger_volumes_state = (s_scenario_kill_trigger_volumes_state *)game_state_malloc("kill trigger volume state", NULL, sizeof(s_scenario_kill_trigger_volumes_state));
	g_scenario_kill_trigger_volumes_state->map_initialized = false;
}

void scenario_kill_trigger_volumes_dispose(void)
{
	match_assert(THIS_FILE, 41, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 42, !g_scenario_kill_trigger_volumes_state->map_initialized);

	g_scenario_kill_trigger_volumes_state = NULL;
}

void scenario_kill_trigger_volumes_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 64, g_scenario_kill_trigger_volumes_state!=NULL);
	match_assert(THIS_FILE, 65, g_scenario_kill_trigger_volumes_state->map_initialized);

	g_scenario_kill_trigger_volumes_state->map_initialized = false;
}
