/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\lruv_cache.c"
#else
#define THIS_FILE "memory\\lruv_cache.c"
#endif

enum
{
	LRUV_CACHE_SIGNATURE = 'weee',

	MAXIMUM_LRUV_CACHE_HOLES = 256
};

/* ---------- macros */

#define lruv_cache_block_get(cache, block_index) (DATUM_GET((cache)->blocks, (block_index), struct lruv_cache_block))

#define NEXT_HOLE_INDEX(index) ((index)==MAXIMUM_LRUV_CACHE_HOLES-1 ? 0 : (index)+1)

/* ---------- types */

struct lruv_cache_hole
{
	long previous_block_index;
	unsigned long last_used_frame_index;
	long first_page_index;
	long page_count;
};

/* ---------- prototypes */

static long lruv_cache_bytes_to_pages(struct lruv_cache *cache, long size_in_bytes);
static void lruv_cache_verify(struct lruv_cache *cache, boolean verify_blocks);

/* ---------- code */

struct lruv_cache *lruv_new(
	char const *name,
	long page_count,
	long page_size_bits,
	long maximum_block_count,
	lruv_delete_block_proc delete_block_proc,
	lruv_locked_block_proc locked_block_proc)
{
	struct lruv_cache *cache = (struct lruv_cache *)match_malloc(THIS_FILE, 99, lruv_allocation_size(maximum_block_count));

	if (cache)
	{
		lruv_initialize(cache, name, page_count, page_size_bits, maximum_block_count, delete_block_proc, locked_block_proc);
	}

	return cache;
}

long lruv_allocation_size(
	long maximum_block_count)
{
	return data_allocation_size((short)maximum_block_count, sizeof(struct lruv_cache_block)) + sizeof(struct lruv_cache);
}

void lruv_initialize(
	struct lruv_cache *cache,
	char const *name,
	long page_count,
	long page_size_bits,
	long maximum_block_count,
	lruv_delete_block_proc delete_block_proc,
	lruv_locked_block_proc locked_block_proc)
{
	struct data_array *blocks = (struct data_array *)(cache + 1);

	match_assert(THIS_FILE, 140, name);
	match_assert(THIS_FILE, 141, page_count>0);
	match_assert(THIS_FILE, 142, page_size_bits>0 && page_size_bits<SHORT_BITS);
	match_assert(THIS_FILE, 143, maximum_block_count>0);

	data_initialize((struct data_array *)(cache + 1), name, (short)maximum_block_count, sizeof(struct lruv_cache_block));
	data_make_valid(blocks);

	csmemset(cache, 0, sizeof(*cache));
	csstrncpy(cache->name, name, sizeof(cache->name) - 1);
	cache->delete_block_proc = delete_block_proc;
	cache->locked_block_proc = locked_block_proc;
	cache->page_count = page_count;
	cache->page_size_bits = page_size_bits;
	cache->blocks = blocks;
	cache->signature = LRUV_CACHE_SIGNATURE;
	cache->first_block_index = NONE;
	cache->last_block_index = NONE;
	cache->frame_index = 1;
	lruv_cache_verify(cache, TRUE);
}

void lruv_update_function_pointers(
	struct lruv_cache *cache,
	lruv_delete_block_proc delete_block_proc,
	lruv_locked_block_proc locked_block_proc)
{
	match_assert(THIS_FILE, 184, cache);

	cache->delete_block_proc = delete_block_proc;
	cache->locked_block_proc = locked_block_proc;
}

void lruv_delete(
	struct lruv_cache *cache)
{
	lruv_cache_verify(cache, TRUE);
	csmemset(cache, 0, sizeof(*cache));
	match_free(THIS_FILE, 205, cache);
}

void lruv_idle(
	struct lruv_cache *cache)
{
	lruv_cache_verify(cache, FALSE);
	cache->frame_index++;
}

void lruv_flush(
	struct lruv_cache *cache)
{
	struct data_iterator iterator;
	struct lruv_cache_block *block;

	lruv_cache_verify(cache, TRUE);

	data_iterator_new(&iterator, cache->blocks);
	while ((block = (struct lruv_cache_block *)data_iterator_next(&iterator)) != NULL)
	{
		lruv_block_delete(cache, iterator.index);
	}
}

long lruv_block_new(
	struct lruv_cache *cache,
	long size)
{
	long desired_page_count = lruv_cache_bytes_to_pages(cache, size);
	long new_block_index = NONE;
	struct lruv_cache_hole best_hole;
	boolean best_hole_valid = FALSE;
	long oldest_unlocked_block_index = NONE;
	unsigned long oldest_block_last_used_frame_index;

	match_assert(THIS_FILE, 277, desired_page_count>0);

	{
		struct lruv_cache_hole holes[MAXIMUM_LRUV_CACHE_HOLES];
		short hole_read_index = 0;
		short hole_write_index = 0;
		long block_index = cache->first_block_index;
		long previous_block_index = NONE;
		long page_index = 0;

		while (page_index < cache->page_count)
		{
			unsigned long last_used_frame_index;
			long page_count;
			boolean locked;

			if (NEXT_HOLE_INDEX(hole_write_index) != hole_read_index)
			{
				struct lruv_cache_hole *hole = &holes[hole_write_index];

				hole->previous_block_index = previous_block_index;
				hole->first_page_index = page_index;
				hole->last_used_frame_index = 0;
				hole->page_count = 0;
				hole_write_index = NEXT_HOLE_INDEX(hole_write_index);
			}

			if (block_index == NONE)
			{
				last_used_frame_index = 0;
				page_count = cache->page_count - page_index;
				locked = FALSE;
				page_index = cache->page_count;
			}
			else
			{
				struct lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

				if (page_index == block->first_page_index)
				{
					last_used_frame_index = block->last_used_frame_index;
					page_count = block->page_count;
					locked = cache->locked_block_proc && cache->locked_block_proc(block_index);

					if (block->last_used_frame_index == cache->frame_index)
					{
						locked = TRUE;
					}

					if (!locked && (oldest_unlocked_block_index == NONE || block->last_used_frame_index < oldest_block_last_used_frame_index))
					{
						oldest_unlocked_block_index = block_index;
						oldest_block_last_used_frame_index = block->last_used_frame_index;
					}

					page_index = block->first_page_index + block->page_count;
					previous_block_index = block_index;
					block_index = block->next_block_index;
				}
				else
				{
					last_used_frame_index = 0;
					page_count = block->first_page_index - page_index;
					locked = FALSE;
					match_assert(THIS_FILE, 363, page_count>0);
					page_index = block->first_page_index;
				}
			}

			if (locked)
			{
				hole_read_index = hole_write_index;
			}
			else
			{
				short hole_index;

				for (hole_index = hole_read_index; hole_index != hole_write_index; hole_index = NEXT_HOLE_INDEX(hole_index))
				{
					struct lruv_cache_hole *hole = &holes[hole_index];

					if (last_used_frame_index > hole->last_used_frame_index)
					{
						hole->last_used_frame_index = last_used_frame_index;
					}

					hole->page_count += page_count;

					if (hole->page_count >= desired_page_count)
					{
						if (!best_hole_valid ||
							hole->last_used_frame_index < best_hole.last_used_frame_index ||
							(hole->last_used_frame_index == best_hole.last_used_frame_index && hole->page_count < best_hole.page_count))
						{
							best_hole = *hole;
							best_hole_valid = TRUE;
						}

						match_assert(THIS_FILE, 403, hole_read_index==hole_index);
						hole_read_index = NEXT_HOLE_INDEX(hole_read_index);
					}
				}
			}
		}
	}

	if (best_hole_valid)
	{
		struct data_iterator iterator;
		struct lruv_cache_block *block;

		data_iterator_new(&iterator, cache->blocks);
		while ((block = (struct lruv_cache_block *)data_iterator_next(&iterator)) != NULL)
		{
			if (block->first_page_index < best_hole.first_page_index + desired_page_count && block->first_page_index + block->page_count > best_hole.first_page_index)
			{
				match_assert(THIS_FILE, 427, !cache->locked_block_proc || !cache->locked_block_proc(iterator.index));
				lruv_block_delete(cache, iterator.index);
			}
		}

		if (cache->blocks->actual_count == cache->blocks->maximum_count && oldest_unlocked_block_index != NONE)
		{
			if (best_hole.previous_block_index == oldest_unlocked_block_index)
			{
				best_hole.previous_block_index = lruv_cache_block_get(cache, oldest_unlocked_block_index)->previous_block_index;
			}

			match_assert(THIS_FILE, 444, lruv_cache_block_get(cache, oldest_unlocked_block_index));
			match_assert(THIS_FILE, 445, !cache->locked_block_proc || !cache->locked_block_proc(oldest_unlocked_block_index));
			lruv_block_delete(cache, oldest_unlocked_block_index);
		}

		new_block_index = datum_new(cache->blocks);

		if (new_block_index != NONE)
		{
			struct lruv_cache_block *block = lruv_cache_block_get(cache, new_block_index);

			if (best_hole.previous_block_index == NONE)
			{
				if (cache->first_block_index == NONE)
				{
					match_assert(THIS_FILE, 460, cache->last_block_index==NONE);
					block->previous_block_index = NONE;
					cache->last_block_index = new_block_index;
				}
				else
				{
					struct lruv_cache_block *next_block = lruv_cache_block_get(cache, cache->first_block_index);

					match_assert(THIS_FILE, 468, next_block->previous_block_index==NONE);
					block->previous_block_index = NONE;
					next_block->previous_block_index = new_block_index;
				}
			}
			else
			{
				struct lruv_cache_block *previous_block = lruv_cache_block_get(cache, best_hole.previous_block_index);

				if (previous_block->next_block_index == NONE)
				{
					block->previous_block_index = cache->last_block_index;
					cache->last_block_index = new_block_index;
				}
				else
				{
					struct lruv_cache_block *next_block = lruv_cache_block_get(cache, previous_block->next_block_index);

					block->previous_block_index = next_block->previous_block_index;
					next_block->previous_block_index = new_block_index;
				}
			}

			if (best_hole.previous_block_index == NONE)
			{
				block->next_block_index = cache->first_block_index;
				cache->first_block_index = new_block_index;
			}
			else
			{
				struct lruv_cache_block *previous_block = lruv_cache_block_get(cache, best_hole.previous_block_index);

				block->next_block_index = previous_block->next_block_index;
				previous_block->next_block_index = new_block_index;
			}

			block->first_page_index = best_hole.first_page_index;
			block->page_count = desired_page_count;
			block->last_used_frame_index = cache->frame_index;
			lruv_cache_verify(cache, TRUE);
		}
	}

	return new_block_index;
}

void lruv_block_delete(
	struct lruv_cache *cache,
	long block_index)
{
	struct lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

	lruv_cache_verify(cache, TRUE);

	if (cache->delete_block_proc)
	{
		cache->delete_block_proc(block_index);
	}

	if (block->previous_block_index != NONE)
	{
		struct lruv_cache_block *previous_block = lruv_cache_block_get(cache, block->previous_block_index);

		previous_block->next_block_index = block->next_block_index;
	}
	else
	{
		match_assert(THIS_FILE, 540, cache->first_block_index==block_index);
		cache->first_block_index = block->next_block_index;
	}

	if (block->next_block_index != NONE)
	{
		struct lruv_cache_block *next_block = lruv_cache_block_get(cache, block->next_block_index);

		next_block->previous_block_index = block->previous_block_index;
	}
	else
	{
		match_assert(THIS_FILE, 553, cache->last_block_index==block_index);
		cache->last_block_index = block->previous_block_index;
	}

	datum_delete(cache->blocks, block_index);
	lruv_cache_verify(cache, TRUE);
}

void lruv_block_touch(
	struct lruv_cache *cache,
	long block_index)
{
	struct lruv_cache_block *block;

	lruv_cache_verify(cache, FALSE);
	block = lruv_cache_block_get(cache, block_index);
	block->last_used_frame_index = cache->frame_index;
}

unsigned long lruv_block_get_address(
	struct lruv_cache *cache,
	long block_index)
{
	struct lruv_cache_block *block;

	lruv_cache_verify(cache, FALSE);
	block = lruv_cache_block_get(cache, block_index);

	return block->first_page_index << cache->page_size_bits;
}

boolean lruv_block_touched(
	struct lruv_cache *cache,
	long block_index)
{
	struct lruv_cache_block *block;

	lruv_cache_verify(cache, FALSE);
	block = lruv_cache_block_get(cache, block_index);

	return block->last_used_frame_index == cache->frame_index;
}

void lruv_cache_get_page_usage(
	struct lruv_cache *cache,
	byte *page_usage)
{
	struct data_iterator iterator;
	struct lruv_cache_block *block;

	lruv_cache_verify(cache, TRUE);
	csmemset(page_usage, 0, cache->page_count);

	data_iterator_new(&iterator, cache->blocks);
	while ((block = (struct lruv_cache_block *)data_iterator_next(&iterator)) != NULL)
	{
		byte block_usage = FLAG(0);

		if (cache->locked_block_proc && cache->locked_block_proc(iterator.index))
		{
			SET_FLAG(block_usage, 3, TRUE);
		}

		if (block->last_used_frame_index == cache->frame_index)
		{
			SET_FLAG(block_usage, 1, TRUE);
		}

		if (block->last_used_frame_index + 30 < cache->frame_index)
		{
			SET_FLAG(block_usage, 2, TRUE);
		}

		csmemset(page_usage + block->first_page_index, block_usage, block->page_count);
	}
}

void lruv_resize(
	struct lruv_cache *cache,
	long new_page_count)
{
	struct data_iterator iterator;
	struct lruv_cache_block *block;

	match_assert(THIS_FILE, 658, new_page_count>0);
	lruv_cache_verify(cache, TRUE);

	data_iterator_new(&iterator, cache->blocks);
	while ((block = (struct lruv_cache_block *)data_iterator_next(&iterator)) != NULL)
	{
		if (block->first_page_index + block->page_count > new_page_count)
		{
			lruv_block_delete(cache, iterator.index);
		}
	}

	cache->page_count = new_page_count;
}

boolean lruv_has_locked_proc(
	struct lruv_cache const *cache)
{
	match_assert(THIS_FILE, 686, cache);

	return cache->locked_block_proc != NULL;
}

void lruv_debug_to_file(
	char const *path,
	char const *failed_allocation_name,
	long failed_allocation_size,
	struct lruv_cache *cache,
	lruv_header_proc header_proc,
	lruv_name_block_proc name_block_proc)
{
	FILE *file;

	lruv_cache_verify(cache, TRUE);

	file = fopen(path, "w+");
	if (file)
	{
		long block_index;
		long page_index;

		fprintf(file, "%s (v1: only blocks used this frame are locked)\n", cache->name);
		header_proc(file);
		fprintf(file, "\n#%d pages, each #%d bytes\n#%d blocks at frame index #%d\nfailed allocation of \"%s\" was #%d bytes (#%d pages)\n\n",
			cache->page_count,
			FLAG(cache->page_size_bits),
			cache->blocks->actual_count,
			cache->frame_index,
			failed_allocation_name,
			failed_allocation_size,
			lruv_cache_bytes_to_pages(cache, failed_allocation_size));

		block_index = cache->first_block_index;
		page_index = 0;
		while (page_index < cache->page_count)
		{
			unsigned long age = 0;
			char const *name = NULL;
			boolean locked = FALSE;
			long page_count;

			if (block_index == NONE)
			{
				page_count = cache->page_count - page_index;
				page_index = cache->page_count;
			}
			else
			{
				struct lruv_cache_block *block = lruv_cache_block_get(cache, block_index);

				if (page_index == block->first_page_index)
				{
					age = cache->frame_index - block->last_used_frame_index;
					page_count = block->page_count;
					locked = cache->locked_block_proc && cache->locked_block_proc(block_index);

					if (block->last_used_frame_index + 1 >= cache->frame_index)
					{
						locked = TRUE;
					}

					page_index = block->first_page_index + block->page_count;
					name = name_block_proc(block_index);
					block_index = block->next_block_index;
				}
				else
				{
					page_count = block->first_page_index - page_index;
					match_assert(THIS_FILE, 771, page_count>0);
					page_index = block->first_page_index;
				}
			}

			fprintf(file, "%s % 5d% 5d %s\n", locked ? "L" : " ", page_count, VALID_INDEX(age, 9999) ? age : 9999, name ? name : "");
		}

		fprintf(file, "\n");
		fclose(file);
	}
}

static long lruv_cache_bytes_to_pages(
	struct lruv_cache *cache,
	long size_in_bytes)
{
	long page_count = size_in_bytes >> cache->page_size_bits;

	if (size_in_bytes & (FLAG(cache->page_size_bits) - 1))
	{
		page_count++;
	}

	return page_count;
}

static void lruv_cache_verify(
	struct lruv_cache *cache,
	boolean verify_blocks)
{
#ifdef DEBUG
	match_assert(THIS_FILE, 809, cache);
	match_assert(THIS_FILE, 810, cache->signature==LRUV_CACHE_SIGNATURE);

	data_verify(cache->blocks);

	if (verify_blocks)
	{
		long block_index;
		struct lruv_cache_block *block;

		block_index = cache->first_block_index;
		while (block_index != NONE)
		{
			block = lruv_cache_block_get(cache, block_index);

			if (block->previous_block_index == NONE)
			{
				match_assert(THIS_FILE, 825, cache->first_block_index==block_index);
			}
			else
			{
				struct lruv_cache_block *previous_block = lruv_cache_block_get(cache, block->previous_block_index);

				match_assert(THIS_FILE, 831, previous_block->next_block_index==block_index);
				match_assert(THIS_FILE, 832, previous_block->first_page_index<block->first_page_index);
				match_assert(THIS_FILE, 833, previous_block->first_page_index+previous_block->page_count<=block->first_page_index);
			}

			if (block->next_block_index == NONE)
			{
				match_assert(THIS_FILE, 839, cache->last_block_index==block_index);
			}
			else
			{
				struct lruv_cache_block *next_block = lruv_cache_block_get(cache, block->next_block_index);

				match_assert(THIS_FILE, 845, next_block->previous_block_index==block_index);
				match_assert(THIS_FILE, 846, next_block->first_page_index>block->first_page_index);
				match_assert(THIS_FILE, 847, block->first_page_index+block->page_count<=next_block->first_page_index);
			}

			block_index = block->next_block_index;
		}
	}
#endif
}
