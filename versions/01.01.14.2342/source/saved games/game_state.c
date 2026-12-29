/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include "ai/ai_debug.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cutscene/recorded_animations.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "interface/hud_messaging.h"
#include "main/console.h"
#include "main/main.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "rasterizer/rasterizer.h"
#include "saved_games/game_state.h"
#include "saved games/game_state_xbox.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_manager.h"
#include "structures/structure_detail_objects.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\saved games\\game_state.c"

#define BUILD_STRING "01.01.14.2342"

/* ---------- types */

typedef void (*game_state_proc)(void);

struct game_state_globals
{
	void *base_address;
	long cpu_allocation_size;
	long gpu_allocation_size;
	unsigned long allocation_size_checksum;
	boolean locked;
	boolean saved_game_valid;
	long revert_time;
	struct game_state_header *header;
};

struct game_state_header
{
	unsigned long allocation_size_checksum;
	char map_name[256];
	char build_number[32];
	short player_count;
	short difficulty;
	unsigned long cache_file_checksum;
	long unused[7];
	unsigned long checksum;
};

/* ---------- prototypes */

static boolean game_state_header_valid(struct game_state_header *header, boolean report);
static void game_state_allocation_record(char const *name, char const *type, long size, boolean gpu);
static void game_state_set_revert_time(void);

/* ---------- globals */

boolean recover_saved_games_hack;

static game_state_proc game_state_before_save_procs[] =
{
	dummy
};

static game_state_proc game_state_before_load_procs[] =
{
	game_sound_clear
};

static game_state_proc game_state_after_load_procs[] =
{
	scenario_reload_structure_bsp_if_necessary,
	sound_stop_all,
	game_sound_restore,
	director_initialize_for_saved_game,
	observer_initialize_for_new_map,
	update_queues_reset_and_fill_with_lies,
	rasterizer_decals_update_function_pointers,
	recorded_animations_clear_debug_storage,
	ai_debug_initialize_for_new_map,
	structure_detail_objects_flush,
	game_state_set_revert_time,
	player_control_fix_for_loaded_game_state,
	scripted_hud_messages_clear
};

static FILE *game_state_allocation_file;
static struct game_state_globals game_state_globals;

/* ---------- code */

void dummy(
	void)
{
}

static void game_state_call_before_save_procs(
	void)
{
	short index;

	for (index = 0; index < NUMBEROF(game_state_before_save_procs); index++)
	{
		game_state_before_save_procs[index]();
	}
}

static void game_state_call_before_load_procs(
	void)
{
	short index;

	for (index = 0; index < NUMBEROF(game_state_before_load_procs); index++)
	{
		game_state_before_load_procs[index]();
	}
}

static void game_state_call_after_load_procs(
	void)
{
	short index;

	for (index = 0; index < NUMBEROF(game_state_after_load_procs); index++)
	{
		game_state_after_load_procs[index]();
	}
}

void game_state_dispose(
	void)
{
	game_state_free_buffer();
	game_state_close_file();
}

void game_state_initialize_for_new_map(
	void)
{
	game_state_globals.locked = TRUE;
	game_state_globals.saved_game_valid = FALSE;
	game_state_globals.revert_time = NONE;

	csmemset(game_state_globals.header, 0, sizeof(struct game_state_header));
	csstrcpy(game_state_globals.header->map_name, tag_get_name(global_scenario_index));
	csstrcpy(game_state_globals.header->build_number, BUILD_STRING);
	game_state_globals.header->player_count = player_spawn_count;
	game_state_globals.header->difficulty = game_difficulty_level_get();
	game_state_globals.header->cache_file_checksum = cache_files_get_checksum();
	game_state_globals.header->allocation_size_checksum = game_state_globals.allocation_size_checksum;
}

void game_state_dispose_from_old_map(
	void)
{
}

void game_state_save(
	void)
{
	game_state_call_before_save_procs();
	main_stop_time();
	game_state_globals.saved_game_valid = game_state_write_to_file() ? TRUE : FALSE;
	main_start_time();
}

void game_state_revert(
	void)
{
	if (game_state_globals.saved_game_valid || recover_saved_games_hack)
	{
		game_state_call_before_load_procs();
		game_state_read_from_file();
		game_state_call_after_load_procs();
	}
	else
	{
		main_reset_map();
	}
}

void game_state_save_to_persistent_storage(
	void)
{
	if (player_spawn_count == 1)
	{
		game_state_revert();
		game_state_write_to_persistent_storage(game_state_globals.base_address, &game_state_globals.header->checksum, sizeof(struct game_state_header), GAME_STATE_SIZE);
	}
}

boolean game_state_test_persistent_storage(
	char *map_name,
	short *difficulty,
	boolean *corrupted)
{
	struct game_state_header header;

	if (game_state_read_header_from_persistent_storage(&header, &header.checksum, sizeof(header), GAME_STATE_SIZE, corrupted))
	{
		*difficulty = header.difficulty;
		csstrcpy(map_name, header.map_name);

		return TRUE;
	}
	else
	{
		*difficulty = 1;
		csstrcpy(map_name, "");

		return FALSE;
	}
}

void game_state_save_core(
	char const *name)
{
	if (game_state_write_core(name, game_state_globals.base_address, GAME_STATE_SIZE))
	{
		console_printf(FALSE, "saved '%s'", name);
	}
	else
	{
		console_printf(FALSE, "error writing '%s'", name);
	}
}

boolean game_state_reverted(
	void)
{
	return game_state_globals.revert_time == game_time_get();
}

static boolean game_state_header_valid(
	struct game_state_header *header,
	boolean report)
{
	boolean valid = FALSE;

	if (csstrcmp(header->build_number, BUILD_STRING))
	{
		if (report)
		{
			match_vassert(THIS_FILE, 405, !report, csprintf(temporary, "expected build #%d but got #%d", BUILD_STRING, header->build_number));
		}
	}
	else if (csstrcmp(header->map_name, tag_get_name(global_scenario_index)))
	{
		if (report)
		{
			match_vassert(THIS_FILE, 409, !report, csprintf(temporary, "expected \"%s\" but got \"%s\"", tag_get_name(global_scenario_index), header->map_name));
		}
	}
	else if (header->allocation_size_checksum != game_state_globals.allocation_size_checksum)
	{
		if (report)
		{
			match_vassert(THIS_FILE, 413, !report, csprintf(temporary, "allocation checksum mismatch"));
		}
	}
	else if (header->player_count != player_spawn_count)
	{
		if (report)
		{
			match_vassert(THIS_FILE, 417, !report, csprintf(temporary, "expected #%d players but got #%d", player_spawn_count, header->player_count));
		}
	}
	else if (header->cache_file_checksum != cache_files_get_checksum())
	{
		if (report)
		{
			match_vassert(THIS_FILE, 422, !report, csprintf(temporary, "checksum from map file doesn't match"));
		}
	}
	else
	{
		valid = TRUE;
	}

	return valid;
}

static void game_state_allocation_record(
	char const *name,
	char const *type,
	long size,
	boolean gpu)
{
	if (!game_state_allocation_file)
	{
		game_state_allocation_file = fopen("d:\\gamestate.txt", "w");
	}

	if (game_state_allocation_file)
	{
		fprintf(game_state_allocation_file, "% 40s% 20s% 10d%s\n", name, type, size, gpu ? "*" : "");
		fflush(game_state_allocation_file);
	}
}

static void game_state_set_revert_time(
	void)
{
	game_state_globals.revert_time = game_time_get();
	game_time_set_paused(FALSE);
}

void *game_state_malloc(
	char const *name,
	char const *type,
	long size)
{
	void *address;

	match_assert(THIS_FILE, 153, !(size&3));
	match_assert(THIS_FILE, 156, !game_state_globals.locked);
	match_assert(THIS_FILE, 159, game_state_globals.cpu_allocation_size+size<=GAME_STATE_CPU_SIZE);

	game_state_allocation_record(name, type, size, FALSE);

	address = (char *)game_state_globals.base_address + game_state_globals.cpu_allocation_size;
	game_state_globals.cpu_allocation_size += size;
	crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));

	return address;
}

void *game_state_gpu_malloc(
	char const *name,
	char const *type,
	long size)
{
	void *address;

	match_assert(THIS_FILE, 182, !(size&3));
	match_assert(THIS_FILE, 185, !game_state_globals.locked);
	match_assert(THIS_FILE, 188, game_state_globals.gpu_allocation_size+size<=GAME_STATE_GPU_SIZE);

	game_state_allocation_record(name, type, size, TRUE);

	game_state_globals.gpu_allocation_size += size;
	address = (char *)game_state_globals.base_address + GAME_STATE_SIZE - game_state_globals.gpu_allocation_size;
	crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));

	return address;
}

struct data_array *game_state_data_new(
	char const *name,
	short maximum_count,
	short size)
{
	long allocation_size = data_allocation_size(maximum_count, size);
	struct data_array *data = game_state_malloc(name, "data array", allocation_size);

	data_initialize(data, name, maximum_count, size);

	return data;
}

struct memory_pool *game_state_memory_pool_new(
	char const *name,
	long size)
{
	long allocation_size = memory_pool_allocation_size(size);
	struct memory_pool *pool = game_state_malloc(name, "memory pool", allocation_size);

	memory_pool_initialize(pool, name, size);

	return pool;
}

struct lruv_cache *game_state_lruv_cache_new(
	char const *name,
	long page_count,
	long page_size_bits,
	long maximum_block_count,
	lruv_delete_block_proc delete_block_proc,
	lruv_locked_block_proc locked_block_proc)
{
	long allocation_size = lruv_allocation_size(maximum_block_count);
	struct lruv_cache *cache = game_state_malloc(name, "lruv cache", allocation_size);

	lruv_initialize(cache, name, page_count, page_size_bits, maximum_block_count, delete_block_proc, locked_block_proc);

	return cache;
}

void game_state_try_and_load_from_persistent_storage(
	void)
{
	struct game_state_header header;

	if (game_state_read_header_from_persistent_storage(&header, &header.checksum, sizeof(header), GAME_STATE_SIZE, NULL)
		&& game_state_header_valid(&header, FALSE)
		&& main_get_difficulty() == header.difficulty)
	{
		game_state_call_before_load_procs();
		game_state_read_from_persistent_storage(game_state_globals.base_address, GAME_STATE_SIZE);
		game_difficulty_level_set(main_get_difficulty());
		game_state_call_after_load_procs();
		game_state_save();
	}
}

void game_state_load_core(
	char const *name)
{
	struct game_state_header header;

	if (game_state_read_core_header(name, &header, sizeof(header)) && game_state_header_valid(&header, TRUE))
	{
		game_state_call_before_load_procs();
		game_state_read_core(name, game_state_globals.base_address, GAME_STATE_SIZE);
		console_printf(FALSE, "loaded '%s'", name);
		game_state_call_after_load_procs();
	}
	else
	{
		console_printf(FALSE, "couldn't open '%s'", name);
	}
}

void game_state_initialize(
	void)
{
	crc_new(&game_state_globals.allocation_size_checksum);
	game_state_globals.base_address = game_state_allocate_buffer(GAME_STATE_BASE_ADDRESS, GAME_STATE_CPU_SIZE, GAME_STATE_GPU_SIZE);
	game_state_create_or_open_file();
	game_state_globals.header = game_state_malloc("header", NULL, sizeof(struct game_state_header));
}
