/*
CACHE_FILES_DECOMPRESS_WINDOWS.C
*/

/* ---------- headers */

#include <stddef.h>
#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cache/cache_files.h"
#include "cache/cache_files_decompress_windows.h"
#include "memory/zlib/zlib.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cache\\cache_files_decompress_windows.c"

enum
{
	FILE_BLOCK_SIZE = 0x20000,
	WRITE_FILE_BLOCK_SIZE = 0x400000,
	NUMBER_OF_READ_BUFFERS = 8,
	NUMBER_OF_WRITE_BUFFERS = 1,
	TOTAL_READ_WRITE_BUFFER_SIZE = NUMBER_OF_READ_BUFFERS * FILE_BLOCK_SIZE + NUMBER_OF_WRITE_BUFFERS * WRITE_FILE_BLOCK_SIZE,
	ZLIB_BUFFER_SIZE = 0x12000,
	TOTAL_BUFFER_SIZE = TOTAL_READ_WRITE_BUFFER_SIZE + ZLIB_BUFFER_SIZE,

	CACHE_COPY_THREAD_STACK_SIZE = 0x4000,
#ifdef DEBUG
	CACHE_COPY_TIMEOUT_MILLISECONDS = 5000,
#else
	CACHE_COPY_TIMEOUT_MILLISECONDS = 10000,
#endif
	CACHE_COPY_BLOCKING_SLEEP_MILLISECONDS = 16
};

enum
{
	_cache_copy_bad_file_failure = 0,
	_cache_copy_read_failure,
	_cache_copy_write_failure,
	_cache_copy_in_progress,
	_cache_copy_finised,
	NUMBER_OF_CACHE_COPY_STATES
};

enum
{
	_copy_error_write = 0,
	_copy_error_read,
	_copy_error_bad_file,
	NUMBER_OF_COPY_ERRORS
};

enum
{
	_first_read_index = 0,
	_last_read_index = 7,
	_raw_read_index = 8,
	_first_write_index = 9,
	_last_write_index = 9,
	_raw_write_index = 1,
	_read_buffer_base = 0,
	_write_buffer_base = 9,
	_raw_read_offset = 8,
	_raw_write_offset = 10,
	NUMBER_OF_OVERLAPPED_STRUCTURES = 11
};

enum
{
	_timing_initialize = 0,
	_timing_read_file,
	_timing_write_file,
	_timing_zlib,
	_timing_zlib_during_write,
	_timing_blocked,
	_timing_blocked_on_read,
	_timing_blocked_on_write,
	_timing_copying,
	NUMBER_OF_TIMINGS
};

/* ---------- types */

struct cache_copy_read_request
{
	short read_sequence_index;
};

struct cache_copy_write_request
{
	short write_sequence_index;
};

struct simple_decompressor_definition
{
	char source_file_name[260];
	struct cache_file_header header;
	long volatile flags;
	z_stream zlib_stream;
	byte *zlib_buffer;
	long zlib_buffer_size;
	byte *next_allocation;
	HANDLE copy_start_event;
	HANDLE copy_stop_event;
	HANDLE copy_complete_event;
	HANDLE progress_update_event;
	HANDLE copy_thread;
	byte *allocated_buffer;
	byte *read_buffers[NUMBER_OF_READ_BUFFERS];
	byte *write_buffers[NUMBER_OF_WRITE_BUFFERS];
	boolean blocking;
	HANDLE write_file_handle;
	HANDLE read_file_handle;
	unsigned long overlapped_in_use_flags[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_OVERLAPPED_STRUCTURES)];
	unsigned long overlapped_completed_flags[BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_OVERLAPPED_STRUCTURES)];
	OVERLAPPED overlapped[NUMBER_OF_OVERLAPPED_STRUCTURES];
	struct cache_copy_read_request read_requests[NUMBER_OF_READ_BUFFERS];
	struct cache_copy_write_request write_requests[NUMBER_OF_WRITE_BUFFERS];
	long read_file_size;
	long async_read_bytes_left;
	long read_bytes_left;
	long async_write_bytes_left;
	long write_bytes_left;
	real volatile read_progress;
	long current_write_offset;
	long current_read_offset;
	struct cache_copy_read_request *current_request;
	struct cache_copy_write_request *current_write_request;
	long write_requests_pending;
	short current_read_sequence_index;
	unsigned short current_sequence_index;
	short current_write_buffer_index;
	short current_write_sequence_index;
	short next_write_sequence_index;
	short current_read_sequence_count;
	LARGE_INTEGER issue_times[NUMBER_OF_OVERLAPPED_STRUCTURES];
	byte unknown_B20[0x30];
};

/* ---------- prototypes */

static boolean copy_should_stop(void);
static void cache_copy_initialize_zlib(struct simple_decompressor_definition *self);
static void cache_copy_dispose_zlib(struct simple_decompressor_definition *self);
static voidpf cache_copy_compressed_alloc(voidpf opaque, uInt items, uInt size);
static void cache_copy_compressed_free(voidpf opaque, voidpf address);
static void cache_copy_initialize_and_fill_with_garbage(struct simple_decompressor_definition *self);
static void cache_copy_initialize_read_data(struct simple_decompressor_definition *self);
static VOID WINAPI cache_copy_FileIOCompletionRoutine(DWORD dwErrorCode, DWORD dwNumberOfBytesTransfered, OVERLAPPED *lpOverlapped);
static void wait_for_raw_read(struct simple_decompressor_definition *self);
static void wait_for_raw_write(struct simple_decompressor_definition *self);
static long get_read_request_size(struct simple_decompressor_definition *self, struct cache_copy_read_request *request);
static byte *get_read_request_buffer(struct simple_decompressor_definition *self, struct cache_copy_read_request *request);
static byte *get_write_buffer(struct simple_decompressor_definition *self, short write_buffer_index);
static long get_write_buffer_size(struct simple_decompressor_definition *self, short write_buffer_index);
static boolean any_bit_vector_flag_set(unsigned long *vector, long count);
static void wait_for_io_to_complete(struct simple_decompressor_definition *self);
static void set_copy_error(short error_code);
static long get_copy_error_flags(void);
static void initialize_timing(void);
static void begin_timing(long timing_index);
static void end_timing(long timing_index);
static void print_timing(void);
static void give_up_time_if_necessary(void);
static void cache_copy_issue_read_internal(struct simple_decompressor_definition *self, void *buffer, long size, long offset, short overlapped_index);
static void cache_copy_issue_write_internal(struct simple_decompressor_definition *self, void *buffer, long size, long offset, short write_index);
static void cache_copy_issue_read_raw(struct simple_decompressor_definition *self, void *buffer, long size, long offset);
static void cache_copy_issue_write_raw(struct simple_decompressor_definition *self, void *buffer, long size, long offset);
static void cache_copy_issue_read_request_internal(struct simple_decompressor_definition *self, struct cache_copy_read_request *request, short read_buffer_index);
static void cache_copy_issue_read_request(struct simple_decompressor_definition *self, struct cache_copy_read_request *request);
static void cache_copy_issue_read(struct simple_decompressor_definition *self, short read_buffer_index);
static void release_read_request(struct simple_decompressor_definition *self, struct cache_copy_read_request *request);
static void cache_copy_issue_write(struct simple_decompressor_definition *self, short write_buffer_index);
static void cache_copy_initialize_file_data(struct simple_decompressor_definition *self);
static void cache_copy_initialize_read_buffers(struct simple_decompressor_definition *self);
static void cache_copy_update_write_buffers(struct simple_decompressor_definition *self);
static void cache_copy_run_decompression(struct simple_decompressor_definition *self);
static DWORD WINAPI simple_cache_copy_thread(void);

/* ---------- globals */

static struct simple_decompressor_definition decompressor_globals;
static struct simple_decompressor_definition *global_self = &decompressor_globals;
static long timing_frequency = 1;
static long timing_totals[NUMBER_OF_TIMINGS];
static LARGE_INTEGER timing_start_times[NUMBER_OF_TIMINGS];

boolean decompressor_print_timing;

/* ---------- public code */

static boolean copy_should_stop(
	void)
{
	return WaitForSingleObject(global_self->copy_stop_event, 0) == WAIT_OBJECT_0;
}

long cache_copy_buffer_size(
	boolean fast)
{
	cache_copy_set_priority(fast);

	return TOTAL_BUFFER_SIZE;
}

void cache_copy_set_priority(
	boolean fast)
{
	global_self->blocking = fast;
	if (fast)
	{
		SetThreadPriority(global_self->copy_thread, THREAD_PRIORITY_ABOVE_NORMAL);
	}
	else
	{
		SetThreadPriority(global_self->copy_thread, THREAD_PRIORITY_NORMAL);
	}

	return;
}

boolean cache_copy_compressed_file_complete(
	void)
{
	return WaitForSingleObject(global_self->copy_complete_event, 0) == WAIT_OBJECT_0;
}

void cache_copy_begin(
	void *buffer,
	long size,
	void *destination_file,
	long destination_file_size,
	char const *source_file_name)
{
	if (cache_copy_compressed_file_complete())
	{
		match_assert(THIS_FILE, 524, source_file_name);
		match_assert(THIS_FILE, 525, destination_file!=INVALID_HANDLE_VALUE);
		match_assert(THIS_FILE, 526, buffer);
		match_assert(THIS_FILE, 527, size>= TOTAL_BUFFER_SIZE);
		match_assert(THIS_FILE, 528, destination_file_size==GetFileSize(destination_file, NULL));
		match_assert(THIS_FILE, 530, global_self->copy_complete_event);
		match_assert(THIS_FILE, 531, global_self->copy_stop_event);
		match_assert(THIS_FILE, 532, global_self->copy_start_event);
		match_assert(THIS_FILE, 533, global_self->progress_update_event);
		match_assert(THIS_FILE, 535, global_self->copy_thread);
		match_assert(THIS_FILE, 537, global_self->zlib_stream.zalloc);
		match_assert(THIS_FILE, 538, global_self->zlib_stream.zfree);

		global_self->flags = 0;
		global_self->allocated_buffer = buffer;
		csstrcpy(global_self->source_file_name, source_file_name);
		global_self->write_file_handle = destination_file;
		global_self->read_progress = 0.0f;
		ResetEvent(global_self->copy_complete_event);
		ResetEvent(global_self->copy_stop_event);
		csmemset(&global_self->header, 0, sizeof(global_self->header));
		SetEvent(global_self->copy_start_event);
	}
	else
	{
		match_vassert(THIS_FILE, 564, FALSE, "previous copy session did not complete");
	}

	return;
}

short cache_copy_get_status(
	real *progress)
{
	long flags = get_copy_error_flags();
	short status = _cache_copy_bad_file_failure;

	match_assert(THIS_FILE, 574, progress);

	if (global_self->blocking)
	{
		Sleep(CACHE_COPY_BLOCKING_SLEEP_MILLISECONDS);
	}

	if (!flags && global_self->copy_thread)
	{
		if (global_self->header.size > 0)
		{
			status = cache_copy_compressed_file_complete() ? _cache_copy_finised : _cache_copy_in_progress;
			if (WaitForSingleObject(global_self->progress_update_event, 0) == WAIT_OBJECT_0)
			{
				*progress = PIN(global_self->read_progress, 0.0f, 1.0f);
			}
		}
		else
		{
			*progress = 0.0f;
			status = _cache_copy_in_progress;
		}
	}
	else
	{
		if (TEST_FLAG(flags, _copy_error_read))
		{
			status = _cache_copy_read_failure;
		}
		else if (TEST_FLAG(flags, _copy_error_bad_file))
		{
			status = _cache_copy_bad_file_failure;
		}
		else if (TEST_FLAG(flags, _copy_error_write))
		{
			status = _cache_copy_write_failure;
		}
		else
		{
			match_unreachable(THIS_FILE, 626);
		}
		*progress = 0.0f;
	}

	return status;
}

void cache_copy_queue_end(
	void)
{
	if (!cache_copy_compressed_file_complete())
	{
		SetEvent(global_self->copy_stop_event);
	}

	return;
}

static void cache_copy_initialize_zlib(
	struct simple_decompressor_definition *self)
{
	self->zlib_stream.next_in = NULL;
	self->zlib_stream.avail_in = 0;
	self->zlib_stream.next_out = NULL;
	self->zlib_stream.avail_out = 0;
	inflateInit(&self->zlib_stream);

	return;
}

static void cache_copy_dispose_zlib(
	struct simple_decompressor_definition *self)
{
	inflateEnd(&self->zlib_stream);
	self->zlib_stream.next_in = NULL;
	self->zlib_stream.avail_in = 0;
	self->zlib_stream.next_out = NULL;
	self->zlib_stream.avail_out = 0;

	return;
}

static voidpf cache_copy_compressed_alloc(
	voidpf opaque,
	uInt items,
	uInt size)
{
	byte *address = global_self->next_allocation;

	global_self->next_allocation += items * size;
	match_assert(THIS_FILE, 701, global_self->next_allocation-global_self->zlib_buffer<global_self->zlib_buffer_size);

	return address;
}

static void cache_copy_compressed_free(
	voidpf opaque,
	voidpf address)
{
	match_assert(THIS_FILE, 710, (byte*)address<=global_self->next_allocation);
	global_self->next_allocation = address;

	return;
}

static void cache_copy_initialize_and_fill_with_garbage(
	struct simple_decompressor_definition *self)
{
	short read_buffer_index;
	short write_buffer_index;
	byte *buffer = self->allocated_buffer;

	for (read_buffer_index = 0; read_buffer_index < NUMBER_OF_READ_BUFFERS; read_buffer_index++)
	{
		global_self->read_buffers[read_buffer_index] = buffer;
		buffer += FILE_BLOCK_SIZE;
	}
	for (write_buffer_index = 0; write_buffer_index < NUMBER_OF_WRITE_BUFFERS; write_buffer_index++)
	{
		global_self->write_buffers[write_buffer_index] = buffer;
		buffer += WRITE_FILE_BLOCK_SIZE;
	}

#ifdef DEBUG
	XPhysicalProtect(self->allocated_buffer, TOTAL_BUFFER_SIZE, PAGE_READWRITE);
	csmemset(self->allocated_buffer, 0xfd, TOTAL_READ_WRITE_BUFFER_SIZE);
#endif
	XPhysicalProtect(self->allocated_buffer, TOTAL_READ_WRITE_BUFFER_SIZE, PAGE_READONLY);

	self->zlib_buffer_size = ZLIB_BUFFER_SIZE;
	self->zlib_buffer = self->allocated_buffer + TOTAL_READ_WRITE_BUFFER_SIZE;
	self->next_allocation = self->zlib_buffer;

	csmemset(&self->read_file_handle, 0xfa, sizeof(*self) - offsetof(struct simple_decompressor_definition, read_file_handle));

	return;
}

static void cache_copy_initialize_read_data(
	struct simple_decompressor_definition *self)
{
	short read_buffer_index;
	short write_buffer_index;

	self->read_file_handle = CreateFileA(self->source_file_name, GENERIC_READ, 0, NULL, OPEN_EXISTING,
		FILE_FLAG_OVERLAPPED | FILE_FLAG_NO_BUFFERING, NULL);
	self->read_bytes_left = GetFileSize(self->read_file_handle, NULL);
	self->read_file_size = self->read_bytes_left;
	self->async_read_bytes_left = self->read_bytes_left;
	csmemset(self->overlapped, 0, sizeof(self->overlapped));
	match_assert(THIS_FILE, 964, self->read_bytes_left>=sizeof(self->header));
	csmemset(self->overlapped_in_use_flags, 0, sizeof(self->overlapped_in_use_flags));
	csmemset(self->overlapped_completed_flags, 0, sizeof(self->overlapped_completed_flags));
	for (read_buffer_index = 0; read_buffer_index < NUMBER_OF_READ_BUFFERS; read_buffer_index++)
	{
		self->read_requests[read_buffer_index].read_sequence_index = NONE;
	}
	for (write_buffer_index = 0; write_buffer_index < NUMBER_OF_WRITE_BUFFERS; write_buffer_index++)
	{
		self->write_requests[write_buffer_index].write_sequence_index = NONE;
	}

	self->current_read_sequence_index = 0;
	self->current_sequence_index = 0;
	self->current_write_sequence_index = 0;
	self->next_write_sequence_index = 0;
	self->write_requests_pending = 0;
	self->current_write_buffer_index = NONE;

	return;
}

static VOID WINAPI cache_copy_FileIOCompletionRoutine(
	DWORD dwErrorCode,
	DWORD dwNumberOfBytesTransfered,
	OVERLAPPED *lpOverlapped)
{
	unsigned long *in_use_flags = global_self->overlapped_in_use_flags;
	unsigned long *completed_flags = global_self->overlapped_completed_flags;
	long overlapped_index = lpOverlapped - global_self->overlapped;

	match_assert(THIS_FILE, 1271, dwErrorCode==0);

	if (overlapped_index >= 0 && overlapped_index < NUMBER_OF_OVERLAPPED_STRUCTURES)
	{
		LARGE_INTEGER time;

		QueryPerformanceCounter(&time);
		BIT_VECTOR_SET_FLAG(in_use_flags, overlapped_index, FALSE);
		BIT_VECTOR_SET_FLAG(completed_flags, overlapped_index, TRUE);
	}

	if (overlapped_index >= _first_read_index && overlapped_index <= _last_read_index)
	{
		match_assert(THIS_FILE, 1291, global_self->async_read_bytes_left>0);
		global_self->async_read_bytes_left -= dwNumberOfBytesTransfered;
		ResetEvent(global_self->progress_update_event);
		global_self->read_progress = (real)(global_self->header.size - global_self->async_read_bytes_left) / (real)global_self->header.size;
		SetEvent(global_self->progress_update_event);
	}
	else if (overlapped_index >= _first_write_index && overlapped_index <= _last_write_index)
	{
		match_assert(THIS_FILE, 1300, global_self->async_write_bytes_left>0);
		global_self->async_write_bytes_left -= dwNumberOfBytesTransfered;
	}

	return;
}

static void wait_for_raw_read(
	struct simple_decompressor_definition *self)
{
	DWORD wait_result = WaitForSingleObjectEx(self->copy_stop_event, CACHE_COPY_TIMEOUT_MILLISECONDS, TRUE);

	match_assert(THIS_FILE, 1482, !BIT_VECTOR_TEST_FLAG(self->overlapped_in_use_flags, _raw_read_offset));
	match_assert(THIS_FILE, 1483, wait_result==WAIT_IO_COMPLETION);
	BIT_VECTOR_SET_FLAG(self->overlapped_in_use_flags, _raw_read_offset, FALSE);

	return;
}

static void wait_for_raw_write(
	struct simple_decompressor_definition *self)
{
	DWORD wait_result;

	match_assert(THIS_FILE, 1494, BIT_VECTOR_TEST_FLAG(self->overlapped_in_use_flags, _raw_write_offset));
	wait_result = WaitForSingleObjectEx(self->copy_stop_event, CACHE_COPY_TIMEOUT_MILLISECONDS, TRUE);
	match_assert(THIS_FILE, 1498, !BIT_VECTOR_TEST_FLAG(self->overlapped_in_use_flags, _raw_write_offset));
	match_assert(THIS_FILE, 1499, wait_result==WAIT_IO_COMPLETION);
	BIT_VECTOR_SET_FLAG(self->overlapped_in_use_flags, _raw_write_offset, FALSE);

	return;
}

struct cache_copy_read_request *acquire_read_request(
	struct simple_decompressor_definition *self,
	short read_sequence_index)
{
	struct cache_copy_read_request *request = NULL;
	short read_buffer_index;

	for (read_buffer_index = 0; read_buffer_index < NUMBER_OF_READ_BUFFERS; read_buffer_index++)
	{
		if (self->read_requests[read_buffer_index].read_sequence_index == read_sequence_index && BIT_VECTOR_TEST_FLAG(self->overlapped_completed_flags, read_buffer_index))
		{
			request = &self->read_requests[read_buffer_index];
			XPhysicalProtect(self->read_buffers[read_buffer_index], FILE_BLOCK_SIZE, PAGE_READONLY);
			break;
		}
	}

	return request;
}

static long get_read_request_size(
	struct simple_decompressor_definition *self,
	struct cache_copy_read_request *request)
{
	return FILE_BLOCK_SIZE;
}

static byte *get_read_request_buffer(
	struct simple_decompressor_definition *self,
	struct cache_copy_read_request *request)
{
	short read_buffer_index = (short)(request - self->read_requests);

	match_assert(THIS_FILE, 1606, read_buffer_index>=0 && read_buffer_index<NUMBER_OF_READ_BUFFERS);

	return self->read_buffers[read_buffer_index];
}

static byte *get_write_buffer(
	struct simple_decompressor_definition *self,
	short write_buffer_index)
{
	match_assert(THIS_FILE, 1633, write_buffer_index>=0 && write_buffer_index<NUMBER_OF_WRITE_BUFFERS);

	return self->write_buffers[write_buffer_index];
}

static long get_write_buffer_size(
	struct simple_decompressor_definition *self,
	short write_buffer_index)
{
	match_assert(THIS_FILE, 1642, write_buffer_index>=0 && write_buffer_index<NUMBER_OF_WRITE_BUFFERS);

	return WRITE_FILE_BLOCK_SIZE;
}

static boolean any_bit_vector_flag_set(
	unsigned long *vector,
	long count)
{
	boolean result = FALSE;
	short i;

	for (i = 0; i < count; i++)
	{
		result = result || vector[i] != 0;
	}

	return result;
}

static void wait_for_io_to_complete(
	struct simple_decompressor_definition *self)
{
	short attempts = NUMBER_OF_OVERLAPPED_STRUCTURES;

	while (any_bit_vector_flag_set(self->overlapped_in_use_flags, BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_OVERLAPPED_STRUCTURES)) && attempts--)
	{
		DWORD wait_result = SleepEx(CACHE_COPY_TIMEOUT_MILLISECONDS, TRUE);

		match_assert(THIS_FILE, 1695, wait_result==WAIT_IO_COMPLETION);
	}
	match_assert(THIS_FILE, 1699, !any_bit_vector_flag_set(self->overlapped_in_use_flags, BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_OVERLAPPED_STRUCTURES)));
	csmemset(self->overlapped_completed_flags, 0, sizeof(self->overlapped_completed_flags));

	return;
}

static void set_copy_error(
	short error_code)
{
	long previous = InterlockedExchangeAdd((long *)&global_self->flags, FLAG(error_code));

	if (previous & FLAG(_copy_error_read))
	{
		InterlockedExchangeAdd((long *)&global_self->flags, -FLAG(error_code));
	}

	return;
}

static long get_copy_error_flags(
	void)
{
	return InterlockedExchangeAdd((long *)&global_self->flags, 0);
}

static void initialize_timing(
	void)
{
	csmemset(timing_totals, 0, sizeof(timing_totals));

	return;
}

static void begin_timing(
	long timing_index)
{
	QueryPerformanceCounter(&timing_start_times[timing_index]);

	return;
}

static void end_timing(
	long timing_index)
{
	LARGE_INTEGER time;

	QueryPerformanceCounter(&time);
	timing_totals[timing_index] = timing_totals[timing_index] + time.LowPart - timing_start_times[timing_index].LowPart;

	return;
}

static void print_timing(
	void)
{
	error(2, "Timing for copying last cache file:");
	error(2, "    Total read file time: %.3f", (double)timing_totals[_timing_read_file] / timing_frequency);
	error(2, "    Total write file time: %.3f", (double)timing_totals[_timing_write_file] / timing_frequency);
	error(2, "    Total zlib time: %.3f", (double)timing_totals[_timing_zlib] / timing_frequency);
	error(2, "    Total zlib during write file time: %.3f", (double)timing_totals[_timing_zlib_during_write] / timing_frequency);
	error(2, "    Total thread blocked time: %.3f", (double)timing_totals[_timing_blocked] / timing_frequency);
	error(2, "    Total thread blocked on read time: %.3f", (double)timing_totals[_timing_blocked_on_read] / timing_frequency);
	error(2, "    Total thread blocked on write time: %.3f", (double)timing_totals[_timing_blocked_on_write] / timing_frequency);
	error(2, "    Total copying time: %.3f", (double)timing_totals[_timing_copying] / timing_frequency);

	return;
}

static void give_up_time_if_necessary(
	void)
{
	if (!global_self->blocking)
	{
		SwitchToThread();
	}

	return;
}

void cache_copy_end(
	void)
{
	if (!cache_copy_compressed_file_complete())
	{
		SetEvent(global_self->copy_stop_event);
		WaitForSingleObject(global_self->copy_complete_event, INFINITE);
	}
	if (decompressor_print_timing)
	{
		print_timing();
	}

	return;
}

static void cache_copy_issue_read_internal(
	struct simple_decompressor_definition *self,
	void *buffer,
	long size,
	long offset,
	short overlapped_index)
{
	HANDLE file;
	OVERLAPPED *overlapped;
	BOOL success;
	DWORD error_code;

	begin_timing(_timing_read_file);
	file = self->read_file_handle;
	overlapped = &self->overlapped[overlapped_index];
	match_assert(THIS_FILE, 1334, !BIT_VECTOR_TEST_FLAG(self->overlapped_in_use_flags, overlapped_index));
	BIT_VECTOR_SET_FLAG(self->overlapped_in_use_flags, overlapped_index, TRUE);
	overlapped->hEvent = (HANDLE)overlapped_index;
	overlapped->Offset = offset;
	overlapped->OffsetHigh = 0;
	QueryPerformanceCounter(&self->issue_times[overlapped_index]);

	do
	{
		SleepEx(0, TRUE);
		SetLastError(0);
		success = ReadFileEx(file, buffer, size, overlapped, cache_copy_FileIOCompletionRoutine);
		error_code = GetLastError();
	}
	while (!success && (error_code == ERROR_INVALID_USER_BUFFER || error_code == ERROR_NOT_ENOUGH_MEMORY || error_code == ERROR_NO_SYSTEM_RESOURCES));

	if (!success)
	{
		match_vassert(THIS_FILE, 1369, FALSE, "couldn't issue an asynchronous read");
		set_copy_error(_copy_error_read);
	}
	end_timing(_timing_read_file);

	return;
}

static void cache_copy_issue_write_internal(
	struct simple_decompressor_definition *self,
	void *buffer,
	long size,
	long offset,
	short write_index)
{
	HANDLE file;
	OVERLAPPED *overlapped;
	BOOL success;
	DWORD error_code;
	long overlapped_index;

	begin_timing(_timing_write_file);
	overlapped_index = write_index + _first_write_index;
	file = self->write_file_handle;
	overlapped = &self->overlapped[overlapped_index];
	match_assert(THIS_FILE, 1411, !BIT_VECTOR_TEST_FLAG(self->overlapped_in_use_flags, overlapped_index));
	BIT_VECTOR_SET_FLAG(self->overlapped_in_use_flags, overlapped_index, TRUE);
	overlapped->hEvent = (HANDLE)overlapped_index;
	overlapped->Offset = offset;
	overlapped->OffsetHigh = 0;
	QueryPerformanceCounter(&self->issue_times[overlapped_index]);

	do
	{
		SleepEx(0, TRUE);
		SetLastError(0);
		success = WriteFileEx(file, buffer, size, overlapped, cache_copy_FileIOCompletionRoutine);
		error_code = GetLastError();
	}
	while (!success && (error_code == ERROR_INVALID_USER_BUFFER || error_code == ERROR_NOT_ENOUGH_MEMORY || error_code == ERROR_NO_SYSTEM_RESOURCES));

	if (!success)
	{
		match_vassert(THIS_FILE, 1441, FALSE, "couldn't issue an asynchronous write");
		set_copy_error(_copy_error_write);
	}
	end_timing(_timing_write_file);

	return;
}

static void cache_copy_issue_read_raw(
	struct simple_decompressor_definition *self,
	void *buffer,
	long size,
	long offset)
{
	cache_copy_issue_read_internal(self, buffer, size, offset, _raw_read_index);

	return;
}

static void cache_copy_issue_write_raw(
	struct simple_decompressor_definition *self,
	void *buffer,
	long size,
	long offset)
{
	cache_copy_issue_write_internal(self, buffer, size, offset, _raw_write_index);

	return;
}

static void cache_copy_issue_read_request_internal(
	struct simple_decompressor_definition *self,
	struct cache_copy_read_request *request,
	short read_buffer_index)
{
	byte *buffer = get_read_request_buffer(self, request);
	long size = self->read_bytes_left < get_read_request_size(self, request) ? self->read_bytes_left : get_read_request_size(self, request);

	match_assert(THIS_FILE, 1516, read_buffer_index>=0 && read_buffer_index<NUMBER_OF_READ_BUFFERS);
	match_assert(THIS_FILE, 1517, request->read_sequence_index==NONE);
	request->read_sequence_index = self->current_read_sequence_index;
	XPhysicalProtect(buffer, size, PAGE_READWRITE);
	cache_copy_issue_read_internal(self, buffer, size, self->current_read_offset, read_buffer_index);
	self->current_read_sequence_index++;
	self->read_bytes_left -= size;
	self->current_read_offset += size;
	match_assert(THIS_FILE, 1537, self->current_read_offset<=self->read_file_size);

	return;
}

static void cache_copy_issue_read_request(
	struct simple_decompressor_definition *self,
	struct cache_copy_read_request *request)
{
	cache_copy_issue_read_request_internal(self, request, (short)(request - self->read_requests));

	return;
}

static void cache_copy_issue_read(
	struct simple_decompressor_definition *self,
	short read_buffer_index)
{
	struct cache_copy_read_request *request = &self->read_requests[read_buffer_index];

	match_assert(THIS_FILE, 1561, read_buffer_index>=0 && read_buffer_index<NUMBER_OF_READ_BUFFERS);
	cache_copy_issue_read_request_internal(self, request, read_buffer_index);

	return;
}

static void release_read_request(
	struct simple_decompressor_definition *self,
	struct cache_copy_read_request *request)
{
	short read_buffer_index = (short)(request - self->read_requests);

	match_assert(THIS_FILE, 1618, read_buffer_index>=0 && read_buffer_index<NUMBER_OF_READ_BUFFERS);
	match_assert(THIS_FILE, 1619, BIT_VECTOR_TEST_FLAG(self->overlapped_completed_flags, _read_buffer_base+read_buffer_index));
	BIT_VECTOR_SET_FLAG(self->overlapped_completed_flags, _read_buffer_base + read_buffer_index, FALSE);
	request->read_sequence_index = NONE;
	cache_copy_issue_read_request(self, request);

	return;
}

static void cache_copy_issue_write(
	struct simple_decompressor_definition *self,
	short write_buffer_index)
{
	byte *buffer = get_write_buffer(self, write_buffer_index);
	long size = self->write_bytes_left < get_write_buffer_size(self, write_buffer_index) ?
		self->write_bytes_left : get_write_buffer_size(self, write_buffer_index);

	match_assert(THIS_FILE, 1654, write_buffer_index>=0 && write_buffer_index<NUMBER_OF_WRITE_BUFFERS);
	XPhysicalProtect(buffer, WRITE_FILE_BLOCK_SIZE, PAGE_READONLY);
	cache_copy_issue_write_internal(self, get_write_buffer(self, write_buffer_index), size, self->current_write_offset, write_buffer_index);
	self->current_write_offset += size;
	self->write_bytes_left -= size;
	match_assert(THIS_FILE, 1666, self->current_write_offset<=self->header.size);

	return;
}

static void cache_copy_initialize_file_data(
	struct simple_decompressor_definition *self)
{
	self->async_write_bytes_left = 0;
	csmemset(&self->header, 0, sizeof(self->header));
	cache_copy_issue_write_raw(self, &self->header, sizeof(self->header), 0);
	wait_for_raw_write(self);
	match_assert(THIS_FILE, 1003, global_self->async_write_bytes_left==0);
	cache_copy_issue_read_raw(self, &self->header, sizeof(self->header), 0);
	wait_for_raw_read(self);
	cache_file_header_verify(&self->header, "blah", TRUE);

	self->read_bytes_left -= sizeof(self->header);
	self->current_read_offset = sizeof(self->header);
	self->current_write_offset = sizeof(self->header);
	self->read_progress = 0.0f;
	self->current_request = NULL;
	self->current_read_sequence_count = 0;
	self->current_write_request = NULL;

	return;
}

static void cache_copy_initialize_read_buffers(
	struct simple_decompressor_definition *self)
{
	short read_buffer_index;

	for (read_buffer_index = 0; read_buffer_index < NUMBER_OF_READ_BUFFERS; read_buffer_index++)
	{
		long overlapped_index = _read_buffer_base + read_buffer_index;

		match_assert(THIS_FILE, 1046, !BIT_VECTOR_TEST_FLAG(self->overlapped_in_use_flags, overlapped_index));
		cache_copy_issue_read(self, read_buffer_index);
		BIT_VECTOR_SET_FLAG(self->overlapped_in_use_flags, overlapped_index, TRUE);
	}

	return;
}

static void cache_copy_update_write_buffers(
	struct simple_decompressor_definition *self)
{
	short write_buffer_index;

	if (self->write_requests_pending > 0 && self->current_write_request)
	{
		for (write_buffer_index = 0; write_buffer_index < NUMBER_OF_WRITE_BUFFERS; write_buffer_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(self->overlapped_completed_flags, _write_buffer_base + write_buffer_index))
			{
				self->write_requests[write_buffer_index].write_sequence_index = NONE;
				BIT_VECTOR_SET_FLAG(self->overlapped_completed_flags, _write_buffer_base + write_buffer_index, FALSE);
				self->write_requests_pending--;
				self->current_write_request = NULL;
				match_assert(THIS_FILE, 1075, self->write_requests_pending>=0);
			}
		}
	}

	if (self->write_bytes_left && !self->current_write_request && self->write_requests_pending > 0)
	{
		if (self->current_write_buffer_index == NONE ||
			self->write_requests[self->current_write_buffer_index].write_sequence_index > self->current_write_sequence_index)
		{
			for (write_buffer_index = 0; write_buffer_index < NUMBER_OF_WRITE_BUFFERS; write_buffer_index++)
			{
				if (self->current_write_buffer_index != write_buffer_index &&
					self->write_requests[write_buffer_index].write_sequence_index == self->current_write_sequence_index)
				{
					self->current_write_request = &self->write_requests[write_buffer_index];
					cache_copy_issue_write(self, write_buffer_index);
					self->current_write_sequence_index++;
					break;
				}
			}
		}
	}

	if (self->current_write_buffer_index == NONE && self->write_requests_pending < NUMBER_OF_WRITE_BUFFERS)
	{
		for (write_buffer_index = 0; write_buffer_index < NUMBER_OF_WRITE_BUFFERS; write_buffer_index++)
		{
			if (self->write_requests[write_buffer_index].write_sequence_index == NONE)
			{
				self->write_requests[write_buffer_index].write_sequence_index = self->next_write_sequence_index++;
				self->write_requests_pending++;
				self->current_write_buffer_index = write_buffer_index;
				XPhysicalProtect(self->write_buffers[write_buffer_index], WRITE_FILE_BLOCK_SIZE, PAGE_READWRITE);
				break;
			}
		}
		match_assert(THIS_FILE, 1124, self->current_write_buffer_index!=NONE);
		match_assert(THIS_FILE, 1125, self->write_requests_pending<=NUMBER_OF_WRITE_BUFFERS);
		match_assert(THIS_FILE, 1126, self->write_requests[self->current_write_buffer_index].write_sequence_index+1==self->next_write_sequence_index);
	}

	return;
}

static void cache_copy_run_decompression(
	struct simple_decompressor_definition *self)
{
	z_stream *zlib_stream = &self->zlib_stream;

	for (;;)
	{
		SleepEx(0, TRUE);
		cache_copy_update_write_buffers(self);

		if (!zlib_stream->avail_in)
		{
			match_assert(THIS_FILE, 1149, !self->current_request);
			match_assert(THIS_FILE, 1150, !self->current_read_sequence_count);
			self->current_request = acquire_read_request(self, self->current_sequence_index);
			if (!self->current_request)
			{
				break;
			}
			zlib_stream->avail_in = FILE_BLOCK_SIZE;
			zlib_stream->next_in = get_read_request_buffer(self, self->current_request);
			self->current_read_sequence_count = 1;
			match_assert(THIS_FILE, 1163, zlib_stream->avail_in==FILE_BLOCK_SIZE);
		}
		match_assert(THIS_FILE, 1172, self->current_request);

		if (self->current_write_buffer_index == NONE)
		{
			break;
		}
		if (!zlib_stream->avail_out)
		{
			zlib_stream->next_out = get_write_buffer(self, self->current_write_buffer_index);
			zlib_stream->avail_out = get_write_buffer_size(self, self->current_write_buffer_index);
		}

		if (zlib_stream->avail_in && zlib_stream->avail_out)
		{
			int code;

			give_up_time_if_necessary();
			begin_timing(_timing_zlib);
			if (self->write_requests_pending > 1)
			{
				begin_timing(_timing_zlib_during_write);
			}
			code = inflate(zlib_stream, Z_NO_FLUSH);
			end_timing(_timing_zlib);
			if (self->write_requests_pending > 1)
			{
				end_timing(_timing_zlib_during_write);
			}

			if (code == Z_OK || code == Z_STREAM_END)
			{
				if (!zlib_stream->avail_in)
				{
					release_read_request(self, self->current_request);
					self->current_sequence_index++;
					self->current_read_sequence_count--;
					self->current_request = NULL;
				}
				if (!zlib_stream->avail_out || code == Z_STREAM_END)
				{
					self->current_write_buffer_index = NONE;
				}
			}
			else
			{
				if (!copy_should_stop())
				{
					match_vassert(THIS_FILE, 1248, FALSE,
						csprintf(temporary, "decompression fucked up with error code (%d), msg '%s'",
							code, zlib_stream->msg ? zlib_stream->msg : ""));
					set_copy_error(_copy_error_bad_file);
				}
				break;
			}
		}
	}

	return;
}

static DWORD WINAPI simple_cache_copy_thread(
	void)
{
	struct simple_decompressor_definition *self = global_self;

	for (;;)
	{
		WaitForSingleObject(self->copy_start_event, INFINITE);
		initialize_timing();
		begin_timing(_timing_copying);
		cache_copy_initialize_and_fill_with_garbage(self);
		cache_copy_initialize_read_data(self);

		if (!copy_should_stop())
		{
			begin_timing(_timing_initialize);
			cache_copy_initialize_file_data(self);
			cache_copy_initialize_zlib(self);
			end_timing(_timing_initialize);

			if (cache_file_header_verify(&self->header, "cache decompressed", TRUE))
			{
				boolean decompressing = TRUE;

				self->write_bytes_left = self->header.size - sizeof(self->header);
				self->async_write_bytes_left = self->write_bytes_left;
				cache_copy_initialize_read_buffers(self);

				while (!copy_should_stop() && self->write_bytes_left > 0 && decompressing)
				{
					DWORD wait_result;

					if (self->overlapped_in_use_flags[0])
					{
						boolean waiting_for_read = !acquire_read_request(self, self->current_sequence_index);
						boolean waiting_for_write = self->write_requests_pending == 1 && self->current_write_buffer_index == NONE;

						if (waiting_for_read || waiting_for_write)
						{
							if (waiting_for_read)
							{
								begin_timing(_timing_blocked_on_read);
							}
							if (waiting_for_write)
							{
								begin_timing(_timing_blocked_on_write);
							}
							begin_timing(_timing_blocked);
							SetEvent(self->progress_update_event);
							wait_result = WaitForSingleObjectEx(self->copy_stop_event, CACHE_COPY_TIMEOUT_MILLISECONDS, TRUE);
							end_timing(_timing_blocked);
							if (waiting_for_write)
							{
								end_timing(_timing_blocked_on_write);
							}
							if (waiting_for_read)
							{
								end_timing(_timing_blocked_on_read);
							}
						}
						else
						{
							wait_result = WAIT_IO_COMPLETION;
						}
					}
					else
					{
						wait_result = WAIT_IO_COMPLETION;
					}

					decompressing = FALSE;
					switch (wait_result)
					{
					case WAIT_OBJECT_0:
						break;
					case WAIT_IO_COMPLETION:
						match_assert(THIS_FILE, 849, any_bit_vector_flag_set(self->overlapped_completed_flags, BIT_VECTOR_SIZE_IN_LONGS(NUMBER_OF_OVERLAPPED_STRUCTURES)));
						cache_copy_update_write_buffers(self);
						cache_copy_run_decompression(self);
						decompressing = !(get_copy_error_flags() & MASK(NUMBER_OF_COPY_ERRORS));
						break;
					case WAIT_TIMEOUT:
						match_vassert(THIS_FILE, 866, FALSE, "timeout for asynchronous i/o");
						break;
					default:
						match_unreachable(THIS_FILE, 875);
						break;
					}
				}

				if (!self->write_bytes_left)
				{
					wait_for_io_to_complete(self);
					cache_copy_issue_write_raw(self, &self->header, sizeof(self->header), 0);
				}
			}
			cache_copy_dispose_zlib(self);
		}

		CloseHandle(self->read_file_handle);
		self->read_file_handle = NULL;
		wait_for_io_to_complete(self);
		end_timing(_timing_copying);
		self->write_file_handle = NULL;
		SetEvent(self->copy_complete_event);
	}
}

void cache_copy_initialize(
	void)
{
	LARGE_INTEGER freq;

	QueryPerformanceFrequency(&freq);
	match_assert(THIS_FILE, 487, freq.u.HighPart==0);
	timing_frequency = freq.u.LowPart;

	global_self->copy_complete_event = CreateEventA(NULL, TRUE, TRUE, NULL);
	global_self->copy_start_event = CreateEventA(NULL, FALSE, FALSE, NULL);
	global_self->copy_stop_event = CreateEventA(NULL, TRUE, FALSE, NULL);
	global_self->progress_update_event = CreateEventA(NULL, TRUE, FALSE, NULL);
	global_self->zlib_stream.zalloc = cache_copy_compressed_alloc;
	global_self->zlib_stream.zfree = cache_copy_compressed_free;
	global_self->copy_thread = CreateThread(NULL, CACHE_COPY_THREAD_STACK_SIZE, (LPTHREAD_START_ROUTINE)simple_cache_copy_thread, NULL, 0, NULL);

	return;
}
