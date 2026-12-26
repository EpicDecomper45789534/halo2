#ifndef __NETWORK_LOCATOR_STATS_H__
#define __NETWORK_LOCATOR_STATS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/locator/xlocator_interface.h"

/* ---------- constants */

enum e_locator_statistics_property
{
	_locator_property_total_games = 0,
	_locator_property_public_server_games,
	_locator_property_gold_only_server_games,
	_locator_property_peer_hosted_games,
	k_number_of_locator_statistics_properties
};

/* ---------- types */

/* The number of games on Live, NONE while it is not known. */
struct s_network_locator_statistics
{
	long total_games;
	long public_server_games;
	long gold_only_server_games;
	long peer_hosted_games;
};

/* Its messages call it "live stats"; the assertions name m_locator_properties, the rest is ours. */
class c_network_locator_stats
{
public:
	c_network_locator_stats(void);

	void initialize(void);
	void dispose(void);
	void start(void);
	bool pending(void) const;
	void cancel(void);
	void get_results(s_network_locator_statistics *results);

private:
	s_xuser_property m_locator_properties[k_number_of_locator_statistics_properties];
	bool m_pending;
	s_xlive_overlapped m_overlapped;
};

#endif // __NETWORK_LOCATOR_STATS_H__
