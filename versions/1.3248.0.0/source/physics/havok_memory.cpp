#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok_memory.h"
#include "physics/havok.h"
#include "visibility/visibility_collection.h"
#include "cache/texture_cache.h"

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

enum e_havok_memory_condition_type
{
	_havok_memory_condition_type_green = 0,
	_havok_memory_condition_type_yellow,
	_havok_memory_condition_type_orange,
	_havok_memory_condition_type_red,

	k_havok_memory_condition_type_count
};

enum { k_minimum_overflow_memory_size = 0x25800 };

void *debug_malloc(size_t size, long alignment_bits, char const *source_file, long source_line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *source_file, long source_line);
long calculate_16byte_aligned_runtime_pool_size();
void havok_compute_runtime_pool_memory_in_use(s_runtime_pool_memory_usage *runtime_pool_memory_usage, hkMemory *pool);
e_havok_memory_condition_type havok_get_runtime_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
long calculate_16byte_aligned_startup_pool_size();
void havok_compute_startup_pool_memory_in_use(s_startup_pool_memory_usage *startup_pool_memory_usage, hkMemory *pool);
long calculate_16byte_aligned_overflow_pool_size();
hkMemory *initialize_overflow_pool(void *memory, char *buffer, long buffer_count);
void dispose_overflow_pool(hkMemory *overflow_pool);
void havok_compute_overflow_pool_memory_in_use(s_overflow_pool_memory_usage *overflow_pool_memory_usage, hkMemory *pool);
e_havok_memory_condition_type havok_get_overflow_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
unsigned long havok_get_overflow_pool_memory_usage(hkMemory *pool);
long calculate_16byte_aligned_2nd_overflow_pool_size();
void dispose_2nd_overflow_pool(hkMemory *overflow_pool);
void havok_compute_2nd_overflow_pool_memory_in_use(s_2nd_overflow_pool_memory_usage *overflow_pool_memory_usage, hkMemory *pool);
e_havok_memory_condition_type havok_get_2nd_overflow_pool_memory_condition_type(hkMemory *pool, bool inside_havok_simulation_step);
unsigned long havok_get_2nd_overflow_pool_memory_usage(hkMemory *pool);

void havok_memory_initialize_global_allocations()
{
	long const k_alignement_bits = 4;

	match_assert(THIS_FILE, 198, g_havok_memory_globals.memory_allocator_buffer==NULL);
	match_assert(THIS_FILE, 199, g_havok_memory_globals.second_overflow_pool_buffer==NULL);

	g_havok_memory_globals.memory_allocator_buffer = (char *)debug_malloc(havok_get_maximum_memory_allocated(), k_alignement_bits, THIS_FILE, 201, NULL, NULL, NULL);
}

void havok_memory_dispose_global_allocations()
{
	match_assert(THIS_FILE, 209, g_havok_memory_globals.memory_allocator_buffer!=NULL);
	match_assert(THIS_FILE, 210, g_havok_memory_globals.second_overflow_pool_buffer==NULL);

	debug_free(g_havok_memory_globals.memory_allocator_buffer, THIS_FILE, 212);
	g_havok_memory_globals.memory_allocator_buffer = NULL;
}

void havok_memory_update_initialize()
{
	match_assert(THIS_FILE, 229, g_havok_memory_globals.overflow_pool_memory==NULL);
	match_assert(THIS_FILE, 230, g_havok_memory_globals.memory_allocator_buffer!=NULL);

	long overflow_memory_size;
	long const k_16_byte_alignment_mask = 15;
	char *overflow_memory_buffer = (char *)visibility_collection_borrow_region_memory(&overflow_memory_size);
	match_vassert(THIS_FILE, 235, overflow_memory_size >= k_minimum_overflow_memory_size, "hey Ben! why are you short changing me?");

	if (TEST_MASK(reinterpret_cast<size_t>(overflow_memory_buffer), k_16_byte_alignment_mask))
	{
		long const offset = (16 - reinterpret_cast<size_t>(overflow_memory_buffer)) & k_16_byte_alignment_mask;

		overflow_memory_buffer += offset;
		overflow_memory_size -= offset;
	}

	match_vassert(THIS_FILE, 245, (reinterpret_cast<size_t>(overflow_memory_buffer)&k_16_byte_alignment_mask) == 0, "(reinterpret_cast<long>(overflow_memory_buffer)&k_16_byte_alignment_mask) == 0");

	g_havok_memory_globals.overflow_pool_memory = initialize_overflow_pool(
		g_havok_memory_globals.memory_allocator_buffer + calculate_16byte_aligned_startup_pool_size() + calculate_16byte_aligned_runtime_pool_size(),
		overflow_memory_buffer,
		overflow_memory_size);
}

void havok_memory_garbage_collect_reset_allocated_state()
{
	bool update_memory_initialized = is_havok_update_memory_initialized();

	havok_dispose_all_allocated_state();
	havok_initialize_all_allocated_state();

	if (update_memory_initialized && !is_havok_update_memory_initialized())
	{
		havok_memory_update_initialize();
	}
}

void havok_memory_update_dispose()
{
	if (g_havok_memory_globals.overflow_pool_memory)
	{
		dispose_overflow_pool(g_havok_memory_globals.overflow_pool_memory);
		g_havok_memory_globals.overflow_pool_memory = NULL;
		visibility_collection_return_region_memory();
	}

	match_assert(THIS_FILE, 373, (g_havok_memory_globals.second_overflow_pool_buffer==NULL) == (g_havok_memory_globals.second_overflow_pool_memory==NULL));

	if (g_havok_memory_globals.second_overflow_pool_memory)
	{
		dispose_2nd_overflow_pool(g_havok_memory_globals.second_overflow_pool_memory);
		g_havok_memory_globals.second_overflow_pool_memory = NULL;
		texture_cache_free(g_havok_memory_globals.second_overflow_pool_buffer, THIS_FILE, 379);
		g_havok_memory_globals.second_overflow_pool_buffer = NULL;
	}
}

size_t havok_get_maximum_memory_allocated()
{
	return calculate_16byte_aligned_runtime_pool_size() +
		calculate_16byte_aligned_startup_pool_size() +
		calculate_16byte_aligned_overflow_pool_size() +
		calculate_16byte_aligned_2nd_overflow_pool_size();
}

void havok_compute_memory_in_use(s_havok_memory_usage *havok_memory_usage)
{
	match_assert(THIS_FILE, 452, havok_memory_usage!=NULL);

	havok_compute_2nd_overflow_pool_memory_in_use(&havok_memory_usage->second_overflow_pool_memory_usage, g_havok_memory_globals.second_overflow_pool_memory);
	havok_compute_overflow_pool_memory_in_use(&havok_memory_usage->overflow_pool_memory_usage, g_havok_memory_globals.overflow_pool_memory);
	havok_compute_runtime_pool_memory_in_use(&havok_memory_usage->runtime_pool_memory_usage, g_havok_memory_globals.runtime_pool_memory);
	havok_compute_startup_pool_memory_in_use(&havok_memory_usage->startup_pool_memory_usage, g_havok_memory_globals.startup_pool_memory);
}

e_havok_memory_condition_type havok_get_memory_condition_type(bool inside_havok_simulation_step)
{
	e_havok_memory_condition_type second_overflow_pool_havok_memory_condition_type = havok_get_2nd_overflow_pool_memory_condition_type(g_havok_memory_globals.second_overflow_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type overflow_pool_havok_memory_condition_type = havok_get_overflow_pool_memory_condition_type(g_havok_memory_globals.overflow_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type runtime_pool_havok_memory_condition_type = havok_get_runtime_pool_memory_condition_type(g_havok_memory_globals.runtime_pool_memory, inside_havok_simulation_step);
	e_havok_memory_condition_type havok_memory_condition_type = MAX(overflow_pool_havok_memory_condition_type, MAX(runtime_pool_havok_memory_condition_type, second_overflow_pool_havok_memory_condition_type));

	match_assert(THIS_FILE, 596, IN_RANGE(havok_memory_condition_type, 0, k_havok_memory_condition_type_count-1));

	return havok_memory_condition_type;
}

unsigned long havok_get_overflow_memory_usage()
{
	unsigned long const overflow_pool_memory_usage = havok_get_overflow_pool_memory_usage(g_havok_memory_globals.overflow_pool_memory);
	unsigned long const second_overflow_pool_memory_usage = havok_get_2nd_overflow_pool_memory_usage(g_havok_memory_globals.second_overflow_pool_memory);

	return overflow_pool_memory_usage + second_overflow_pool_memory_usage;
}
