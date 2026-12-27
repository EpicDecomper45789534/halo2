#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_networking.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_search.h"
#include "networking/network_event.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_manager.cpp"

/* ---------- public code */

void c_life_cycle_state_manager::register_state_handler(
	e_life_cycle_state state,
	c_life_cycle_state_handler *handler)
{
	match_assert(THIS_FILE, 154, m_handlers[state]==NULL);
	m_handlers[state] = handler;
}

void c_life_cycle_state_manager::deregister_state_handler(
	e_life_cycle_state state,
	c_life_cycle_state_handler *handler)
{
	match_assert(THIS_FILE, 162, m_handlers[state]==handler);
	m_handlers[state] = NULL;
}
