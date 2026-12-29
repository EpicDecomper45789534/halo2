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
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cache\\cache_files_windows.c"

#define BUILD_NUMBER "01.01.14.2342"

enum
{
	NUMBER_OF_CACHED_MAP_FILES = 6,
	NUMBER_OF_CACHE_FILES_ON_DISK = 20,
	MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS = 0x200,

	CACHE_FILE_SECTOR_SIZE = 0x200,
	CACHE_FILE_THREAD_STACK_SIZE = 0x4000,
	CACHE_FILE_BLOCK_TIMEOUT_MILLISECONDS = 5000,

	_rasterizer_lock_vertex_buffer_deregister = 17
};

#define SOLO_CACHE_FILE_SIZE 0x11600000
#define MULTIPLAYER_CACHE_FILE_SIZE 0x2F00000
#define USER_INTERFACE_CACHE_FILE_SIZE 0x2300000

enum
{
	_cached_map_file_solo_first = 0,
	_cached_map_file_solo_last = 1,
	_cached_map_file_user_interface = 2,
	_cached_map_file_multiplayer_first = 3,
	_cached_map_file_multiplayer_last = 5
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
	OVERLAPPED overlapped;
	long size;
	void *buffer;
	boolean blocking;
	boolean pending;
	boolean running;
};

/* ---------- prototypes */

static void cached_map_issue_async_request(BOOL (WINAPI *async_request_function)(HANDLE, void *, DWORD, OVERLAPPED *, LPOVERLAPPED_COMPLETION_ROUTINE),
	HANDLE file, OVERLAPPED *overlapped, void *buffer, long size, long offset, boolean volatile *completion_flag, LPOVERLAPPED_COMPLETION_ROUTINE completion_routine);
static boolean cached_map_block_on_async_request(boolean volatile *completion_flag);
static struct cache_request *cache_request_get(short request_index);
static short cache_request_next_free_index(void);
static void cache_requests_flush(void);
static struct cached_map_file *cached_map_file_get(short map_file_index);
static void cached_map_file_invalidate(short map_file_index);
static HANDLE cached_map_file_get_handle(short map_file_index);
static long cached_map_file_get_size(short map_file_index);
static void cached_map_file_get_path(short map_file_index, char *path);
static void cache_file_windows_thread_wake(void);
static void WINAPI cache_file_read_io_completion_routine(DWORD error_code, DWORD bytes_transferred, OVERLAPPED *overlapped);
static void WINAPI cache_file_blocking_io_completion_routine(DWORD error_code, DWORD bytes_transferred, OVERLAPPED *overlapped);
static void scenario_name_to_cache_file_path(char const *scenario_name, char *path);
static boolean cache_file_read_header_from_dvd(char const *scenario_name, struct cache_file_header *header);
static void cached_map_issue_async_read(HANDLE file, OVERLAPPED *overlapped, void *buffer, long size, long offset, boolean volatile *completion_flag, LPOVERLAPPED_COMPLETION_ROUTINE completion_routine);
static void cached_map_issue_async_write(HANDLE file, OVERLAPPED *overlapped, void *buffer, long size, long offset, boolean volatile *completion_flag, LPOVERLAPPED_COMPLETION_ROUTINE completion_routine);
static void cached_map_files_delete(short map_file_index);
static void cached_map_file_set_modification_date(short map_file_index);
static void cached_map_file_read_header(short map_file_index);
static short cached_map_files_find_map(char const *scenario_name);
static short cached_map_files_find_free_map(short scenario_type, long size);
static DWORD WINAPI cache_file_windows_thread_proc(void);
static void cached_map_files_open_all(void);
static void cache_file_windows_thread_create(void);
static void cached_map_files_verify_language(void);

/* ---------- globals */

static struct
{
	struct cached_map_file map_files[NUMBER_OF_CACHED_MAP_FILES];
	boolean copy_in_progress;
	short copying_map_file_index;
	char copying_map_name[32];
	short open_map_file_index;
	HANDLE sleep_event;
	HANDLE thread;
	struct cache_request *requests;
} cache_file_globals;

/* ---------- public code */

void cache_files_dispose(
	void)
{
	match_assert(THIS_FILE, 207, cache_file_globals.open_map_file_index==NONE);

	match_free(THIS_FILE, 209, cache_file_globals.requests);

	return;
}

/* ---------- private code */

static void cached_map_issue_async_request(
	BOOL (WINAPI *async_request_function)(HANDLE, void *, DWORD, OVERLAPPED *, LPOVERLAPPED_COMPLETION_ROUTINE),
	HANDLE file,
	OVERLAPPED *overlapped,
	void *buffer,
	long size,
	long offset,
	boolean volatile *completion_flag,
	LPOVERLAPPED_COMPLETION_ROUTINE completion_routine)
{
	match_assert(THIS_FILE, 390, async_request_function);
	match_assert(THIS_FILE, 391, file!=INVALID_HANDLE_VALUE);
	match_assert(THIS_FILE, 392, overlapped);
	match_assert(THIS_FILE, 393, buffer);
	match_assert(THIS_FILE, 394, completion_flag);
	match_assert(THIS_FILE, 395, completion_routine);

	csmemset(overlapped, 0, sizeof(OVERLAPPED));
	overlapped->Offset = offset;
	overlapped->OffsetHigh = 0;
	overlapped->hEvent = (HANDLE)completion_flag;

	SleepEx(0, TRUE);
	SetLastError(0);

	while (!async_request_function(file, buffer, size, overlapped, completion_routine))
	{
		DWORD error_code = GetLastError();

		match_vassert(THIS_FILE, 422,
			error_code==ERROR_NOT_ENOUGH_MEMORY || error_code==ERROR_NO_SYSTEM_RESOURCES || error_code==ERROR_INVALID_USER_BUFFER,
			csprintf(temporary, "Read/WriteFileEx() returned #%d", GetLastError()));

		SleepEx(0, TRUE);
		SetLastError(0);
	}

	return;
}

static boolean cached_map_block_on_async_request(
	boolean volatile *completion_flag)
{
	boolean result = FALSE;

	while (!*completion_flag)
	{
		if (SleepEx(CACHE_FILE_BLOCK_TIMEOUT_MILLISECONDS, TRUE) != WAIT_IO_COMPLETION)
		{
			break;
		}
	}

	result = *completion_flag;

	return result;
}

static struct cache_request *cache_request_get(
	short request_index)
{
	match_assert(THIS_FILE, 614, request_index>=0 && request_index<MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS);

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
			overflowed = TRUE;
		}
	}
}

static void cache_requests_flush(
	void)
{
	short request_index;

	match_assert(THIS_FILE, 651, cache_file_globals.open_map_file_index!=NONE);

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
	if (cache_file_globals.copying_map_file_index != NONE &&
		csstrcmp(cache_file_globals.copying_map_name, tag_name_strip_path(name)) == 0)
	{
		return TRUE;
	}

	return FALSE;
}

void cache_files_precache_map_queue_end(
	void)
{
	match_assert(THIS_FILE, 1022, cache_file_globals.copy_in_progress);

	cache_copy_queue_end();

	return;
}

/* ---------- private code */

static struct cached_map_file *cached_map_file_get(
	short map_file_index)
{
	match_assert(THIS_FILE, 1208, map_file_index>=0 && map_file_index<NUMBER_OF_CACHED_MAP_FILES);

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
	match_assert(THIS_FILE, 1232, map_file_index>=0 && map_file_index<NUMBER_OF_CACHED_MAP_FILES);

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

static void WINAPI cache_file_read_io_completion_routine(
	DWORD error_code,
	DWORD bytes_transferred,
	OVERLAPPED *overlapped)
{
	struct cache_request *finished_request;

	match_assert(THIS_FILE, 1387, error_code==ERROR_SUCCESS);

	finished_request = (struct cache_request *)overlapped;
	match_assert(THIS_FILE, 1388, bytes_transferred==finished_request->size);
	match_assert(THIS_FILE, 1389, finished_request->overlapped.hEvent);

	*(boolean *)finished_request->overlapped.hEvent = TRUE;
	finished_request->pending = FALSE;
	finished_request->running = FALSE;

	return;
}

static void WINAPI cache_file_blocking_io_completion_routine(
	DWORD error_code,
	DWORD bytes_transferred,
	OVERLAPPED *overlapped)
{
	match_assert(THIS_FILE, 1405, error_code==ERROR_SUCCESS);
	match_assert(THIS_FILE, 1406, overlapped->hEvent);

	*(boolean *)overlapped->hEvent = TRUE;

	return;
}

static void scenario_name_to_cache_file_path(
	char const *scenario_name,
	char *path)
{
	sprintf(path, "%s%s.map", cache_files_map_directory(), scenario_name);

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

	match_assert(THIS_FILE, 269, cache_file_globals.open_map_file_index!=NONE);
	match_assert(THIS_FILE, 272, buffer);
	match_assert(THIS_FILE, 273, completion_flag_reference);
	match_assert(THIS_FILE, 276, offset>=0);

	if (size & (CACHE_FILE_SECTOR_SIZE - 1))
	{
		size = (size | (CACHE_FILE_SECTOR_SIZE - 1)) + 1;
	}

	*completion_flag_reference = FALSE;
	csmemset(request, 0, sizeof(OVERLAPPED));
	request->overlapped.hEvent = completion_flag_reference;
	request->size = size;
	request->overlapped.OffsetHigh = 0;
	request->overlapped.Offset = offset;
	request->buffer = buffer;
	request->pending = TRUE;
	request->blocking = blocking;
	request->running = FALSE;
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
	boolean result = FALSE;
	char path[256];
	HANDLE file;

	scenario_name_to_cache_file_path(scenario_name, path);
	file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
	if (file != INVALID_HANDLE_VALUE)
	{
		DWORD bytes_read;

		if (ReadFile(file, header, sizeof(struct cache_file_header), &bytes_read, NULL) &&
			bytes_read == sizeof(struct cache_file_header) &&
			cache_file_header_verify(header, path, TRUE))
		{
			result = TRUE;
		}

		CloseHandle(file);
	}

	return result;
}

static void cached_map_issue_async_read(
	HANDLE file,
	OVERLAPPED *overlapped,
	void *buffer,
	long size,
	long offset,
	boolean volatile *completion_flag,
	LPOVERLAPPED_COMPLETION_ROUTINE completion_routine)
{
	cached_map_issue_async_request((BOOL (WINAPI *)(HANDLE, void *, DWORD, OVERLAPPED *, LPOVERLAPPED_COMPLETION_ROUTINE))ReadFileEx,
		file, overlapped, buffer, size, offset, completion_flag, completion_routine);

	return;
}

static void cached_map_issue_async_write(
	HANDLE file,
	OVERLAPPED *overlapped,
	void *buffer,
	long size,
	long offset,
	boolean volatile *completion_flag,
	LPOVERLAPPED_COMPLETION_ROUTINE completion_routine)
{
	cached_map_issue_async_request((BOOL (WINAPI *)(HANDLE, void *, DWORD, OVERLAPPED *, LPOVERLAPPED_COMPLETION_ROUTINE))WriteFileEx,
		file, overlapped, buffer, size, offset, completion_flag, completion_routine);

	return;
}

/* ---------- public code */

void cache_file_block_until_not_busy(
	void)
{
	boolean busy;

	do
	{
		short request_index;

		SleepEx(0, TRUE);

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
		match_assert(THIS_FILE, 523, !IDirect3DVertexBuffer8_IsBusy(vertex_buffer));
	}

	for (index = 0; index < tags_header->index_buffer_count; index++)
	{
		D3DIndexBuffer *index_buffer = (D3DIndexBuffer *)tags_header->index_buffers + index;

		IDirect3DIndexBuffer8_BlockUntilNotBusy(index_buffer);
		match_assert(THIS_FILE, 536, !IDirect3DIndexBuffer8_IsBusy(index_buffer));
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

	rasterizer_globals.current_lock_operation = _rasterizer_lock_vertex_buffer_deregister;

	for (index = 0; index < header->vertex_buffer_count; index++)
	{
		IDirect3DVertexBuffer8_BlockUntilNotBusy((D3DVertexBuffer *)header->vertex_buffers + index);
	}

	for (index = 0; index < header->lightmap_vertex_buffer_count; index++)
	{
		IDirect3DVertexBuffer8_BlockUntilNotBusy((D3DVertexBuffer *)header->lightmap_vertex_buffers + index);
	}

	rasterizer_globals.current_lock_operation = 0;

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

	match_assert(THIS_FILE, 984, cache_file_globals.copy_in_progress);

	switch (cache_copy_get_status(progress))
	{
	case 0:
	case 1:
		result = 2;
		break;

	case 2:
		cached_map_file_invalidate(cache_file_globals.copying_map_file_index);
		result = 2;
		break;

	case 3:
		result = 0;
		break;

	case 4:
		result = 1;
		break;

	default:
		match_halt(THIS_FILE, 1013);
		break;
	}

	return result;
}

/* ---------- private code */

static void cached_map_file_set_modification_date(
	short map_file_index)
{
	struct cached_map_file *map_file = cached_map_file_get(map_file_index);
	SYSTEMTIME system_time;

	GetSystemTime(&system_time);
	SystemTimeToFileTime(&system_time, &map_file->last_modification_date);
	SetFileTime(map_file->handle, &map_file->last_modification_date, NULL, NULL);

	return;
}

static void cached_map_file_read_header(
	short map_file_index)
{
	struct cached_map_file *map_file = cached_map_file_get(map_file_index);
	char path[256];
	boolean volatile done;
	OVERLAPPED overlapped;

	cached_map_file_get_path(map_file_index, path);
	GetFileTime(map_file->handle, &map_file->last_modification_date, NULL, NULL);

	done = FALSE;
	cached_map_issue_async_read(map_file->handle, &overlapped, &map_file->header, sizeof(struct cache_file_header), 0, &done,
		cache_file_blocking_io_completion_routine);
	cached_map_block_on_async_request(&done);
	if (done)
	{
		if (!cache_file_header_verify(&map_file->header, path, FALSE))
		{
			csmemset(&map_file->header, 0, sizeof(struct cache_file_header));
			csmemset(&map_file->last_modification_date, 0, sizeof(FILETIME));
		}
	}
	else
	{
		match_vassert(THIS_FILE, 1121, FALSE, csprintf(temporary, "couldn't read header from cache file (#%d)", GetLastError()));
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
		if (!stricmp(scenario_name, cached_map_file_get(map_file_index)->header.name))
		{
			return map_file_index;
		}
	}

	return NONE;
}

static short cached_map_files_find_free_map(
	short scenario_type,
	long size)
{
	short best_map_file_index = NONE;
	struct cached_map_file *best_map_file;
	short first_map_file_index;
	short last_map_file_index;
	short map_file_index;

	switch (scenario_type)
	{
	case 0:
		first_map_file_index = _cached_map_file_solo_first;
		last_map_file_index = _cached_map_file_solo_last;
		break;

	case 1:
		first_map_file_index = _cached_map_file_multiplayer_first;
		last_map_file_index = _cached_map_file_multiplayer_last;
		break;

	case 2:
		first_map_file_index = _cached_map_file_user_interface;
		last_map_file_index = _cached_map_file_user_interface;
		break;

	default:
		match_halt(THIS_FILE, 1172);
		break;
	}

	for (map_file_index = first_map_file_index; map_file_index <= last_map_file_index; map_file_index++)
	{
		if (cache_file_globals.open_map_file_index != map_file_index)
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
	}

	match_assert(THIS_FILE, 1200, cache_file_globals.open_map_file_index!=best_map_file_index);

	return best_map_file_index;
}

static DWORD WINAPI cache_file_windows_thread_proc(
	void)
{
	while (TRUE)
	{
		if (WaitForSingleObjectEx(cache_file_globals.sleep_event, INFINITE, TRUE) != WAIT_IO_COMPLETION)
		{
			while (TRUE)
			{
				struct cache_request *best_request = NULL;
				short request_index;
				HANDLE file;

				for (request_index = 0; request_index < MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS; request_index++)
				{
					struct cache_request *request = cache_request_get(request_index);

					if (request->pending && !request->running)
					{
						if (!best_request ||
							(best_request->blocking > request->blocking &&
							best_request->overlapped.Offset > request->overlapped.Offset))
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
				match_assert(THIS_FILE, 1327, !best_request->running);
				best_request->running = TRUE;
				cached_map_issue_async_read(file, &best_request->overlapped, best_request->buffer, best_request->size,
					best_request->overlapped.Offset, (boolean *)best_request->overlapped.hEvent, cache_file_read_io_completion_routine);
			}
		}
	}
}

/* ---------- public code */

boolean cache_file_open(
	char const *scenario_name,
	struct cache_file_header *header)
{
	short map_file_index = cached_map_files_find_map(scenario_name);

	match_assert(THIS_FILE, 220, scenario_name);
	match_assert(THIS_FILE, 221, header);
	match_assert(THIS_FILE, 223, cache_file_globals.open_map_file_index==NONE);
	match_assert(THIS_FILE, 224, map_file_index!=NONE);

	csmemset(cache_file_globals.requests, 0, MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS * sizeof(struct cache_request));
	cache_file_globals.open_map_file_index = map_file_index;
	{
		struct cached_map_file *map_file = cached_map_file_get(map_file_index);

		csmemcpy(header, &map_file->header, sizeof(struct cache_file_header));
	}

	return TRUE;
}

/* ---------- private code */

static void cached_map_files_verify_language(
	void)
{
	unsigned long language = XGetLanguage();
	long last_language = NONE;
	struct file_reference file;

	if (file_reference_create_from_path(&file, "z:\\last_language.dat", FALSE) && file_open(&file, FLAG(_permission_read_bit)))
	{
		long value;

		if (file_read(&file, sizeof(value), &value))
		{
			last_language = value;
		}

		file_close(&file);
	}

	if (last_language != language)
	{
		short map_file_index;

		for (map_file_index = NONE; map_file_index < NUMBER_OF_CACHED_MAP_FILES; map_file_index++)
		{
			cached_map_files_delete(map_file_index);
		}
	}

	if (file_reference_create_from_path(&file, "z:\\last_language.dat", FALSE) && file_create(&file) &&
		file_open(&file, FLAG(_permission_write_bit)))
	{
		file_write(&file, sizeof(language), &language);
		file_close(&file);
	}

	return;
}

static void cached_map_files_open_all(
	void)
{
	boolean deleted_files = FALSE;
	short map_file_index;

	cached_map_files_delete(NUMBER_OF_CACHED_MAP_FILES);

	for (map_file_index = 0; map_file_index < NUMBER_OF_CACHED_MAP_FILES; map_file_index++)
	{
		struct cached_map_file *map_file = cached_map_file_get(map_file_index);
		boolean success = FALSE;
		char path[256];
		long size;
		HANDLE file;

		cached_map_file_get_path(map_file_index, path);
		size = cached_map_file_get_size(map_file_index);

		file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_FLAG_OVERLAPPED | FILE_FLAG_NO_BUFFERING, NULL);
		if (file != INVALID_HANDLE_VALUE)
		{
			if (GetLastError() == ERROR_ALREADY_EXISTS && GetFileSize(file, NULL) == size)
			{
				success = TRUE;
			}
			else
			{
				char sector[0x800];
				boolean volatile done;
				OVERLAPPED overlapped;

				if (!deleted_files)
				{
					cached_map_files_delete(map_file_index);
					deleted_files = TRUE;
				}

				done = FALSE;
				cached_map_issue_async_write(file, &overlapped, sector, sizeof(sector), 0, &done,
					cache_file_blocking_io_completion_routine);
				cached_map_block_on_async_request(&done);

				if (done &&
					SetFilePointer(file, size, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
					SetEndOfFile(file))
				{
					success = TRUE;
				}
				else
				{
					success = FALSE;
					match_vassert(THIS_FILE, 811, FALSE, csprintf(temporary, "setup for new cache file failed (#%d)", GetLastError()));
					CloseHandle(file);
					file = INVALID_HANDLE_VALUE;
				}
			}
		}
		else
		{
			match_vassert(THIS_FILE, 823, FALSE, csprintf(temporary, "couldn't open or create new cache file (#%d)", GetLastError()));
		}

		map_file->handle = file;

		if (success)
		{
			struct cache_file_header dvd_header;
			struct cache_file_header *header = &cached_map_file_get(map_file_index)->header;

			cached_map_file_read_header(map_file_index);

			if (csstrcmp(header->build_number, BUILD_NUMBER))
			{
				success = FALSE;
			}

			if (!cache_file_read_header_from_dvd(header->name, &dvd_header) ||
				header->checksum != dvd_header.checksum)
			{
				success = FALSE;
			}
		}

		if (!success)
		{
			csmemset(&map_file->header, 0, sizeof(struct cache_file_header));
		}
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
	boolean result = FALSE;

	if (cached_map_files_find_map(tag_name_strip_path(scenario_name)) != NONE)
	{
		result = TRUE;
	}
	else
	{
		struct cache_file_header header;

		if (cache_file_read_header_from_dvd(name, &header))
		{
			long buffer_size = cache_copy_buffer_size(fatal);
			void *buffer = texture_cache_steal_memory(buffer_size);
			short map_file_index = cached_map_files_find_free_map(header.scenario_type, header.size);
			char path[256];
			struct cached_map_file *map_file = cached_map_file_get(map_file_index);

			csmemset(&map_file->header, 0, sizeof(struct cache_file_header));
			cache_file_globals.copy_in_progress = TRUE;
			cache_file_globals.copying_map_file_index = map_file_index;
			csstrncpy(cache_file_globals.copying_map_name, name, 31);
			cache_file_globals.copying_map_name[31] = 0;
			sprintf(path, "%s%s.map", cache_files_map_directory(), name);
			error(_error_silent, "starting precaching of map '%s'", name);
			cache_copy_begin(buffer, buffer_size, cached_map_file_get_handle(map_file_index),
				cached_map_file_get_size(map_file_index), path);
			result = TRUE;
		}
		else
		{
			error(_error_silent, "couldn't find map '%s' on the DVD", name);
			error(_error_silent, "full path name '%s'", scenario_name);
			if (fatal)
			{
				display_error_damaged_media();
			}
		}
	}

	return result;
}

void cache_files_precache_map_end(
	void)
{
	match_assert(THIS_FILE, 1031, cache_file_globals.copy_in_progress);

	cache_copy_end();
	texture_cache_return_memory();
	cached_map_file_set_modification_date(cache_file_globals.copying_map_file_index);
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
	match_assert(THIS_FILE, 1253, cache_file_globals.sleep_event);

	cache_file_globals.thread = CreateThread(NULL, CACHE_FILE_THREAD_STACK_SIZE, (LPTHREAD_START_ROUTINE)cache_file_windows_thread_proc, NULL, 0, NULL);
	match_assert(THIS_FILE, 1257, cache_file_globals.thread);

	return;
}

/* ---------- public code */

void cache_files_initialize(
	void)
{
	cache_file_globals.open_map_file_index = NONE;
	cache_file_globals.requests = (struct cache_request *)match_malloc(THIS_FILE, 187,
		MAXIMUM_SIMULTANEOUS_CACHE_REQUESTS * sizeof(struct cache_request));
	match_assert(THIS_FILE, 188, cache_file_globals.requests);

	cache_file_windows_thread_create();
	cached_map_files_verify_language();
	cached_map_files_open_all();
	cache_copy_initialize();

	return;
}
