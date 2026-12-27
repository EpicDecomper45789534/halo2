#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "networking/logic/storage/network_storage_item.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/online/online_nat.h"
#include "networking/online/voice_routing.h"
#include "networking/online/voice_xbox.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\online\\voice_routing.cpp"

/* ---------- public code */

c_voice_routing::c_voice_routing()
{
	m_initialized = false;
}

void c_voice_routing::initialize()
{
	match_assert(THIS_FILE, 29, !m_initialized);

	m_repeater_peer_index = NONE;
	m_repeater_usage = _voice_repeater_usage_none;
	m_forced_repeater_peer_index = NONE;
	m_in_game_outgoing_channel_count = k_maximum_voice_peers - 1;
	m_out_of_game_outgoing_channel_count = k_maximum_voice_peers - 1;
	m_initialized = true;
}

long c_voice_routing::get_outgoing_channel_count()
{
	long outgoing_channel_count = 0;

	if (m_initialized)
	{
		switch (voice_get_lifecycle())
		{
		case _voice_lifecycle_in_game:
			outgoing_channel_count = m_in_game_outgoing_channel_count;
			break;
		case _voice_lifecycle_out_of_game:
		case _voice_lifecycle_out_of_game_team_only:
			outgoing_channel_count = m_out_of_game_outgoing_channel_count;
			break;
		default:
			outgoing_channel_count = 0;
			break;
		}
	}

	return outgoing_channel_count;
}

/* ---------- private code */

void c_voice_routing::consume_voice_channels_by_desired_peer_mask(
	unsigned long *desired_peer_mask,
	unsigned long peer_mask,
	word *routed_peer_mask,
	long *available_outgoing_voice_channel_count,
	bool repeater_available,
	long repeater_peer_index,
	bool *use_voice_repeater)
{
	match_assert(THIS_FILE, 427, desired_peer_mask);
	match_assert(THIS_FILE, 428, routed_peer_mask);
	match_assert(THIS_FILE, 429, available_outgoing_voice_channel_count);
	match_assert(THIS_FILE, 430, use_voice_repeater);

	if (repeater_available)
	{
		match_assert(THIS_FILE, 434, repeater_peer_index != NONE);
	}

	for (long peer_index = 0; peer_index < k_maximum_voice_peers; peer_index++)
	{
		if (TEST_FLAG(*desired_peer_mask, peer_index) &&
			TEST_FLAG(peer_mask, peer_index) &&
			*available_outgoing_voice_channel_count > 0)
		{
			if (repeater_available && repeater_peer_index == peer_index)
			{
				continue;
			}

			if (*available_outgoing_voice_channel_count == 1 && repeater_available)
			{
				bool more_than_one_peer = FLAG(peer_index) != *desired_peer_mask;
				*use_voice_repeater = *use_voice_repeater || more_than_one_peer;
				if (*use_voice_repeater)
				{
					break;
				}
			}

			SET_FLAG(*routed_peer_mask, peer_index, true);
			SET_FLAG(*desired_peer_mask, peer_index, false);
			(*available_outgoing_voice_channel_count)--;
		}
	}
}
