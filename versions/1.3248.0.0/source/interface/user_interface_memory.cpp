#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

#include "cache/physical_memory_map.h"
#include "cseries/allocation.h"
#include "cseries/profile.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "main/console.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "memory/static_arrays.h"

static s_memory_pool *g_ui_memory_pool;

void *operator new(size_t size, char const *file, long line, e_ui_allocation_marker marker)
{
	return user_interface_malloc_tracked(size, file, line);
}

void user_interface_memory_dump(char const *prefix)
{
	memory_pool_dump_to_file(g_ui_memory_pool, prefix);
}
