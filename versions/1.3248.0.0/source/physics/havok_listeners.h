#pragma once

struct hkContactPointAddedEvent;
struct hkContactPointRemovedEvent;
struct hkContactProcessEvent;

// Partial declarations for the game listeners. Only c_world_entity_listener
// is allocated here. Its three callbacks are the only observed virtual slots.
class c_entity_listener
{
public:
	virtual ~c_entity_listener();

	static c_entity_listener *get_global_entity_listener();
	static void intialize_for_new_map();
	static void dispose_from_old_map();

private:
	static c_entity_listener *g_entity_listener;
};

class c_world_entity_listener
{
public:
	virtual void contactPointAddedCallback(hkContactPointAddedEvent &event);
	virtual void contactPointRemovedCallback(hkContactPointRemovedEvent &event);
	virtual void contactProcessCallback(hkContactProcessEvent &event);

	static c_world_entity_listener *get_global_entity_listener();
	static void intialize_for_new_map();
	static void dispose_from_old_map();

private:
	static c_world_entity_listener *g_entity_listener;
};
