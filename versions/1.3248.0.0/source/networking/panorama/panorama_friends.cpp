#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "interface/user_interface_guide.h"
#include "networking/network_event.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/transport/transport_security.h"

#include <windows.h>

#undef memcmp

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\panorama\\panorama_friends.cpp"

/* ---------- public code */

c_panorama_friends::c_panorama_friends(void)
{
	m_state = NULL;
	m_enumerator = INVALID_HANDLE_VALUE;
	m_update_number = 0;
	m_valid = false;
	m_op_pending = false;
	csmemset(&m_overlapped, 0, sizeof(m_overlapped));

	for (long i = 0; i < k_panorama_friends_block_count; i++)
	{
		csmemset(&m_friends_block[i], 0, sizeof(m_friends_block[i]));
	}

	m_current_friends_block = &m_friends_block[0];
	m_pending_friends_block = &m_friends_block[1];
}

void c_panorama_friends::start_enumeration(void)
{
	cancel();

	if (user_interface_guide_get()->has_multiplayer_privilege())
	{
		m_state = &c_panorama_friends::create_enumerator;
	}
}

unsigned long c_panorama_friends::count_friends_in_session(s_transport_secure_identifier const *session_id, bool any) const
{
	unsigned long friend_count = 0;
	s_transport_secure_identifier const invalid_session_id = { 0 };

	/* only the first byte is compared, as in the original */
	if (m_valid && memcmp(session_id, &invalid_session_id, sizeof(invalid_session_id.data[0])) != 0)
	{
		for (unsigned long friend_index = 0; friend_index < m_current_friends_block->friend_count; friend_index++)
		{
			if (memcmp(m_current_friends_block->buffer[friend_index].session_id, session_id, sizeof(*session_id)) == 0)
			{
				friend_count++;
				if (any)
				{
					break;
				}
			}
		}
	}

	return friend_count;
}

bool c_panorama_friends::session_has_friends(s_transport_secure_identifier const *session_id) const
{
	return count_friends_in_session(session_id, true) > 0;
}
