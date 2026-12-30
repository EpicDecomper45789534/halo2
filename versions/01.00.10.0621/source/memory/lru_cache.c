/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/lru_cache.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\lru_cache.c"
#else
#define THIS_FILE "memory\\lru_cache.c"
#endif

#define LRU_CACHE_SIGNATURE 'lruc'
#define LRU_CACHE_BLOCK_SIGNATURE 'Ublj'
#define LRU_CACHE_BLOCK_LOCKED_FLAG 1
#define LRU_CACHE_BLOCK_ALIGNMENT 4

/* ---------- types */

struct lru_cache_block
{
	void *user_data;
	unsigned long flags;
	unsigned long sequence;
	unsigned long unused;
};

struct lru_cache
{
	char name[32];
	long block_count;
	long block_size;
	long total_size;
	lru_new_block_proc new_block;
	lru_purge_block_proc purge_block;
	void *base_address;
	boolean free_base_address_on_dispose;
	unsigned long sequence;
	long used_block_count;
	unsigned long signature;
};

/* ---------- prototypes */

static void lru_default_new_block_proc(void *user_data, void *data);
static void lru_default_purge_block_proc(void *user_data);
static long get_lru_cache_block_offset(struct lru_cache *cache, struct lru_cache_block *block);
static void verify_lru_cache_block(struct lru_cache *cache, struct lru_cache_block *block);
static void verify_lru_cache(struct lru_cache *cache);

/* ---------- code */

struct lru_cache *lru_new(
	char const *name,
	long total_size,
	long block_size,
	lru_new_block_proc new_block,
	lru_purge_block_proc purge_block,
	void *base_address)
{
	struct lru_cache *cache;
	long block_count;

	match_assert(THIS_FILE, 94, block_size>=0);
	match_assert(THIS_FILE, 95, total_size>=block_size);

	if (!new_block || !purge_block)
	{
		new_block = lru_default_new_block_proc;
		purge_block = lru_default_purge_block_proc;
	}

	block_size += sizeof(struct lru_cache_block);
	if (block_size & (LRU_CACHE_BLOCK_ALIGNMENT - 1))
	{
		block_size = (block_size | (LRU_CACHE_BLOCK_ALIGNMENT - 1)) + 1;
	}
	block_count = total_size / block_size;

	cache = (struct lru_cache *)match_malloc(THIS_FILE, 110, sizeof(struct lru_cache));
	if (cache)
	{
		boolean free_base_address_on_dispose = FALSE;

		if (!base_address)
		{
			base_address = match_malloc(THIS_FILE, 117, block_count * block_size);
			free_base_address_on_dispose = TRUE;
		}

		if (base_address)
		{
			csmemset(cache, 0, sizeof(struct lru_cache));
			cache->block_count = block_count;
			cache->block_size = block_size;
			cache->total_size = block_size * block_count;
			cache->signature = LRU_CACHE_SIGNATURE;
			cache->base_address = base_address;
			cache->new_block = new_block;
			cache->sequence = 0;
			cache->used_block_count = 0;
			cache->purge_block = purge_block;
			cache->free_base_address_on_dispose = free_base_address_on_dispose;
			csstrncpy(cache->name, name, sizeof(cache->name) - 1);
			cache->name[sizeof(cache->name) - 1] = 0;

			verify_lru_cache(cache);
		}
		else
		{
			match_free(THIS_FILE, 142, cache);
			cache = NULL;
		}
	}

	return cache;
}

void lru_dispose(
	struct lru_cache *cache)
{
	verify_lru_cache(cache);

	if (cache->free_base_address_on_dispose)
	{
		match_free(THIS_FILE, 156, cache->base_address);
	}
	match_free(THIS_FILE, 157, cache);
}

void lru_flush(
	struct lru_cache *cache)
{
	long block_index;
	struct lru_cache_block *block;

	verify_lru_cache(cache);

	for (block_index = 0, block = (struct lru_cache_block *)cache->base_address;
		block_index < cache->used_block_count;
		block_index++, block = (struct lru_cache_block *)offset_pointer(block, cache->block_size))
	{
		verify_lru_cache_block(cache, block);
		cache->purge_block(block->user_data);
	}
	cache->used_block_count = 0;
}

long lru_free_blocks(
	struct lru_cache *cache)
{
	verify_lru_cache(cache);

	return cache->block_count - cache->used_block_count;
}

void *lru_allocate(
	struct lru_cache *cache,
	void *user_data)
{
	struct lru_cache_block *block = NULL;
	void *result = NULL;

	verify_lru_cache(cache);

	if (cache->used_block_count == cache->block_count)
	{
		long block_index;
		unsigned long oldest_sequence;
		struct lru_cache_block *candidate;

		for (block_index = 0, candidate = (struct lru_cache_block *)cache->base_address; block_index < cache->used_block_count;
			block_index++, candidate = (struct lru_cache_block *)offset_pointer(candidate, cache->block_size))
		{
			verify_lru_cache_block(cache, candidate);
			if (!(candidate->flags & LRU_CACHE_BLOCK_LOCKED_FLAG) && (!block || oldest_sequence > candidate->sequence))
			{
				block = candidate;
				oldest_sequence = candidate->sequence;
			}
		}

		if (block)
		{
			cache->purge_block(block->user_data);
		}
	}
	else
	{
		block = (struct lru_cache_block *)((char *)cache->base_address + cache->used_block_count * cache->block_size);
		cache->used_block_count++;
	}

	if (block)
	{
		block->flags = LRU_CACHE_BLOCK_SIGNATURE;
		block->user_data = user_data;
		block->sequence = cache->sequence;
		cache->sequence++;
		block->unused = 0;
		result = block + 1;
		cache->new_block(block->user_data, result);
	}

	return result;
}

void lru_lock(
	struct lru_cache *cache,
	void *data)
{
	struct lru_cache_block *block = (struct lru_cache_block *)data - 1;

	verify_lru_cache(cache);
	verify_lru_cache_block(cache, block);

	block->flags |= LRU_CACHE_BLOCK_LOCKED_FLAG;
}

void lru_unlock(
	struct lru_cache *cache,
	void *data)
{
	struct lru_cache_block *block = (struct lru_cache_block *)data - 1;

	verify_lru_cache(cache);
	verify_lru_cache_block(cache, block);

	block->flags &= ~LRU_CACHE_BLOCK_LOCKED_FLAG;
}

void lru_touch(
	struct lru_cache *cache,
	void *data)
{
	struct lru_cache_block *block = (struct lru_cache_block *)data - 1;

	verify_lru_cache(cache);
	verify_lru_cache_block(cache, block);

	block->sequence = cache->sequence;
	cache->sequence++;
}

static void lru_default_new_block_proc(
	void *user_data,
	void *data)
{
	*(void **)user_data = data;
}

static void lru_default_purge_block_proc(
	void *user_data)
{
	*(void **)user_data = NULL;
}

static long get_lru_cache_block_offset(
	struct lru_cache *cache,
	struct lru_cache_block *block)
{
	verify_lru_cache_block(cache, block);

	return (char *)block - (char *)cache->base_address;
}

static void verify_lru_cache_block(
	struct lru_cache *cache,
	struct lru_cache_block *block)
{
#ifdef DEBUG
	boolean valid = FALSE;
	long offset;

	if ((block->flags & ~LRU_CACHE_BLOCK_LOCKED_FLAG) == LRU_CACHE_BLOCK_SIGNATURE &&
		block->unused == 0 &&
		(offset = get_lru_cache_block_offset(cache, block)) >= 0 &&
		offset + cache->block_size <= cache->total_size &&
		block->sequence < cache->sequence)
	{
		valid = TRUE;
	}
	match_vassert(THIS_FILE, 342, valid, csprintf(temporary, "lru cache %s @%p block @%p appears to be corrupt", cache->name, cache, block));
#endif
}

static void verify_lru_cache(
	struct lru_cache *cache)
{
#ifdef DEBUG
	boolean valid = FALSE;

	if (cache->signature == LRU_CACHE_SIGNATURE &&
		cache->base_address &&
		cache->new_block &&
		cache->purge_block &&
		cache->total_size == cache->block_size * cache->block_count &&
		cache->block_size >= sizeof(struct lru_cache_block) &&
		cache->block_count >= 0 &&
		cache->used_block_count >= 0 &&
		cache->used_block_count <= cache->block_count)
	{
		valid = TRUE;
	}
	match_vassert(THIS_FILE, 363, valid, csprintf(temporary, "lru cache %s @%p appears to be corrupt", cache->name, cache));
#endif
}
