#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "havok_listeners.h"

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
