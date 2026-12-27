#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/debug_memory.h"
#include "memory/wrapped_arrays.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\game_state_pc.cpp"

enum
{
	NUMBER_OF_SAVED_GAME_FILES = 2,
	k_game_state_size = 0x3FE000,
	PAGE_READWRITE = 4,
	MEM_COMMIT = 0x1000,
	MEM_RESERVE = 0x2000,
	MEM_RELEASE = 0x8000
};

extern "C" __declspec(dllimport) void *VirtualAlloc(void *, size_t, dword, dword);
extern "C" __declspec(dllimport) int VirtualFree(void *, size_t, dword);
extern "C" __declspec(dllimport) dword GetFileAttributesW(wchar_t const *path);

extern c_normal_allocation *g_normal_allocation;
void game_state_reset_mapping(long game_state_proc_flags);
void *shell_get_game_engine();

enum e_shell_application_type
{
	_shell_application_tool = 0,
	_shell_application_editor,
	_shell_application_game,
	k_shell_application_count
};

e_shell_application_type shell_application_type();

struct s_saved_game_io_completion;

template<long k_maximum_count>
class c_static_wchar_string
{
public:
	c_static_wchar_string()
	{
		m_string[0] = 0;
	}

	operator wchar_t const *() const
	{
		return m_string;
	}

private:
	wchar_t m_string[k_maximum_count];
};

bool saved_game_file_read_auxilary_data_nonblocking(long index, void *header, long header_size, void *data, long data_size, s_saved_game_io_completion *completion);
bool saved_game_file_get_auxilary_file_path(long index, c_static_wchar_string<256> *path);

struct s_game_state_storage
{
	void *address;
	size_t size;

	void clear()
	{
		address = NULL;
		size = 0;
	}

	void dispose()
	{
		if (size)
		{
			g_normal_allocation->deallocate(address, WRAPPED_ARRAYS_H, 1011);
			clear();
		}
	}
};

struct s_pc_game_state_globals
{
	bool buffer_allocated;
	bool is_storage_memory_allocated;
	long buffer_size;
	void *buffer;
	s_game_state_storage storage[NUMBER_OF_SAVED_GAME_FILES];
};

static s_pc_game_state_globals pc_game_state_globals;

void *game_state_allocate_buffer(long cpu_size)
{
	match_assert(THIS_FILE, 52, !pc_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 54, cpu_size>0);

	void *result = VirtualAlloc(NULL, cpu_size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	debug_track_nonheap_alloc(result, cpu_size, _debug_memory_type_normal, THIS_FILE, 67, "game state buffer", "", NULL);
	pc_game_state_globals.buffer_allocated = true;
	pc_game_state_globals.buffer = result;
	pc_game_state_globals.buffer_size = cpu_size;
	return result;
}

void game_state_free_buffer()
{
	match_assert(THIS_FILE, 90, pc_game_state_globals.buffer_allocated);

	game_state_reset_mapping(0);
	debug_track_nonheap_free(pc_game_state_globals.buffer, THIS_FILE, 94);
	VirtualFree(pc_game_state_globals.buffer, 0, MEM_RELEASE);
	pc_game_state_globals.buffer = NULL;
	pc_game_state_globals.buffer_allocated = false;
}

void game_state_create_or_open_file()
{
	match_assert(THIS_FILE, 106, pc_game_state_globals.buffer_allocated);

	if (shell_get_game_engine() || shell_application_type() == _shell_application_game)
	{
		for (s_game_state_storage &storage : pc_game_state_globals.storage)
		{
			storage.address = g_normal_allocation->c_normal_allocation::allocate(k_game_state_size, THIS_FILE, 117, NULL, NULL, "game state storage");
			storage.size = k_game_state_size;
		}
	}
	else
	{
		for (s_game_state_storage &storage : pc_game_state_globals.storage)
		{
			storage.clear();
		}
	}

	pc_game_state_globals.is_storage_memory_allocated = true;
}

void game_state_close_file()
{
	match_assert(THIS_FILE, 133, pc_game_state_globals.is_storage_memory_allocated);

	for (s_game_state_storage &storage : pc_game_state_globals.storage)
	{
		storage.dispose();
	}
	pc_game_state_globals.is_storage_memory_allocated = false;
}

bool game_state_persistent_storage_exists(long saved_game_file_index)
{
	c_static_wchar_string<256> path;
	return saved_game_file_get_auxilary_file_path(saved_game_file_index, &path) && GetFileAttributesW(path) != NONE;
}

bool game_state_read_header_from_persistent_storage_nonblocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion)
{
	return saved_game_file_read_auxilary_data_nonblocking(saved_game_file_index, header, header_size, NULL, buffer_size - header_size, completion);
}
