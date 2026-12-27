#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/replication/replication_entity_manager.h"
#include "networking/replication/replication_entity_manager_view.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\replication\\replication_entity_manager.cpp"

enum
{
	k_entity_description_buffer_length = 256,
};

/* ---------- public code */

c_replication_entity_manager::c_replication_entity_manager()
{
}

void c_replication_entity_manager::destroy()
{
	match_assert(THIS_FILE, 74, m_view_mask==0);
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		match_assert(THIS_FILE, 77, m_views[view_index]==NULL);
	}
}

void c_replication_entity_manager::attach_client(c_replication_entity_manager_client *client)
{
	match_assert(THIS_FILE, 87, client);
	match_assert(THIS_FILE, 88, m_client==NULL);
	match_assert(THIS_FILE, 89, m_view_mask==0);
	m_client = client;
}

void c_replication_entity_manager::detach_client(c_replication_entity_manager_client *client)
{
	match_assert(THIS_FILE, 100, client==m_client);
	m_client = NULL;
}

#ifdef DEBUG
void c_replication_entity_manager::validate() const
{
	for (long view_index = 0; view_index < k_network_maximum_views_per_simulation; view_index++)
	{
		if (m_views[view_index] != NULL)
		{
			m_views[view_index]->validate();
		}
	}
}
#endif
