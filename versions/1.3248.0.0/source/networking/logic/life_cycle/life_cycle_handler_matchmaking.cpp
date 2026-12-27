#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/logic/life_cycle/life_cycle_handler_matchmaking.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/logic_matchmaking.h"
#include "networking/network_event.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_matchmaking.cpp"

/* ---------- public code */

bool c_life_cycle_state_handler_matchmaking::begin()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_matchmaker &matchmaker = m_matchmaker;

	match_assert(THIS_FILE, 33, !matchmaker.matchmaker_in_progress());
	matchmaker.initialize();
	manager->request_state_change(_life_cycle_state_matchmaking, 0, NULL);

	return true;
}

void c_life_cycle_state_handler_matchmaking::abort()
{
	c_life_cycle_state_manager *manager = get_manager();
	c_matchmaker &matchmaker = m_matchmaker;

	if (matchmaker.matchmaker_in_progress())
	{
		matchmaker.abort();
	}
	manager->request_state_change(_life_cycle_state_none, 0, NULL);
}

bool c_life_cycle_state_handler_matchmaking::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_matchmaker &matchmaker = m_matchmaker;

	if (matchmaker.matchmaker_failed() || matchmaker.matchmaker_aborted())
	{
		manager->request_state_change(_life_cycle_state_none, 0, NULL);
	}

	return handled;
}
