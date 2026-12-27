#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle_manager.h"
#include "cache/cache_files_windows.h"
#include "networking/logic/life_cycle/life_cycle_handler_pre_game.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_time.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "shell/shell.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_pre_game.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_pre_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_pre_game,
		requires_squad_session);
}

void c_life_cycle_state_handler_pre_game::dispose()
{
	c_life_cycle_state_handler::dispose();
}

void c_life_cycle_state_handler_pre_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 133, entry_data_size==0);
	match_assert(THIS_FILE, 134, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	m_last_countdown_timer = NONE;
	m_last_countdown_timestamp = 0;
	m_game_start_timestamp = 0;
	cache_file_map_clear_all_failures();
	if (!is_dedicated_server())
	{
		panorama_presence_set(_panorama_presence_pre_game);
	}
}

void c_life_cycle_state_handler_pre_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}
