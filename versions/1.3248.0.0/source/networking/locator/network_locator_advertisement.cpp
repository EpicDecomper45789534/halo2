#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/system_headers.h"
#include "networking/locator/network_locator_advertisement.h"
#include "networking/locator/network_locator_properties.h"
#include "networking/locator/xlocator_interface.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_time.h"

/* ---------- constants */

static unsigned long const k_locator_advertisement_error_backoff_minimum_msec = 1000;
static unsigned long const k_locator_advertisement_error_backoff_maximum_msec = 30000;

enum
{
	k_locator_advertisement_dispose_sleep_msec = 15,
};

/* HRESULT_FROM_WIN32(ERROR_IO_PENDING) */
#define k_locator_result_io_pending ((long)0x800703e5)
/* no text names it; the game answers it by taking its server off the list */
#define k_locator_result_advertisement_exists 0x80500013

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\locator\\network_locator_advertisement.cpp"

/* ---------- prototypes */

extern "C"
{
	long __stdcall XLocatorServerAdvertise(
		unsigned long user_index,
		unsigned long server_type,
		s_transport_secure_identifier session_id,
		s_transport_secure_key session_key,
		unsigned long maximum_public_slots,
		unsigned long maximum_private_slots,
		unsigned long filled_public_slots,
		unsigned long filled_private_slots,
		unsigned long property_count,
		s_xuser_property *properties,
		s_xlive_overlapped *overlapped);
	long __stdcall XLocatorServerUnAdvertise(unsigned long user_index, s_xlive_overlapped *overlapped);
}

/* ---------- globals */

static c_network_locator_advertisement g_network_locator_advertisement;

/* ---------- public code */

void network_locator_advertisement_dispose(void)
{
	g_network_locator_advertisement.dispose();
}

void c_network_locator_advertisement::dispose()
{
	stop();
	update();

	while (m_state != _state_idle)
	{
		Sleep(k_locator_advertisement_dispose_sleep_msec);
		update();
	}
}

void c_network_locator_advertisement::stop()
{
	m_desired_advertise = false;
}
