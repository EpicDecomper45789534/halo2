/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/stack_memory_pool.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\stack_memory_pool.c"
#else
#define THIS_FILE "memory\\stack_memory_pool.c"
#endif

enum
{
	MEMORY_BLOCK_HEADER_SIGNATURE = 'fryd',
	MEMORY_BLOCK_TRAILER_SIGNATURE = 'chkn',

#ifdef DEBUG
	MEMORY_BLOCK_OVERHEAD = sizeof(struct memory_block) + sizeof(unsigned long),
#else
	MEMORY_BLOCK_OVERHEAD = sizeof(struct memory_block),
#endif
#ifdef DEBUG
	MEMORY_BLOCK_FIELDS_SIZE = offsetof(struct memory_block, signature),
#else
	MEMORY_BLOCK_FIELDS_SIZE = sizeof(struct memory_block),
#endif
	MEMORY_BLOCK_SIZE_MASK = 0x7FFFFFFF,
	MEMORY_BLOCK_LOCKED_FLAG = 0x80000000
};

/* ---------- macros */

#define MEMORY_BLOCK_SIZE(block) ((block)->bits & MEMORY_BLOCK_SIZE_MASK)

#define stack_memory_pool_statistics_add(pool, block) \
	(pool)->statistics.current_size += memory_block_get_real_size(block); \
	(pool)->statistics.current_count++; \
	stack_memory_pool_statistics_update(pool, block)

#define stack_memory_pool_statistics_update(pool, block) \
	if ((pool)->statistics.current_size > (pool)->statistics.maximum_size) \
	{ \
		(pool)->statistics.maximum_size = (pool)->statistics.current_size; \
	} \
	if ((pool)->statistics.current_count > (pool)->statistics.maximum_count) \
	{ \
		(pool)->statistics.maximum_count = (pool)->statistics.current_count; \
	} \
	if (memory_block_get_real_size(block) > (pool)->statistics.largest_block_size) \
	{ \
		(pool)->statistics.largest_block_size = memory_block_get_real_size(block); \
	}

/* ---------- prototypes */

static void memory_block_set_size_and_index(struct memory_block *block, unsigned long size, long index);
static unsigned long memory_block_get_real_size(struct memory_block *block);
static unsigned long memory_block_get_user_size(struct memory_block *block);
static long memory_block_get_pool_index(struct memory_block *block);
static unsigned long stack_memory_pool_free_space_at_end_of_pool(struct stack_memory_pool *pool);
static long stack_memory_pool_find_first_unused_memory_block(struct stack_memory_pool *pool);
static void stack_memory_pool_set_next_block_index(struct stack_memory_pool *pool);
static byte *stack_memory_pool_find_space_between_blocks(struct stack_memory_pool *pool, unsigned long size, struct memory_block **previous_block_reference);
static boolean memory_block_valid(struct memory_block *block);
static void memory_block_lock(struct memory_block *block);
static void memory_block_unlock(struct memory_block *block);
static boolean memory_block_is_locked(struct memory_block *block);
static void *memory_block_get_user_address(struct memory_block *block);
static void stack_memory_pool_compact(struct stack_memory_pool *pool);
static boolean stack_memory_pool_valid_block(struct stack_memory_pool *pool, struct memory_block *reference);
static void stack_memory_pool_dispose_block(struct stack_memory_pool *pool, struct memory_block *reference);
static void *stack_memory_pool_lock_block(struct stack_memory_pool *pool, struct memory_block *reference);
static void stack_memory_pool_unlock_block(struct stack_memory_pool *pool, struct memory_block *reference);
static struct memory_block *stack_memory_pool_allocate(struct stack_memory_pool *pool, unsigned long size MEMORY_DEBUG_PARAMETERS);
static struct memory_block *stack_memory_pool_new_block(struct stack_memory_pool *pool, unsigned long size MEMORY_DEBUG_PARAMETERS);
static struct memory_block *stack_memory_pool_new_block_clear(struct stack_memory_pool *pool, unsigned long size MEMORY_DEBUG_PARAMETERS);
static struct memory_block *stack_memory_pool_resize_block(struct stack_memory_pool *pool, struct memory_block *block, unsigned long size MEMORY_DEBUG_PARAMETERS);

/* ---------- code */

boolean pool_resize_handle(
	struct stack_memory_pool *pool,
	struct memory_block **h,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	boolean success;
	struct memory_block *block;

	match_assert(THIS_FILE, 193, h);

	block = *h;
	success = stack_memory_pool_valid_block(pool, block);
	match_vassert(THIS_FILE, 197, success, "not a valid handle, or trying to resize a locked handle");

	if (success)
	{
		unsigned long old_size = memory_block_get_real_size(block);

		block = stack_memory_pool_resize_block(pool, block, size MEMORY_DEBUG_ARGUMENTS);
		if (block)
		{
			*h = block;
			pool->statistics.current_size += memory_block_get_real_size(block) - old_size;
			if (pool->statistics.current_size > pool->statistics.maximum_size)
			{
				pool->statistics.maximum_size = pool->statistics.current_size;
			}
			if (memory_block_get_real_size(block) > pool->statistics.largest_block_size)
			{
				pool->statistics.largest_block_size = memory_block_get_real_size(block);
			}
		}
		else
		{
			success = FALSE;
		}
	}

	return success;
}

void dispose_handle(
	struct stack_memory_pool *pool,
	struct memory_block *reference)
{
	struct memory_block *block = reference;
	unsigned long size;

	match_vassert(THIS_FILE, 232, stack_memory_pool_valid_block(pool, block), "not a valid handle, or handle is locked");

	size = memory_block_get_real_size(block);
	stack_memory_pool_dispose_block(pool, block);
	pool->statistics.current_size -= size;
	pool->statistics.current_count--;
}

void lock_handle(
	struct stack_memory_pool *pool,
	struct memory_block **h)
{
	struct memory_block *block;

	match_assert(THIS_FILE, 247, h);

	block = *h;
	match_vassert(THIS_FILE, 250, stack_memory_pool_valid_block(pool, block), "not a valid handle, or handle is already locked");

	*h = (struct memory_block *)stack_memory_pool_lock_block(pool, block);
}

void unlock_handle(
	struct stack_memory_pool *pool,
	void *h)
{
	struct memory_block *block = NULL;
	long index;

	match_assert(THIS_FILE, 263, h);

	for (index = 0; index < (unsigned long)pool->number_of_blocks; index++)
	{
		if (pool->blocks[index] && memory_block_get_user_address(pool->blocks[index]) == h)
		{
			block = pool->blocks[index];
			break;
		}
	}

	match_vassert(THIS_FILE, 273, block, "invalid handle, or handle was not locked");

	stack_memory_pool_unlock_block(pool, block);
}

void dispose_pointer(
	struct stack_memory_pool *pool,
	void *p)
{
	struct memory_block *block;
	unsigned long size;

	match_assert(THIS_FILE, 407, p);

	block = (struct memory_block *)((byte *)p - MEMORY_BLOCK_FIELDS_SIZE);
#ifdef DEBUG
	block = (struct memory_block *)((byte *)block - sizeof(block->signature));
#endif
	match_vassert(THIS_FILE, 413, stack_memory_pool_valid_block(pool, block), "invalid pointer");

	size = memory_block_get_real_size(block);
	stack_memory_pool_dispose_block(pool, block);
	pool->statistics.current_size -= size;
	pool->statistics.current_count--;
}

void stack_memory_pool_reset(
	struct stack_memory_pool *pool)
{
	char *name;
	byte *base_address;
	struct memory_block **blocks_array;
	long number_of_blocks;
	unsigned long pool_size;

	match_assert(THIS_FILE, 432, pool);

	name = pool->name;
	base_address = pool->base_address;
	number_of_blocks = pool->number_of_blocks;
	blocks_array = pool->blocks;
	pool_size = pool->pool_size;

	csmemset(pool->blocks, 0, pool->number_of_blocks * sizeof(struct memory_block *));
	csmemset(pool, 0, offsetof(struct stack_memory_pool, blocks));

	pool->name = name;
	pool->base_address = base_address;
	pool->number_of_blocks = number_of_blocks;
	pool->pool_size = pool_size;
	csmemcpy(pool->blocks, &blocks_array, sizeof(blocks_array));
}

struct memory_block *pool_new_handle(
	struct stack_memory_pool *pool,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	struct memory_block *block = stack_memory_pool_new_block(pool, size MEMORY_DEBUG_ARGUMENTS);

	if (block)
	{
		stack_memory_pool_statistics_add(pool, block);
		return block;
	}

	return NULL;
}

struct memory_block *pool_new_handle_clear(
	struct stack_memory_pool *pool,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	struct memory_block *block = stack_memory_pool_new_block_clear(pool, size MEMORY_DEBUG_ARGUMENTS);

	if (block)
	{
		stack_memory_pool_statistics_add(pool, block);
		return block;
	}

	return NULL;
}

void *pool_new_pointer(
	struct stack_memory_pool *pool,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	void *result = NULL;
	struct memory_block *block = stack_memory_pool_new_block(pool, size MEMORY_DEBUG_ARGUMENTS);

	if (block)
	{
		stack_memory_pool_lock_block(pool, block);
		result = memory_block_get_user_address(block);
		stack_memory_pool_statistics_add(pool, block);
	}

	return result;
}

void *pool_new_pointer_clear(
	struct stack_memory_pool *pool,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	void *result = NULL;
	struct memory_block *block = stack_memory_pool_new_block_clear(pool, size MEMORY_DEBUG_ARGUMENTS);

	if (block)
	{
		stack_memory_pool_lock_block(pool, block);
		result = memory_block_get_user_address(block);
		stack_memory_pool_statistics_add(pool, block);
	}

	return result;
}

void *pool_resize_pointer(
	struct stack_memory_pool *pool,
	void *p,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	struct memory_block *block = p ? (struct memory_block *)((byte *)p - MEMORY_BLOCK_FIELDS_SIZE) : NULL;
	long old_size = 0;

	if (block)
	{
#ifdef DEBUG
		block = (struct memory_block *)((byte *)block - sizeof(block->signature));
#endif
		old_size = memory_block_get_real_size(block);
	}

	block = stack_memory_pool_resize_block(pool, block, size MEMORY_DEBUG_ARGUMENTS);

	if (block)
	{
		if (!memory_block_is_locked(block))
		{
			stack_memory_pool_lock_block(pool, block);
		}
		p = memory_block_get_user_address(block);
		pool->statistics.current_size += memory_block_get_real_size(block) - old_size;
		pool->statistics.current_count += old_size > 0 ? 0 : 1;
		stack_memory_pool_statistics_update(pool, block);
	}
	else
	{
		p = NULL;
	}

	return p;
}

static boolean memory_block_valid(
	struct memory_block *block)
{
	boolean valid;

	if (!block)
	{
		valid = FALSE;
	}
	else
	{
		unsigned long size = memory_block_get_real_size(block);

		if (size - MEMORY_BLOCK_OVERHEAD <= 0)
		{
			match_assert(THIS_FILE, 484, !"pointer has invalid size");
			valid = FALSE;
		}
#ifdef DEBUG
		else if (block->signature != MEMORY_BLOCK_HEADER_SIGNATURE)
		{
			match_assert(THIS_FILE, 489, !"this memory has been corrupted");
			valid = FALSE;
		}
		else if (*(unsigned long *)((byte *)block + size - sizeof(unsigned long)) != MEMORY_BLOCK_TRAILER_SIGNATURE)
		{
			match_assert(THIS_FILE, 494, !"wrote beyond the valid address space for this block");
			valid = FALSE;
		}
#endif
		else
		{
			valid = TRUE;
		}
	}

	return valid;
}

static void memory_block_lock(
	struct memory_block *block)
{
	match_assert(THIS_FILE, 515, memory_block_valid(block));

	block->bits |= MEMORY_BLOCK_LOCKED_FLAG;
}

static void memory_block_unlock(
	struct memory_block *block)
{
	match_assert(THIS_FILE, 524, memory_block_valid(block));

	block->bits &= ~MEMORY_BLOCK_LOCKED_FLAG;
}

static boolean memory_block_is_locked(
	struct memory_block *block)
{
	match_assert(THIS_FILE, 533, memory_block_valid(block));

	return TEST_FLAG(block->bits, 31) ? TRUE : FALSE;
}

static void memory_block_set_size_and_index(
	struct memory_block *block,
	unsigned long size,
	long index)
{
	match_assert(THIS_FILE, 543, block);

	block->bits = size;
	block->index = index;
#ifdef DEBUG
	block->signature = MEMORY_BLOCK_HEADER_SIGNATURE;
	*(unsigned long *)((byte *)block + size - sizeof(unsigned long)) = MEMORY_BLOCK_TRAILER_SIGNATURE;
#endif
}

static unsigned long memory_block_get_real_size(
	struct memory_block *block)
{
	match_assert(THIS_FILE, 559, block);

	return MEMORY_BLOCK_SIZE(block);
}

static unsigned long memory_block_get_user_size(
	struct memory_block *block)
{
	match_assert(THIS_FILE, 567, block);

	return memory_block_get_real_size(block) - MEMORY_BLOCK_OVERHEAD;
}

static void *memory_block_get_user_address(
	struct memory_block *block)
{
	match_assert(THIS_FILE, 575, memory_block_valid(block));

	return block + 1;
}

static long memory_block_get_pool_index(
	struct memory_block *block)
{
	match_assert(THIS_FILE, 586, block);

	return block->index;
}

static struct memory_block *stack_memory_pool_new_block(
	struct stack_memory_pool *pool,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	return stack_memory_pool_allocate(pool, size MEMORY_DEBUG_ARGUMENTS);
}

static struct memory_block *stack_memory_pool_new_block_clear(
	struct stack_memory_pool *pool,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	struct memory_block *block = stack_memory_pool_allocate(pool, size MEMORY_DEBUG_ARGUMENTS);

	if (block)
	{
		csmemset(memory_block_get_user_address(block), 0, size);
	}

	return block;
}

static struct memory_block *stack_memory_pool_resize_block(
	struct stack_memory_pool *pool,
	struct memory_block *reference,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	struct memory_block *result = NULL;

	if (size > 0)
	{
		if (!reference)
		{
			result = stack_memory_pool_allocate(pool, size MEMORY_DEBUG_ARGUMENTS);
		}
		else
		{
			match_assert(THIS_FILE, 692, stack_memory_pool_valid_block(pool, reference));

			if (memory_block_get_user_size(reference) >= size)
			{
				result = reference;
			}
			else
			{
				result = stack_memory_pool_allocate(pool, size MEMORY_DEBUG_ARGUMENTS);
				if (result)
				{
					csmemcpy(memory_block_get_user_address(result), memory_block_get_user_address(reference), memory_block_get_user_size(reference));
					stack_memory_pool_dispose_block(pool, reference);
				}
			}
		}
	}

	return result;
}

static void stack_memory_pool_dispose_block(
	struct stack_memory_pool *pool,
	struct memory_block *reference)
{
	long index;

	match_assert(THIS_FILE, 723, stack_memory_pool_valid_block(pool, reference));

	index = memory_block_get_pool_index(reference);

	if (reference->previous_block)
	{
		reference->previous_block->next_block = reference->next_block;
	}
	if (reference->next_block)
	{
		reference->next_block->previous_block = reference->previous_block;
	}
	if (reference == pool->first_block)
	{
		pool->first_block = reference->next_block;
	}
	if (reference == pool->last_block)
	{
		pool->last_block = reference->previous_block;
	}

	pool->blocks[index] = NULL;
	pool->next_block_index = !pool->first_block ? 0 : index;
}

static void *stack_memory_pool_lock_block(
	struct stack_memory_pool *pool,
	struct memory_block *reference)
{
	match_assert(THIS_FILE, 741, stack_memory_pool_valid_block(pool, reference) && !memory_block_is_locked(reference));

	memory_block_lock(reference);

	return memory_block_get_user_address(reference);
}

static void stack_memory_pool_unlock_block(
	struct stack_memory_pool *pool,
	struct memory_block *reference)
{
	match_assert(THIS_FILE, 752, stack_memory_pool_valid_block(pool, reference) && memory_block_is_locked(reference));

	memory_block_unlock(reference);
}

static unsigned long stack_memory_pool_free_space_at_end_of_pool(
	struct stack_memory_pool *pool)
{
	unsigned long free_space;

	match_assert(THIS_FILE, 764, pool && pool->base_address);

	if (!pool->first_block)
	{
		free_space = pool->pool_size;
	}
	else
	{
		free_space = pool->pool_size - ((byte *)pool->last_block + memory_block_get_real_size(pool->last_block) - pool->base_address);
	}

	return free_space;
}

static long stack_memory_pool_find_first_unused_memory_block(
	struct stack_memory_pool *pool)
{
	long index;
	long result;

	match_assert(THIS_FILE, 784, pool);

	index = 0;
	result = NONE;
	for (; index < (unsigned long)pool->number_of_blocks; index++)
	{
		if (!pool->blocks[index])
		{
			result = index;
			break;
		}
	}

	return result;
}

static void stack_memory_pool_set_next_block_index(
	struct stack_memory_pool *pool)
{
	match_assert(THIS_FILE, 801, pool);

	if (pool->next_block_index != NONE)
	{
		long index = pool->next_block_index + 1;

		pool->next_block_index = NONE;
		for (; index < pool->number_of_blocks; index++)
		{
			if (!pool->blocks[index])
			{
				pool->next_block_index = index;
				break;
			}
		}
	}
}

static struct memory_block *stack_memory_pool_allocate(
	struct stack_memory_pool *pool,
	unsigned long size MEMORY_DEBUG_PARAMETERS)
{
	struct memory_block *block = NULL;

	match_assert(THIS_FILE, 834, pool && pool->base_address);

	if (size > 0 && size <= MEMORY_BLOCK_SIZE_MASK && size < pool->pool_size)
	{
		unsigned long free_space;
		struct memory_block *free_space_in_pool_previous;
		byte *free_space_in_pool;

		free_space_in_pool_previous = NULL;
		free_space_in_pool = NULL;
		size += MEMORY_BLOCK_OVERHEAD;
		while (size % 4)
		{
			size++;
		}

		free_space = stack_memory_pool_free_space_at_end_of_pool(pool);
		if (free_space < size)
		{
			stack_memory_pool_compact(pool);
			free_space = stack_memory_pool_free_space_at_end_of_pool(pool);
		}
		if (free_space < size)
		{
			free_space_in_pool = stack_memory_pool_find_space_between_blocks(pool, size, &free_space_in_pool_previous);
		}

		if (free_space >= size || free_space_in_pool)
		{
			if (pool->next_block_index == NONE)
			{
				if ((pool->next_block_index = stack_memory_pool_find_first_unused_memory_block(pool)) == NONE)
				{
					match_vwarn_always(THIS_FILE, 863, "the memory pool has no more unsused master pointers; you need to use a bigger pool");
				}
			}

			if (pool->next_block_index != NONE)
			{
				if (free_space_in_pool)
				{
					pool->blocks[pool->next_block_index] = (struct memory_block *)free_space_in_pool;
				}
				else if (!pool->first_block)
				{
					pool->blocks[pool->next_block_index] = (struct memory_block *)pool->base_address;
				}
				else
				{
					match_assert(THIS_FILE, 880, pool->last_block);
					pool->blocks[pool->next_block_index] = (struct memory_block *)((byte *)pool->last_block + memory_block_get_real_size(pool->last_block));
				}

				memory_block_set_size_and_index(pool->blocks[pool->next_block_index], size, pool->next_block_index);
				block = pool->blocks[pool->next_block_index];
#ifdef DEBUG
				block->file = file;
				block->line = line;
#endif

				if (!pool->first_block)
				{
					match_assert(THIS_FILE, 893, (pool->last_block == NULL) && (pool->next_block_index == 0));
					pool->last_block = block;
					pool->first_block = block;
					block->previous_block = NULL;
					block->next_block = NULL;
				}
				else if (block < pool->first_block)
				{
					block->previous_block = NULL;
					block->next_block = pool->first_block;
					pool->first_block->previous_block = block;
					pool->first_block = block;
				}
				else if (block > pool->last_block)
				{
					block->previous_block = pool->last_block;
					block->next_block = NULL;
					pool->last_block->next_block = block;
					pool->last_block = block;
				}
				else
				{
					match_assert(THIS_FILE, 916, free_space_in_pool_previous);
					block->previous_block = free_space_in_pool_previous;
					block->next_block = free_space_in_pool_previous->next_block;
					free_space_in_pool_previous->next_block = block;
					if (block->next_block)
					{
						block->next_block->previous_block = block;
					}
				}

				stack_memory_pool_set_next_block_index(pool);
			}
		}
		else
		{
			match_vwarn_always(THIS_FILE, 927, "allocation from memory pool failed; unable to find sufficient space in the pool");
		}
	}
	else
	{
		match_vwarn_always(THIS_FILE, 932, "invalid size");
	}

	return block;
}

static void stack_memory_pool_compact(
	struct stack_memory_pool *pool)
{
	match_assert(THIS_FILE, 941, pool && pool->base_address && pool->blocks);

	if (pool->first_block && !pool->locked)
	{
		byte *previous_address = pool->base_address;
		struct memory_block *block = pool->first_block;
		long previous_size = 0;

		while (block)
		{
			if (!memory_block_is_locked(block))
			{
				long distance = (byte *)block - (previous_address + previous_size);

				if (distance > 0)
				{
					csmemmove(previous_address + previous_size, block, memory_block_get_real_size(block));
					block = (struct memory_block *)(previous_address + previous_size);
					if (block->previous_block)
					{
						block->previous_block->next_block = block;
					}
				}
			}

			previous_size = memory_block_get_real_size(block);
			previous_address = (byte *)block;
			block = block->next_block;
		}
	}
}

static boolean stack_memory_pool_valid_block(
	struct stack_memory_pool *pool,
	struct memory_block *reference)
{
	boolean result = FALSE;

	match_assert(THIS_FILE, 983, pool && pool->base_address);

	if ((byte *)reference >= pool->base_address && (byte *)reference < pool->base_address + pool->pool_size && memory_block_valid(reference))
	{
		unsigned long index = memory_block_get_pool_index(reference);

		if (index < (unsigned long)pool->number_of_blocks)
		{
			if (pool->blocks[index] && pool->blocks[index]->bits == reference->bits && pool->blocks[index]->previous_block == reference->previous_block && pool->blocks[index]->next_block == reference->next_block)
			{
				result = TRUE;
			}
		}
	}

	return result;
}

static byte *stack_memory_pool_find_space_between_blocks(
	struct stack_memory_pool *pool,
	unsigned long size,
	struct memory_block **previous_block_reference)
{
	byte *result = NULL;

	if (pool->first_block && (unsigned long)((byte *)pool->first_block - pool->base_address) >= size)
	{
		result = pool->base_address;
	}
	else
	{
		struct memory_block *block = pool->first_block;
		struct memory_block *next = pool->first_block ? pool->first_block->next_block : NULL;

		while (next)
		{
			unsigned long free_space = (byte *)next - ((byte *)block + memory_block_get_real_size(block));

			if (free_space >= size)
			{
				result = (byte *)block + memory_block_get_real_size(block);
				*previous_block_reference = block;
				break;
			}

			block = next;
			next = next->next_block;
		}
	}

	return result;
}
