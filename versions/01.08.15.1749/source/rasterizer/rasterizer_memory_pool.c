/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "rasterizer/rasterizer_memory_pool.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_memory_pool.c"

enum
{
	RASTERIZER_MEMORY_POOL_SIZE = 0x18000
};

/* ---------- globals */

static struct
{
	byte *base_address;
	unsigned long size;
} rasterizer_memory_pool;

/* ---------- public code */

boolean rasterizer_memory_pool_initialize(void)
{
	boolean success = TRUE;

	rasterizer_memory_pool.base_address = match_malloc(THIS_FILE, 19, RASTERIZER_MEMORY_POOL_SIZE);
	if (!rasterizer_memory_pool.base_address)
	{
		error(_error_silent, "### ERROR rasterizer failed to allocate global memory pool");
		success = FALSE;
	}

	return success;
}

void rasterizer_memory_pool_begin(void)
{
	rasterizer_memory_pool.size = 0;
}

void *rasterizer_memory_alloc(void const *src, unsigned long size)
{
	void *result = NULL;

	if (rasterizer_memory_pool.size + size <= RASTERIZER_MEMORY_POOL_SIZE)
	{
		result = rasterizer_memory_pool.base_address + rasterizer_memory_pool.size;
		rasterizer_memory_pool.size += size;
		if (src)
		{
			csmemcpy(result, src, size);
		}
	}
	else
	{
		error(_error_silent, "### ERROR rasterizer memory pool exceeded");
	}

	return result;
}

void const *rasterizer_memory_alloc_const(void const *src, unsigned long size)
{
	match_assert(THIS_FILE, 66, src);

	return rasterizer_memory_alloc(src, size);
}

void rasterizer_memory_pool_end(void)
{
}

void rasterizer_memory_pool_dispose(void)
{
	if (rasterizer_memory_pool.base_address)
	{
		match_free(THIS_FILE, 80, rasterizer_memory_pool.base_address);
	}

	rasterizer_memory_pool.base_address = NULL;
	rasterizer_memory_pool.size = 0;
}
