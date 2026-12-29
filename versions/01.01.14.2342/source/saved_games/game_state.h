#ifndef __GAME_STATE_H__
#define __GAME_STATE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/lruv_cache.h"

/* ---------- constants */

enum
{
	GAME_STATE_CPU_SIZE = 0x305000,
	GAME_STATE_GPU_SIZE = 0x40000,
	GAME_STATE_SIZE = GAME_STATE_CPU_SIZE + GAME_STATE_GPU_SIZE
};

#define GAME_STATE_BASE_ADDRESS 0x80061000

/* ---------- types */

struct data_array;
struct memory_pool;

/* ---------- prototypes */

void dummy(void);
void game_state_initialize(void);
void game_state_dispose(void);
void game_state_initialize_for_new_map(void);
void game_state_dispose_from_old_map(void);
void game_state_save(void);
void game_state_revert(void);
void game_state_save_to_persistent_storage(void);
boolean game_state_test_persistent_storage(char *map_name, short *difficulty, boolean *corrupted);
void game_state_save_core(char const *name);
void game_state_load_core(char const *name);
boolean game_state_reverted(void);
void *game_state_malloc(char const *name, char const *type, long size);
void *game_state_gpu_malloc(char const *name, char const *type, long size);
struct data_array *game_state_data_new(char const *name, short maximum_count, short size);
struct memory_pool *game_state_memory_pool_new(char const *name, long size);
struct lruv_cache *game_state_lruv_cache_new(char const *name, long page_count, long page_size_bits, long maximum_block_count, lruv_delete_block_proc delete_block_proc, lruv_locked_block_proc locked_block_proc);
void game_state_try_and_load_from_persistent_storage(void);

/* ---------- globals */

extern boolean recover_saved_games_hack;

#endif
