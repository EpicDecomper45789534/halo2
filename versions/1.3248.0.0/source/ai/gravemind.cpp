#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/gravemind.h"
#include "ai/props.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_dialogue.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\gravemind.cpp"

enum
{
	k_maximum_gravemind_ticks = 5000,
	k_gravemind_death_threshold = 3,
	k_gravemind_scream_slot_count = 3
};

static real const k_gravemind_death_reset_time = 10.0f;

/* ---------- types */

struct s_gravemind
{
	short state;
	short state_ticks;
	short time_since_retreating_target;
	short actor_count;
	short death_count;
	long last_death_time;
	bool retreating_target_visible;
	short scream_delays[k_gravemind_scream_slot_count];
	long scream_actors[k_gravemind_scream_slot_count];
};

/* ---------- globals */

s_gravemind *g_gravemind;

/* ---------- code */

void gravemind_initialize(void)
{
	g_gravemind = (s_gravemind *)game_state_malloc("grave mind", NULL, sizeof(s_gravemind));
	match_assert(THIS_FILE, 36, g_gravemind);
}
