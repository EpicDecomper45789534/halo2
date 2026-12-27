#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/transport/transport_security.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\session\\network_session_manager.cpp"

/* ---------- public code */

void c_network_session_manager::destroy_session_manager()
{
	for (long session_index = 0; session_index < NUMBEROF(m_sessions); session_index++)
	{
		match_assert(THIS_FILE, 25, m_sessions[session_index]==NULL);
	}
}

c_network_session *c_network_session_manager::get_session(
	s_transport_secure_identifier const *session_id)
{
	c_network_session *result = NULL;

	for (long session_index = 0; session_index < NUMBEROF(m_sessions); session_index++)
	{
		if (m_sessions[session_index] != NULL)
		{
			s_transport_secure_identifier id;
			if (m_sessions[session_index]->get_secure_key(&id, NULL, NULL, NULL) &&
				csmemcmp(&id, session_id, sizeof(id)) == 0)
			{
				result = m_sessions[session_index];
				break;
			}
		}
	}

	return result;
}

c_network_session *c_network_session_manager::get_session(
	long session_index)
{
	match_assert(THIS_FILE, 92, session_index>=0 && session_index<NUMBEROF(m_sessions));
	return m_sessions[session_index];
}
