#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok_memory.h"

class hkMemory;

struct s_havok_memory_globals
{
	bool initialized;
	long last_garbage_collection_reset_time;
	char *memory_allocator_buffer;
	char *second_overflow_pool_buffer;
	e_memory_allocator_type active_memory_allocator_type;
	hkMemory *startup_pool_memory;
	hkMemory *runtime_pool_memory;
	hkMemory *overflow_pool_memory;
	hkMemory *second_overflow_pool_memory;
};

extern s_havok_memory_globals g_havok_memory_globals;

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_memory.cpp"

bool havok_overflow_memory_is_active()
{
	match_assert(THIS_FILE, 221, havok_memory_allocator_is_initialized());

	return g_havok_memory_globals.overflow_pool_memory != NULL;
}

bool is_havok_update_memory_initialized()
{
	bool const update_memory_initialized = g_havok_memory_globals.overflow_pool_memory != NULL;

	return update_memory_initialized;
}

void *havok_aligned_malloc(int size, int alignment)
{
	match_unreachable(THIS_FILE, 467);

	return NULL;
}

void havok_aligned_free(void *pointer)
{
	match_unreachable(THIS_FILE, 505);
}

void havok_set_active_memory_allocator(e_memory_allocator_type memory_allocator)
{
	match_assert(THIS_FILE, 523, g_havok_memory_globals.active_memory_allocator_type!=memory_allocator);
	match_assert(THIS_FILE, 524, g_havok_memory_globals.active_memory_allocator_type!=_memory_allocator_type_none);
	match_assert(THIS_FILE, 525, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	if (!g_havok_memory_always_system)
	{
		g_havok_memory_globals.active_memory_allocator_type = memory_allocator;
	}
}

e_memory_allocator_type havok_get_active_memory_allocator()
{
	match_assert(THIS_FILE, 538, g_havok_memory_globals.active_memory_allocator_type!=_memory_allocator_type_none);
	match_assert(THIS_FILE, 539, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	return g_havok_memory_globals.active_memory_allocator_type;
}

bool havok_memory_allocator_is_initialized()
{
	match_assert(THIS_FILE, 547, IN_RANGE(g_havok_memory_globals.active_memory_allocator_type, 0, k_memory_allocator_type_count-1));

	return g_havok_memory_globals.active_memory_allocator_type != _memory_allocator_type_none;
}

void havok_memory_temporary_initialize_system_allocator()
{
	match_unreachable(THIS_FILE, 556);
}

void havok_memory_temporary_dispose_system_allocator()
{
	match_unreachable(THIS_FILE, 580);
}
