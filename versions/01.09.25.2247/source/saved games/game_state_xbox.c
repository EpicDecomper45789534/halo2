/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cache/physical_memory_map.h"
#include "interface/player_ui.h"
#include "memory/crc.h"
#include "saved_games/game_state.h"
#include "saved games/game_state_xbox.h"
#include <stdio.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\saved games\\game_state_xbox.c"

enum
{
	CPU_PAGE_SIZE = 0x1000,
	PERSISTENT_STORAGE_SIZE = 0x380000,
	PERSISTENT_STORAGE_HEADER_SIZE = 0x800
};

#define SAVEGAME_FILENAME "z:\\savegame.bin"
#define CORE_DIRECTORY "d:\\core"

/* ---------- types */

struct xbox_game_state_globals
{
	boolean buffer_allocated;
	void *buffer;
	unsigned long buffer_size;
	boolean file_open;
	boolean file_valid_for_read;
	HANDLE file;
};

/* ---------- prototypes */

static boolean game_state_get_persistent_storage_path(char *path);
static void delete_persistent_storage(void);
static HANDLE game_state_open_persistent_storage(char const *path);

/* ---------- globals */

static struct xbox_game_state_globals xbox_game_state_globals;

/* ---------- code */

void *game_state_allocate_buffer(
	unsigned long address,
	unsigned long cpu_size,
	unsigned long gpu_size)
{
	void *result;

	match_assert(THIS_FILE, 45, !xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 47, address);
	match_assert(THIS_FILE, 48, cpu_size>0);
	match_assert(THIS_FILE, 49, gpu_size>0);
	match_assert(THIS_FILE, 52, !(cpu_size&(CPU_PAGE_SIZE-1)));
	match_assert(THIS_FILE, 53, !(gpu_size&(CPU_PAGE_SIZE-1)));

	result = physical_memory_get_game_state_base_address();
	match_assert(THIS_FILE, 57, result);
	match_assert(THIS_FILE, 58, (unsigned long)result==address);

	XPhysicalProtect((void *)(address + cpu_size), gpu_size, PAGE_READWRITE | PAGE_WRITECOMBINE);

	xbox_game_state_globals.buffer_size = cpu_size + gpu_size;
	xbox_game_state_globals.buffer_allocated = TRUE;
	xbox_game_state_globals.buffer = (void *)address;

	return result;
}

void game_state_free_buffer(
	void)
{
	match_assert(THIS_FILE, 74, xbox_game_state_globals.buffer_allocated);

	XPhysicalFree(xbox_game_state_globals.buffer);
	xbox_game_state_globals.buffer_allocated = FALSE;
}

void game_state_create_or_open_file(
	void)
{
	match_assert(THIS_FILE, 85, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 86, !xbox_game_state_globals.file_open);

	xbox_game_state_globals.file = CreateFileA(SAVEGAME_FILENAME, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
		FILE_FLAG_NO_BUFFERING | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
	if (xbox_game_state_globals.file != INVALID_HANDLE_VALUE
		&& SetFilePointer(xbox_game_state_globals.file, PERSISTENT_STORAGE_SIZE, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
		&& SetEndOfFile(xbox_game_state_globals.file))
	{
		xbox_game_state_globals.file_open = TRUE;
	}
	else
	{
		match_vassert(THIS_FILE, 96, FALSE, csprintf(temporary, "couldn't open or create saved game file (#%d)", GetLastError()));
	}
}

void game_state_close_file(
	void)
{
	match_assert(THIS_FILE, 105, xbox_game_state_globals.file_open);

	CloseHandle(xbox_game_state_globals.file);
	xbox_game_state_globals.file_open = FALSE;
}

boolean game_state_write_to_file(
	void)
{
	boolean success = FALSE;
	DWORD bytes_written;

	match_assert(THIS_FILE, 119, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 120, xbox_game_state_globals.file_open);

	if (SetFilePointer(xbox_game_state_globals.file, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
		&& WriteFile(xbox_game_state_globals.file, xbox_game_state_globals.buffer, xbox_game_state_globals.buffer_size, &bytes_written, NULL)
		&& bytes_written == xbox_game_state_globals.buffer_size)
	{
		xbox_game_state_globals.file_valid_for_read = TRUE;
		success = TRUE;
	}
	else
	{
		match_vassert(THIS_FILE, 131, FALSE, csprintf(temporary, "couldn't write saved game file (#%d)", GetLastError()));
	}

	return success;
}

boolean game_state_read_from_file(
	void)
{
	boolean success = FALSE;
	DWORD bytes_read;

	match_assert(THIS_FILE, 143, xbox_game_state_globals.buffer_allocated);
	match_assert(THIS_FILE, 144, xbox_game_state_globals.file_open);
	match_assert(THIS_FILE, 145, xbox_game_state_globals.file_valid_for_read || recover_saved_games_hack);

	if (SetFilePointer(xbox_game_state_globals.file, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
		&& ReadFile(xbox_game_state_globals.file, xbox_game_state_globals.buffer, xbox_game_state_globals.buffer_size, &bytes_read, NULL)
		&& bytes_read == xbox_game_state_globals.buffer_size)
	{
		success = TRUE;
	}
	else
	{
		match_vassert(THIS_FILE, 155, FALSE, csprintf(temporary, "couldn't read saved game file (#%d)", GetLastError()));
	}

	return success;
}

boolean game_state_write_core(
	char const *name,
	void const *buffer,
	long size)
{
	boolean success = FALSE;
	char path[1024];
	HANDLE file;
	DWORD bytes_written;

	CreateDirectoryA(CORE_DIRECTORY, NULL);
	sprintf(path, CORE_DIRECTORY "\\%s", name);

	file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file != INVALID_HANDLE_VALUE)
	{
		if (WriteFile(file, buffer, size, &bytes_written, NULL) && bytes_written == size)
		{
			success = TRUE;
		}
	}
	CloseHandle(file);

	return success;
}

boolean game_state_read_core_header(
	char const *name,
	void *buffer,
	long size)
{
	boolean success = FALSE;
	char path[1024];
	HANDLE file;
	DWORD bytes_read;

	sprintf(path, CORE_DIRECTORY "\\%s", name);

	file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file != INVALID_HANDLE_VALUE)
	{
		if (ReadFile(file, buffer, size, &bytes_read, NULL) && bytes_read == size)
		{
			success = TRUE;
		}
	}
	CloseHandle(file);

	return success;
}

void game_state_read_core(
	char const *name,
	void *buffer,
	long size)
{
	char path[1024];
	HANDLE file;
	DWORD bytes_read;

	sprintf(path, CORE_DIRECTORY "\\%s", name);

	file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (!(file != INVALID_HANDLE_VALUE && ReadFile(file, buffer, size, &bytes_read, NULL) && bytes_read == size))
	{
		match_vassert(THIS_FILE, 225, FALSE, "game state has been corrupted (thank you, come again)");
	}
	CloseHandle(file);
}

char const *game_state_get_persistent_storage_filename(
	void)
{
	return "savegame.bin";
}

static boolean game_state_get_persistent_storage_path(
	char *path)
{
	if (player_ui_get_path_to_local_player_profile_directory(0, path))
	{
		return TRUE;
	}

	return FALSE;
}

static void delete_persistent_storage(
	void)
{
	char path[256];

	if (game_state_get_persistent_storage_path(path))
	{
		DeleteFileA(path);
	}
}

static HANDLE game_state_open_persistent_storage(
	char const *path_override)
{
	char path[256];
	HANDLE file;
	boolean success = FALSE;

	if (path_override || game_state_get_persistent_storage_path(path))
	{
		if (path_override)
		{
			csstrcpy(path, path_override);
		}
		else
		{
			game_state_get_persistent_storage_path(path);
		}
		csstrcat(path, game_state_get_persistent_storage_filename());

		file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, 0, NULL);
		if (file != INVALID_HANDLE_VALUE)
		{
			if (GetFileSize(file, NULL) != PERSISTENT_STORAGE_SIZE)
			{
				char buffer[0x4000];
				DWORD bytes_written;

				csmemset(buffer, 0, sizeof(buffer));
				if (WriteFile(file, buffer, sizeof(buffer), &bytes_written, NULL)
					&& bytes_written == sizeof(buffer)
					&& SetFilePointer(file, PERSISTENT_STORAGE_SIZE, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
					&& SetEndOfFile(file))
				{
					success = TRUE;
				}
				else
				{
					match_vassert(THIS_FILE, 488, FALSE, csprintf(temporary, "couldn't resize persistent storage \"%s\"", path));
					delete_persistent_storage();
					CloseHandle(file);
				}
			}
			else
			{
				success = TRUE;
			}
		}
		else
		{
			match_vassert(THIS_FILE, 495, FALSE, csprintf(temporary, "couldn't open or create persistent storage \"%s\"", path));
		}
	}

	if (!success)
	{
		file = INVALID_HANDLE_VALUE;
	}

	return file;
}

boolean game_state_read_header_from_persistent_storage(
	void *header,
	unsigned long *checksum,
	long header_size,
	long size,
	boolean *corrupted)
{
	HANDLE file = game_state_open_persistent_storage(NULL);
	boolean success = FALSE;
	DWORD bytes_read;

	if (corrupted)
	{
		*corrupted = FALSE;
	}

	if (file != INVALID_HANDLE_VALUE)
	{
		if (SetFilePointer(file, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
			&& ReadFile(file, header, header_size, &bytes_read, NULL)
			&& bytes_read == header_size)
		{
			unsigned long stored_checksum = *checksum;
			unsigned long crc;
			long remaining;
			unsigned long count;
			char buffer[0x20000];

			crc_new(&crc);
			*checksum = 0;
			crc_checksum_buffer(&crc, header, header_size);

			for (remaining = size - header_size; remaining > 0; remaining -= count)
			{
				count = remaining < sizeof(buffer) ? remaining : sizeof(buffer);

				if (ReadFile(file, buffer, count, &bytes_read, NULL) && bytes_read == count)
				{
					crc_checksum_buffer(&crc, buffer, count);
				}
			}

			if (crc == stored_checksum)
			{
				success = TRUE;
			}
			else
			{
				if (corrupted && stored_checksum)
				{
					*corrupted = TRUE;
				}
				error(_error_silent, "checksum failed on persistent storage");
			}
		}
		else
		{
			match_vassert(THIS_FILE, 295, FALSE, csprintf(temporary, "couldn't read header from persistent storage (#%d)", GetLastError()));
			delete_persistent_storage();
		}

		CloseHandle(file);
	}

	return success;
}

void game_state_write_to_persistent_storage(
	void *buffer,
	unsigned long *checksum,
	long header_size,
	long size)
{
	HANDLE file = game_state_open_persistent_storage(NULL);

	if (file != INVALID_HANDLE_VALUE)
	{
		char saved_header[PERSISTENT_STORAGE_HEADER_SIZE];
		unsigned long crc;
		DWORD bytes_written;

		*checksum = 0;
		crc_new(&crc);
		crc_checksum_buffer(&crc, buffer, GAME_STATE_SIZE);
		*checksum = crc;

		match_assert(THIS_FILE, 330, header_size<sizeof(saved_header));
		csmemcpy(saved_header, buffer, header_size);
		csmemset(buffer, 0, header_size);

		if (!(SetFilePointer(file, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
			&& WriteFile(file, buffer, size, &bytes_written, NULL)
			&& bytes_written == size
			&& SetFilePointer(file, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
			&& WriteFile(file, saved_header, header_size, &bytes_written, NULL)
			&& bytes_written == header_size))
		{
			match_vassert(THIS_FILE, 348, FALSE, csprintf(temporary, "failed to write to persistent storage (#%d)", GetLastError()));
			delete_persistent_storage();
		}

		csmemcpy(buffer, saved_header, header_size);
		CloseHandle(file);
	}
}

void game_state_read_from_persistent_storage(
	void *buffer,
	long size)
{
	HANDLE file = game_state_open_persistent_storage(NULL);
	DWORD bytes_read;

	if (file != INVALID_HANDLE_VALUE)
	{
		if (!(SetFilePointer(file, 0, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER
			&& ReadFile(file, buffer, size, &bytes_read, NULL)
			&& bytes_read == size))
		{
			match_vassert(THIS_FILE, 380, FALSE, csprintf(temporary, "failed to read from persistent storage (#%d)", GetLastError()));
			delete_persistent_storage();
		}

		CloseHandle(file);
	}
}

void game_state_create_persistent_storage(
	char const *path)
{
	HANDLE file = game_state_open_persistent_storage(path);

	if (file != INVALID_HANDLE_VALUE)
	{
		CloseHandle(file);
	}
}
