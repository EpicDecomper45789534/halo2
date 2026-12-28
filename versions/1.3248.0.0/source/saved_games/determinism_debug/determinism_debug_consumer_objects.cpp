#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_objects.h"
#include "saved_games/determinism_debug/determinism_debug_log.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\determinism_debug\\determinism_debug_consumer_objects.cpp"

enum
{
	k_maximum_determinism_item_size = 0x7800
};

/* ---------- types */

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_mcc_profile_section_scoped
{
public:
	c_mcc_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_mcc_profile_section_scoped()
	{
		profile_exit();
	}
};

/* ---------- prototypes */

void *determinism_debug_manager_get_item_buffer(void);
long determinism_debug_manager_get_item_buffer_size(void);

long determinism_debug_get_object_data(long object_index, void *data_out, long max_size);
void determinism_debug_describe_objects_size_mismatch(s_determinism_log_item const *item_1, s_determinism_log_item const *item_2);

/* no other function in this file uses these yet */
template void c_static_flags<k_max_nodes_per_animation>::copy(c_static_flags<k_max_nodes_per_animation> const *vector_a);
template void c_static_flags<k_max_nodes_per_animation>::invert_bits();
template void c_static_flags<k_max_nodes_per_animation>::keep_range(long count);
template bool c_static_flags<k_max_nodes_per_animation>::is_clear() const;

/* ---------- globals */

c_game_state_consumer_objects g_objects_consumer;

/* ---------- code */

unsigned long c_game_state_consumer_objects::checksum_object(unsigned long initial_checksum, long object_index)
{
	long max_size = determinism_debug_manager_get_item_buffer_size();
	void *data = determinism_debug_manager_get_item_buffer();
	long size = determinism_debug_get_object_data(object_index, data, max_size);

	return checksum_buffer(initial_checksum, data, size);
}

void determinism_debug_describe_objects_size_mismatch(s_determinism_log_item const *item_1, s_determinism_log_item const *item_2)
{
	/* the object as it is now, for the debugger */
	byte current_data[k_maximum_determinism_item_size];

	datum_get(object_header_data, item_1->index);
	determinism_debug_get_object_data(item_1->index, current_data, sizeof(current_data));

	g_objects_consumer.compare_items(item_1->index, item_1->size, item_1 + 1, item_2->index, item_2->size, item_2 + 1);
}

unsigned long c_game_state_consumer_objects::checksum(unsigned long initial_checksum, long index, void *game_state_base_address)
{
	long max_size = determinism_debug_manager_get_item_buffer_size();
	void *data = determinism_debug_manager_get_item_buffer();
	long size = determinism_debug_get_object_data(index, data, max_size);

	return checksum_buffer(initial_checksum, data, size);
}

long c_game_state_consumer_objects::get_item_size(void *iterator)
{
	match_assert(THIS_FILE, 828, iterator);

	return object_type_get_datum_size((e_object_type)get_iterator(iterator)->m_datum->type);
}

void c_game_state_consumer_objects::describe(void *iterator, c_static_string<128> *description_out)
{
	match_assert(THIS_FILE, 844, iterator);
	match_assert(THIS_FILE, 845, description_out);

	description_out->set(object_describe(get_iterator(iterator)->get_index()));
}

void c_game_state_consumer_objects::get_item(long index, void *game_state_base_address, void *data_out, long max_size, long *size_out)
{
	c_mcc_profile_section_scoped profile_scope(L"objects_get_det_item_data");

	match_assert(THIS_FILE, 874, index != NONE);
	match_assert(THIS_FILE, 875, game_state_base_address);
	match_assert(THIS_FILE, 876, data_out);
	match_assert(THIS_FILE, 877, size_out);

	*size_out = determinism_debug_get_object_data(index, data_out, max_size);
}
