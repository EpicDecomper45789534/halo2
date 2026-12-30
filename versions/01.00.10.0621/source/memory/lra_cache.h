#ifndef __LRA_CACHE_H__
#define __LRA_CACHE_H__

#include "cseries/cseries.h"

/* ---------- types */

struct lra_cache;

typedef void (*lra_new_block_proc)(void *user_data, void *data);
typedef void (*lra_purge_block_proc)(void *user_data);

/* ---------- prototypes */

boolean lra_full(struct lra_cache *cache);
struct lra_cache *lra_new(char const *name, long size, lra_new_block_proc new_block, lra_purge_block_proc purge_block, void *base_address);
void lra_dispose(struct lra_cache *cache);
void lra_flush(struct lra_cache *cache);
void lra_free(struct lra_cache *cache, void *pointer);
void lra_lock(struct lra_cache *cache, void *pointer);
void lra_unlock(struct lra_cache *cache, void *pointer);
void *lra_allocate(struct lra_cache *cache, long size, void *user_data);

#endif
