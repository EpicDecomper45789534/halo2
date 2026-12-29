#ifndef __DEBUG_MEMORY_H__
#define __DEBUG_MEMORY_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- macros */

#ifdef DEBUG
#define match_malloc(file, line, size) debug_malloc(size, FALSE, file, line)
#define match_calloc(file, line, count, size) debug_malloc((count) * (size), TRUE, file, line)
#define match_realloc(file, line, pointer, size) debug_realloc(pointer, size, file, line)
#define match_free(file, line, pointer) debug_free(pointer, file, line)
#else
#define match_malloc(file, line, size) system_malloc(size)
#define match_calloc(file, line, count, size) system_calloc(count, size)
#define match_realloc(file, line, pointer, size) system_realloc(pointer, size)
#define match_free(file, line, pointer) system_free(pointer)
#endif

/* ---------- types */

struct memory_status
{
	unsigned long minimum_free;
	unsigned long maximum_free;
};

/* ---------- prototypes */

void check_memory_status(struct memory_status *status, char const *string);

void debug_memory_manager_initialize(void);
void debug_check_memory(char const *file, long line);
void debug_dump_memory_for_file(char const *file);
void debug_dump_memory_by_file(void);
void debug_dump_memory(void);

#endif
