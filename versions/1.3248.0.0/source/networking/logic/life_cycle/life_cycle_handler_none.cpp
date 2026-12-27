#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle_manager.h"
#include "networking/logic/life_cycle/life_cycle_handler_none.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/session/network_session.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_none.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_none::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = false;

	c_life_cycle_state_handler::initialize(manager, _life_cycle_state_none, requires_squad_session);
}

void c_life_cycle_state_handler_none::dispose()
{
	c_life_cycle_state_handler::dispose();
}

void c_life_cycle_state_handler_none::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	match_assert(THIS_FILE, 56, entry_data_size==0);
	match_assert(THIS_FILE, 57, entry_data==NULL);

	c_life_cycle_state_handler::enter(from, 0, NULL);
}

void c_life_cycle_state_handler_none::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}
