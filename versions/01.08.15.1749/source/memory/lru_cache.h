#ifndef __LRU_CACHE_H__
#define __LRU_CACHE_H__

#include "cseries/cseries.h"

/* ---------- types */

struct lru_cache;

typedef void (*lru_new_block_proc)(void *user_data, void *data);
typedef void (*lru_purge_block_proc)(void *user_data);

/* ---------- prototypes */

struct lru_cache *lru_new(char const *name, long total_size, long block_size, lru_new_block_proc new_block, lru_purge_block_proc purge_block, void *base_address);
void lru_dispose(struct lru_cache *cache);
void lru_flush(struct lru_cache *cache);
long lru_free_blocks(struct lru_cache *cache);
void *lru_allocate(struct lru_cache *cache, void *user_data);
void lru_lock(struct lru_cache *cache, void *data);
void lru_unlock(struct lru_cache *cache, void *data);
void lru_touch(struct lru_cache *cache, void *data);

#endif
