/*
PHYSICAL_MEMORY_MAP.C
*/

/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "cache/physical_memory_map.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cache\\physical_memory_map.c"

#define GAME_STATE_BASE_ADDRESS 0x80061000
#define TAG_CACHE_BASE_ADDRESS 0x803af000

#define GAME_STATE_SIZE 0x305000
#define GAME_STATE_ALLOCATION_SIZE 0x345000
#define TAG_CACHE_SIZE 0x1600000
#define TEXTURE_CACHE_SIZE 0x1600000
#define SOUND_CACHE_SIZE 0x400000

/* ---------- globals */

static struct
{
	void *game_state_base_address;
	void *tag_cache_base_address;
	void *texture_cache_base_address;
	void *sound_cache_base_address;
} physical_memory_map_globals;

/* ---------- public code */

void physical_memory_allocate(
	void)
{
	physical_memory_map_globals.game_state_base_address = XPhysicalAlloc(GAME_STATE_ALLOCATION_SIZE, GAME_STATE_BASE_ADDRESS & 0x7fffffff, 0, PAGE_READWRITE);
	match_assert(THIS_FILE, 31, (unsigned long)physical_memory_map_globals.game_state_base_address==GAME_STATE_BASE_ADDRESS);

	physical_memory_map_globals.tag_cache_base_address = XPhysicalAlloc(TAG_CACHE_SIZE, TAG_CACHE_BASE_ADDRESS & 0x7fffffff, 0, PAGE_READWRITE);
	match_assert(THIS_FILE, 35, (unsigned long)physical_memory_map_globals.tag_cache_base_address==TAG_CACHE_BASE_ADDRESS);

	physical_memory_map_globals.texture_cache_base_address = XPhysicalAlloc(TEXTURE_CACHE_SIZE, MAXULONG_PTR, 0, PAGE_READWRITE | PAGE_WRITECOMBINE);
	match_assert(THIS_FILE, 40, physical_memory_map_globals.texture_cache_base_address);

	physical_memory_map_globals.sound_cache_base_address = XPhysicalAlloc(SOUND_CACHE_SIZE, MAXULONG_PTR, 0, PAGE_READWRITE);
	match_assert(THIS_FILE, 43, physical_memory_map_globals.sound_cache_base_address);

	return;
}

void physical_memory_verify(
	void)
{
#ifdef DEBUG
	byte *address;

	for (address = (byte *)physical_memory_map_globals.tag_cache_base_address;
		address < (byte *)physical_memory_map_globals.tag_cache_base_address + TAG_CACHE_SIZE;
		address += 0x1000)
	{
		DWORD page_status = XQueryMemoryProtect(address);

		match_assert(THIS_FILE, 62, page_status == PAGE_READWRITE);
	}

	for (address = (byte *)physical_memory_map_globals.game_state_base_address;
		address < (byte *)physical_memory_map_globals.game_state_base_address + GAME_STATE_SIZE;
		address += 0x1000)
	{
		DWORD page_status = XQueryMemoryProtect(address);

		match_assert(THIS_FILE, 71, page_status == PAGE_READWRITE);
	}
#endif

	return;
}

void physical_memory_free(
	void)
{
	if (physical_memory_map_globals.game_state_base_address)
	{
		XPhysicalFree(physical_memory_map_globals.game_state_base_address);
	}
	if (physical_memory_map_globals.tag_cache_base_address)
	{
		XPhysicalFree(physical_memory_map_globals.tag_cache_base_address);
	}
	if (physical_memory_map_globals.texture_cache_base_address)
	{
		XPhysicalFree(physical_memory_map_globals.texture_cache_base_address);
	}
	if (physical_memory_map_globals.sound_cache_base_address)
	{
		XPhysicalFree(physical_memory_map_globals.sound_cache_base_address);
	}

	return;
}

void *physical_memory_get_game_state_base_address(
	void)
{
	return physical_memory_map_globals.game_state_base_address;
}

void *physical_memory_get_tag_cache_base_address(
	void)
{
	return physical_memory_map_globals.tag_cache_base_address;
}

void *physical_memory_get_texture_cache_base_address(
	void)
{
	return physical_memory_map_globals.texture_cache_base_address;
}

void *physical_memory_get_sound_cache_base_address(
	void)
{
	return physical_memory_map_globals.sound_cache_base_address;
}
