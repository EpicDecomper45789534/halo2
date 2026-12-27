#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/debug_memory.h"
#include "cseries/cseries_system_memory.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_errors.h"
#include "cseries/allocation.h"
#include "memory/crc.h"
#include "memory/constant_pool.h"
#include "memory/hashtable.h"
#include "tag_files/files.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cseries\\debug_memory.cpp"
#define HEAP_DUMP_FILENAME "heap_dump.txt"
#define strcmp strcmp_debug
#define strlen strlen_debug
#define offset_pointer(pointer, offset) ((byte *)(pointer) + (offset))
#define match_warn(file, line, expression) match_display_assert(file, line, expression, #expression, false)

struct CRITICAL_SECTION
{
	void *DebugInfo;
	long LockCount;
	long RecursionCount;
	void *OwningThread;
	void *LockSemaphore;
	size_t SpinCount;
};

struct FILE;

extern "C"
{
	int atexit(void (*function)());
	char const *strstr(char const *, char const *);
	__declspec(dllimport) int fopen_s(FILE **, char const *, char const *);
	__declspec(dllimport) int fclose(FILE *);
	__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *);
	__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *);
}

bool is_string_literal(char const *string);
unsigned long string_hash_table_hash_function(void const *key);

// The two directory buffers and the method names are inferred from the path helpers.
class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

enum
{
	DEBUG_MEMORY_GLOBALS_SIGNATURE = 'SAFT',
	POINTER_HEADER_SIGNATURE = '--->',
	POINTER_TRAILER_SIGNATURE = '<---',
	POINTER_FREED_SIGNATURE = '<BAD',
	k_maximum_nonheap_resources = 0x3000,
	k_nonheap_table_bucket_count = 2 * k_maximum_nonheap_resources,
	k_maximum_constant_string_count = 0x4000,
	k_maximum_constant_string_size = 0x20000,
	k_freed_memory_fill = 0xDD
};

struct s_pointer_header
{
	unsigned long signature;
	long identifier;
	s_pointer_header *next;
	s_pointer_header *previous;
	size_t size;
	size_t offset;
	char const *source_file;
	long source_line;
	char const *type;
	char const *subtype;
	char const *name;
	void const *nonheap_resource;
	unsigned long free_on_exit : 1;
	unsigned long checksum;
};
static_assert(sizeof(s_pointer_header) == 0x60, "allocation header size");

struct s_pointer_trailer
{
	unsigned long signature;
};

struct s_debug_memory_globals
{
	unsigned long header_signature;
	long current_heap_size;
	long current_nonheap_size;
	long largest_heap_size;
	long largest_nonheap_size;
	s_pointer_header *header_queue;
	s_pointer_header *released_headers;
	s_pointer_header *valid_header_range_bottom;
	s_pointer_header *valid_header_range_top;
	long identifier;
	bool heap_dumped;
	bool initialized_for_exit;
	bool unknown3E;
	bool disposed;
	long debug_allocation_identifier;
	long debug_free_identifier;
	unsigned long trailer_signature;
};

struct s_debug_source_file_data
{
	char const *name;
	long total_count;
	long total_size;
	long heap_count;
	long heap_size;
	long nonheap_count;
	long nonheap_size;
	unsigned long minimum_size;
	unsigned long maximum_size;
};

s_debug_memory_globals debug_memory_globals =
{
	DEBUG_MEMORY_GLOBALS_SIGNATURE,
	0, 0, 0, 0,
	NULL, NULL, NULL, NULL,
	0,
	false, false, false, false,
	NONE, NONE,
	DEBUG_MEMORY_GLOBALS_SIGNATURE
};

static s_constant_pool *g_debug_memory_constant_strings;
static CRITICAL_SECTION g_debug_memory_critical_section;
static c_hash_table<s_pointer_header *, void> g_nonheap_table;

class c_debug_memory_allocation : public c_allocation_base
{
public:
	virtual void *allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name);
	virtual void deallocate(void *pointer, char const *file, long line);
};

c_debug_memory_allocation g_debug_memory_allocation;

void *c_debug_memory_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	void *pointer = system_malloc(size, file, line);
	if (pointer)
	{
		debug_track_nonheap_alloc(pointer, size, _debug_memory_type_free_on_exit, file, line, type, subtype, name);
	}
	return pointer;
}

void c_debug_memory_allocation::deallocate(void *pointer, char const *file, long line)
{
	system_free(pointer);
}

void debug_memory_initialize_critical_section(void)
{
	static bool initialized = false;

	if (!initialized)
	{
		InitializeCriticalSection(&g_debug_memory_critical_section);
		initialized = true;
	}
}

unsigned long nonheap_hash_function(void const *key)
{
	return (unsigned long)(size_t)key;
}

bool nonheap_compare_function(void const *key1, void const *key2)
{
	bool equal = key1 == key2;

	return equal;
}

void debug_memory_manager_initialize(void)
{
	g_nonheap_table.create("nonheap table", k_nonheap_table_bucket_count, k_maximum_nonheap_resources, nonheap_hash_function, nonheap_compare_function, THIS_FILE, 302, &g_debug_memory_allocation);
	g_debug_memory_constant_strings = constant_pool_new("debug memory strings", k_maximum_constant_string_count, k_maximum_constant_string_size, constant_pool_string_size_function, string_hash_table_hash_function, NULL, string_hash_table_compare_function, NULL, &g_debug_memory_allocation);
	match_vassert(THIS_FILE, 315, g_debug_memory_constant_strings, "failed to create debug memory constant string pool");
}

static void check_debug_memory_globals(char const *source_file, long source_line)
{
	match_vassert(THIS_FILE, 359, debug_memory_globals.header_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE && debug_memory_globals.trailer_signature == DEBUG_MEMORY_GLOBALS_SIGNATURE,
		csnzprintf(temporary, sizeof(temporary), "Debug memory manager is uninitialized or corrupted. (%s:%d)", source_file, source_line));
}

void debug_memory_manager_dispose(void)
{
	check_debug_memory_globals(THIS_FILE, 323);
	for (s_pointer_header *header = debug_memory_globals.released_headers; header;)
	{
		s_pointer_header *next = header->next;
		system_free(header);
		header = next;
	}
	if (g_debug_memory_constant_strings)
	{
		constant_pool_dispose(g_debug_memory_constant_strings);
		g_debug_memory_constant_strings = NULL;
	}
	if (g_nonheap_table.created())
	{
		g_nonheap_table.dispose(THIS_FILE, 344);
	}
	debug_memory_globals.disposed = true;
}

static unsigned long checksum_header(s_pointer_header *header)
{
	unsigned long checksum;

	crc_new(&checksum);
	crc_checksum_buffer(&checksum, header, sizeof(s_pointer_header) - sizeof(header->checksum));

	return checksum;
}

static void check_header(s_pointer_header *header, char const *source_file, long source_line)
{
	char const *failure = NULL;

	match_vassert(THIS_FILE, 375, debug_memory_globals.header_queue,
		csnzprintf(temporary, sizeof(temporary), "Attempted an operation with pointer at 0x%p when no pointers have been allocated. (%s:%d)", header + 1, source_file, source_line));
	match_vassert(THIS_FILE, 380, header >= debug_memory_globals.valid_header_range_bottom && header <= debug_memory_globals.valid_header_range_top,
		csnzprintf(temporary, sizeof(temporary), "Attempted an operation with pointer at 0x%p, outside of the valid pointer range. (%s:%d)", header + 1, source_file, source_line));

	if (header->signature == POINTER_FREED_SIGNATURE)
	{
		failure = "Pointer has been disposed.";
	}
	else if (header->signature != POINTER_HEADER_SIGNATURE)
	{
		failure = "Signature is incorrect.";
	}
	else if (checksum_header(header) != header->checksum)
	{
		failure = "Checksum is incorrect.";
	}

	match_vassert(THIS_FILE, 398, !failure,
		csnzprintf(temporary, sizeof(temporary), "Invalid pointer: %s header: 0x%p signature: 0x%x size: 0x%x (accessed by %s:%d)", failure, header, header->signature, (unsigned long)header->size, source_file, source_line));
}

static void _assert_return(void *pointer, char const *source_file, long source_line)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;
	s_pointer_trailer *trailer = (s_pointer_trailer *)offset_pointer(pointer, header->nonheap_resource ? 0 : header->size);
	match_vassert(THIS_FILE, 417, trailer->signature == POINTER_TRAILER_SIGNATURE,
		csnzprintf(temporary, sizeof(temporary), "Pointer allocated at %s, %d has overrun the end of its buffer. (Size: %d) (%s:%d)", header->source_file, header->source_line, header->size, source_file, source_line));
}

char const *build_constant_string(char const *string)
{
	char const *result = NULL;

	if (is_string_literal(string))
	{
		result = string;
	}
	else if (g_debug_memory_constant_strings && string)
	{
		static bool warned = false;

		result = (char const *)constant_pool_add(g_debug_memory_constant_strings, string);

		if (result)
		{
			match_assert(THIS_FILE, 480, strcmp(string, result)==0);
		}
		else if (!warned)
		{
			match_vwarn(THIS_FILE, 488, false, "debug constant string pool is out of memory! (increase k_maximum_constant_string_size)");
			warned = true;
		}
	}

	if (string && !result)
	{
		result = "<???>";
	}
	return result;
}

static char const *strip_source_directory(char const *source_file)
{
	if (source_file)
	{
		char const *separator = strstr(source_file, "source\\");

		if (separator)
		{
			source_file = separator + strlen("source\\");
		}
	}

	return source_file;
}

bool debug_pointer_valid(void *pointer)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;
	bool valid = false;

	if (debug_memory_globals.header_queue &&
		header >= debug_memory_globals.valid_header_range_bottom &&
		header <= debug_memory_globals.valid_header_range_top &&
		header->signature == POINTER_HEADER_SIGNATURE)
	{
		valid = true;
	}

	return valid;
}

static void *get_system_pointer_from_header_const(s_pointer_header const *header)
{
	return (byte *)header - header->offset;
}

size_t debug_get_used_memory_size(void *pointer, char const *source_file, long source_line)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;

	source_file = strip_source_directory(source_file);
	check_debug_memory_globals(source_file, source_line);
	check_header(header, source_file, source_line);
	_assert_return(pointer, source_file, source_line);
	match_assert(THIS_FILE, 838, system_get_used_memory_size(get_system_pointer_from_header_const(header))>=header->offset+sizeof(s_pointer_header)+header->size+sizeof(s_pointer_trailer));

	return header->size;
}

long debug_memory_get_minidump_block_count(void)
{
	s_pointer_header *header = debug_memory_globals.header_queue;
	long memory_block_count = 0;

	while (header)
	{
		if (!header->nonheap_resource)
		{
			memory_block_count++;
		}

		header = header->next;
	}

	return memory_block_count;
}

void debug_memory_write_to_minidump_stream(c_minidump_stream *minidump_stream)
{
	match_assert(THIS_FILE, 1210, minidump_stream);
}

void debug_begin_tracking_nonheap_allocation(s_system_memory_information *initial_memory)
{
	system_memory_information_get(initial_memory);
}

void debug_memory_initialize_for_exit(void)
{
	if (!debug_memory_globals.initialized_for_exit)
	{
		debug_memory_globals.initialized_for_exit = true;
		atexit(debug_memory_manager_dispose);
		atexit(debug_dump_memory);
	}
}

static void queue_header(s_pointer_header *header)
{
	debug_memory_initialize_for_exit();

	if (header->identifier == debug_memory_globals.debug_allocation_identifier)
	{
		match_vwarn(THIS_FILE, 1357, false, "hit debug allocation");
	}

	if (!debug_memory_globals.header_queue || header < debug_memory_globals.valid_header_range_bottom)
	{
		debug_memory_globals.valid_header_range_bottom = header;
	}

	if (!debug_memory_globals.header_queue || header > debug_memory_globals.valid_header_range_top)
	{
		debug_memory_globals.valid_header_range_top = header;
	}

	header->next = debug_memory_globals.header_queue;

	if (header->next)
	{
		header->next->previous = header;
		header->next->checksum = checksum_header(header->next);
	}

	header->previous = NULL;
	debug_memory_globals.header_queue = header;
	header->checksum = checksum_header(header);
}

void build_header_and_trailer(void *pointer, size_t size, long offset, char const *source_file, long source_line, char const *type, char const *subtype, char const *name, void const *nonheap_resource, bool free_on_exit)
{
	s_pointer_header *header = (s_pointer_header *)pointer - 1;

	csmemset(header, 0, sizeof(*header));
	header->signature = POINTER_HEADER_SIGNATURE;
	header->size = size;
	header->offset = offset;
	header->identifier = debug_memory_globals.identifier++;
	header->source_file = source_file;
	header->source_line = source_line;
	header->type = type;
	header->subtype = subtype;
	header->name = name;
	header->nonheap_resource = nonheap_resource;
	header->free_on_exit = free_on_exit;

	s_pointer_trailer *trailer = (s_pointer_trailer *)offset_pointer(header + 1, header->nonheap_resource ? 0 : header->size);

	trailer->signature = POINTER_TRAILER_SIGNATURE;
	queue_header(header);
}


static void dequeue_header(s_pointer_header *header, char const *source_file, long source_line)
{
	if (header->identifier == debug_memory_globals.debug_free_identifier && is_debugger_present())
	{
		match_vwarn(THIS_FILE, 1397, false, "hit debug free");
	}

	match_vassert(THIS_FILE, 1406, !debug_memory_globals.disposed, "memory is being freed after the manager was disposed");

	if (header->nonheap_resource && !header->free_on_exit)
	{
		bool success = g_nonheap_table.remove(header->nonheap_resource);

		match_assert(THIS_FILE, 1442, success);
	}

	if (header == debug_memory_globals.header_queue)
	{
		debug_memory_globals.header_queue = header->next;

		if (debug_memory_globals.header_queue)
		{
			debug_memory_globals.header_queue->previous = NULL;
			debug_memory_globals.header_queue->checksum = checksum_header(debug_memory_globals.header_queue);
		}
	}
	else
	{
		s_pointer_header *previous = header->previous;

		match_assert(THIS_FILE, 1460, previous);
		previous->next = header->next;
		previous->checksum = checksum_header(previous);

		if (previous->next)
		{
			previous->next->previous = previous;
			previous->next->checksum = checksum_header(previous->next);
		}
	}

	header->signature = POINTER_FREED_SIGNATURE;
	header->checksum = checksum_header(header);
}

void debug_free(void *pointer, char const *source_file, long source_line)
{
	if (pointer)
	{
		debug_memory_initialize_critical_section();
		EnterCriticalSection(&g_debug_memory_critical_section);

		s_pointer_header *header = (s_pointer_header *)pointer - 1;

		source_file = strip_source_directory(source_file);
		check_debug_memory_globals(source_file, source_line);
		check_header(header, source_file, source_line);
		_assert_return(pointer, source_file, source_line);
		debug_memory_globals.current_heap_size -= header->size;
		dequeue_header(header, source_file, source_line);
		csmemset(pointer, k_freed_memory_fill, header->size);
		system_free(offset_pointer(header, -header->offset));
		LeaveCriticalSection(&g_debug_memory_critical_section);
	}
}

void debug_check_memory(char const *source_file, long source_line)
{
	check_debug_memory_globals(source_file, source_line);

	for (s_pointer_header *header = debug_memory_globals.header_queue; header; header = header->next)
	{
		check_header(header, source_file, source_line);
		_assert_return(header + 1, source_file, source_line);
	}
}

void debug_dump_memory_erase_file(void)
{
	FILE *dump_file;
	c_report_directory directory;

	if (fopen_s(&dump_file, directory.get_path(HEAP_DUMP_FILENAME), "w") == 0)
	{
		fclose(dump_file);
	}
}

void debug_dump_memory(void)
{
	debug_dump_memory_erase_file();
	debug_dump_memory_by_file();
	debug_dump_memory_for_file(NULL);
}

int compare_files_by_total_size(void const *elem0, void const *elem1)
{
	s_debug_source_file_data const *row0 = (s_debug_source_file_data const *)elem0;
	s_debug_source_file_data const *row1 = (s_debug_source_file_data const *)elem1;

	return row1->total_size - row0->total_size;
}

void debug_memory_get_tracked_sizes(long *current_heap_size, long *current_nonheap_size)
{
	if (current_heap_size)
	{
		*current_heap_size = debug_memory_globals.current_heap_size;
	}

	if (current_nonheap_size)
	{
		*current_nonheap_size = debug_memory_globals.current_nonheap_size;
	}
}

long upload_heap_dump_start(long maximum_file_count, s_file_reference *out_file_list)
{
	long file_count = 0;

	match_assert(THIS_FILE, 2104, out_file_list);
	match_assert(THIS_FILE, 2105, maximum_file_count > 0);

	if (debug_memory_globals.heap_dumped)
	{
		c_report_directory directory;
		file_reference_create_from_path(&out_file_list[file_count], directory.get_path(HEAP_DUMP_FILENAME), false);
		file_count++;
	}

	return file_count;
}


void debug_dump_out_of_memory(char const *source_file, long source_line)
{
	c_report_directory directory;
	error(_error_log, "dumping heap usage (currently %d bytes) to %s...", debug_memory_globals.current_heap_size + debug_memory_globals.current_nonheap_size, directory.get_path(HEAP_DUMP_FILENAME));
	debug_dump_memory_erase_file();
	debug_dump_memory_by_file();
	debug_dump_memory_for_file(NULL);
}


// The getter names and the second queue name are inferred from the disposal loop.
s_pointer_header *get_released_headers()
{
	return debug_memory_globals.released_headers;
}

s_pointer_header *get_allocated_headers()
{
	return debug_memory_globals.header_queue;
}

char const *get_debug_memory_string(char const *string)
{
	char const *result = NULL;
	if (g_debug_memory_constant_strings)
	{
		return string;
	}
	if (is_string_literal(string))
	{
		result = string;
	}
	return result;
}

template bool c_hash_table<s_pointer_header *, void>::created();
template bool c_hash_table<s_pointer_header *, void>::remove(void const *key);
template void const *c_hash_table<s_pointer_header *, void>::find(void const *key, s_pointer_header **data);

void check_nonheap_header(s_pointer_header *header)
{
	if (header->nonheap_resource)
	{
		if (g_nonheap_table.created() && header->nonheap_resource != (void *)NONE)
		{
			s_pointer_header *found_header = NULL;
			void const *found_nonheap_resource = g_nonheap_table.find(header->nonheap_resource, &found_header);
			if (found_nonheap_resource)
			{
				match_assert(THIS_FILE, 440, found_header==header);
				match_assert(THIS_FILE, 441, found_nonheap_resource==header->nonheap_resource);
			}
			else
			{
				match_vassert(THIS_FILE, 449, header->free_on_exit, "nonheap resources not in the hash table must be implicitly-free-on-exit");
			}
		}
		else
		{
			match_vassert(THIS_FILE, 455, header->free_on_exit, "nonheap resources not in the hash table must be implicitly-free-on-exit");
		}
	}
}

void debug_alloc_failed(size_t size, size_t old_size, bool nonheap, char const *source_file, long source_line, char const *type, char const *subtype, char const *name)
{
	if (!type)
	{
		type = "<unknown>";
	}

	if (!subtype)
	{
		subtype = "<unknown>";
	}

	if (!name)
	{
		name = "<unknown>";
	}

	if (nonheap)
	{
		error(_error_log, "### OUT OF MEMORY: %s line %d failed to allocate a nonheap tracking block: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, type, subtype, name);
	}
	else if (old_size == 0)
	{
		error(_error_log, "### OUT OF MEMORY: %s line %d failed to allocate %d bytes: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, (long)size, type, subtype, name);
	}
	else
	{
		error(_error_log, "### OUT OF MEMORY: %s line %d failed to reallocate %d -> %d bytes: type= '%s', subtype= '%s', name= '%s'", source_file, source_line, (long)old_size, (long)size, type, subtype, name);
	}

	if (!debug_memory_globals.heap_dumped)
	{
		debug_memory_globals.heap_dumped = true;
		debug_dump_out_of_memory(source_file, source_line);
	}
}


struct s_xbox_memory_globals
{
	char const *consumer;
	char const *source_file;
	long source_line;
};

s_xbox_memory_globals xbox_memory_globals = { "", "", 0 };

void debug_xbox_memory_consumer(char const *consumer, char const *source_file, long source_line)
{
	xbox_memory_globals.consumer = consumer;
	xbox_memory_globals.source_file = source_file;
	xbox_memory_globals.source_line = source_line;
}

template bool c_hash_table<s_pointer_header *, void>::add(void const *key, s_pointer_header *const *data);
