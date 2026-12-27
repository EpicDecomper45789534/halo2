#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data.h"
#include "physics/havok_component.h"
#include "physics/havok_entity_iterator.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_entity_iterator.cpp"

/* ---------- globals */

short c_havok_entity_iterator::g_num_entity_iterators_in_use;

/* ---------- public code */

c_havok_entity_iterator::c_havok_entity_iterator(hkWorld *world, e_iteration_type iteration_type)
{
	m_world = world;
	m_iteration_type = iteration_type;
	match_assert(THIS_FILE, 25, m_world != NULL);
	match_assert(THIS_FILE, 26, IN_RANGE(iteration_type, 0, k_iteration_type_count));
	m_iterating = false;
}

c_havok_entity_iterator::~c_havok_entity_iterator()
{
	match_vassert(THIS_FILE, 36, !m_iterating, "you must call end before finishing with this iterator");
}

void c_havok_entity_iterator::notify_entity_activation_change()
{
	match_vassert(THIS_FILE, 45, g_num_entity_iterators_in_use == 0, "there are c_havok_entity_iterator's in use.  Adding or remoing entities from the world or activating or deactivating entites won't fly right now.");
}

void c_havok_entity_iterator::begin()
{
	match_assert(THIS_FILE, 54, m_world != NULL);
	match_assert(THIS_FILE, 55, !m_iterating);
	m_active_islands_processed = false;
	m_island_index = NONE;
	m_entity_index = NONE;
	m_iterating = true;
	g_num_entity_iterators_in_use++;
}

void c_havok_entity_iterator::end()
{
	match_assert(THIS_FILE, 70, m_iterating);
	m_iterating = false;
	g_num_entity_iterators_in_use--;
}
