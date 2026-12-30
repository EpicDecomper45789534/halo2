/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/lrar_cache.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\lrar_cache.c"
#else
#define THIS_FILE "memory\\lrar_cache.c"
#endif

#define LRAR_CACHE_SIGNATURE 'lrar'
#define LRAR_CACHE_BLOCK_SIGNATURE 'Rblk'

/* ---------- types */

struct lrar_cache_block
{
	void *user_data;
	unsigned long signature;
	unsigned long address;
	long size;
};

struct lrar_cache
{
	char name[32];
	short alignment_bit;
	short boundary_bit;
	unsigned long minimum_address;
	unsigned long maximum_address;
	long size;
	struct lrar_cache_block *blocks;
	short oldest_block_index;
	short last_allocated_block_index;
	short block_count;
	lrar_new_block_proc new_block;
	lrar_purge_block_proc purge_block;
	unsigned long signature;
};

/* ---------- prototypes */

static void lrar_default_new_block_proc(void *user_data, short block_index);
static void lrar_default_purge_block_proc(void *user_data);
static void lrar_purge_block(struct lrar_cache *cache, struct lrar_cache_block *block);
static void verify_lrar_cache_block(struct lrar_cache *cache, struct lrar_cache_block *block);
static void verify_lrar_cache(struct lrar_cache *cache);
static struct lrar_cache_block *get_lrar_cache_block(struct lrar_cache *cache, short block_index);

/* ---------- code */

struct lrar_cache *lrar_new(
	char const *name,
	unsigned long minimum_address,
	unsigned long maximum_address,
	short block_count,
	short alignment_bit,
	short boundary_bit,
	lrar_new_block_proc new_block,
	lrar_purge_block_proc purge_block)
{
	struct lrar_cache *cache = (struct lrar_cache *)match_malloc(THIS_FILE, 86, sizeof(struct lrar_cache));

	match_assert(THIS_FILE, 88, minimum_address<maximum_address);

	if (minimum_address & MASK(alignment_bit))
	{
		minimum_address = (minimum_address | MASK(alignment_bit)) + 1;
	}

	if (!new_block || !purge_block)
	{
		new_block = lrar_default_new_block_proc;
		purge_block = lrar_default_purge_block_proc;
	}

	match_assert(THIS_FILE, 102, alignment_bit>=0);
	match_assert(THIS_FILE, 103, boundary_bit==NONE || boundary_bit>=0);
	match_assert(THIS_FILE, 104, block_count>0);

	if (cache)
	{
		struct lrar_cache_block *blocks = (struct lrar_cache_block *)match_malloc(THIS_FILE, 108, block_count * sizeof(struct lrar_cache_block));

		if (blocks)
		{
			csmemset(cache, 0, sizeof(struct lrar_cache));
			csmemset(blocks, 0, block_count * sizeof(struct lrar_cache_block));
			csstrncpy(cache->name, name, sizeof(cache->name) - 1);
			cache->name[sizeof(cache->name) - 1] = 0;
			cache->minimum_address = minimum_address;
			cache->maximum_address = maximum_address;
			cache->size = cache->maximum_address - cache->minimum_address;
			cache->alignment_bit = alignment_bit;
			cache->boundary_bit = boundary_bit;
			cache->blocks = blocks;
			cache->last_allocated_block_index = cache->oldest_block_index = NONE;
			cache->block_count = block_count;
			cache->purge_block = purge_block;
			cache->new_block = new_block;
			cache->signature = LRAR_CACHE_SIGNATURE;

			verify_lrar_cache(cache);
		}
		else
		{
			match_free(THIS_FILE, 138, cache);
			cache = NULL;
		}
	}

	return cache;
}

void lrar_dispose(
	struct lrar_cache *cache)
{
	verify_lrar_cache(cache);

	match_free(THIS_FILE, 152, cache->blocks);
	match_free(THIS_FILE, 153, cache);
}

void lrar_flush(
	struct lrar_cache *cache)
{
	short block_index;

	verify_lrar_cache(cache);

	block_index = cache->oldest_block_index;
	while (block_index != NONE)
	{
		struct lrar_cache_block *block = get_lrar_cache_block(cache, block_index);

		lrar_purge_block(cache, block);

		if (block_index == cache->last_allocated_block_index)
		{
			block_index = NONE;
		}
		else
		{
			block_index = block_index + 1;
			if (block_index == cache->block_count)
			{
				block_index = 0;
			}
		}
	}

	cache->oldest_block_index = NONE;
	cache->last_allocated_block_index = NONE;
}

short lrar_allocate(
	struct lrar_cache *cache,
	long size,
	void *user_data)
{
	short new_block_index = NONE;

	verify_lrar_cache(cache);

	if (size & MASK(cache->alignment_bit))
	{
		size = (size | MASK(cache->alignment_bit)) + 1;
	}

	if (size >= 0 && size <= cache->size)
	{
		short block_index = cache->oldest_block_index;
		boolean done = FALSE;

		new_block_index = cache->last_allocated_block_index == NONE ? 0 : cache->last_allocated_block_index + 1;

		if (new_block_index >= cache->block_count)
		{
			new_block_index = 0;
		}

		while (!done)
		{
			unsigned long new_block_address;
			unsigned long adjusted_new_block_address;

			if (cache->last_allocated_block_index == NONE)
			{
				new_block_address = cache->minimum_address;
			}
			else
			{
				struct lrar_cache_block *last_block = get_lrar_cache_block(cache, cache->last_allocated_block_index);

				new_block_address = last_block->address + last_block->size;
			}

			adjusted_new_block_address = new_block_address;
			if (cache->boundary_bit != NONE)
			{
				unsigned long boundary_mask = ~MASK(cache->boundary_bit);

				if ((new_block_address & boundary_mask) != ((new_block_address + size) & boundary_mask))
				{
					adjusted_new_block_address = (new_block_address & boundary_mask) + FLAG(cache->boundary_bit);
				}
			}

			if (block_index != NONE)
			{
				struct lrar_cache_block *block = get_lrar_cache_block(cache, block_index);

				while (block_index == new_block_index ||
					(new_block_address <= block->address && adjusted_new_block_address + size > block->address))
				{
					lrar_purge_block(cache, block);
					block->signature = NONE;

					block_index += 1;
					if (block_index >= cache->block_count)
					{
						block_index = 0;
					}
					block = get_lrar_cache_block(cache, block_index);
				}
			}

			if (adjusted_new_block_address + size > cache->maximum_address)
			{
				cache->last_allocated_block_index = NONE;
			}
			else
			{
				struct lrar_cache_block *new_block = cache->blocks + new_block_index;
				short test_block_index;

				match_assert(THIS_FILE, 273, adjusted_new_block_address>=cache->minimum_address && adjusted_new_block_address+size<=cache->maximum_address);

				for (test_block_index = 0; test_block_index < cache->block_count; test_block_index++)
				{
					struct lrar_cache_block *test_block = cache->blocks + test_block_index;

					if (test_block->signature == LRAR_CACHE_BLOCK_SIGNATURE)
					{
						match_assert(THIS_FILE, 284, adjusted_new_block_address>=test_block->address+test_block->size || adjusted_new_block_address+size<=test_block->address);
					}
				}

				new_block->signature = LRAR_CACHE_BLOCK_SIGNATURE;
				new_block->size = size;
				new_block->address = adjusted_new_block_address;
				new_block->user_data = user_data;
				cache->new_block(user_data, new_block_index);
				done = TRUE;
			}
		}

		cache->last_allocated_block_index = new_block_index;
		if (block_index == NONE)
		{
			block_index = new_block_index;
		}
		cache->oldest_block_index = block_index;
	}

	return new_block_index;
}

unsigned long lrar_block_address(
	struct lrar_cache *cache,
	short block_index)
{
	return get_lrar_cache_block(cache, block_index)->address;
}

void lrar_deallocate(
	struct lrar_cache *cache,
	short block_index)
{
	verify_lrar_cache(cache);

	lrar_purge_block(cache, get_lrar_cache_block(cache, block_index));
}

static struct lrar_cache_block *get_lrar_cache_block(
	struct lrar_cache *cache,
	short block_index)
{
	struct lrar_cache_block *block;

	verify_lrar_cache(cache);
	match_assert(THIS_FILE, 366, block_index>=0 && block_index<cache->block_count);

	block = cache->blocks + block_index;
	verify_lrar_cache_block(cache, block);

	return block;
}

static void lrar_default_new_block_proc(
	void *user_data,
	short block_index)
{
	*(short *)user_data = block_index;
}

static void lrar_default_purge_block_proc(
	void *user_data)
{
	*(short *)user_data = NONE;
}

static void lrar_purge_block(
	struct lrar_cache *cache,
	struct lrar_cache_block *block)
{
	if (block->user_data)
	{
		cache->purge_block(block->user_data);
		block->user_data = NULL;
	}
}

static void verify_lrar_cache_block(
	struct lrar_cache *cache,
	struct lrar_cache_block *block)
{
#ifdef DEBUG
	boolean valid = FALSE;

	if (block->signature == LRAR_CACHE_BLOCK_SIGNATURE &&
		block->size >= 0 &&
		block->size < cache->size &&
		block->address >= cache->minimum_address &&
		block->address + block->size <= cache->maximum_address)
	{
		valid = TRUE;
	}
	match_vassert(THIS_FILE, 390, valid, csprintf(temporary, "lrar cache %s @%p block @%p appears to be corrupt", cache->name, cache, block));
#endif
}

static void verify_lrar_cache(
	struct lrar_cache *cache)
{
#ifdef DEBUG
	boolean valid = FALSE;

	if (cache->signature == LRAR_CACHE_SIGNATURE &&
		cache->minimum_address < cache->maximum_address &&
		cache->size > 0 &&
		cache->block_count > 0)
	{
		valid = TRUE;
	}
	match_vassert(THIS_FILE, 409, valid, csprintf(temporary, "lrar cache %s @%p appears to be corrupt", cache->name, cache));
#endif
}
