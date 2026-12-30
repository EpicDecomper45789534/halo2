/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/lra_cache.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\lra_cache.c"
#else
#define THIS_FILE "memory\\lra_cache.c"
#endif

#define LRA_CACHE_SIGNATURE 'lrac'
#define LRA_CACHE_BLOCK_SIGNATURE 'Ablh'

#define LRA_CACHE_BLOCK_ALIGNMENT 4

enum
{
	_lra_cache_block_locked_bit,
	_lra_cache_block_purged_bit,
	NUMBER_OF_LRA_CACHE_BLOCK_FLAGS
};

/* ---------- types */

struct lra_cache_block
{
	void *user_data;
	unsigned long flags;
	long size;
	struct lra_cache_block *next_block;
};

struct lra_cache
{
	char name[32];
	long size;
	void *base_address;
	boolean free_base_address_on_dispose;
	struct lra_cache_block *last_block_allocated;
	lra_new_block_proc new_block;
	lra_purge_block_proc purge_block;
	unsigned long signature;
};

/* ---------- prototypes */

static void lra_default_new_block_proc(void *user_data, void *data);
static void lra_default_purge_block_proc(void *user_data);
static void lra_purge_block(struct lra_cache *cache, struct lra_cache_block *block);
static long get_cache_block_offset(struct lra_cache *cache, struct lra_cache_block *block);
static void verify_lra_cache_block(struct lra_cache *cache, struct lra_cache_block *block);
static void verify_lra_cache(struct lra_cache *cache);

/* ---------- code */

boolean lra_full(
	struct lra_cache *cache)
{
	return cache->last_block_allocated && cache->last_block_allocated->next_block;
}

struct lra_cache *lra_new(
	char const *name,
	long size,
	lra_new_block_proc new_block,
	lra_purge_block_proc purge_block,
	void *base_address)
{
	struct lra_cache *cache = (struct lra_cache *)match_malloc(THIS_FILE, 86, sizeof(struct lra_cache));

	match_assert(THIS_FILE, 88, size>=0);

	if (!new_block || !purge_block)
	{
		new_block = lra_default_new_block_proc;
		purge_block = lra_default_purge_block_proc;
	}

	if (cache)
	{
		boolean free_base_address_on_dispose = FALSE;

		if (!base_address)
		{
			base_address = match_malloc(THIS_FILE, 102, size);
			free_base_address_on_dispose = TRUE;
		}

		if (base_address)
		{
			match_assert(THIS_FILE, 107, !((long)base_address&3));

			csmemset(cache, 0, sizeof(struct lra_cache));
			csstrncpy(cache->name, name, sizeof(cache->name) - 1);
			cache->name[sizeof(cache->name) - 1] = 0;
			cache->size = size;
			cache->base_address = base_address;
			cache->last_block_allocated = NULL;
			cache->signature = LRA_CACHE_SIGNATURE;
			cache->free_base_address_on_dispose = free_base_address_on_dispose;
			cache->purge_block = purge_block;
			cache->new_block = new_block;

			verify_lra_cache(cache);
		}
		else
		{
			match_free(THIS_FILE, 126, cache);
			cache = NULL;
		}
	}

	return cache;
}

void lra_dispose(
	struct lra_cache *cache)
{
	verify_lra_cache(cache);

	if (cache->free_base_address_on_dispose)
	{
		match_free(THIS_FILE, 140, cache->base_address);
	}
	match_free(THIS_FILE, 141, cache);
}

void lra_flush(
	struct lra_cache *cache)
{
	verify_lra_cache(cache);

	if (cache->last_block_allocated)
	{
		struct lra_cache_block *block;

		for (block = (struct lra_cache_block *)cache->base_address; block; block = block->next_block)
		{
			lra_purge_block(cache, block);
		}
	}
	cache->last_block_allocated = NULL;
}

void lra_free(
	struct lra_cache *cache,
	void *pointer)
{
	struct lra_cache_block *block = (struct lra_cache_block *)pointer - 1;

	match_assert(THIS_FILE, 285, pointer);

	verify_lra_cache(cache);
	verify_lra_cache_block(cache, block);
	lra_purge_block(cache, block);
}

void lra_lock(
	struct lra_cache *cache,
	void *pointer)
{
	struct lra_cache_block *block = (struct lra_cache_block *)pointer - 1;

	match_assert(THIS_FILE, 301, pointer);

	verify_lra_cache(cache);
	verify_lra_cache_block(cache, block);
	block->flags |= FLAG(_lra_cache_block_locked_bit);
}

void lra_unlock(
	struct lra_cache *cache,
	void *pointer)
{
	struct lra_cache_block *block = (struct lra_cache_block *)pointer - 1;

	match_assert(THIS_FILE, 317, pointer);

	verify_lra_cache(cache);
	verify_lra_cache_block(cache, block);
	block->flags &= ~FLAG(_lra_cache_block_locked_bit);
}

void *lra_allocate(
	struct lra_cache *cache,
	long size,
	void *user_data)
{
	void *result = NULL;

	verify_lra_cache(cache);

	size += sizeof(struct lra_cache_block);
	if (size & (LRA_CACHE_BLOCK_ALIGNMENT - 1))
	{
		size = (size | (LRA_CACHE_BLOCK_ALIGNMENT - 1)) + 1;
	}

	if (size >= 0 && size <= cache->size)
	{
		struct lra_cache_block *previous_block = cache->last_block_allocated;
		struct lra_cache_block *next_block = previous_block ? previous_block->next_block : NULL;
		struct lra_cache_block *first_overlapping_block = NULL;
		short wrap_count = 0;

		do
		{
			long offset = previous_block ? get_cache_block_offset(cache, previous_block) + previous_block->size : 0;

			if (next_block)
			{
				verify_lra_cache_block(cache, next_block);
			}

			if (next_block && offset + size > get_cache_block_offset(cache, next_block))
			{
				if (next_block->flags & FLAG(_lra_cache_block_locked_bit))
				{
					first_overlapping_block = NULL;
					previous_block = next_block;
				}
				else if (!first_overlapping_block)
				{
					first_overlapping_block = next_block;
				}
				next_block = next_block->next_block;
			}
			else if (offset + size > cache->size)
			{
				next_block = (struct lra_cache_block *)cache->base_address;
				first_overlapping_block = previous_block = NULL;

				if (wrap_count++)
				{
					break;
				}
			}
			else
			{
				struct lra_cache_block *overlapping_block;
				struct lra_cache_block *block;

				for (overlapping_block = first_overlapping_block; overlapping_block && overlapping_block != next_block; overlapping_block = overlapping_block->next_block)
				{
					lra_purge_block(cache, overlapping_block);
				}

				block = (struct lra_cache_block *)((char *)cache->base_address + offset);
				block->flags = LRA_CACHE_BLOCK_SIGNATURE;
				block->size = size;
				block->user_data = user_data;
				block->next_block = next_block;
				result = block + 1;
				cache->new_block(user_data, result);

				if (previous_block)
				{
					previous_block->next_block = block;
				}
				cache->last_block_allocated = block;
			}
		}
		while (!result);
	}

	return result;
}

static void lra_default_new_block_proc(
	void *user_data,
	void *data)
{
	*(void **)user_data = data;
}

static void lra_default_purge_block_proc(
	void *user_data)
{
	*(void **)user_data = NULL;
}

static void lra_purge_block(
	struct lra_cache *cache,
	struct lra_cache_block *block)
{
	if (!(block->flags & FLAG(_lra_cache_block_purged_bit)))
	{
		cache->purge_block(block->user_data);
		block->flags &= ~FLAG(_lra_cache_block_locked_bit);
		block->flags |= FLAG(_lra_cache_block_purged_bit);
	}
}

static long get_cache_block_offset(
	struct lra_cache *cache,
	struct lra_cache_block *block)
{
	verify_lra_cache_block(cache, block);

	return (char *)block - (char *)cache->base_address;
}

static void verify_lra_cache_block(
	struct lra_cache *cache,
	struct lra_cache_block *block)
{
#ifdef DEBUG
	boolean valid = FALSE;

	if ((block->flags & ~MASK(NUMBER_OF_LRA_CACHE_BLOCK_FLAGS)) == LRA_CACHE_BLOCK_SIGNATURE &&
		block->size >= 0 &&
		block->size < cache->size)
	{
		long offset = (char *)block - (char *)cache->base_address;

		if (offset >= 0 && offset + block->size <= cache->size)
		{
			long next_offset = block->next_block ? (char *)block->next_block - (char *)cache->base_address : 0;

			if (next_offset >= 0 && next_offset + sizeof(struct lra_cache_block) <= cache->size)
			{
				valid = TRUE;
			}
		}
	}

	match_vassert(THIS_FILE, 401, valid, csprintf(temporary, "lra cache %s @%p block @%p appears to be corrupt", cache->name, cache, block));
#endif
}

static void verify_lra_cache(
	struct lra_cache *cache)
{
#ifdef DEBUG
	boolean valid = FALSE;

	match_assert(THIS_FILE, 411, cache);

	if (cache->signature == LRA_CACHE_SIGNATURE && cache->base_address && cache->size >= 0)
	{
		valid = TRUE;
	}

	match_vassert(THIS_FILE, 421, valid, csprintf(temporary, "lra cache %s @%p appears to be corrupt", cache->name, cache));

	if (cache->last_block_allocated)
	{
		verify_lra_cache_block(cache, cache->last_block_allocated);
	}
#endif
}
