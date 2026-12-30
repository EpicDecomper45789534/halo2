/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/memory_pool.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\memory_pool.c"
#else
#define THIS_FILE "memory\\memory_pool.c"
#endif

#define POOL_SIGNATURE 'pool'
#define BLOCK_HEADER_SIGNATURE 'head'
#define BLOCK_TRAILER_SIGNATURE 'tail'
#define MEMORY_POOL_BLOCK_ALIGNMENT 4

/* ---------- prototypes */

static long memory_pool_block_compute_actual_size(long size);
static struct memory_pool_block *memory_pool_block_new(struct memory_pool *pool, long actual_size);
static void memory_pool_verify(struct memory_pool *pool);
static struct memory_pool_block *memory_pool_block_get(struct memory_pool *pool, void **reference);

/* ---------- code */

long memory_pool_allocation_size(
	long size)
{
	return size + sizeof(struct memory_pool);
}

void memory_pool_initialize(
	struct memory_pool *pool,
	char const *name,
	long size)
{
	csmemset(pool, 0, sizeof(struct memory_pool));
	pool->signature = POOL_SIGNATURE;
	csstrncpy(pool->name, name, sizeof(pool->name) - 1);
	pool->base_address = pool + 1;
	pool->size = size;
	pool->free_size = size;
	pool->first_block = NULL;
	pool->last_block = NULL;
}

long memory_pool_get_free_size(
	struct memory_pool *pool)
{
	return pool->free_size;
}

long memory_pool_get_used_size(
	struct memory_pool *pool)
{
	return pool->last_block == NULL ? 0 : (char *)pool->last_block + pool->last_block->size - (char *)pool->base_address;
}

long memory_pool_get_contiguous_free_size(
	struct memory_pool *pool)
{
	return pool->size - memory_pool_get_used_size(pool);
}

struct memory_pool *memory_pool_new(
	char const *name,
	long size)
{
	struct memory_pool *pool;

	pool = (struct memory_pool *)match_malloc(THIS_FILE, 73, memory_pool_allocation_size(size));
	if (pool)
	{
		memory_pool_initialize(pool, name, size);
	}

	return pool;
}

void memory_pool_delete(
	struct memory_pool *pool)
{
	memory_pool_verify(pool);
	csmemset(pool, 0, sizeof(struct memory_pool));
	match_free(THIS_FILE, 85, pool);
}

boolean memory_pool_block_allocate(
	struct memory_pool *pool,
	void **reference,
	long size)
{
	long actual_size = memory_pool_block_compute_actual_size(size);
	struct memory_pool_block *block;
	boolean success;

	memory_pool_verify(pool);
	match_assert(THIS_FILE, 156, size>=0);

	block = memory_pool_block_new(pool, actual_size);
	if (block)
	{
		block->header_signature = BLOCK_HEADER_SIGNATURE;
		block->size = actual_size;
		block->reference = reference;
		block->next_block = NULL;
		block->previous_block = pool->last_block;
		block->trailer_signature = BLOCK_TRAILER_SIGNATURE;

		if (!pool->first_block) pool->first_block = block;
		if (pool->last_block) pool->last_block->next_block = block;
		pool->last_block = block;

		pool->free_size -= block->size;

		match_assert(THIS_FILE, 188, pool->free_size>=0);

		*reference = block + 1;
		success = TRUE;
	}
	else
	{
		success = FALSE;
	}

	return success;
}

boolean memory_pool_block_reallocate(
	struct memory_pool *pool,
	void **reference,
	long new_size)
{
	struct memory_pool_block *block = memory_pool_block_get(pool, reference);
	char *maximum_address;
	long actual_new_size = memory_pool_block_compute_actual_size(new_size);

	match_assert(THIS_FILE, 206, new_size>=0);

	maximum_address = block->next_block ? (char *)block->next_block : (char *)pool->base_address + pool->size;

	if ((char *)block + actual_new_size <= maximum_address)
	{
		pool->free_size += block->size - actual_new_size;

		match_assert(THIS_FILE, 216, pool->free_size>=0 && pool->free_size<=pool->size);
		block->size = actual_new_size;
		return TRUE;
	}
	else
	{
		void *new_reference;

		if (memory_pool_block_allocate(pool, &new_reference, new_size))
		{

			match_assert(THIS_FILE, 232, actual_new_size>block->size);
			csmemcpy(new_reference, *reference, block->size - sizeof(struct memory_pool_block));
			memory_pool_block_free(pool, reference);
			memory_pool_block_get(pool, &new_reference)->reference = reference;
			*reference = new_reference;
			return TRUE;
		}
	}

	return FALSE;
}

void memory_pool_block_free(
	struct memory_pool *pool,
	void **reference)
{
	struct memory_pool_block *block = memory_pool_block_get(pool, reference);

	pool->free_size += block->size;
	match_assert(THIS_FILE, 262, pool->free_size<=pool->size);

	if (block->previous_block)
	{
		block->previous_block->next_block = block->next_block;
	}
	else
	{
		pool->first_block = block->next_block;
	}

	if (block->next_block)
	{
		block->next_block->previous_block = block->previous_block;
	}
	else
	{
		pool->last_block = block->previous_block;
	}

#ifdef DEBUG
	csmemset(block, 0, block->size);
#endif
}

void memory_pool_compact(
	struct memory_pool *pool)
{
	if (pool->first_block)
	{
		struct memory_pool_block *block = pool->first_block;
		struct memory_pool_block *previous_block = NULL;
		void *end_of_previous_block = pool->base_address;

		while (block)
		{
			if ((void *)block > end_of_previous_block)
			{
				csmemmove(end_of_previous_block, block, block->size);
				block = (struct memory_pool_block *)end_of_previous_block;
				*block->reference = block + 1;
			}

			block->previous_block = previous_block;
			if (previous_block)
			{
				previous_block->next_block = block;
			}
			else
			{
				pool->first_block = block;
			}

			end_of_previous_block = (char *)block + block->size;
			previous_block = block;
			block = block->next_block;
		}

		previous_block->next_block = NULL;
		pool->last_block = previous_block;
	}

	memory_pool_verify(pool);
}

static long memory_pool_block_compute_actual_size(
	long size)
{
	size += sizeof(struct memory_pool_block);
	if (size & (MEMORY_POOL_BLOCK_ALIGNMENT - 1))
	{
		size = (size | (MEMORY_POOL_BLOCK_ALIGNMENT - 1)) + 1;
	}

	return size;
}

static struct memory_pool_block *memory_pool_block_new(
	struct memory_pool *pool,
	long actual_size)
{
	char *end_of_last_block = pool->last_block ? (char *)pool->last_block + pool->last_block->size : (char *)pool->base_address;

	struct memory_pool_block *block;

	if (end_of_last_block + actual_size <= (char *)pool->base_address + pool->size)
	{
		block = (struct memory_pool_block *)end_of_last_block;
	}
	else
	{
		block = NULL;
	}

	return block;
}

static void memory_pool_verify(
	struct memory_pool *pool)
{
#ifdef DEBUG
	struct memory_pool_block *block;
	struct memory_pool_block *previous_block;

	match_assert(THIS_FILE, 372, pool->signature==POOL_SIGNATURE);
	match_assert(THIS_FILE, 373, pool->size>0);

	if (pool->verification_disabled)
	{
		return;
	}

	for (block = pool->first_block, previous_block = NULL; block; previous_block = block, block = block->next_block)
	{
		match_assert(THIS_FILE, 388, block->previous_block==previous_block);
		match_assert(THIS_FILE, 389, block->next_block || pool->last_block==block);

		match_assert(THIS_FILE, 391, block->header_signature==BLOCK_HEADER_SIGNATURE);
		match_assert(THIS_FILE, 392, block->trailer_signature==BLOCK_TRAILER_SIGNATURE);

		match_assert(THIS_FILE, 394, (byte *)block>=(byte *)pool->base_address);
		match_assert(THIS_FILE, 395, (byte *)block+block->size<=(byte *)pool->base_address+pool->size);
	}
#endif
}

static struct memory_pool_block *memory_pool_block_get(
	struct memory_pool *pool,
	void **reference)
{
	struct memory_pool_block *block;

	match_assert(THIS_FILE, 408, reference && (*reference));

	memory_pool_verify(pool);

	block = (struct memory_pool_block *)*reference - 1;

	match_vassert(THIS_FILE, 415, block->reference==reference, csprintf(temporary, "expected reference %08x but got %08x", block->reference, reference));

#ifdef DEBUG
	{
		struct memory_pool_block *other_block;

		for (other_block = pool->first_block; other_block && block != other_block; other_block = other_block->next_block)
		{
		}
		match_assert(THIS_FILE, 424, other_block);
	}
#endif

	return block;
}
