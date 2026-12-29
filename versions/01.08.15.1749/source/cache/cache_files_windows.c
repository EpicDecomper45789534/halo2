/*
CACHE_FILES_WINDOWS.C
*/

/* ---------- headers */

#include <stdio.h>
#include <string.h>
#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "cache/cache_files.h"
#include "cache/cache_files_decompress_windows.h"
#include "cache/cache_files_windows.h"
#include "cache/xbox_texture_cache.h"
#include "interface/ui_widget.h"
#include "rasterizer/rasterizer.h"
#include "tag_files/tag_files.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cache\\cache_files_windows.c"

#define BUILD_NUMBER "01.08.15.1749"

enum
{
	NUMBER_OF_CACHED_MAP_FILES = 11,
	NUMBER_OF_CACHE_FILES_ON_DISK = 20,
	MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS = 0x80,

	CACHE_FILE_SECTOR_SIZE = 0x200,
	CACHE_FILE_THREAD_STACK_SIZE = 0x4000,
	CACHE_FILE_BLOCK_TIMEOUT_MILLISECONDS = 5000,

	_rasterizer_lock_vertex_buffer_deregister = 17
};

#define SOLO_CACHE_FILE_SIZE 0xb400000
#define MULTIPLAYER_CACHE_FILE_SIZE 0x2300000
#define USER_INTERFACE_CACHE_FILE_SIZE 0x4B00000

enum
{
	_cached_map_file_solo_first = 0,
	_cached_map_file_solo_last = 1,
	_cached_map_file_user_interface = 2,
	_cached_map_file_multiplayer_first = 3,
	_cached_map_file_multiplayer_last = 10
};

/* ---------- types */

struct cached_map_file
{
	HANDLE handle;
	FILETIME last_modification_date;
	struct cache_file_header header;
};

struct cache_request
{
	boolean blocking;
	boolean pending;
	boolean *completion_flag;
	long offset;
	long size;
	void *buffer;
};

/* ---------- prototypes */

static struct cache_request *cache_request_get(short request_index);
static short cache_request_next_free_index(void);
static void cache_requests_flush(void);
static struct cached_map_file *cached_map_file_get(short map_file_index);
static void cached_map_file_invalidate(short map_file_index);
static HANDLE cached_map_file_get_handle(short map_file_index);
static long cached_map_file_get_size(short map_file_index);
static void cached_map_file_get_path(short map_file_index, char *path);
static void cache_file_windows_thread_wake(void);
static void scenario_name_to_cache_file_path(char const *scenario_name, char *path);
static boolean cache_file_read_header_from_dvd(char const *scenario_name, struct cache_file_header *header);
static void cached_map_files_delete(short map_file_index);
static void cached_map_file_read_header(short map_file_index);
static short cached_map_files_find_map(char const *scenario_name);
static short cached_map_files_find_free_map(long size);
static DWORD WINAPI cache_file_windows_thread_proc(void);
static void cached_map_files_open_all(void);
static void cache_file_windows_thread_create(void);

/* ---------- globals */

static struct
{
	struct cached_map_file map_files[NUMBER_OF_CACHED_MAP_FILES];
	boolean copy_in_progress;
	short copying_map_file_index;
	short open_map_file_index;
	HANDLE sleep_event;
	HANDLE thread;
	struct cache_request *requests;
} cache_file_globals;

boolean never_use_cached_map_files = FALSE;

/* ---------- public code */

void cache_files_dispose(
	void)
{
	match_assert(THIS_FILE, 151, cache_file_globals.open_map_file_index==NONE);

	match_free(THIS_FILE, 153, cache_file_globals.requests);

	return;
}

/* ---------- private code */

static struct cache_request *cache_request_get(
	short request_index)
{
	match_assert(THIS_FILE, 438, request_index>=0 && request_index<MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS);

	return &cache_file_globals.requests[request_index];
}

static short cache_request_next_free_index(
	void)
{
	boolean overflowed = FALSE;

	while (TRUE)
	{
		short request_index;

		for (request_index = 0; request_index < MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS; request_index++)
		{
			if (!cache_request_get(request_index)->pending)
			{
				return request_index;
			}
		}

		if (!overflowed)
		{
			error(_error_silent, "### BLOCKING ON CACHE REQUEST BUFFER OVERFLOW");
			overflowed = TRUE;
		}
	}
}

static void cache_requests_flush(
	void)
{
	short request_index;

	match_assert(THIS_FILE, 475, cache_file_globals.open_map_file_index!=NONE);

	for (request_index = 0; request_index < MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS; request_index++)
	{
		struct cache_request *request = cache_request_get(request_index);

		while (*(volatile boolean *)&request->pending)
		{
		}
	}

	return;
}

/* ---------- public code */

void cache_files_precache_set_priority(
	long priority)
{
	cache_copy_set_priority(priority);

	return;
}

boolean cache_files_precache_in_progress(
	void)
{
	return cache_file_globals.copy_in_progress;
}

boolean cache_files_precache_is_copying_map(
	char const *name)
{
	return cache_file_globals.copying_map_file_index != NONE &&
		!csstrcmp(cached_map_file_get(cache_file_globals.copying_map_file_index)->header.name, tag_name_strip_path(name));
}

void cache_files_precache_map_queue_end(
	void)
{
	match_assert(THIS_FILE, 971, cache_file_globals.copy_in_progress);

	cache_copy_queue_end();

	return;
}

/* ---------- private code */

static struct cached_map_file *cached_map_file_get(
	short map_file_index)
{
	match_assert(THIS_FILE, 836, map_file_index>=0 && map_file_index<NUMBER_OF_CACHED_MAP_FILES);

	return &cache_file_globals.map_files[map_file_index];
}

static void cached_map_file_invalidate(
	short map_file_index)
{
	cached_map_file_get(map_file_index)->handle = INVALID_HANDLE_VALUE;

	return;
}

static HANDLE cached_map_file_get_handle(
	short map_file_index)
{
	return cached_map_file_get(map_file_index)->handle;
}

static long cached_map_file_get_size(
	short map_file_index)
{
	match_assert(THIS_FILE, 860, map_file_index>=0 && map_file_index<NUMBER_OF_CACHED_MAP_FILES);

	if (map_file_index <= _cached_map_file_solo_last)
	{
		return SOLO_CACHE_FILE_SIZE;
	}

	return map_file_index <= _cached_map_file_user_interface ? USER_INTERFACE_CACHE_FILE_SIZE : MULTIPLAYER_CACHE_FILE_SIZE;
}

static void cached_map_file_get_path(
	short map_file_index,
	char *path)
{
	sprintf(path, "z:\\cache%03d.map", map_file_index);

	return;
}

static void cache_file_windows_thread_wake(
	void)
{
	SetEvent(cache_file_globals.sleep_event);

	return;
}

static void scenario_name_to_cache_file_path(
	char const *scenario_name,
	char *path)
{
	sprintf(path, "d:\\maps\\%s.map", scenario_name);

	return;
}

/* ---------- public code */

void cache_file_close(
	void)
{
	if (cache_file_globals.open_map_file_index != NONE)
	{
		cache_requests_flush();
		cache_file_globals.open_map_file_index = NONE;
	}

	return;
}

short cache_file_read(
	long tag_index,
	long offset,
	long size,
	void *buffer,
	boolean *completion_flag_reference,
	boolean blocking)
{
	short request_index = cache_request_next_free_index();
	struct cache_request *request = cache_request_get(request_index);

	match_assert(THIS_FILE, 213, cache_file_globals.open_map_file_index!=NONE);
	match_assert(THIS_FILE, 216, buffer);
	match_assert(THIS_FILE, 217, completion_flag_reference);
	match_assert(THIS_FILE, 220, offset>=0);

	if (size & (CACHE_FILE_SECTOR_SIZE - 1))
	{
		size = (size | (CACHE_FILE_SECTOR_SIZE - 1)) + 1;
	}

	*completion_flag_reference = FALSE;
	request->size = size;
	request->completion_flag = completion_flag_reference;
	request->offset = offset;
	request->buffer = buffer;
	request->pending = TRUE;
	request->blocking = blocking;
	cache_file_windows_thread_wake();

	return request_index;
}

void cache_file_promote_read(
	short request_index)
{
	cache_request_get(request_index)->blocking = TRUE;

	return;
}

/* ---------- private code */

static boolean cache_file_read_header_from_dvd(
	char const *scenario_name,
	struct cache_file_header *header)
{
	char path[256];
	HANDLE file;

	scenario_name_to_cache_file_path(scenario_name, path);
	file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (file != INVALID_HANDLE_VALUE)
	{
		DWORD bytes_read;

		if (ReadFile(file, header, sizeof(struct cache_file_header), &bytes_read, NULL) &&
			bytes_read == sizeof(struct cache_file_header) &&
			CloseHandle(file) &&
			cache_file_header_verify(header, path, TRUE))
		{
			return TRUE;
		}
	}

	return FALSE;
}

/* ---------- public code */

void cache_file_block_until_not_busy(
	void)
{
	boolean busy;

	do
	{
		short request_index;

		busy = FALSE;
		for (request_index = 0; request_index < MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS; request_index++)
		{
			if (cache_request_get(request_index)->pending)
			{
				busy = TRUE;
			}
		}
	} while (busy);

	return;
}

void tags_header_register_vertex_and_index_buffers(
	struct cache_file_tags_header *tags_header)
{
	short index;

	for (index = 0; index < tags_header->vertex_buffer_count; index++)
	{
		D3DVertexBuffer *vertex_buffer = (D3DVertexBuffer *)tags_header->vertex_buffers + index;

		vertex_buffer->Common = D3DCOMMON_TYPE_VERTEXBUFFER | 1;
		IDirect3DVertexBuffer8_Register(vertex_buffer, NULL);
	}

	for (index = 0; index < tags_header->index_buffer_count; index++)
	{
		D3DIndexBuffer *index_buffer = (D3DIndexBuffer *)tags_header->index_buffers + index;

		index_buffer->Common = D3DCOMMON_TYPE_INDEXBUFFER | 1;
	}

	return;
}

void tags_header_deregister_vertex_and_index_buffers(
	struct cache_file_tags_header *tags_header)
{
	short index;

	for (index = 0; index < tags_header->vertex_buffer_count; index++)
	{
		D3DVertexBuffer *vertex_buffer = (D3DVertexBuffer *)tags_header->vertex_buffers + index;

		IDirect3DVertexBuffer8_BlockUntilNotBusy(vertex_buffer);
		match_assert(THIS_FILE, 351, !IDirect3DVertexBuffer8_IsBusy(vertex_buffer));
	}

	for (index = 0; index < tags_header->index_buffer_count; index++)
	{
		D3DIndexBuffer *index_buffer = (D3DIndexBuffer *)tags_header->index_buffers + index;

		IDirect3DIndexBuffer8_BlockUntilNotBusy(index_buffer);
		match_assert(THIS_FILE, 364, !IDirect3DIndexBuffer8_IsBusy(index_buffer));
	}

	return;
}

void structure_bsp_header_register_vertex_buffers(
	struct cache_file_structure_bsp_header *header)
{
	short index;

	for (index = 0; index < header->vertex_buffer_count; index++)
	{
		D3DVertexBuffer *vertex_buffer = (D3DVertexBuffer *)header->vertex_buffers + index;

		vertex_buffer->Common = D3DCOMMON_TYPE_VERTEXBUFFER | 1;
		IDirect3DVertexBuffer8_Register(vertex_buffer, NULL);
	}

	for (index = 0; index < header->lightmap_vertex_buffer_count; index++)
	{
		D3DVertexBuffer *vertex_buffer = (D3DVertexBuffer *)header->lightmap_vertex_buffers + index;

		vertex_buffer->Common = D3DCOMMON_TYPE_VERTEXBUFFER | 1;
		IDirect3DVertexBuffer8_Register(vertex_buffer, NULL);
	}

	return;
}

void structure_bsp_header_deregister_vertex_buffers(
	struct cache_file_structure_bsp_header *header)
{
	short index;


	for (index = 0; index < header->vertex_buffer_count; index++)
	{
		IDirect3DVertexBuffer8_BlockUntilNotBusy((D3DVertexBuffer *)header->vertex_buffers + index);
	}

	for (index = 0; index < header->lightmap_vertex_buffer_count; index++)
	{
		IDirect3DVertexBuffer8_BlockUntilNotBusy((D3DVertexBuffer *)header->lightmap_vertex_buffers + index);
	}


	return;
}

/* ---------- private code */

static void cached_map_files_delete(
	short map_file_index)
{
	short index;
	char path[256];

	for (index = map_file_index + 1; index < NUMBER_OF_CACHE_FILES_ON_DISK; index++)
	{
		cached_map_file_get_path(index, path);
		DeleteFileA(path);
	}

	SetLastError(0);

	return;
}

/* ---------- public code */

short cache_files_precache_map_status(
	real *progress)
{
	short result;

	match_assert(THIS_FILE, 680, cache_file_globals.copy_in_progress);

	switch (cache_copy_get_status(progress))
	{
	case 0:
		match_halt(THIS_FILE, 685);
		break;

	case 1:
		match_halt(THIS_FILE, 690);
		break;

	case 2:
		cached_map_file_invalidate(cache_file_globals.copying_map_file_index);
		match_halt(THIS_FILE, 697);
		break;

	case 3:
		result = 0;
		break;

	case 4:
		result = 1;
		break;

	default:
		match_halt(THIS_FILE, 709);
		break;
	}

	return result;
}

/* ---------- private code */

static void cached_map_file_read_header(
	short map_file_index)
{
	struct cached_map_file *map_file = cached_map_file_get(map_file_index);
	char path[256];
	WIN32_FILE_ATTRIBUTE_DATA attributes;
	DWORD bytes_read;

	cached_map_file_get_path(map_file_index, path);
	if (GetFileAttributesExA(path, GetFileExInfoStandard, &attributes))
	{
		csmemcpy(&map_file->last_modification_date, &attributes.ftLastWriteTime, sizeof(FILETIME));
	}
	else
	{
		match_vassert(THIS_FILE, 754, FALSE, csprintf(temporary, "couldn't get last modification date (#%d)", GetLastError()));
		cached_map_file_invalidate(map_file_index);
	}

	if (SetFilePointer(map_file->handle, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
		ReadFile(map_file->handle, &map_file->header, sizeof(struct cache_file_header), &bytes_read, NULL) &&
		bytes_read == sizeof(struct cache_file_header))
	{
		if (!cache_file_header_verify(&map_file->header, path, FALSE))
		{
			csmemset(&map_file->header, 0, sizeof(struct cache_file_header));
		}
	}
	else
	{
		match_vassert(THIS_FILE, 780, FALSE, csprintf(temporary, "couldn't read header from cache file (#%d)", GetLastError()));
		cached_map_file_invalidate(map_file_index);
	}

	return;
}

static short cached_map_files_find_map(
	char const *scenario_name)
{
	short map_file_index;

	for (map_file_index = 0; map_file_index < NUMBER_OF_CACHED_MAP_FILES; map_file_index++)
	{
		if (!_stricmp(scenario_name, cached_map_file_get(map_file_index)->header.name))
		{
			return map_file_index;
		}
	}

	return NONE;
}

static short cached_map_files_find_free_map(
	long size)
{
	short best_map_file_index = NONE;
	struct cached_map_file *best_map_file;
	short map_file_index;

	for (map_file_index = 0; map_file_index < NUMBER_OF_CACHED_MAP_FILES; map_file_index++)
	{
		struct cached_map_file *map_file = cached_map_file_get(map_file_index);

		if (cached_map_file_get_size(map_file_index) > size)
		{
			if (best_map_file_index == NONE ||
				cached_map_file_get_size(map_file_index) < cached_map_file_get_size(best_map_file_index) ||
				CompareFileTime(&best_map_file->last_modification_date, &map_file->last_modification_date) > 0)
			{
				best_map_file_index = map_file_index;
				best_map_file = map_file;
			}
		}
	}

	return best_map_file_index;
}

static DWORD WINAPI cache_file_windows_thread_proc(
	void)
{
	while (TRUE)
	{
		WaitForSingleObject(cache_file_globals.sleep_event, INFINITE);

		while (TRUE)
		{
			struct cache_request *best_request = NULL;
			short request_index;
			HANDLE file;
			DWORD bytes_read;

			for (request_index = 0; request_index < MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS; request_index++)
			{
				struct cache_request *request = cache_request_get(request_index);

				if (request->pending)
				{
					if (!best_request ||
						best_request->blocking > request->blocking ||
						(best_request->blocking == request->blocking && best_request->offset > request->offset))
					{
						best_request = request;
					}
				}
			}

			if (!best_request)
			{
				break;
			}

			file = cached_map_file_get_handle(cache_file_globals.open_map_file_index);
			if (SetFilePointer(file, best_request->offset, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER)
			{
				if (!ReadFile(file, best_request->buffer, best_request->size, &bytes_read, NULL) ||
					bytes_read != best_request->size)
				{
					match_vassert(THIS_FILE, 946, FALSE, csprintf(temporary, "ReadFile(%08x, %08x, %d) read %d and returned %d",
						file, best_request->buffer, best_request->size, bytes_read, GetLastError()));
				}
			}
			else
			{
				match_vassert(THIS_FILE, 951, FALSE, csprintf(temporary, "SetFilePointer(%08x, %08x) returned %d",
					file, best_request->offset, GetLastError()));
			}

			*best_request->completion_flag = TRUE;
			best_request->pending = FALSE;
		}
	}
}

/* ---------- public code */

boolean cache_file_open(
	char const *scenario_name,
	struct cache_file_header *header)
{
	short map_file_index = cached_map_files_find_map(scenario_name);

	match_assert(THIS_FILE, 164, scenario_name);
	match_assert(THIS_FILE, 165, header);
	match_assert(THIS_FILE, 167, cache_file_globals.open_map_file_index==NONE);
	match_assert(THIS_FILE, 168, map_file_index!=NONE);

	csmemset(cache_file_globals.requests, 0, MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS * sizeof(struct cache_request));
	cache_file_globals.open_map_file_index = map_file_index;
	{
		struct cached_map_file *map_file = cached_map_file_get(map_file_index);

		csmemcpy(header, &map_file->header, sizeof(struct cache_file_header));
	}

	return TRUE;
}

/* ---------- private code */

static void cached_map_files_open_all(
	void)
{
	boolean deleted_files = FALSE;
	short map_file_index;

	cached_map_files_delete(NUMBER_OF_CACHED_MAP_FILES);

	for (map_file_index = 0; map_file_index < NUMBER_OF_CACHED_MAP_FILES; map_file_index++)
	{
		struct cached_map_file *map_file = cached_map_file_get(map_file_index);
		char path[256];
		long size;
		HANDLE file;

		cached_map_file_get_path(map_file_index, path);
		size = cached_map_file_get_size(map_file_index);

		file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_FLAG_NO_BUFFERING | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
		if (file != INVALID_HANDLE_VALUE)
		{
			if (GetLastError() != ERROR_ALREADY_EXISTS || GetFileSize(file, NULL) != size)
			{
				char sector[0x800];
				DWORD bytes_written;

				if (!deleted_files)
				{
					cached_map_files_delete(map_file_index);
					deleted_files = TRUE;
				}

				csmemset(sector, 0, sizeof(sector));
				if (!WriteFile(file, sector, sizeof(sector), &bytes_written, NULL) ||
					SetFilePointer(file, size, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
					!SetEndOfFile(file) ||
					bytes_written != sizeof(sector))
				{
					match_vassert(THIS_FILE, 566, FALSE, csprintf(temporary, "setup for new cache file failed (#%d)", GetLastError()));
					CloseHandle(file);
					file = INVALID_HANDLE_VALUE;
				}
			}
		}
		else
		{
			match_vassert(THIS_FILE, 578, FALSE, csprintf(temporary, "couldn't open or create new cache file (#%d)", GetLastError()));
		}

		map_file->handle = file;
		cached_map_file_read_header(map_file_index);
	}

	return;
}

/* ---------- public code */

boolean cache_files_precache_map_loaded(
	char const *name)
{
	return cached_map_files_find_map(tag_name_strip_path(name)) != NONE;
}

boolean cache_files_precache_map_begin(
	char const *scenario_name,
	boolean fatal)
{
	char const *name = tag_name_strip_path(scenario_name);
	boolean started = FALSE;

	if (never_use_cached_map_files || cached_map_files_find_map(name) == NONE)
	{
		struct cache_file_header header;

		if (cache_file_read_header_from_dvd(name, &header))
		{
			long buffer_size = cache_copy_buffer_size(fatal);
			void *buffer = texture_cache_steal_memory(buffer_size);
			short map_file_index = cached_map_files_find_free_map(header.size);
			char path[256];
			struct cached_map_file *map_file = cached_map_file_get(map_file_index);

			csmemset(&map_file->header, 0, sizeof(struct cache_file_header));
			cache_file_globals.copy_in_progress = TRUE;
			cache_file_globals.copying_map_file_index = map_file_index;
			csstrncpy(map_file->header.name, name, 31);
			sprintf(path, "d:\\maps\\%s.map", name);
			cache_copy_begin(buffer, buffer_size, cached_map_file_get_handle(map_file_index),
				cached_map_file_get_size(map_file_index), path);
			started = TRUE;
		}
		else
		{
			error(_error_silent, "couldn't find map '%s' on the DVD", name);
		}
	}

	return !started;
}

void cache_files_precache_map_end(
	void)
{
	match_assert(THIS_FILE, 718, cache_file_globals.copy_in_progress);

	cache_copy_end();
	texture_cache_return_memory();
	cached_map_file_read_header(cache_file_globals.copying_map_file_index);
	cache_file_globals.copy_in_progress = FALSE;
	cache_file_globals.copying_map_file_index = NONE;

	return;
}

/* ---------- private code */

static void cache_file_windows_thread_create(
	void)
{
	cache_file_globals.sleep_event = CreateEventA(NULL, FALSE, FALSE, NULL);
	match_assert(THIS_FILE, 881, cache_file_globals.sleep_event);

	cache_file_globals.thread = CreateThread(NULL, CACHE_FILE_THREAD_STACK_SIZE, (LPTHREAD_START_ROUTINE)cache_file_windows_thread_proc, NULL, 0, NULL);
	match_assert(THIS_FILE, 885, cache_file_globals.thread);

	return;
}

/* ---------- public code */

void cache_files_initialize(
	void)
{
	cache_file_globals.open_map_file_index = NONE;
	cache_file_globals.requests = (struct cache_request *)match_malloc(THIS_FILE, 133,
		MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS * sizeof(struct cache_request));
	match_assert(THIS_FILE, 134, cache_file_globals.requests);

	cache_file_windows_thread_create();
	cached_map_files_open_all();
	cache_copy_initialize();

	return;
}
