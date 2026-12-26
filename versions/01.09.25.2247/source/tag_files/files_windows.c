#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "tag_files/files.h"
#include "text/international_strings.h"

#include <ctype.h>
#include <xtl.h>

#define THIS_FILE "c:\\halo\\SOURCE\\tag_files\\files_windows.c"

#ifdef DEBUG
#define strlen csstrlen
#endif

/* ---------- constants */

enum
{
	DIRECTORY_SEPARATOR = '\\',
	EXTENSION_SEPARATOR = '.',
	MAXIMUM_SEARCH_DEPTH = 16
};

/* an assert spells it like this */
enum
{
	has_filename_bit = _has_filename_bit
};

/* ---------- types */

/* file_reference_info with what only Windows keeps */
struct windows_file_reference_info
{
	unsigned long signature;
	word flags;
	short location;
	char path[MAXIMUM_FILENAME_LENGTH + 1];
	HANDLE file_handle;
};

struct find_files_state
{
	unsigned long flags;
	short depth;
	short location;
	char path[MAXIMUM_FILENAME_LENGTH + 1];
	HANDLE handles[MAXIMUM_SEARCH_DEPTH];
	WIN32_FIND_DATAA data;
};

/* ---------- prototypes */

static void file_error(char const *function_name, struct file_reference const *file);

/* ---------- globals */

static struct find_files_state find_files_globals;

/* ---------- code */

boolean file_location_is_valid(
	short location)
{
	return TRUE;
}

long file_compare_last_modification_dates(
	struct file_last_modification_date const *date1,
	struct file_last_modification_date const *date2)
{
	return csmemcmp(date1, date2, sizeof(struct file_last_modification_date));
}

boolean file_create(
	struct file_reference *file)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	boolean success = FALSE;

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_FLAG(info->flags, _has_filename_bit))
	{
		HANDLE file_handle = CreateFileA(full_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

		if (file_handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file_handle);
			success = TRUE;
		}
	}
	else if (CreateDirectoryA(info->path, NULL))
	{
		success = TRUE;
	}

	if (!success) file_error("file_create", file);

	return success;
}

boolean file_delete(
	struct file_reference *file)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	boolean success = FALSE;

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_FLAG(info->flags, _has_filename_bit))
	{
		if (SetFileAttributesA(full_path, FILE_ATTRIBUTE_NORMAL) && DeleteFileA(full_path))
		{
			success = TRUE;
		}
	}
	else if (RemoveDirectoryA(full_path))
	{
		success = TRUE;
	}

	if (!success) file_error("file_delete", file);

	return success;
}

boolean file_exists(
	struct file_reference const *file)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	boolean success = FALSE;

	file_location_get_full_path(info->location, info->path, full_path);

	if (GetFileAttributesA(full_path) != NONE)
	{
		success = TRUE;
	}
	else if (GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND)
	{
		file_error("file_exists", file);
	}

	return success;
}

boolean file_rename(
	struct file_reference *file,
	char const *name)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	char new_full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	boolean success = FALSE;

	file_location_get_full_path(info->location, info->path, full_path);
	csstrcpy(new_full_path, full_path);
	file_path_remove_name(new_full_path);
	file_path_add_name(new_full_path, name);

	if (MoveFileA(full_path, new_full_path))
	{
		file_path_remove_name(info->path);
		file_path_add_name(info->path, name);
		success = TRUE;
	}

	return success;
}

boolean file_open(
	struct file_reference *file,
	unsigned long flags)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	unsigned long access = 0;
	boolean success = FALSE;
	HANDLE file_handle;

	match_assert(THIS_FILE, 308, VALID_FLAGS(flags, NUMBER_OF_PERMISSION_FLAGS));
	match_assert(THIS_FILE, 309, flags & (FLAG(_permission_read_bit)|FLAG(_permission_write_bit)));
	match_assert(THIS_FILE, 310, TEST_FLAG(flags, _permission_write_bit) || !TEST_FLAG(flags, _permission_append_bit));

	file_location_get_full_path(info->location, info->path, full_path);

	if (TEST_FLAG(flags, _permission_read_bit))
	{
		access = GENERIC_READ;
	}
	if (TEST_FLAG(flags, _permission_write_bit))
	{
		access |= GENERIC_WRITE;
	}

	file_handle = CreateFileA(full_path, access, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file_handle != INVALID_HANDLE_VALUE)
	{
		info->file_handle = file_handle;
		success = TRUE;

		if (TEST_FLAG(flags, _permission_append_bit) &&
			SetFilePointer(file_handle, 0, NULL, FILE_END) == NONE)
		{
			CloseHandle(info->file_handle);
			info->file_handle = NULL;
			success = FALSE;
		}
	}

	if (!success) file_error("file_open", file);

	return success;
}

boolean file_close(
	struct file_reference *file)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	boolean success = FALSE;

	if (CloseHandle(info->file_handle))
	{
		info->file_handle = NULL;
		success = TRUE;
	}
	else
	{
		file_error("file_close", file);
	}

	return success;
}

unsigned long file_get_position(
	struct file_reference const *file)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	unsigned long position = SetFilePointer(info->file_handle, 0, NULL, FILE_CURRENT);

	if (position == NONE) file_error("file_get_position", file);

	return position;
}

boolean file_set_position(
	struct file_reference *file,
	unsigned long position)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	boolean success = SetFilePointer(info->file_handle, position, NULL, FILE_BEGIN) != NONE;

	if (!success) file_error("file_set_position", file);

	return success;
}

unsigned long file_get_eof(
	struct file_reference const *file)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	unsigned long eof = GetFileSize(info->file_handle, NULL);

	if (eof == NONE) file_error("file_get_eof", file);

	return eof;
}

boolean file_set_eof(
	struct file_reference *file,
	unsigned long position)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	boolean success = file_set_position(file, position) && SetEndOfFile(info->file_handle);

	if (!success) file_error("file_set_eof", file);

	return success;
}

boolean file_read(
	struct file_reference *file,
	unsigned long count,
	void *buffer)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	boolean success = FALSE;
	unsigned long bytes_read;

	match_assert(THIS_FILE, 423, buffer);

	if (ReadFile(info->file_handle, buffer, count, &bytes_read, NULL))
	{
		if (bytes_read == count)
		{
			success = TRUE;
		}
		else
		{
			SetLastError(ERROR_HANDLE_EOF);
		}
	}

	if (!success) file_error("file_read", file);

	return success;
}

boolean file_write(
	struct file_reference *file,
	unsigned long count,
	void const *buffer)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	boolean success = FALSE;
	unsigned long bytes_written;

	match_assert(THIS_FILE, 451, buffer);

	if (WriteFile(info->file_handle, buffer, count, &bytes_written, NULL) && bytes_written == count)
	{
		success = TRUE;
	}
	else
	{
		file_error("file_write", file);
	}

	return success;
}

boolean file_read_from_position(
	struct file_reference *file,
	unsigned long position,
	unsigned long count,
	void *buffer)
{
	return file_set_position(file, position) && file_read(file, count, buffer);
}

boolean file_write_to_position(
	struct file_reference *file,
	unsigned long position,
	unsigned long count,
	void const *buffer)
{
	return file_set_position(file, position) && file_write(file, count, buffer);
}

boolean file_get_last_modification_date(
	struct file_reference const *file,
	struct file_last_modification_date *date)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	WIN32_FILE_ATTRIBUTE_DATA attributes;

	csmemset(date, 0, sizeof(struct file_last_modification_date));
	file_location_get_full_path(info->location, info->path, full_path);

	if (GetFileAttributesExA(full_path, GetFileExInfoStandard, &attributes))
	{
		csmemcpy(date, &attributes.ftLastWriteTime, sizeof(struct file_last_modification_date));
	}
	else
	{
		file_error("file_get_last_modification_date", file);
	}

	return TRUE;
}

boolean file_get_size(
	struct file_reference const *file,
	unsigned long *size)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	boolean success = FALSE;
	WIN32_FILE_ATTRIBUTE_DATA attributes;

	match_assert(THIS_FILE, 524, size);

	file_location_get_full_path(info->location, info->path, full_path);

	if (GetFileAttributesExA(full_path, GetFileExInfoStandard, &attributes))
	{
		*size = attributes.nFileSizeLow;
		success = TRUE;
	}
	else
	{
		file_error("file_get_size", file);
	}

	return success;
}

void find_files_start(
	unsigned long flags,
	struct file_reference const *directory)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(directory);
	short depth = find_files_globals.depth;

	match_assert(THIS_FILE, 548, VALID_FLAGS(flags, NUMBER_OF_FIND_FILES_FLAGS));
	match_assert(THIS_FILE, 549, !TEST_FLAG(info->flags, has_filename_bit));

	for (; depth >= 0; depth--)
	{
		if (find_files_globals.handles[depth] != INVALID_HANDLE_VALUE)
		{
			CloseHandle(find_files_globals.handles[depth]);
			find_files_globals.handles[depth] = INVALID_HANDLE_VALUE;
		}
	}

	find_files_globals.flags = flags;
	find_files_globals.depth = 0;
	find_files_globals.location = info->location;
	csstrcpy(find_files_globals.path, info->path);
}

boolean find_files_next(
	struct file_reference *file,
	struct file_last_modification_date *date)
{
	short depth = find_files_globals.depth;
	char full_path[MAXIMUM_FILENAME_LENGTH + 1] = "";
	boolean success = FALSE;

	while (depth >= 0)
	{
		if (find_files_globals.handles[depth] == INVALID_HANDLE_VALUE)
		{
			file_location_get_full_path(find_files_globals.location, find_files_globals.path, full_path);
			file_path_add_name(full_path, "*.*");

			find_files_globals.handles[depth] = FindFirstFileA(full_path, &find_files_globals.data);
			if (find_files_globals.handles[depth] == INVALID_HANDLE_VALUE)
			{
				file_path_remove_name(find_files_globals.path);
				depth--;
				continue;
			}
		}
		else if (!FindNextFileA(find_files_globals.handles[depth], &find_files_globals.data))
		{
			CloseHandle(find_files_globals.handles[depth]);
			find_files_globals.handles[depth] = INVALID_HANDLE_VALUE;
			file_path_remove_name(find_files_globals.path);
			depth--;
			continue;
		}

		if (find_files_globals.data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (csstrcmp(find_files_globals.data.cFileName, ".") &&
				csstrcmp(find_files_globals.data.cFileName, ".."))
			{
				if (TEST_FLAG(find_files_globals.flags, _find_files_enumerate_directories_bit))
				{
					file_reference_create(file, find_files_globals.location);
					file_reference_add_directory(file, find_files_globals.path);
					file_reference_add_directory(file, find_files_globals.data.cFileName);
				}

				if (TEST_FLAG(find_files_globals.flags, _find_files_recursive_bit))
				{
					if (!TEST_FLAG(find_files_globals.flags, _find_files_enumerate_directories_bit))
					{
						file_path_add_name(find_files_globals.path, find_files_globals.data.cFileName);
					}
					depth++;
				}

				if (TEST_FLAG(find_files_globals.flags, _find_files_enumerate_directories_bit))
				{
					if (date)
					{
						csmemcpy(date, &find_files_globals.data.ftLastWriteTime, sizeof(struct file_last_modification_date));
					}
					success = TRUE;
					break;
				}
			}
		}
		else if (!TEST_FLAG(find_files_globals.flags, _find_files_enumerate_directories_bit))
		{
			file_reference_create(file, find_files_globals.location);
			file_reference_add_directory(file, find_files_globals.path);
			file_reference_set_name(file, find_files_globals.data.cFileName);
			if (date)
					{
						csmemcpy(date, &find_files_globals.data.ftLastWriteTime, sizeof(struct file_last_modification_date));
					}
					success = TRUE;
					break;
		}

	}

	find_files_globals.depth = depth;

	return success;
}

void file_path_add_name(
	char *path,
	char const *name)
{
	if (*name)
	{
		char *tail;

		match_assert(THIS_FILE, 672, strlen(path)+1+strlen(name)<=MAXIMUM_FILENAME_LENGTH);

		tail = path + strlen(path);
		if (tail != path)
		{
			*tail++ = DIRECTORY_SEPARATOR;
			*tail = 0;
		}

		csstrncpy(tail, name, MAXIMUM_FILENAME_LENGTH - strlen(path));
		path[MAXIMUM_FILENAME_LENGTH] = 0;
	}
}

void file_path_add_extension(
	char *path,
	char const *extension)
{
	if (*extension)
	{
		char *tail;

		match_assert(THIS_FILE, 696, strlen(path)+1+strlen(extension)<=MAXIMUM_FILENAME_LENGTH);

		tail = path + strlen(path);
		if (tail != path)
		{
			*tail++ = EXTENSION_SEPARATOR;
			*tail = 0;
		}

		csstrncpy(tail, extension, MAXIMUM_FILENAME_LENGTH - strlen(path));
		path[MAXIMUM_FILENAME_LENGTH] = 0;
	}
}

void file_path_remove_name(
	char *path)
{
	short index = strlen(path);

	while (index && get_previous_character((unsigned char *)path, &index) != DIRECTORY_SEPARATOR)
		;

	if (get_next_character((unsigned char *)path, &index) == DIRECTORY_SEPARATOR) index--;
	path[index] = 0;
}

void file_path_split(
	char *path,
	char **directory,
	char **parent_directory,
	char **filename,
	char **extension,
	boolean has_filename)
{
	short index = (short)strlen(path);

	*directory = path + index;
	*parent_directory = path + index;
	*filename = path + index;
	*extension = path + index;

	while (index)
	{
		unsigned short character = get_previous_character((unsigned char *)path, &index);

		if (character == EXTENSION_SEPARATOR)
		{
			if (has_filename && !**filename && !**extension)
			{
				path[index] = 0;
				*extension = path + index + 1;
			}
		}
		else if (character == DIRECTORY_SEPARATOR)
		{
			if (has_filename && !**filename)
			{
				path[index] = 0;
				*filename = path + index + 1;
			}
			else if (!**parent_directory)
			{
				*parent_directory = path + index + 1;
			}
		}
	}

	if (has_filename && !**filename)
	{
		*filename = path;
	}
	else if (*filename != path)
	{
		*directory = path;
	}
}

void file_location_get_full_path(
	short location,
	char const *path,
	char *full_path)
{
	match_assert(THIS_FILE, 788, path && full_path);

	full_path[0] = 0;
	if (!(path[0] && path[1] && path[2] && isalpha(path[0]) && path[1] == ':' && path[2] == DIRECTORY_SEPARATOR))
	{
		csstrcpy(full_path, "d:\\");
	}
	csstrcat(full_path, path);
}

boolean file_read_only(
	struct file_reference const *file)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);
	char full_path[MAXIMUM_FILENAME_LENGTH + 1];
	boolean result = FALSE;
	unsigned long attributes;

	file_location_get_full_path(info->location, info->path, full_path);

	attributes = GetFileAttributesA(full_path);
	if (attributes != NONE && (attributes & FILE_ATTRIBUTE_READONLY))
	{
		result = TRUE;
	}

	return result;
}

static void file_error(
	char const *function_name,
	struct file_reference const *file)
{
	struct windows_file_reference_info *info = (struct windows_file_reference_info *)file_reference_get_info(file);

	error(_error_silent, "%s('%s') error 0x%08x", function_name, info->path, GetLastError());
	SetLastError(0);
}
