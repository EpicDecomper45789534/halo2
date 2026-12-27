#include "mcc/vista.h"

/* Searches among the servers of friends and favorites first and among all others last. No assertion of the program names this file: its name is a guess. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface_guide.h"
#include "networking/locator/network_locator_aggregator.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_favorites.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/transport/transport_security.h"

/* ---------- code */

c_network_locator_aggregator::c_network_locator_aggregator()
{
}

bool c_network_locator_aggregator::search_active() const
{
	return m_search.search_active();
}

long c_network_locator_aggregator::get_results(
	s_available_session *sessions,
	unsigned long maximum_session_count)
{
	long session_count = m_search.get_results(sessions, maximum_session_count);

	if (!m_search.search_active() && !start_next_search())
	{
		cancel();
	}

	return session_count;
}
