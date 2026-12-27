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

#undef memset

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

void network_locator_advertisement_initialize(void)
{
	g_network_locator_advertisement.initialize();
}

void network_locator_advertisement_dispose(void)
{
	g_network_locator_advertisement.dispose();
}

void network_locator_advertisement_process(void)
{
	g_network_locator_advertisement.update();
}

void network_locator_advertisement_stop(void)
{
	g_network_locator_advertisement.stop();
}

bool c_network_locator_advertisement::unadvertise()
{
	memset(&m_overlapped, 0, sizeof(m_overlapped));

	long result = XLocatorServerUnAdvertise(0, &m_overlapped);

	if (result < 0 && result != k_locator_result_io_pending)
	{
		NETWORK_EVENT(_network_event_level_error, ("locator:advertise: XLocatorServerUnAdvertise failed, hr=0x%08x", result));
		return false;
	}

	return true;
}

void c_network_locator_advertisement::initialize()
{
	m_state = _state_idle;
	memset(m_desired_owner_gamertag, 0, sizeof(m_desired_owner_gamertag));
	memset(&m_desired_status_data, 0, sizeof(m_desired_status_data));
	memset(m_owner_gamertag, 0, sizeof(m_owner_gamertag));
	memset(&m_status_data, 0, sizeof(m_status_data));
	memset(&m_overlapped, 0, sizeof(m_overlapped));
	m_desired_advertise = false;
	clear_error_backoff();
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

void c_network_locator_advertisement::recover_after_error(
	long recovery_state)
{
	if (m_error_backoff_msec == 0)
	{
		m_error_backoff_msec = k_locator_advertisement_error_backoff_minimum_msec;
	}
	else
	{
		m_error_backoff_msec = MIN(m_error_backoff_msec * 2, k_locator_advertisement_error_backoff_maximum_msec);
	}

	NETWORK_EVENT(_network_event_level_error, ("locator:advertise: error backoff set to %dms", m_error_backoff_msec));

	m_state_timestamp = network_time_get();
	m_state = _state_waiting_to_recover;
	m_recovery_state = recovery_state;
}

void c_network_locator_advertisement::clear_error_backoff()
{
	m_error_backoff_msec = 0;
}
