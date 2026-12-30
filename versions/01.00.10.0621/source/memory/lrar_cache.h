#ifndef __LRAR_CACHE_H__
#define __LRAR_CACHE_H__

#include "cseries/cseries.h"

/* ---------- types */

struct lrar_cache;

typedef void (*lrar_new_block_proc)(void *user_data, short block_index);
typedef void (*lrar_purge_block_proc)(void *user_data);

/* ---------- prototypes */

struct lrar_cache *lrar_new(char const *name, unsigned long minimum_address, unsigned long maximum_address, short block_count, short alignment_bit, short boundary_bit, lrar_new_block_proc new_block, lrar_purge_block_proc purge_block);
void lrar_dispose(struct lrar_cache *cache);
void lrar_flush(struct lrar_cache *cache);
short lrar_allocate(struct lrar_cache *cache, long size, void *user_data);
unsigned long lrar_block_address(struct lrar_cache *cache, short block_index);
void lrar_deallocate(struct lrar_cache *cache, short block_index);

#endif
