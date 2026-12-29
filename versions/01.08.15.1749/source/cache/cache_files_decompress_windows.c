/*
CACHE_FILES_DECOMPRESS_WINDOWS.C
*/

/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cache/cache_files.h"
#include "cache/cache_files_decompress_windows.h"
#include "memory/zlib/zlib.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cache\\cache_files_decompress_windows.c"

#define FILE_BLOCK_SIZE decompressor_globals.file_block_size

enum
{
	SMALL_FILE_BLOCK_SIZE = 0x40000,
	LARGE_FILE_BLOCK_SIZE = 0x400000,
	NUMBER_OF_READ_BUFFERS = 2,
	NUMBER_OF_WRITE_BUFFERS = 1,
	MIN_ZLIB_BUFFER_SIZE = 0x12000,

	CACHE_HEADER_SIZE = 0x800,
	COMPRESSED_CACHE_FILE_SIZE_MASK = CACHE_HEADER_SIZE - 1,

	CACHE_COPY_THREAD_STACK_SIZE = 0x4000,
	CACHE_COPY_TIMEOUT_MILLISECONDS = 30000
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
	_wait_timed_out = 0,
	_wait_stopped,
	_wait_signaled
};

enum
{
	_timing_read_file = 0,
	_timing_blocked_on_read,
	_timing_write_file,
	_timing_zlib,
	_timing_blocked_on_write,
	_timing_copying,
	NUMBER_OF_TIMINGS
};

/* ---------- types */

struct simple_decompressor_definition
{
	z_stream zlib_stream;
	byte *zlib_buffer;
	long zlib_buffer_size;
	byte *next_allocation;
	long volatile flags;
	HANDLE copy_complete_event;
	HANDLE copy_stop_event;
	HANDLE copy_start_event;
	HANDLE write_start_event;
	HANDLE read_sleep_events[NUMBER_OF_READ_BUFFERS];
	HANDLE write_sleep_events[NUMBER_OF_READ_BUFFERS];
	long unknown68;
	HANDLE read_file_handle;
	HANDLE write_file_handle;
	HANDLE read_thread;
	HANDLE write_thread;
	byte *read_buffers[NUMBER_OF_READ_BUFFERS];
	long read_buffer_sizes[NUMBER_OF_READ_BUFFERS];
	long read_bytes_left;
	byte *write_buffer;
	long volatile write_bytes_left;
	long total_size;
	long destination_file_size;
	long file_block_size;
	boolean blocking;
	byte unknownA5[3];
	char source_file_name[260];
	char unknown1AC[260];
	struct cache_file_header header;
};

/* ---------- prototypes */

static boolean copy_should_stop(void);
static voidpf cache_copy_compressed_alloc(voidpf opaque, uInt items, uInt size);
static void cache_copy_compressed_free(voidpf opaque, voidpf address);
static short wait_for_event(HANDLE event);
static void set_copy_error(short error_code);
static long get_copy_error_flags(void);
static void initialize_timing(void);
static void begin_timing(long timing_index);
static void end_timing(long timing_index);
static void print_timing(void);
static void give_up_time_if_necessary(void);
static DWORD WINAPI cache_copy_compressed_read_thread_proc(void);
static DWORD WINAPI cache_copy_compressed_write_thread_proc(void);

/* ---------- globals */

static char error_message[256];
static long timing_totals[NUMBER_OF_TIMINGS];
static LARGE_INTEGER timing_start_times[NUMBER_OF_TIMINGS];
static struct simple_decompressor_definition decompressor_globals;

/* ---------- public code */

static boolean copy_should_stop(
	void)
{
	return WaitForSingleObject(decompressor_globals.copy_stop_event, 0) == WAIT_OBJECT_0;
}

long cache_copy_buffer_size(
	boolean fast)
{
	decompressor_globals.blocking = fast;
	if (fast)
	{
		decompressor_globals.file_block_size = LARGE_FILE_BLOCK_SIZE;
		SetThreadPriority(decompressor_globals.read_thread, THREAD_PRIORITY_HIGHEST);
		SetThreadPriority(decompressor_globals.write_thread, THREAD_PRIORITY_HIGHEST);
	}
	else
	{
		decompressor_globals.file_block_size = SMALL_FILE_BLOCK_SIZE;
		SetThreadPriority(decompressor_globals.read_thread, THREAD_PRIORITY_NORMAL);
		SetThreadPriority(decompressor_globals.write_thread, THREAD_PRIORITY_NORMAL);
	}

	return FILE_BLOCK_SIZE * (NUMBER_OF_READ_BUFFERS + NUMBER_OF_WRITE_BUFFERS) + MIN_ZLIB_BUFFER_SIZE;
}

void cache_copy_set_priority(
	boolean fast)
{
	decompressor_globals.blocking = fast;
	if (fast)
	{
		SetThreadPriority(decompressor_globals.read_thread, THREAD_PRIORITY_HIGHEST);
		SetThreadPriority(decompressor_globals.write_thread, THREAD_PRIORITY_HIGHEST);
	}
	else
	{
		SetThreadPriority(decompressor_globals.read_thread, THREAD_PRIORITY_NORMAL);
		SetThreadPriority(decompressor_globals.write_thread, THREAD_PRIORITY_NORMAL);
	}

	return;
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
	timing_totals[timing_index] += time.LowPart - timing_start_times[timing_index].LowPart;

	return;
}

static void print_timing(
	void)
{
	error(2, "Timing for copying last cache file:");
	error(2, "\tTotal read thread file time: %d", timing_totals[_timing_read_file]);
	error(2, "\tTotal read thread blocked time: %d", timing_totals[_timing_blocked_on_read]);
	error(2, "\tTotal write thread file time: %d", timing_totals[_timing_write_file]);
	error(2, "\tTotal write thread zlib time: %d", timing_totals[_timing_zlib]);
	error(2, "\tTotal write thread blocked time: %d", timing_totals[_timing_blocked_on_write]);
	error(2, "\tTotal copying time: %d", timing_totals[_timing_copying]);

	return;
}

static void give_up_time_if_necessary(
	void)
{
	if (!decompressor_globals.blocking)
	{
		SwitchToThread();
	}

	return;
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
		match_assert(THIS_FILE, 307, source_file_name);
		match_assert(THIS_FILE, 308, destination_file!=INVALID_HANDLE_VALUE);
		match_assert(THIS_FILE, 309, buffer);
		match_assert(THIS_FILE, 310, size>= decompressor_globals.file_block_size*(NUMBER_OF_READ_BUFFERS+NUMBER_OF_WRITE_BUFFERS)+MIN_ZLIB_BUFFER_SIZE);
		match_assert(THIS_FILE, 311, destination_file_size==GetFileSize(destination_file, NULL));
		match_assert(THIS_FILE, 313, decompressor_globals.copy_complete_event);
		match_assert(THIS_FILE, 314, decompressor_globals.copy_stop_event);
		match_assert(THIS_FILE, 315, decompressor_globals.copy_start_event);
		match_assert(THIS_FILE, 316, decompressor_globals.write_start_event);
		match_assert(THIS_FILE, 317, decompressor_globals.read_sleep_events[0]);
		match_assert(THIS_FILE, 318, decompressor_globals.read_sleep_events[1]);
		match_assert(THIS_FILE, 319, decompressor_globals.write_sleep_events[0]);
		match_assert(THIS_FILE, 320, decompressor_globals.write_sleep_events[1]);
		match_assert(THIS_FILE, 322, decompressor_globals.read_thread);
		match_assert(THIS_FILE, 323, decompressor_globals.write_thread);
		match_assert(THIS_FILE, 325, decompressor_globals.zlib_stream.zalloc);
		match_assert(THIS_FILE, 326, decompressor_globals.zlib_stream.zfree);

		decompressor_globals.destination_file_size = destination_file_size;
		decompressor_globals.flags = 0;
		decompressor_globals.read_buffers[0] = buffer;
		decompressor_globals.read_buffers[1] = (byte *)buffer + FILE_BLOCK_SIZE;
		decompressor_globals.write_buffer = (byte *)buffer + 2 * FILE_BLOCK_SIZE;
		decompressor_globals.zlib_buffer = (byte *)buffer + 3 * FILE_BLOCK_SIZE;
		decompressor_globals.next_allocation = decompressor_globals.zlib_buffer;
		decompressor_globals.zlib_buffer_size = MIN_ZLIB_BUFFER_SIZE;
		csstrcpy(decompressor_globals.source_file_name, source_file_name);
		decompressor_globals.write_file_handle = destination_file;
		decompressor_globals.total_size = NONE;
		decompressor_globals.zlib_stream.total_in = 0;
		decompressor_globals.zlib_stream.total_out = 0;
		inflateInit(&decompressor_globals.zlib_stream);
		ResetEvent(decompressor_globals.copy_complete_event);
		ResetEvent(decompressor_globals.copy_stop_event);
		SetEvent(decompressor_globals.read_sleep_events[0]);
		SetEvent(decompressor_globals.read_sleep_events[1]);
		ResetEvent(decompressor_globals.write_sleep_events[0]);
		ResetEvent(decompressor_globals.write_sleep_events[1]);
		initialize_timing();
		begin_timing(_timing_copying);
		SetEvent(decompressor_globals.copy_start_event);
	}
	else
	{
		match_vassert(THIS_FILE, 375, FALSE, "previous copy session did not complete");
	}

	return;
}

boolean cache_copy_compressed_file_complete(
	void)
{
	return WaitForSingleObject(decompressor_globals.copy_complete_event, 0) == WAIT_OBJECT_0;
}

short cache_copy_get_status(
	real *progress)
{
	long flags = get_copy_error_flags();
	short status = _cache_copy_bad_file_failure;

	match_assert(THIS_FILE, 391, progress);

	if (!flags && decompressor_globals.read_thread && decompressor_globals.write_thread)
	{
		if (decompressor_globals.total_size != NONE)
		{
			long bytes_written;

			status = cache_copy_compressed_file_complete() || WaitForSingleObject(decompressor_globals.copy_stop_event, 0) == WAIT_OBJECT_0 ? _cache_copy_finised : _cache_copy_in_progress;
			bytes_written = decompressor_globals.total_size - InterlockedExchangeAdd((long *)&decompressor_globals.write_bytes_left, 0);

			*progress = (real)bytes_written;
			*progress /= (real)decompressor_globals.total_size;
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
			match_unreachable(THIS_FILE, 426);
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
		SetEvent(decompressor_globals.copy_stop_event);
	}

	return;
}

void cache_copy_end(
	void)
{
	end_timing(_timing_copying);
	print_timing();
	if (!cache_copy_compressed_file_complete())
	{
		SetEvent(decompressor_globals.copy_stop_event);
		error(2, "waiting for precaching to terminate");
		WaitForSingleObject(decompressor_globals.copy_complete_event, INFINITE);
		error(2, "precaching terminated");
	}

	return;
}

static voidpf cache_copy_compressed_alloc(
	voidpf opaque,
	uInt items,
	uInt size)
{
	byte *address = decompressor_globals.next_allocation;

	decompressor_globals.next_allocation += items * size;
	match_assert(THIS_FILE, 462, decompressor_globals.next_allocation-decompressor_globals.zlib_buffer<decompressor_globals.zlib_buffer_size);

	return address;
}

static void cache_copy_compressed_free(
	voidpf opaque,
	voidpf address)
{
	match_assert(THIS_FILE, 471, (byte*)address<=decompressor_globals.next_allocation);
	decompressor_globals.next_allocation = address;

	return;
}

static short wait_for_event(
	HANDLE event)
{
	HANDLE events[2];
	DWORD wait_result;
	short status;

	events[0] = decompressor_globals.copy_stop_event;
	events[1] = event;
	wait_result = WaitForMultipleObjects(2, events, FALSE, CACHE_COPY_TIMEOUT_MILLISECONDS);
	if (wait_result == WAIT_OBJECT_0)
	{
		status = _wait_stopped;
	}
	else
	{
		status = wait_result == WAIT_OBJECT_0 + 1 ? _wait_signaled : _wait_timed_out;
		match_vassert(THIS_FILE, 493, status==_wait_stopped || wait_result==WAIT_OBJECT_0+1, csprintf(error_message, "wait timed out, status= %x", wait_result));
	}

	return status;
}

static void set_copy_error(
	short error_code)
{
	long previous = InterlockedExchangeAdd((long *)&decompressor_globals.flags, FLAG(error_code));

	if (previous & FLAG(_copy_error_read))
	{
		InterlockedExchangeAdd((long *)&decompressor_globals.flags, -FLAG(error_code));
	}

	return;
}

static long get_copy_error_flags(
	void)
{
	return InterlockedExchangeAdd((long *)&decompressor_globals.flags, 0);
}

static DWORD WINAPI cache_copy_compressed_read_thread_proc(
	void)
{
	for (;;)
	{
		short buffer_index = 0;

		WaitForSingleObject(decompressor_globals.copy_start_event, INFINITE);
		give_up_time_if_necessary();
		decompressor_globals.read_file_handle = CreateFileA(decompressor_globals.source_file_name, GENERIC_READ, 0, NULL,
			OPEN_EXISTING, FILE_FLAG_NO_BUFFERING | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
		decompressor_globals.read_bytes_left = GetFileSize(decompressor_globals.read_file_handle, NULL);
		match_assert(THIS_FILE, 527, (decompressor_globals.read_bytes_left & COMPRESSED_CACHE_FILE_SIZE_MASK)==0);

		if (decompressor_globals.read_file_handle != INVALID_HANDLE_VALUE)
		{
			long header_size = CACHE_HEADER_SIZE;

			if (ReadFile(decompressor_globals.read_file_handle, &decompressor_globals.header, header_size, &header_size, NULL))
			{
				long remainder;
				byte *buffer;

				match_assert(THIS_FILE, 534, header_size==CACHE_HEADER_SIZE);
				decompressor_globals.read_bytes_left -= header_size;

				/* the partial block at the end is read first, so that the rest is read in whole blocks */
				SetLastError(0);
				remainder = decompressor_globals.read_bytes_left % FILE_BLOCK_SIZE;
				SetFilePointer(decompressor_globals.read_file_handle,
					decompressor_globals.read_bytes_left - remainder + header_size, NULL, FILE_BEGIN);
				buffer = decompressor_globals.read_buffers[0];
				match_assert(THIS_FILE, 545, GetLastError()==S_OK);
				match_vassert(THIS_FILE, 549, ReadFile(decompressor_globals.read_file_handle, buffer,
					remainder, &remainder, NULL), "well, sometimes cache files just don't work");
				SetFilePointer(decompressor_globals.read_file_handle, header_size, NULL, FILE_BEGIN);
				SetEvent(decompressor_globals.write_start_event);
			}
			else
			{
				decompressor_globals.read_bytes_left = 0;
				set_copy_error(_copy_error_read);
			}
		}
		else
		{
			/* bug: the buffer argument is missing */
			match_vassert(THIS_FILE, 569, FALSE, csprintf("couldn't open '%s'", decompressor_globals.source_file_name));
		}

		while (decompressor_globals.read_bytes_left)
		{
			boolean success = FALSE;
			short status;

			begin_timing(_timing_blocked_on_read);
			status = wait_for_event(decompressor_globals.read_sleep_events[buffer_index]);
			end_timing(_timing_blocked_on_read);

			if (status == _wait_signaled)
			{
				byte *buffer = decompressor_globals.read_buffers[buffer_index];
				long *bytes_read = &decompressor_globals.read_buffer_sizes[buffer_index];
				long file_offset;
				long read_size;

				read_size = MIN(FILE_BLOCK_SIZE, decompressor_globals.read_bytes_left);
				*bytes_read = read_size;
				csprintf(error_message, "reading %d bytes begin: %d bytes left\n", read_size, decompressor_globals.read_bytes_left);
				csmemset(buffer, 0xca, read_size);
				file_offset = SetFilePointer(decompressor_globals.read_file_handle, 0, NULL, FILE_CURRENT);
				match_vassert(THIS_FILE, 596, GetFileSize(decompressor_globals.read_file_handle, NULL) - file_offset == decompressor_globals.read_bytes_left,
					"reads out of sync");
				SetLastError(0);
				begin_timing(_timing_read_file);
				if (ReadFile(decompressor_globals.read_file_handle, buffer, read_size, bytes_read, NULL))
				{
					end_timing(_timing_read_file);
					match_assert(THIS_FILE, 608, *bytes_read==FILE_BLOCK_SIZE || decompressor_globals.read_bytes_left==*bytes_read);
					match_assert(THIS_FILE, 610, decompressor_globals.read_bytes_left>FILE_BLOCK_SIZE || decompressor_globals.read_bytes_left==*bytes_read);
					decompressor_globals.read_bytes_left -= *bytes_read;
					csprintf(error_message, "compressed bytes left: %d, compressed bytes read: %d\n",
						decompressor_globals.read_bytes_left, *bytes_read);
					if (decompressor_globals.read_bytes_left == *bytes_read)
					{
						*bytes_read -= decompressor_globals.header.compressed_file_padding;
					}
					SetEvent(decompressor_globals.write_sleep_events[buffer_index]);
					buffer_index = (short)(buffer_index + 1) % NUMBER_OF_READ_BUFFERS;
					success = TRUE;
				}
				else
				{
					match_vassert(THIS_FILE, 639, FALSE, csprintf(error_message,
						"read from compressed cache file failed, last error (%d), last file pointer (%x), last read size (%x), bytes left to read (%x), file pointer should be (%x)",
						GetLastError(), SetFilePointer(decompressor_globals.read_file_handle, 0, NULL, FILE_CURRENT), read_size,
						decompressor_globals.read_bytes_left, GetFileSize(decompressor_globals.read_file_handle, NULL) - decompressor_globals.read_bytes_left));
					set_copy_error(_copy_error_read);
				}
			}
			else if (status == _wait_timed_out)
			{
				match_vassert(THIS_FILE, 645, FALSE, "timeout of 30 seconds waiting for next read buffer");
			}
			else if (status != _wait_stopped)
			{
				match_unreachable(THIS_FILE, 655);
			}

			if (!success)
			{
				break;
			}
		}

		CloseHandle(decompressor_globals.read_file_handle);
		decompressor_globals.read_file_handle = NULL;
	}
}

static DWORD WINAPI cache_copy_compressed_write_thread_proc(
	void)
{
	z_stream *zlib_stream = &decompressor_globals.zlib_stream;
	DWORD sector_size = XGetDiskSectorSizeA("z:\\");

	for (;;)
	{
		long total_bytes_written = 0;
		short buffer_index = 0;
		struct cache_file_header empty_header;
		long bytes_written;

		WaitForSingleObject(decompressor_globals.write_start_event, INFINITE);
		decompressor_globals.write_bytes_left = 0;
		zlib_stream->avail_out = 0;
		decompressor_globals.total_size = NONE;

		/* the header is written last, so that an incomplete copy does not have one */
		bytes_written = CACHE_HEADER_SIZE;
		SetFilePointer(decompressor_globals.write_file_handle, 0, NULL, FILE_BEGIN);
		if (WriteFile(decompressor_globals.write_file_handle, &empty_header, bytes_written, &bytes_written, NULL))
		{
			match_assert(THIS_FILE, 707, bytes_written==CACHE_HEADER_SIZE);
			decompressor_globals.total_size = decompressor_globals.header.size;
			decompressor_globals.write_bytes_left = decompressor_globals.total_size - CACHE_HEADER_SIZE;
		}
		if (decompressor_globals.total_size == NONE)
		{
			match_assert(THIS_FILE, 715, FALSE);
			set_copy_error(_copy_error_write);
		}

		while (decompressor_globals.write_bytes_left)
		{
			boolean success = FALSE;
			short status;

			begin_timing(_timing_blocked_on_write);
			status = wait_for_event(decompressor_globals.write_sleep_events[buffer_index]);
			end_timing(_timing_blocked_on_write);
			give_up_time_if_necessary();

			if (status == _wait_signaled)
			{
				int inflate_status;

				zlib_stream->next_in = decompressor_globals.read_buffers[buffer_index];
				zlib_stream->avail_in = decompressor_globals.read_buffer_sizes[buffer_index];
				if (!zlib_stream->avail_out)
				{
					zlib_stream->next_out = decompressor_globals.write_buffer;
					zlib_stream->avail_out = FILE_BLOCK_SIZE;
				}

				do
				{
					begin_timing(_timing_zlib);
					inflate_status = inflate(zlib_stream, Z_NO_FLUSH);
					end_timing(_timing_zlib);
					give_up_time_if_necessary();

					if (inflate_status == Z_OK || inflate_status == Z_STREAM_END)
					{
						if (!zlib_stream->avail_out || inflate_status == Z_STREAM_END)
						{
							bytes_written = (FILE_BLOCK_SIZE - zlib_stream->avail_out + sector_size - 1) & ~(sector_size - 1);
							begin_timing(_timing_write_file);
							if (WriteFile(decompressor_globals.write_file_handle, decompressor_globals.write_buffer,
								bytes_written, &bytes_written, NULL))
							{
								end_timing(_timing_write_file);
								InterlockedExchangeAdd((long *)&decompressor_globals.write_bytes_left, -bytes_written);
								match_assert(THIS_FILE, 777, (inflate_status==Z_STREAM_END && decompressor_globals.write_bytes_left==0) || FILE_BLOCK_SIZE==bytes_written);
								total_bytes_written += bytes_written;
								match_assert(THIS_FILE, 782, total_bytes_written==zlib_stream->total_out);
								zlib_stream->avail_out = FILE_BLOCK_SIZE;
								zlib_stream->next_out = decompressor_globals.write_buffer;
								success = TRUE;
								give_up_time_if_necessary();
							}
							else
							{
								match_vassert(THIS_FILE, 793, FALSE, "couldn't write decompressed data to the scratch map file");
								set_copy_error(_copy_error_write);
								success = FALSE;
								break;
							}
						}
					}
					else
					{
						match_vassert(THIS_FILE, 802, FALSE, "decompression fucked up");
						set_copy_error(_copy_error_bad_file);
						success = FALSE;
						break;
					}
				}
				while (!copy_should_stop() && inflate_status == Z_OK && zlib_stream->avail_in);

				if (!copy_should_stop())
				{
					SetEvent(decompressor_globals.read_sleep_events[buffer_index]);
					buffer_index = (short)(buffer_index + 1) % NUMBER_OF_READ_BUFFERS;
				}
			}
			else if (status != _wait_timed_out)
			{
				if (status != _wait_stopped)
				{
					match_unreachable(THIS_FILE, 833);
				}
			}
			else
			{
				match_vassert(THIS_FILE, 824, FALSE, "timeout of 30 seconds waiting for next read buffer");
			}

			if (!success)
			{
				break;
			}
		}

		if (!decompressor_globals.write_bytes_left)
		{
			bytes_written = CACHE_HEADER_SIZE;
			SetFilePointer(decompressor_globals.write_file_handle, 0, NULL, FILE_BEGIN);
			if (!WriteFile(decompressor_globals.write_file_handle, &decompressor_globals.header, bytes_written, &bytes_written, NULL) ||
				bytes_written != CACHE_HEADER_SIZE)
			{
				set_copy_error(_copy_error_write);
			}
		}
		inflateEnd(zlib_stream);
		decompressor_globals.write_file_handle = NULL;
		SetEvent(decompressor_globals.copy_complete_event);
	}
}

void cache_copy_initialize(
	void)
{
	decompressor_globals.copy_complete_event = CreateEventA(NULL, TRUE, TRUE, NULL);
	decompressor_globals.copy_stop_event = CreateEventA(NULL, TRUE, FALSE, NULL);
	decompressor_globals.copy_start_event = CreateEventA(NULL, FALSE, FALSE, NULL);
	decompressor_globals.write_start_event = CreateEventA(NULL, FALSE, FALSE, NULL);
	decompressor_globals.read_sleep_events[0] = CreateEventA(NULL, FALSE, FALSE, NULL);
	decompressor_globals.read_sleep_events[1] = CreateEventA(NULL, FALSE, FALSE, NULL);
	decompressor_globals.write_sleep_events[0] = CreateEventA(NULL, FALSE, FALSE, NULL);
	decompressor_globals.write_sleep_events[1] = CreateEventA(NULL, FALSE, FALSE, NULL);
	decompressor_globals.read_buffers[0] = NULL;
	decompressor_globals.read_buffers[1] = NULL;
	decompressor_globals.write_buffer = NULL;
	decompressor_globals.read_thread = CreateThread(NULL, CACHE_COPY_THREAD_STACK_SIZE,
		(LPTHREAD_START_ROUTINE)cache_copy_compressed_read_thread_proc, NULL, 0, NULL);
	decompressor_globals.write_thread = CreateThread(NULL, CACHE_COPY_THREAD_STACK_SIZE,
		(LPTHREAD_START_ROUTINE)cache_copy_compressed_write_thread_proc, NULL, 0, NULL);
	decompressor_globals.zlib_buffer = NULL;
	decompressor_globals.next_allocation = NULL;
	decompressor_globals.source_file_name[0] = 0;
	decompressor_globals.unknown1AC[0] = 0;
	decompressor_globals.zlib_stream.zalloc = cache_copy_compressed_alloc;
	decompressor_globals.zlib_stream.zfree = cache_copy_compressed_free;

	return;
}
