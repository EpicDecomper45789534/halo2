#pragma once

class hkEntity;
class hkWorldPairwiseBackstepFilter;
struct hkContactPointAddedEvent;
struct hkContactPointRemovedEvent;
struct hkContactProcessEvent;

// Partial declarations for the game listeners. Only c_world_entity_listener
// is allocated here. Its three callbacks are the only observed virtual slots.
class c_entity_listener
{
public:
	virtual ~c_entity_listener();
	virtual void entityDeactivatedCallback(hkEntity *entity);
	virtual void entityActivatedCallback(hkEntity *entity);

	void activate_deactivated_entity_queue();
	void deactivate_deactivated_entity_queue();
	bool is_deactivated_entity_queue_empty();
	hkWorldPairwiseBackstepFilter *get_world_pairwise_backstep_filter();

	static c_entity_listener *get_global_entity_listener();
	static void intialize_for_new_map();
	static void dispose_from_old_map();

private:
	// Layout inferred from the MCC listener's activation and queue operations.
	void *m_collision_listener_vtable;
	hkEntity **m_deactivated_entities;
	long m_deactivated_entity_count;
	long m_deactivated_entity_capacity;
	long m_deactivated_entity_current_queue_index;
	bool m_deactivated_entity_queue_active;
	__declspec(align(8)) unsigned char m_world_pairwise_backstep_filter[0x18];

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
