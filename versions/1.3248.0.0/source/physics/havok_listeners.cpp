#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"
#include "physics/havok_component.h"
#include "physics/havok_entity_iterator.h"
#include "havok_listeners.h"

long havok_entity_get_havok_component_index(hkEntity const *entity);

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_listeners.cpp"

c_entity_listener *c_entity_listener::get_global_entity_listener()
{
	match_assert(THIS_FILE, 498, g_entity_listener != NULL);
	return g_entity_listener;
}

void c_entity_listener::dispose_from_old_map()
{
	match_assert(THIS_FILE, 514, g_entity_listener != NULL);
	delete g_entity_listener;
	g_entity_listener = NULL;
}

c_world_entity_listener *c_world_entity_listener::get_global_entity_listener()
{
	match_assert(THIS_FILE, 584, g_entity_listener!=NULL);
	return g_entity_listener;
}

void c_world_entity_listener::intialize_for_new_map()
{
	match_assert(THIS_FILE, 592, g_entity_listener == NULL);
	g_entity_listener = new c_world_entity_listener();
}

void c_world_entity_listener::dispose_from_old_map()
{
	match_assert(THIS_FILE, 602, g_entity_listener != NULL);
	delete g_entity_listener;
	g_entity_listener = NULL;
}

void c_entity_listener::entityActivatedCallback(hkEntity *entity)
{
	c_havok_entity_iterator::notify_entity_activation_change();

	long havok_component_index = havok_entity_get_havok_component_index(entity);
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		havok_component->notify_activated(havok_component_index);
	}
}

void c_entity_listener::activate_deactivated_entity_queue()
{
	match_assert(THIS_FILE, 474, !m_deactivated_entity_queue_active);
	m_deactivated_entity_queue_active = true;
}

void c_entity_listener::deactivate_deactivated_entity_queue()
{
	m_deactivated_entity_queue_active = false;
}

bool c_entity_listener::is_deactivated_entity_queue_empty()
{
	return m_deactivated_entity_current_queue_index + 1 >= m_deactivated_entity_count;
}

hkWorldPairwiseBackstepFilter *c_entity_listener::get_world_pairwise_backstep_filter()
{
	return reinterpret_cast<hkWorldPairwiseBackstepFilter *>(m_world_pairwise_backstep_filter);
}

void c_world_entity_listener::contactPointRemovedCallback(hkContactPointRemovedEvent &event)
{
}

void c_world_entity_listener::contactProcessCallback(hkContactProcessEvent &event)
{
}
