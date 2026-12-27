#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "saved_games/game_state.h"
#include "game/game.h"
#include "game/game_time.h"
#include "cutscene/cinematics.h"

#undef memset

struct s_game_incidents_globals
{
	byte unknown00;
};

extern s_game_incidents_globals *game_incidents_globals;
static long g_game_incidents_counter;
extern long g_game_incidents_map_index;

void game_incidents_initialize(void)
{
	game_incidents_globals = (s_game_incidents_globals *)game_state_malloc("game incidents globals", NULL, sizeof(s_game_incidents_globals));
	memset(game_incidents_globals, 0, sizeof(s_game_incidents_globals));
}

void game_incidents_dispose(void)
{
}

void game_incidents_initialize_for_new_map(void)
{
	memset(game_incidents_globals, 0, sizeof(*game_incidents_globals));
	g_game_incidents_counter = 0;
}

void game_incidents_dispose_from_old_map(void)
{
	g_game_incidents_map_index = NONE;
}

struct s_incident_listener;
struct s_incident_listener_vtable
{
	void *unknown000[143];
	void (*set_elapsed_seconds)(s_incident_listener *, real);
};

struct s_incident_listener
{
	s_incident_listener_vtable *vtable;
};

struct s_incident_host
{
	virtual void unknown00() = 0;
	virtual void unknown08() = 0;
	virtual void unknown10() = 0;
	virtual void unknown18() = 0;
	virtual void unknown20() = 0;
	virtual void unknown28() = 0;
	virtual void unknown30() = 0;
	virtual void unknown38() = 0;
	virtual void unknown40() = 0;
	virtual void unknown48() = 0;
	virtual s_incident_listener *get_listener() = 0;
};

void *shell_get_game_engine(void);
long game_time_get_unknown24(void);

void game_incidents_update(void)
{
	if (game_is_campaign() && !cinematic_in_progress())
	{
		g_game_incidents_counter++;
		long elapsed_ticks = g_game_incidents_counter - game_time_get_unknown24();
		s_incident_host *host = (s_incident_host *)shell_get_game_engine();
		if (host && host->get_listener())
		{
			s_incident_listener *listener = host->get_listener();
			listener->vtable->set_elapsed_seconds(listener, game_ticks_to_seconds((real)elapsed_ticks));
		}
	}
}
