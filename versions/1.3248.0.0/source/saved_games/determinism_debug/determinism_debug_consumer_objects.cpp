#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/objects.h"
#include "saved_games/determinism_debug/determinism_debug_consumer_objects.h"
#include "saved_games/determinism_debug/determinism_debug_log.h"

/* ---------- constants */

enum
{
	k_maximum_determinism_item_size = 0x7800
};

/* ---------- prototypes */

unsigned long checksum_buffer(unsigned long initial_checksum, void const *data, long size);
void *determinism_debug_manager_get_item_buffer(void);
long determinism_debug_manager_get_item_buffer_size(void);

long determinism_debug_get_object_data(long object_index, void *data_out, long max_size);
void determinism_debug_describe_objects_size_mismatch(s_determinism_log_item const *item_1, s_determinism_log_item const *item_2);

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
