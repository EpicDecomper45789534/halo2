#ifndef __STACK_MEMORY_POOL_H__
#define __STACK_MEMORY_POOL_H__

#include "cseries/cseries.h"

/* ---------- macros */

#ifdef DEBUG
#define MEMORY_DEBUG_PARAMETERS , char const *file, long line
#define MEMORY_DEBUG_ARGUMENTS , file, line
#else
#define MEMORY_DEBUG_PARAMETERS
#define MEMORY_DEBUG_ARGUMENTS
#endif

/* ---------- types */

struct memory_block
{
	unsigned long bits;
	unsigned long index;
	struct memory_block *previous_block;
	struct memory_block *next_block;
#ifdef DEBUG
	char const *file;
	long line;
	unsigned long signature;
#endif
};

struct stack_memory_pool_statistics
{
	long current_size;
	long maximum_size;
	unsigned long current_count;
	unsigned long maximum_count;
	unsigned long largest_block_size;
};

struct stack_memory_pool
{
	char *name;
	byte *base_address;
	unsigned long pool_size;
	long number_of_blocks;
	long next_block_index;
	struct stack_memory_pool_statistics statistics;
	boolean locked;
	struct memory_block *first_block;
	struct memory_block *last_block;
	struct memory_block *blocks[1];
};

/* ---------- prototypes */

void stack_memory_pool_reset(struct stack_memory_pool *pool);
void dispose_handle(struct stack_memory_pool *pool, struct memory_block *reference);
void lock_handle(struct stack_memory_pool *pool, struct memory_block **h);
void unlock_handle(struct stack_memory_pool *pool, void *h);
void dispose_pointer(struct stack_memory_pool *pool, void *p);
struct memory_block *pool_new_handle(struct stack_memory_pool *pool, unsigned long size MEMORY_DEBUG_PARAMETERS);
struct memory_block *pool_new_handle_clear(struct stack_memory_pool *pool, unsigned long size MEMORY_DEBUG_PARAMETERS);
boolean pool_resize_handle(struct stack_memory_pool *pool, struct memory_block **h, unsigned long size MEMORY_DEBUG_PARAMETERS);
void *pool_new_pointer(struct stack_memory_pool *pool, unsigned long size MEMORY_DEBUG_PARAMETERS);
void *pool_new_pointer_clear(struct stack_memory_pool *pool, unsigned long size MEMORY_DEBUG_PARAMETERS);
void *pool_resize_pointer(struct stack_memory_pool *pool, void *p, unsigned long size MEMORY_DEBUG_PARAMETERS);

#endif
