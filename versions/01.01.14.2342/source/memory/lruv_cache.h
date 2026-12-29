#ifndef __LRUV_CACHE_H__
#define __LRUV_CACHE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/data.h"
#include <stdio.h>

/* ---------- types */

typedef void (*lruv_delete_block_proc)(long block_index);
typedef boolean (*lruv_locked_block_proc)(long block_index);
typedef void (*lruv_header_proc)(FILE *file);
typedef char const *(*lruv_name_block_proc)(long block_index);

struct lruv_cache
{
	char name[32];
	lruv_delete_block_proc delete_block_proc;
	lruv_locked_block_proc locked_block_proc;
	long page_count;
	long page_size_bits;
	unsigned long frame_index;
	long first_block_index;
	long last_block_index;
	struct data_array *blocks;
	unsigned long signature;
};

struct lruv_cache_block
{
	short identifier;
	byte unused_flags[2];
	long page_count;
	long first_page_index;
	long next_block_index;
	long previous_block_index;
	unsigned long last_used_frame_index;
	unsigned long unused[1];
};

/* ---------- prototypes */

struct lruv_cache *lruv_new(char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc);
long lruv_allocation_size(long maximum_block_count);
void lruv_initialize(struct lruv_cache *cache, char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc);
void lruv_update_function_pointers(struct lruv_cache *cache, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc);
void lruv_delete(struct lruv_cache *cache);
void lruv_idle(struct lruv_cache *cache);
void lruv_flush(struct lruv_cache *cache);
long lruv_block_new(struct lruv_cache *cache, long size);
void lruv_block_delete(struct lruv_cache *cache, long block_index);
void lruv_block_touch(struct lruv_cache *cache, long block_index);
unsigned long lruv_block_get_address(struct lruv_cache *cache, long block_index);
boolean lruv_block_touched(struct lruv_cache *cache, long block_index);
void lruv_cache_get_page_usage(struct lruv_cache *cache, byte *page_usage);
void lruv_resize(struct lruv_cache *cache, long new_page_count);
boolean lruv_has_locked_proc(struct lruv_cache const *cache);
void lruv_debug_to_file(char const *path, char const *failed_allocation_name, long failed_allocation_size, struct lruv_cache *cache, lruv_header_proc header_proc, lruv_name_block_proc name_block_proc);

#endif
