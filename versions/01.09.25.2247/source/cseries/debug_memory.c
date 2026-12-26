/*
DEBUG_MEMORY.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "math/random_math.h"
#include "memory/crc.h"

#include <stdio.h>
#include <stdlib.h>
#include <xtl.h>

#define THIS_FILE "c:\\halo\\SOURCE\\cseries\\debug_memory.c"

/* ---------- constants */

#define DEBUG_MEMORY_SIGNATURE 0x53414654
#define HEADER_SIGNATURE 0x2D2D2D3E
#define TRAILER_SIGNATURE 0x3C2D2D2D
#define DISPOSED_SIGNATURE 0x3C424144
#define MAXIMUM_POINTER_SIZE 0x10000000
#define MAXIMUM_FILES_WITH_POINTERS 512
#define MAXIMUM_MEMORY_DIFFERENCE 0x4000

/* ---------- types */

struct debug_header
{
	unsigned long signature;
	struct debug_header *next;
	struct debug_header *previous;
	unsigned long size;
	char const *file;
	long line;
	long identifier;
	unsigned long checksum;
};

struct debug_memory_globals_type
{
	unsigned long signature;
	long current_heap_size;
	long largest_heap_size;
	struct debug_header *first_header;
	struct debug_header *lowest_header;
	struct debug_header *highest_header;
	long next_identifier;
	unsigned long trailing_signature;
};

struct debug_file_statistics
{
	char const *file;
	long pointer_count;
	unsigned long minimum_size;
	unsigned long maximum_size;
	long total_size;
};

/* ---------- globals */

static struct debug_memory_globals_type debug_memory_globals = { 0 };

/* ---------- prototypes */

static void check_debug_memory_globals(char const *file, long line);
static void check_header(struct debug_header *header, char const *file, long line);
static void check_pointer(void *pointer, char const *file, long line);
static unsigned long checksum_header(struct debug_header *header);
static void debug_randomize_memory(void *pointer, unsigned long size);
static void queue_header(struct debug_header *header);
static void dequeue_header(struct debug_header *header, char const *file, long line);
static int __cdecl compare_files_by_total_size(void const *a, void const *b);

/* ---------- code */

void debug_memory_manager_initialize(void)
{
	debug_memory_globals.signature = DEBUG_MEMORY_SIGNATURE;
	debug_memory_globals.current_heap_size = 0;
	debug_memory_globals.largest_heap_size = 0;
	debug_memory_globals.first_header = NULL;
	debug_memory_globals.lowest_header = NULL;
	debug_memory_globals.highest_header = NULL;
	debug_memory_globals.trailing_signature = DEBUG_MEMORY_SIGNATURE;

	return;
}

void check_memory_status(
	struct memory_status *status,
	char const *string)
{
	MEMORYSTATUS memory;
	unsigned long difference;

	GlobalMemoryStatus(&memory);
	status->minimum_free = MIN(memory.dwAvailPhys, status->minimum_free);
	status->maximum_free = MAX(memory.dwAvailPhys, status->maximum_free);

	difference = status->maximum_free - status->minimum_free;
	if (difference > MAXIMUM_MEMORY_DIFFERENCE)
	{
		error(_error_silent, "memory check failed at %s, difference between min and max memory free is %d", string, difference);
	}

	return;
}

static void check_debug_memory_globals(
	char const *file,
	long line)
{
	match_vassert(THIS_FILE, 145, debug_memory_globals.signature == DEBUG_MEMORY_SIGNATURE && debug_memory_globals.trailing_signature == DEBUG_MEMORY_SIGNATURE, csprintf("Debug memory manager is uninitialized or corrupted. (%s:%d)", file, line));

	return;
}

static void check_header(
	struct debug_header *header,
	char const *file,
	long line)
{
	char const *reason = NULL;

	match_vassert(THIS_FILE, 160, debug_memory_globals.first_header, csprintf(temporary, "Attempted an operation with pointer at 0x%x when no pointers have been allocated. (%s:%d)", header + 1, file, line));
	match_vassert(THIS_FILE, 165, header >= debug_memory_globals.lowest_header && header <= debug_memory_globals.highest_header, csprintf(temporary, "Attempted an operation with pointer at 0x%x, outside of the valid pointer range. (%s:%d)", header + 1, file, line));

	if (header->signature == DISPOSED_SIGNATURE)
	{
		reason = "Pointer has been disposed.";
	}
	else if (header->signature != HEADER_SIGNATURE)
	{
		reason = "Signature is incorrect.";
	}
	else if (checksum_header(header) != header->checksum)
	{
		reason = "Checksum is incorrect.";
	}

	match_vassert(THIS_FILE, 183, !reason, csprintf(temporary, "Invalid pointer: header: 0x%x signature: 0x%x line: %d file: 0x%x size: 0x%x reason: %s (%s:%d)", header, header->signature, header->line, header->file, header->size, reason, file, line));

	return;
}

static void check_pointer(
	void *pointer,
	char const *file,
	long line)
{
	struct debug_header *header = (struct debug_header *)pointer - 1;

	match_vassert(THIS_FILE, 199, *(unsigned long *)((byte *)pointer + header->size) == TRAILER_SIGNATURE, csprintf(temporary, "Pointer allocated at %s, %d has overrun the end of its buffer. (Size: %d) (%s:%d)", header->file, header->line, header->size, file, line));

	return;
}

void *debug_malloc(
	unsigned long size,
	boolean clear,
	char const *file,
	long line)
{
	unsigned long allocation_size = size + sizeof(struct debug_header) + sizeof(unsigned long);
	void *pointer = NULL;
	struct debug_header *header;

	match_assert(THIS_FILE, 214, size>=0 && size<MAXIMUM_POINTER_SIZE);
	check_debug_memory_globals(file, line);

	header = (struct debug_header *)system_malloc(allocation_size);
	if (header)
	{
		header->file = file;
		header->signature = HEADER_SIGNATURE;
		header->line = line;
		header->identifier = debug_memory_globals.next_identifier++;
		header->size = size;
		*(unsigned long *)((byte *)(header + 1) + size) = TRAILER_SIGNATURE;
		queue_header(header);
		pointer = header + 1;
		if (clear)
		{
			csmemset(pointer, 0, size);
		}
		else
		{
			csmemset(pointer, 0xCA, size);
		}
	}

	if (pointer)
	{
		debug_memory_globals.current_heap_size += size;
		if (debug_memory_globals.largest_heap_size < debug_memory_globals.current_heap_size)
		{
			debug_memory_globals.largest_heap_size = debug_memory_globals.current_heap_size;
		}
	}

	return pointer;
}

static void debug_randomize_memory(
	void *pointer,
	unsigned long size)
{
	byte *address;

	match_assert(THIS_FILE, 269, pointer);

	for (address = (byte *)pointer; address < (byte *)pointer + size - 1; address += 2)
	{
		*(word *)address = local_random();
	}

	if (size & 1)
	{
		((byte *)pointer)[size - 1] = (byte)local_random();
	}
}

void debug_free(
	void *pointer,
	char const *file,
	long line)
{
	struct debug_header *header = (struct debug_header *)pointer - 1;

	check_debug_memory_globals(file, line);
	check_header(header, file, line);
	check_pointer(header + 1, file, line);

	debug_memory_globals.current_heap_size -= header->size;
	dequeue_header(header, file, line);
	header->signature = DISPOSED_SIGNATURE;
	system_free(header);

	return;
}

void *debug_realloc(
	void *pointer,
	unsigned long size,
	char const *file,
	long line)
{
	void *result = NULL;
	struct debug_header *header = NULL;
	unsigned long allocation_size = size + sizeof(struct debug_header) + sizeof(unsigned long);
	unsigned long old_size = 0;
	struct debug_header *new_header;

	match_assert(THIS_FILE, 337, pointer || size);
	match_assert(THIS_FILE, 338, size>=0 && size<MAXIMUM_POINTER_SIZE);
	check_debug_memory_globals(file, line);

	if (pointer)
	{
		struct debug_header *old_header = (struct debug_header *)pointer - 1;

		check_header(old_header, file, line);
		check_pointer(pointer, file, line);
		dequeue_header(old_header, file, line);
		old_header->signature = DISPOSED_SIGNATURE;
		header = old_header;
		file = old_header->file;
		line = old_header->line;
		old_size = old_header->size;
	}

	new_header = (struct debug_header *)system_realloc(header, !size && pointer ? 0 : allocation_size);
	if (new_header)
	{
		new_header->signature = HEADER_SIGNATURE;
		new_header->line = line;
		new_header->file = file;
		new_header->identifier = debug_memory_globals.next_identifier++;
		new_header->size = size;
		*(unsigned long *)((byte *)(new_header + 1) + size) = TRAILER_SIGNATURE;
		queue_header(new_header);
		result = new_header + 1;
		if (size > old_size)
		{
			debug_randomize_memory((byte *)result + old_size, size - old_size);
		}
	}

	if (result || !size)
	{
		debug_memory_globals.current_heap_size += size - old_size;
		if (debug_memory_globals.largest_heap_size < debug_memory_globals.current_heap_size)
		{
			debug_memory_globals.largest_heap_size = debug_memory_globals.current_heap_size;
		}
	}

	return result;
}

static void queue_header(
	struct debug_header *header)
{
	if (!debug_memory_globals.first_header || header < debug_memory_globals.lowest_header)
	{
		debug_memory_globals.lowest_header = header;
	}
	if (!debug_memory_globals.first_header || header > debug_memory_globals.highest_header)
	{
		debug_memory_globals.highest_header = header;
	}

	header->next = debug_memory_globals.first_header;
	if (debug_memory_globals.first_header)
	{
		debug_memory_globals.first_header->previous = header;
		header->next->checksum = checksum_header(header->next);
	}
	header->previous = NULL;
	debug_memory_globals.first_header = header;
	header->checksum = checksum_header(header);

	return;
}

static void dequeue_header(
	struct debug_header *header,
	char const *file,
	long line)
{
	if (header == debug_memory_globals.first_header)
	{
		debug_memory_globals.first_header = header->next;
		if (debug_memory_globals.first_header)
		{
			debug_memory_globals.first_header->previous = NULL;
			debug_memory_globals.first_header->checksum = checksum_header(debug_memory_globals.first_header);
		}
	}
	else
	{
		struct debug_header *previous = header->previous;

		match_assert(THIS_FILE, 446, previous);

		previous->next = header->next;
		previous->checksum = checksum_header(previous);
		if (previous->next)
		{
			previous->next->previous = previous;
			previous->next->checksum = checksum_header(previous->next);
		}
	}

	return;
}

void debug_check_memory(
	char const *file,
	long line)
{
	struct debug_header *header;

	check_debug_memory_globals(file, line);

	for (header = debug_memory_globals.first_header; header; header = header->next)
	{
		check_header(header, file, line);
		check_pointer(header + 1, file, line);
	}

	return;
}

void debug_dump_memory_for_file(
	char const *file_substring)
{
	struct debug_header *header = debug_memory_globals.first_header;
	FILE *stream = NULL;
	long total_size = 0;

	debug_check_memory(THIS_FILE, 513);

	for (; header; header = header->next)
	{
		if (!file_substring || strstr(header->file, file_substring))
		{
			if (!stream)
			{
				stream = fopen("d:\\heap_dump.txt", "a+b");
				if (stream)
				{
					fprintf(stream, "% 40s  % 6s % 10s % 10s\r\n", "file", "line", "id", "size");
				}
			}

			if (stream)
			{
				fprintf(stream, "% 40s  % 6d % 10d % 10d bytes\r\n", header->file, header->line, header->identifier, header->size);
			}
			total_size += header->size;
		}
	}

	if (stream)
	{
		fprintf(stream, "\r\nTotal Allocated: %d bytes\r\n\r\n", total_size);
		fclose(stream);
	}

	return;
}

void debug_dump_memory_by_file(void)
{
	short file_count = 0;
	struct debug_header *header = debug_memory_globals.first_header;
	short i;
	long total_pointer_count = 0;
	struct debug_file_statistics files[MAXIMUM_FILES_WITH_POINTERS];
	long total_pointer_size = 0;

	debug_check_memory(THIS_FILE, 553);

	for (; header; header = header->next)
	{
		total_pointer_count++;
		total_pointer_size += header->size;

		for (i = 0; i < file_count; i++)
		{
			if (header->file == files[i].file)
			{
				files[i].pointer_count++;
				files[i].total_size += header->size;
				if (header->size < files[i].minimum_size)
				{
					files[i].minimum_size = header->size;
				}
				if (header->size > files[i].maximum_size)
				{
					files[i].maximum_size = header->size;
				}
				break;
			}
		}

		if (i == file_count)
		{
			match_assert(THIS_FILE, 585, file_count<MAXIMUM_FILES_WITH_POINTERS);

			files[file_count].file = header->file;
			files[file_count].pointer_count = 1;
			files[file_count].total_size = files[file_count].minimum_size = files[file_count].maximum_size = header->size;
			file_count++;
		}
	}

	if (file_count)
	{
		FILE *stream = fopen("d:\\heap_dump.txt", "a+b");

		if (stream)
		{
			qsort(files, file_count, sizeof(files[0]), compare_files_by_total_size);
			for (i = 0; i < file_count; i++)
			{
				fprintf(stream, "File: %32s %8d bytes in %4d pointers. (Min: %8d Max: %8d Avg: %5.3f)\r\n",
					files[i].file, files[i].total_size, files[i].pointer_count, files[i].minimum_size, files[i].maximum_size,
					(real)files[i].total_size / files[i].pointer_count);
			}

			match_assert(THIS_FILE, 612, total_pointer_size==debug_memory_globals.current_heap_size);

			fprintf(stream, "\r\nTotal: %40d bytes in %4d pointers\r\n\r\nLargest Heap Size: %28d bytes\r\n\r\n",
				total_pointer_size, total_pointer_count, debug_memory_globals.largest_heap_size);
			fclose(stream);
		}
	}

	return;
}

void debug_dump_memory(void)
{
	debug_dump_memory_for_file(NULL);

	return;
}

static unsigned long checksum_header(
	struct debug_header *header)
{
	unsigned long checksum;

	crc_new(&checksum);
	crc_checksum_buffer(&checksum, header, offsetof(struct debug_header, checksum));

	return checksum;
}

static int __cdecl compare_files_by_total_size(
	void const *a,
	void const *b)
{
	return ((struct debug_file_statistics const *)b)->total_size - ((struct debug_file_statistics const *)a)->total_size;
}
