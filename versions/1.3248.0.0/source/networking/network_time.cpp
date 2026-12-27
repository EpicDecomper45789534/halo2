#include "mcc/vista.h"

/*
NETWORK_TIME.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "main/main_time.h"
#include "networking/network_time.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_time.cpp"

/* ---------- types */

struct s_network_time_globals
{
	bool time_locked;
	unsigned long time_locked_timestamp;
	c_network_session_manager *session_manager;
};

/* ---------- globals */

static s_network_time_globals network_time_globals;

/* ---------- public code */

void network_time_lock(
	bool locked)
{
	network_time_globals.time_locked = locked;
	network_time_globals.time_locked_timestamp = system_milliseconds();
}

unsigned long network_time_get(
	void)
{
	return network_time_globals.time_locked
		? network_time_globals.time_locked_timestamp
		: network_time_get_exact();
}

unsigned long network_time_get_exact(
	void)
{
	return system_milliseconds();
}

long network_time_difference_msec(
	unsigned long timestamp1,
	unsigned long timestamp2)
{
	return timestamp2 - timestamp1;
}

long network_time_since(
	unsigned long timestamp)
{
	return network_time_difference_msec(timestamp, network_time_get());
}

void network_session_time_register_session_manager(
	c_network_session_manager *session_manager)
{
	match_assert(THIS_FILE, 106, network_time_globals.session_manager==NULL);
	network_time_globals.session_manager = session_manager;
}

void network_session_time_deregister_session_manager(
	void)
{
	match_assert(THIS_FILE, 113, network_time_globals.session_manager!=NULL);
	network_time_globals.session_manager = NULL;
}
