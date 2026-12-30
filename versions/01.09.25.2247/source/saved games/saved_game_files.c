/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include <time.h>
#include <xtl.h>
#include "bungie_net/common/thread_win32.h"
#include "cseries/errors.h"
#include "interface/ui_widget.h"
#include "memory/crc.h"
#include "saved_games/game_variant.h"
#include "saved_games/player_profile.h"
#include "saved_games/playlist_profile.h"
#include "saved_games/saved_game_files.h"
#include "saved games/game_state_xbox.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\saved games\\saved_game_files.c"

enum
{
	_saved_game_file_type_player_profile = 0,
	_saved_game_file_type_playlist_profile,
	NUMBER_OF_SAVED_GAME_FILE_TYPES
};

enum
{
	_memory_unit_hard_drive = 0,
	NUMBER_OF_MEMORY_UNITS = 9,
	NUMBER_OF_AVAILABLE_MEMORY_UNITS = 1,
	MAXIMUM_GAMEPADS = 4
};

enum
{
	_file_system_check_ok = 0,
	_file_system_check_not_enough_space,
	_file_system_check_too_many_files
};

enum
{
	MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT = 100,
	MAXIMUM_SAVED_GAME_NAME_LENGTH = 128,
	MAXIMUM_SAVED_GAME_PATH_LENGTH = 256,
	MAXIMUM_UNTITLED_PROFILES = 999,
	NUMBER_OF_DEFAULT_PLAYER_PROFILES = 2,
	SAVED_GAME_FILE_BLOCK_SIZE = 512,
	SAVED_GAME_FILE_CHECKSUM_SIZE = 20,
	MINIMUM_FREE_SPACE = 40 * 1024 * 1024
};

enum
{
	_saved_game_file_index_default_file_bit = 30,
	_saved_game_file_index_checksum_valid_bit = 31
};

#ifdef DEBUG
#define SAVED_GAME_MUTEX_TIMEOUT (60 * 60 * 1000)
#else
#define SAVED_GAME_MUTEX_TIMEOUT (5 * 1000)
#endif

#define UNTITLED_DRIVE_LENGTH 8

#define LAST_PROFILE_FILE "z:\\lastprof.txt"
#define LAST_MULTIPLAYER_VARIANT_FILE "z:\\lastmpvr.txt"
#define LAST_MULTIPLAYER_MAP_FILE "z:\\lastmpmp.txt"

#define SAVED_GAME_FILE_INDEX_TYPE(index) ((index) & 0xf)
#define SAVED_GAME_FILE_INDEX_MEMORY_UNIT(index) (((index) >> 8) & 0xff)
#define SAVED_GAME_FILE_INDEX_NUMBER(index) (((index) >> 16) & 0xfff)

/* ---------- types */

struct enumerated_saved_game_file
{
	char full_path[MAXIMUM_SAVED_GAME_PATH_LENGTH];
	wchar_t display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH];
	short type;
	short index;
	boolean default_file;
	boolean checksum_valid;
};

struct saved_game_files_globals
{
	struct file_reference mapfile;
	struct mutex *mutex;
	struct mutex *mapfile_mutex;
	short next_enumerated_profile_index;
	boolean initialized;
	boolean memory_units_changed;
	boolean enumeration_in_progress;
};

/* ---------- prototypes */

static boolean find_and_create_directory_if_necessary(char const *path);
static boolean enumerate_saved_game_files_start(unsigned short memory_unit);
static boolean enumerate_saved_game_files_end(unsigned short memory_unit);
static boolean enumerate_saved_game_file(struct enumerated_saved_game_file *file);
static boolean enumerate_mapfile_start(unsigned short memory_unit_index);
static boolean enumerate_mapfile_end(unsigned short memory_unit_index);
static boolean enumerate_saved_game_file_from_mapfile(struct enumerated_saved_game_file *file);
static long count_enumerated_profiles_in_mapfile(unsigned short memory_unit_index);
static boolean saved_game_files_take_mapfile_mutex(void);
static void saved_game_files_release_mapfile_mutex(void);
static long build_saved_game_file_index(long type, long memory_unit, long n, boolean default_file, boolean checksum_valid);
static short enumerate_default_playlist_profiles(void);
static short enumerate_default_player_profiles(void);
static boolean get_nth_entry_in_mapfile(unsigned short memory_unit_index, unsigned short n, struct enumerated_saved_game_file *file);
static boolean set_nth_entry_in_mapfile(unsigned short memory_unit_index, unsigned short n, struct enumerated_saved_game_file *file);
static boolean append_entry_to_mapfile(unsigned short memory_unit_index, struct enumerated_saved_game_file *file, long *profile_index);
static boolean remove_nth_entry_in_mapfile(unsigned short memory_unit_index, unsigned short n);
static short enumerate_default_profiles(void);
static void enumerate_memory_units(void);

/* ---------- globals */

static wchar_t const *memory_unit_drives[NUMBER_OF_AVAILABLE_MEMORY_UNITS] =
{
	L"u:\\"
};

static char const *memory_unit_mapfiles[NUMBER_OF_AVAILABLE_MEMORY_UNITS] =
{
	"z:\\saved\\hdmu.map"
};

struct saved_game_files_globals saved_game_files_globals;

/* ---------- code */

static __inline boolean memory_unit_mount(
	long memory_unit)
{
	return memory_unit == _memory_unit_hard_drive;
}

static __inline void memory_unit_unmount(
	long memory_unit)
{
	if (memory_unit != _memory_unit_hard_drive)
	{
		error(_error_silent, "failed to unmount memory unit");
	}
}

void saved_game_files_dispose(
	void)
{
	if (saved_game_files_globals.mutex)
	{
		dispose_mutex(saved_game_files_globals.mutex);
		saved_game_files_globals.mutex = NULL;
	}

	if (saved_game_files_globals.mapfile_mutex)
	{
		dispose_mutex(saved_game_files_globals.mapfile_mutex);
		saved_game_files_globals.mapfile_mutex = NULL;
	}

	player_profiles_dispose();
	playlist_profiles_dispose();
	saved_game_files_globals.initialized = FALSE;
}

boolean saved_game_file_close(
	struct file_reference *saved_game_file,
	long index)
{
	long type = SAVED_GAME_FILE_INDEX_TYPE(index);
	long memory_unit = SAVED_GAME_FILE_INDEX_MEMORY_UNIT(index);
	long n = SAVED_GAME_FILE_INDEX_NUMBER(index);

	match_assert(THIS_FILE, 596, memory_unit==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 599, saved_game_file);
	match_assert(THIS_FILE, 600, (type >= 0) && (type < NUMBER_OF_SAVED_GAME_FILE_TYPES));
	match_assert(THIS_FILE, 601, (memory_unit >= 0) && (memory_unit < NUMBER_OF_MEMORY_UNITS));
	match_assert(THIS_FILE, 602, (n >= 0) && (n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT));

	if (file_close(saved_game_file) && memory_unit == _memory_unit_hard_drive)
	{
		return TRUE;
	}

	return FALSE;
}

word saved_game_file_get_type(
	long index)
{
	return SAVED_GAME_FILE_INDEX_TYPE(index);
}

void saved_game_files_notify_memory_units_changed(
	void)
{
	saved_game_files_globals.memory_units_changed = TRUE;
}

void saved_game_file_get_useable_untitled_profile_name(
	wchar_t *display_name)
{
	long string_list_index;

	match_assert(THIS_FILE, 698, display_name);

	display_name[0] = 0;

	string_list_index = tag_loaded('ustr', "ui\\saved_game_file_strings");
	if (string_list_index != NONE)
	{
		char drive[UNTITLED_DRIVE_LENGTH] = "";
		char path[MAXIMUM_SAVED_GAME_PATH_LENGTH] = "";
		long n;

		wide_to_ascii(memory_unit_drives[_memory_unit_hard_drive], drive, sizeof(drive));

		for (n = 0; n < MAXIMUM_UNTITLED_PROFILES; n++)
		{
			usnprintf(display_name, MAXIMUM_SAVED_GAME_NAME_LENGTH - 1, unicode_string_list_get_string(string_list_index, 2), n + 1);
			display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH - 1] = 0;
			if (XCreateSaveGame(drive, display_name, OPEN_EXISTING, 0, path, sizeof(path)) != ERROR_SUCCESS)
			{
				break;
			}
		}

		if (n == MAXIMUM_UNTITLED_PROFILES)
		{
			error(_error_silent, "%d untitled saved games! clean up your hard drive!!", MAXIMUM_UNTITLED_PROFILES);
			display_name[0] = 0;
		}
	}
	else
	{
		error(_error_silent, "unicode string lis tag '%s' not loaded", "ui\\saved_game_file_strings");
	}
}

boolean saved_game_files_take_mutex(
	void)
{
	return take_mutex(saved_game_files_globals.mutex, SAVED_GAME_MUTEX_TIMEOUT);
}

void saved_game_files_release_mutex(
	void)
{
	release_mutex(saved_game_files_globals.mutex);
}

short saved_game_perform_file_system_checks(
	void)
{
	ULARGE_INTEGER free_bytes_available;
	ULARGE_INTEGER total_bytes;
	ULARGE_INTEGER total_free_bytes;
	char drive[UNTITLED_DRIVE_LENGTH];
	XGAME_FIND_DATA find_data;
	HANDLE find_handle;
	unsigned long count;
	short result = _file_system_check_ok;

	if (GetDiskFreeSpaceExA(wide_to_ascii(memory_unit_drives[_memory_unit_hard_drive], drive, sizeof(drive)), &free_bytes_available, &total_bytes, &total_free_bytes)
		&& free_bytes_available.QuadPart < MINIMUM_FREE_SPACE)
	{
		result = _file_system_check_not_enough_space;
	}
	else
	{
		find_handle = XFindFirstSaveGame(wide_to_ascii(memory_unit_drives[_memory_unit_hard_drive], drive, sizeof(drive)), &find_data);
		count = 1;
		if (find_handle != INVALID_HANDLE_VALUE)
		{
			do
			{
				if (count >= MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
				{
					break;
				}
				count++;
			}
			while ((boolean)XFindNextSaveGame(find_handle, &find_data) == TRUE);

			if (!XFindClose(find_handle))
			{
				error(_error_silent, "XFindClose() failed");
			}

			if (count >= MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
			{
				result = _file_system_check_too_many_files;
			}
		}
	}

	return result;
}

boolean saved_game_file_name_unique(
	wchar_t *name)
{
	boolean unique = FALSE;

	if (name && *name)
	{
		char drive[UNTITLED_DRIVE_LENGTH];
		char path[MAXIMUM_SAVED_GAME_PATH_LENGTH];

		if (XCreateSaveGame(wide_to_ascii(memory_unit_drives[_memory_unit_hard_drive], drive, sizeof(drive)), name, OPEN_EXISTING, 0, path, sizeof(path)) != ERROR_SUCCESS)
		{
			unique = TRUE;
		}
	}

	return unique;
}

void saved_game_file_remember_player1_last_used_profile_directory(
	char const *directory_path)
{
	struct file_reference file;

	match_assert(THIS_FILE, 1043, directory_path);

	if (file_reference_create_from_path(&file, LAST_PROFILE_FILE, FALSE) && file_create(&file) && file_open(&file, FLAG(1)))
	{
		if (!file_write(&file, MAXIMUM_SAVED_GAME_PATH_LENGTH, directory_path))
		{
			error(_error_silent, "failed to write to '%s'", LAST_PROFILE_FILE);
		}
		file_close(&file);
	}
	else
	{
		error(_error_silent, "failed to open '%s'", LAST_PROFILE_FILE);
	}
}

boolean saved_game_file_retrieve_player1_last_used_profile_directory(
	char *directory_path)
{
	boolean success = FALSE;
	struct file_reference file;

	match_assert(THIS_FILE, 1069, directory_path);

	if (file_reference_create_from_path(&file, LAST_PROFILE_FILE, FALSE) && file_open(&file, FLAG(0)))
	{
		success = file_read(&file, MAXIMUM_SAVED_GAME_PATH_LENGTH, directory_path);
		if (!success)
		{
			error(_error_silent, "failed to read from '%s'", LAST_PROFILE_FILE);
		}
		file_close(&file);
	}
	else
	{
		error(_error_silent, "failed to open '%s'", LAST_PROFILE_FILE);
	}

	directory_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';

	return success;
}

void saved_game_file_remember_last_used_multiplayer_variant_directory(
	char const *directory_path)
{
	struct file_reference file;

	match_assert(THIS_FILE, 1095, directory_path);

	if (file_reference_create_from_path(&file, LAST_MULTIPLAYER_VARIANT_FILE, FALSE) && file_create(&file) && file_open(&file, FLAG(1)))
	{
		if (!file_write(&file, MAXIMUM_SAVED_GAME_PATH_LENGTH, directory_path))
		{
			error(_error_silent, "failed to write to '%s'", LAST_MULTIPLAYER_VARIANT_FILE);
		}
		file_close(&file);
	}
	else
	{
		error(_error_silent, "failed to open '%s'", LAST_MULTIPLAYER_VARIANT_FILE);
	}
}

boolean saved_game_file_retrieve_last_used_multiplayer_variant_directory(
	char *directory_path)
{
	boolean success = FALSE;
	struct file_reference file;

	match_assert(THIS_FILE, 1121, directory_path);

	if (file_reference_create_from_path(&file, LAST_MULTIPLAYER_VARIANT_FILE, FALSE) && file_open(&file, FLAG(0)))
	{
		success = file_read(&file, MAXIMUM_SAVED_GAME_PATH_LENGTH, directory_path);
		if (!success)
		{
			error(_error_silent, "failed to read from '%s'", LAST_MULTIPLAYER_VARIANT_FILE);
		}
		file_close(&file);
	}
	else
	{
		error(_error_silent, "failed to open '%s'", LAST_MULTIPLAYER_VARIANT_FILE);
	}

	directory_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';

	return success;
}

void saved_game_file_remember_last_used_multiplayer_map(
	char const *map_name)
{
	struct file_reference file;

	match_assert(THIS_FILE, 1200, map_name);

	if (file_reference_create_from_path(&file, LAST_MULTIPLAYER_MAP_FILE, FALSE) && file_create(&file) && file_open(&file, FLAG(1)))
	{
		if (!file_write(&file, MAXIMUM_SAVED_GAME_PATH_LENGTH, map_name))
		{
			error(_error_silent, "failed to write to '%s'", LAST_MULTIPLAYER_MAP_FILE);
		}
		file_close(&file);
	}
	else
	{
		error(_error_silent, "failed to open '%s'", LAST_MULTIPLAYER_MAP_FILE);
	}
}

boolean saved_game_file_retrieve_last_used_multiplayer_map(
	char *map_name)
{
	boolean success = FALSE;
	struct file_reference file;

	match_assert(THIS_FILE, 1226, map_name);

	if (file_reference_create_from_path(&file, LAST_MULTIPLAYER_MAP_FILE, FALSE) && file_open(&file, FLAG(0)))
	{
		success = file_read(&file, MAXIMUM_SAVED_GAME_PATH_LENGTH, map_name);
		if (!success)
		{
			error(_error_silent, "failed to read from '%s'", LAST_MULTIPLAYER_MAP_FILE);
		}
		file_close(&file);
	}
	else
	{
		error(_error_silent, "failed to open '%s'", LAST_MULTIPLAYER_MAP_FILE);
	}

	map_name[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';

	return success;
}

void saved_game_file_generate_checksum(
	void const *buffer,
	unsigned short buffer_size,
	void *checksum)
{
	HANDLE signature;

	match_assert(THIS_FILE, 1252, buffer);

	signature = XCalculateSignatureBegin(0);
	if (signature != INVALID_HANDLE_VALUE)
	{
		if (XCalculateSignatureUpdate(signature, buffer, buffer_size))
		{
			error(_error_silent, "XCalculateSignatureUpdate() failed");
		}
		if (XCalculateSignatureEnd(signature, checksum))
		{
			error(_error_silent, "XCalculateSignatureEnd() failed");
		}
	}
	else
	{
		error(_error_silent, "XCalculateSignatureBegin() failed");
	}
}

static boolean find_and_create_directory_if_necessary(
	char const *path)
{
	boolean success = TRUE;
	struct file_reference directory;

	if (!file_reference_create_from_path(&directory, path, TRUE) || (!file_exists(&directory) && !file_create(&directory)))
	{
		success = FALSE;
	}

	return success;
}

static boolean enumerate_saved_game_files_start(
	unsigned short memory_unit)
{
	match_assert(THIS_FILE, 1636, memory_unit==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 1640, !saved_game_files_globals.enumeration_in_progress);

	if (file_reference_create_from_path(&saved_game_files_globals.mapfile, memory_unit_mapfiles[memory_unit], FALSE)
		&& file_create(&saved_game_files_globals.mapfile)
		&& file_open(&saved_game_files_globals.mapfile, FLAG(1)))
	{
		saved_game_files_globals.next_enumerated_profile_index = 0;
		saved_game_files_globals.enumeration_in_progress = TRUE;
	}
	else
	{
		error(_error_silent, "failed to create/open memory unit mapfile for memory unit #%d", memory_unit);
		saved_game_files_globals.next_enumerated_profile_index = NONE;
	}

	return saved_game_files_globals.enumeration_in_progress;
}

static boolean enumerate_saved_game_files_end(
	unsigned short memory_unit)
{
	match_assert(THIS_FILE, 1662, memory_unit==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 1664, saved_game_files_globals.enumeration_in_progress);

	if (!file_close(&saved_game_files_globals.mapfile))
	{
		error(_error_silent, "failed to close memory unit mapfile for memory unit #%d", memory_unit);
	}

	saved_game_files_globals.next_enumerated_profile_index = NONE;
	saved_game_files_globals.enumeration_in_progress = FALSE;

	return TRUE;
}

static boolean enumerate_saved_game_file(
	struct enumerated_saved_game_file *file)
{
	match_assert(THIS_FILE, 1850, (saved_game_files_globals.enumeration_in_progress) && (saved_game_files_globals.next_enumerated_profile_index >= 0));

	if (saved_game_files_globals.next_enumerated_profile_index < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
	{
		file->index = saved_game_files_globals.next_enumerated_profile_index++;
		return file_write(&saved_game_files_globals.mapfile, sizeof(*file), file);
	}

	error(_error_silent, "the maximum number of game files have already been enumerated (time to clean up your hard drive and/or memory cards)");

	return FALSE;
}

static boolean enumerate_mapfile_start(
	unsigned short memory_unit_index)
{
	match_assert(THIS_FILE, 1876, memory_unit_index==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 1880, !saved_game_files_globals.enumeration_in_progress);

	if (file_reference_create_from_path(&saved_game_files_globals.mapfile, memory_unit_mapfiles[memory_unit_index], FALSE)
		&& file_open(&saved_game_files_globals.mapfile, FLAG(0)))
	{
		if (file_get_eof(&saved_game_files_globals.mapfile) % sizeof(struct enumerated_saved_game_file))
		{
			error(_error_silent, "memory unit mapfile for memory unit #%d is possibly corrupt", memory_unit_index);
		}
		return TRUE;
	}

	error(_error_silent, "failed to open memory unit mapfile for memory unit #%d", memory_unit_index);

	return FALSE;
}

static boolean enumerate_mapfile_end(
	unsigned short memory_unit_index)
{
	boolean success;

	match_assert(THIS_FILE, 1909, memory_unit_index==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 1911, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 1912, memory_unit_index < NUMBER_OF_MEMORY_UNITS);

	success = file_close(&saved_game_files_globals.mapfile);
	if (!success)
	{
		error(_error_silent, "enumerate_mapfile_end FAILED on memory unit #%d", memory_unit_index);
	}

	return success;
}

static boolean enumerate_saved_game_file_from_mapfile(
	struct enumerated_saved_game_file *file)
{
	match_assert(THIS_FILE, 1932, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 1933, file);

	return file_read(&saved_game_files_globals.mapfile, sizeof(*file), file);
}

static long count_enumerated_profiles_in_mapfile(
	unsigned short memory_unit_index)
{
	unsigned long size;

	match_assert(THIS_FILE, 2137, memory_unit_index==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 2139, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 2140, memory_unit_index < NUMBER_OF_MEMORY_UNITS);

	if (file_reference_create_from_path(&saved_game_files_globals.mapfile, memory_unit_mapfiles[memory_unit_index], FALSE)
		&& file_get_size(&saved_game_files_globals.mapfile, &size))
	{
		return size / sizeof(struct enumerated_saved_game_file);
	}

	return 0;
}

static boolean saved_game_files_take_mapfile_mutex(
	void)
{
	return take_mutex(saved_game_files_globals.mapfile_mutex, SAVED_GAME_MUTEX_TIMEOUT);
}

static void saved_game_files_release_mapfile_mutex(
	void)
{
	release_mutex(saved_game_files_globals.mapfile_mutex);
}

static long build_saved_game_file_index(
	long type,
	long memory_unit,
	long n,
	boolean default_file,
	boolean checksum_valid)
{
	long index = ((((n & 0xfff) << 8) | (memory_unit & 0xff)) << 8) | (type & 0xf);

	if (default_file == TRUE)
	{
		index |= FLAG(_saved_game_file_index_default_file_bit);
	}
	if (checksum_valid == TRUE)
	{
		index |= FLAG(_saved_game_file_index_checksum_valid_bit);
	}

	return index;
}

void saved_game_files_initialize(
	void)
{
	if (!find_and_create_directory_if_necessary("z:\\saved"))
	{
		error(_error_silent, "failed to find/create '%s' directory", "z:\\saved");
	}
	if (!find_and_create_directory_if_necessary("z:\\saved\\player_profiles"))
	{
		error(_error_silent, "failed to find/create '%s' directory", "z:\\saved\\player_profiles");
	}
	if (!find_and_create_directory_if_necessary("z:\\saved\\player_profiles\\default_profile"))
	{
		error(_error_silent, "failed to find/create '%s' directory", "z:\\saved\\player_profiles\\default_profile");
	}
	if (!find_and_create_directory_if_necessary("z:\\saved\\playlists"))
	{
		error(_error_silent, "failed to find/create '%s' directory", "z:\\saved\\playlists");
	}
	if (!find_and_create_directory_if_necessary("z:\\saved\\playlists\\default_playlist"))
	{
		error(_error_silent, "failed to find/create '%s' directory", "z:\\saved\\playlists\\default_playlist");
	}
	if (!find_and_create_directory_if_necessary("z:\\saved\\recordings"))
	{
		error(_error_silent, "failed to find/create '%s' directory", "z:\\saved\\recordings");
	}
	if (!find_and_create_directory_if_necessary("z:\\saved\\recordings\\last_recording"))
	{
		error(_error_silent, "failed to find/create '%s' directory", "z:\\saved\\recordings\\last_recording");
	}

	csmemset(&saved_game_files_globals, 0, sizeof(saved_game_files_globals));
	saved_game_files_globals.memory_units_changed = TRUE;
	saved_game_files_globals.mutex = NULL;
	saved_game_files_globals.mapfile_mutex = NULL;

	if (create_mutex(&saved_game_files_globals.mutex) && create_mutex(&saved_game_files_globals.mapfile_mutex))
	{
		saved_game_files_globals.initialized = TRUE;
	}
	else
	{
		saved_game_files_globals.initialized = FALSE;
		match_vassert(THIS_FILE, 191, FALSE, "failed to initialize saved game files");
	}

	player_profiles_initialize();
	playlist_profiles_initialize();
}

long saved_game_file_find_profile_index_for_directory_path(
	char const *directory_path,
	short type)
{
	short memory_unit = _memory_unit_hard_drive;
	long profile_index = NONE;
	long length;

	match_assert(THIS_FILE, 1151, directory_path);

	length = csstrlen(directory_path);

	if (saved_game_files_take_mutex())
	{
		if (saved_game_files_take_mapfile_mutex())
		{
			long count = count_enumerated_profiles_in_mapfile(memory_unit);

			if (enumerate_mapfile_start(memory_unit))
			{
				long i;

				for (i = 0; i < count; i++)
				{
					struct enumerated_saved_game_file file;

					if (!enumerate_saved_game_file_from_mapfile(&file))
					{
						break;
					}

					if (file.type == type && !_strnicmp(directory_path, file.full_path, length))
					{
						profile_index = build_saved_game_file_index(type, memory_unit, i, file.default_file, file.checksum_valid);
						break;
					}
				}

				enumerate_mapfile_end(memory_unit);
			}

			saved_game_files_release_mapfile_mutex();
		}
		else
		{
			error(_error_silent, "failed to take mapfile mutex");
		}

		saved_game_files_release_mutex();
	}
	else
	{
		error(_error_silent, "failed to take save game files mutex");
	}

	return profile_index;
}

static short enumerate_default_playlist_profiles(
	void)
{
	short count = playlist_profile_number_of_default_profiles_on_disk();
	long string_list_index = tag_loaded('ustr', "ui\\default_multiplayer_game_setting_names");
	short i = 0;

	if (string_list_index != NONE)
	{
		for (; i < count; i++)
		{
			wchar_t const *name = unicode_string_list_get_string(string_list_index, i);
			char path[MAXIMUM_SAVED_GAME_PATH_LENGTH];
			struct file_reference file_ref;

			_snprintf(path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "z:\\saved\\playlists\\default_playlist\\%02d\\blam.lst", i);
			if (file_reference_create_from_path(&file_ref, path, FALSE) && file_exists(&file_ref))
			{
				struct enumerated_saved_game_file file = { 0 };

				csstrncpy(file.full_path, path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1);
				file.full_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';
				ustrncpy(file.display_name, name, MAXIMUM_SAVED_GAME_NAME_LENGTH - 1);
				file.display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH - 1] = 0;
				file.type = _saved_game_file_type_playlist_profile;
				file.default_file = TRUE;

				if (file_open(&file_ref, FLAG(0)))
				{
					byte block[SAVED_GAME_FILE_BLOCK_SIZE];

					if (file_read(&file_ref, SAVED_GAME_FILE_BLOCK_SIZE, block))
					{
						byte checksum[SAVED_GAME_FILE_CHECKSUM_SIZE];

						saved_game_file_generate_checksum(block, sizeof(struct game_variant), checksum);
						if (!csmemcmp(checksum, block + sizeof(struct game_variant), SAVED_GAME_FILE_CHECKSUM_SIZE))
						{
							file.checksum_valid = TRUE;
						}
						else
						{
							error(_error_silent, "checksum validation failed for '%s'", file.full_path);
						}
					}
					else
					{
						error(_error_silent, "failed to read saved game variant file to verify checksum");
					}

					if (!file_close(&file_ref))
					{
						error(_error_silent, "failed to close saved game variant file after verifying checksum");
					}
				}
				else
				{
					error(_error_silent, "failed to open saved game variant file to verify checksum");
				}

				if (!enumerate_saved_game_file(&file))
				{
					error(_error_silent, "failed to enumerate default playlist file '%s'", path);
					break;
				}
			}
		}
	}
	else
	{
		error(_error_silent, "failed to enumerate default playlist files because their name string list tag was not loaded");
	}

	return i;
}

static short enumerate_default_player_profiles(
	void)
{
	long string_list_index = tag_loaded('ustr', "ui\\shell\\strings\\default_player_profile_names");
	short i = 0;

	if (string_list_index != NONE)
	{
		for (; i < NUMBER_OF_DEFAULT_PLAYER_PROFILES; i++)
		{
			wchar_t const *name = unicode_string_list_get_string(string_list_index, i);
			char path[MAXIMUM_SAVED_GAME_PATH_LENGTH];
			struct file_reference file_ref;

			_snprintf(path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "z:\\saved\\player_profiles\\default_profile\\%02d.sav", i);
			if (file_reference_create_from_path(&file_ref, path, FALSE) && file_exists(&file_ref))
			{
				struct enumerated_saved_game_file file = { 0 };

				csstrncpy(file.full_path, path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1);
				file.full_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';
				ustrncpy(file.display_name, name, MAXIMUM_SAVED_GAME_NAME_LENGTH - 1);
				file.display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH - 1] = 0;
				file.type = _saved_game_file_type_player_profile;
				file.default_file = TRUE;

				if (file_open(&file_ref, FLAG(0)))
				{
					byte block[SAVED_GAME_FILE_BLOCK_SIZE];

					if (file_read(&file_ref, SAVED_GAME_FILE_BLOCK_SIZE, block))
					{
						byte checksum[SAVED_GAME_FILE_CHECKSUM_SIZE];

						saved_game_file_generate_checksum(block, sizeof(struct player_profile), checksum);
						if (!csmemcmp(checksum, block + sizeof(struct player_profile), SAVED_GAME_FILE_CHECKSUM_SIZE))
						{
							file.checksum_valid = TRUE;
						}
						else
						{
							error(_error_silent, "checksum validation failed for '%s'", file.full_path);
						}
					}
					else
					{
						error(_error_silent, "failed to read saved game player profile file to verify checksum");
					}

					if (!file_close(&file_ref))
					{
						error(_error_silent, "failed to close saved game player profile file after verifying checksum");
					}
				}
				else
				{
					error(_error_silent, "failed to open saved game player profile file to verify checksum");
				}

				if (!enumerate_saved_game_file(&file))
				{
					error(_error_silent, "failed to enumerate default player profile file '%s'", path);
					break;
				}
			}
		}
	}
	else
	{
		error(_error_silent, "failed to enumerate default player profile files because their name string list tag was not loaded");
	}

	return i;
}

static boolean get_nth_entry_in_mapfile(
	unsigned short memory_unit_index,
	unsigned short n,
	struct enumerated_saved_game_file *file)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 1952, memory_unit_index==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 1954, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 1955, (memory_unit_index < NUMBER_OF_MEMORY_UNITS) && (file != NULL));

	if (saved_game_files_take_mapfile_mutex())
	{
		if (file_reference_create_from_path(&saved_game_files_globals.mapfile, memory_unit_mapfiles[memory_unit_index], FALSE)
			&& file_open(&saved_game_files_globals.mapfile, FLAG(0)))
		{
			unsigned long size = file_get_eof(&saved_game_files_globals.mapfile);
			unsigned long offset = n * sizeof(struct enumerated_saved_game_file);

			if (size % sizeof(struct enumerated_saved_game_file))
			{
				error(_error_silent, "memory unit mapfile for memory unit #%d is possibly corrupt", memory_unit_index);
			}

			if (offset + sizeof(struct enumerated_saved_game_file) <= size)
			{
				if (file_set_position(&saved_game_files_globals.mapfile, offset)
					&& file_read(&saved_game_files_globals.mapfile, sizeof(*file), file))
				{
					success = TRUE;
				}
				else
				{
					success = FALSE;
					error(_error_silent, "failed to retrieve entry #%d from memory unit mapfile (#%d)", n, memory_unit_index);
				}
			}
			else
			{
				error(_error_silent, "invalid profile index (#%d) into memory unit #%d specified", n, memory_unit_index);
			}

			if (!file_close(&saved_game_files_globals.mapfile))
			{
				error(_error_silent, "failed to close memory unit mapfile for memory unit #%d", memory_unit_index);
				success = FALSE;
			}
		}
		else
		{
			error(_error_silent, "failed to open memory unit mapfile for memory unit #%d", memory_unit_index);
		}

		saved_game_files_release_mapfile_mutex();
	}
	else
	{
		error(_error_silent, "failed to take mapfile mutex");
	}

	return success;
}

static boolean set_nth_entry_in_mapfile(
	unsigned short memory_unit_index,
	unsigned short n,
	struct enumerated_saved_game_file *file)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 2011, memory_unit_index==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 2013, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 2014, (memory_unit_index < NUMBER_OF_MEMORY_UNITS) && (file != NULL));

	if (saved_game_files_take_mapfile_mutex())
	{
		if (file_reference_create_from_path(&saved_game_files_globals.mapfile, memory_unit_mapfiles[memory_unit_index], FALSE)
			&& file_open(&saved_game_files_globals.mapfile, FLAG(1)))
		{
			unsigned long size = file_get_eof(&saved_game_files_globals.mapfile);
			unsigned long offset = n * sizeof(struct enumerated_saved_game_file);

			if (size % sizeof(struct enumerated_saved_game_file))
			{
				error(_error_silent, "memory unit mapfile for memory unit #%d is possibly corrupt", memory_unit_index);
			}

			if (offset + sizeof(struct enumerated_saved_game_file) <= size)
			{
				if (file_set_position(&saved_game_files_globals.mapfile, offset)
					&& file_write(&saved_game_files_globals.mapfile, sizeof(*file), file))
				{
					success = TRUE;
				}
				else
				{
					success = FALSE;
					error(_error_silent, "failed to update entry #%d from memory unit mapfile (#%d)", n, memory_unit_index);
				}
			}
			else
			{
				error(_error_silent, "invalid profile index (#%d) into memory unit #%d specified", n, memory_unit_index);
			}

			if (!file_close(&saved_game_files_globals.mapfile))
			{
				error(_error_silent, "failed to close memory unit mapfile for memory unit #%d", memory_unit_index);
				success = FALSE;
			}
		}
		else
		{
			error(_error_silent, "failed to open memory unit mapfile for memory unit #%d", memory_unit_index);
		}

		saved_game_files_release_mapfile_mutex();
	}
	else
	{
		error(_error_silent, "failed to take mapfile mutex");
	}

	return success;
}

static boolean append_entry_to_mapfile(
	unsigned short memory_unit_index,
	struct enumerated_saved_game_file *file,
	long *profile_index)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 2074, memory_unit_index==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 2076, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 2077, (memory_unit_index < NUMBER_OF_MEMORY_UNITS) && (file != NULL) && (profile_index != NULL));

	if (saved_game_files_take_mapfile_mutex())
	{
		if (file_reference_create_from_path(&saved_game_files_globals.mapfile, memory_unit_mapfiles[memory_unit_index], FALSE)
			&& file_open(&saved_game_files_globals.mapfile, FLAG(1)))
		{
			unsigned long size = file_get_eof(&saved_game_files_globals.mapfile);
			long count = size / sizeof(struct enumerated_saved_game_file);
			unsigned long offset = count * sizeof(struct enumerated_saved_game_file);

			if (count < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
			{
				if (size % sizeof(struct enumerated_saved_game_file))
				{
					error(_error_silent, "memory unit mapfile for memory unit #%d is possibly corrupt", memory_unit_index);
				}

				if (file_set_position(&saved_game_files_globals.mapfile, offset)
					&& file_write(&saved_game_files_globals.mapfile, sizeof(*file), file))
				{
					success = TRUE;
					*profile_index = count;
				}
				else
				{
					success = FALSE;
					error(_error_silent, "failed to append entry to memory unit mapfile (#%d)", memory_unit_index);
				}
			}
			else
			{
				error(_error_silent, "can't add new entry to memory unit mapfile because the maximum number of profiles have already been added");
			}

			if (!file_close(&saved_game_files_globals.mapfile))
			{
				error(_error_silent, "failed to close memory unit mapfile for memory unit #%d", memory_unit_index);
				success = FALSE;
			}
		}
		else
		{
			error(_error_silent, "failed to open memory unit mapfile for memory unit #%d", memory_unit_index);
		}

		saved_game_files_release_mapfile_mutex();
	}
	else
	{
		error(_error_silent, "failed to take mapfile mutex");
	}

	return success;
}

static boolean remove_nth_entry_in_mapfile(
	unsigned short memory_unit_index,
	unsigned short n)
{
	unsigned long offset = n * sizeof(struct enumerated_saved_game_file);
	boolean success = FALSE;

	match_assert(THIS_FILE, 2163, memory_unit_index==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 2165, !saved_game_files_globals.enumeration_in_progress);
	match_assert(THIS_FILE, 2166, memory_unit_index < NUMBER_OF_MEMORY_UNITS);

	if (saved_game_files_take_mapfile_mutex())
	{
		unsigned long size;

		if (file_reference_create_from_path(&saved_game_files_globals.mapfile, memory_unit_mapfiles[memory_unit_index], FALSE)
			&& file_get_size(&saved_game_files_globals.mapfile, &size)
			&& size >= offset + sizeof(struct enumerated_saved_game_file)
			&& file_open(&saved_game_files_globals.mapfile, FLAG(0) | FLAG(1)))
		{
			success = file_set_position(&saved_game_files_globals.mapfile, offset);
			if (success == TRUE)
			{
				unsigned long source;

				for (source = offset + sizeof(struct enumerated_saved_game_file); source < size; source += sizeof(struct enumerated_saved_game_file))
				{
					struct enumerated_saved_game_file file;

					if (!(file_read_from_position(&saved_game_files_globals.mapfile, source, sizeof(file), &file)
						&& file_write_to_position(&saved_game_files_globals.mapfile, offset, sizeof(file), &file)))
					{
						error(_error_silent, "failed to update memory unit mapfile after removing an enumerated file");
						success = FALSE;
						break;
					}
					offset += sizeof(struct enumerated_saved_game_file);
				}
			}

			if (success)
			{
				success = file_set_eof(&saved_game_files_globals.mapfile, size - sizeof(struct enumerated_saved_game_file));
			}

			if (!file_close(&saved_game_files_globals.mapfile))
			{
				error(_error_silent, "failed to close memory unit map file");
				success = FALSE;
			}
		}

		saved_game_files_release_mapfile_mutex();
	}
	else
	{
		error(_error_silent, "failed to take mapfile mutex");
	}

	return success;
}

wchar_t *saved_game_file_get_display_name(
	long index)
{
	static wchar_t display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH];
	long memory_unit = SAVED_GAME_FILE_INDEX_MEMORY_UNIT(index);
	long n = SAVED_GAME_FILE_INDEX_NUMBER(index);

	match_assert(THIS_FILE, 299, memory_unit==_memory_unit_hard_drive);

	display_name[0] = 0;

	if (memory_unit >= 0 && memory_unit < NUMBER_OF_MEMORY_UNITS
		&& n >= 0 && n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
	{
		struct enumerated_saved_game_file file;

		if (get_nth_entry_in_mapfile(memory_unit, (unsigned short)n, &file))
		{
			ustrncpy(display_name, file.display_name, MAXIMUM_SAVED_GAME_NAME_LENGTH - 1);
			display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH - 1] = 0;
		}
	}
	else
	{
		error(_error_silent, "invalid saved game file index");
	}

	return display_name;
}

boolean delete_enumerated_saved_game_file(
	long index)
{
	boolean success = FALSE;

	if (saved_game_files_globals.memory_units_changed)
	{
		error(_error_silent, "failed to delete saved game file because memory units have been inserted/removed");
	}
	else
	{
		long type = SAVED_GAME_FILE_INDEX_TYPE(index);
		long memory_unit = SAVED_GAME_FILE_INDEX_MEMORY_UNIT(index);
		long n = SAVED_GAME_FILE_INDEX_NUMBER(index);

		match_assert(THIS_FILE, 495, memory_unit==_memory_unit_hard_drive);

		if (type >= 0 && type < NUMBER_OF_SAVED_GAME_FILE_TYPES
			&& memory_unit >= 0 && memory_unit < NUMBER_OF_MEMORY_UNITS
			&& n >= 0 && n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
		{
			struct enumerated_saved_game_file file;

			if (get_nth_entry_in_mapfile(memory_unit, (unsigned short)n, &file))
			{
				char drive[UNTITLED_DRIVE_LENGTH] = "";

				success = memory_unit_mount(memory_unit);
				if (success)
				{
					if (!(index & FLAG(_saved_game_file_index_default_file_bit)))
					{
						if (XDeleteSaveGame(wide_to_ascii(memory_unit_drives[memory_unit], drive, sizeof(drive)), file.display_name) != ERROR_SUCCESS)
						{
							error(_error_silent, "XDeleteSaveGame() failed... ghost meta data likely");
							success = FALSE;
						}
					}

					if (!remove_nth_entry_in_mapfile(memory_unit, (unsigned short)n))
					{
						error(_error_silent, "remove_nth_entry_in_mapfile() failed");
						success = FALSE;
					}

					memory_unit_unmount(memory_unit);
				}
				else
				{
					error(_error_silent, "failed to mount memory unit #%d", memory_unit);
				}
			}
			else
			{
				error(_error_silent, "get_nth_entry_in_mapfile() failed in delete_enumerated_saved_game_file()");
			}
		}
		else
		{
			error(_error_silent, "delete_enumerated_saved_game_file() failed because the game file index was invalid");
		}
	}

	return success;
}

boolean saved_game_file_open(
	struct file_reference *saved_game_file,
	long index)
{
	long type = SAVED_GAME_FILE_INDEX_TYPE(index);
	long memory_unit = SAVED_GAME_FILE_INDEX_MEMORY_UNIT(index);
	long n = SAVED_GAME_FILE_INDEX_NUMBER(index);
	struct enumerated_saved_game_file file;

	match_assert(THIS_FILE, 570, memory_unit==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 573, saved_game_file);
	match_assert(THIS_FILE, 574, (type >= 0) && (type < NUMBER_OF_SAVED_GAME_FILE_TYPES));
	match_assert(THIS_FILE, 575, (memory_unit >= 0) && (memory_unit < NUMBER_OF_MEMORY_UNITS));
	match_assert(THIS_FILE, 576, (n >= 0) && (n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT));

	if (get_nth_entry_in_mapfile(memory_unit, (unsigned short)n, &file)
		&& file_reference_create_from_path(saved_game_file, file.full_path, FALSE)
		&& memory_unit == _memory_unit_hard_drive
		&& file_open(saved_game_file, FLAG(0) | FLAG(1)))
	{
		return TRUE;
	}

	return FALSE;
}

boolean synchronize_metadata_display_name_with_profile_name(
	long index,
	wchar_t const *game_display_name)
{
	boolean success = TRUE;
	long type = SAVED_GAME_FILE_INDEX_TYPE(index);
	long memory_unit = SAVED_GAME_FILE_INDEX_MEMORY_UNIT(index);
	long n = SAVED_GAME_FILE_INDEX_NUMBER(index);
	struct enumerated_saved_game_file file;

	match_assert(THIS_FILE, 767, memory_unit==_memory_unit_hard_drive);
	match_assert(THIS_FILE, 770, (type >= 0) && (type < NUMBER_OF_SAVED_GAME_FILE_TYPES));
	match_assert(THIS_FILE, 771, (memory_unit >= 0) && (memory_unit < NUMBER_OF_MEMORY_UNITS));
	match_assert(THIS_FILE, 772, (n >= 0) && (n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT));
	match_assert(THIS_FILE, 774, ustrlen(game_display_name)<MAXIMUM_SAVED_GAME_NAME_LENGTH);

	if (get_nth_entry_in_mapfile(memory_unit, (unsigned short)n, &file))
	{
		if (game_display_name && *game_display_name && ustrcmp(file.display_name, game_display_name))
		{
			if (memory_unit_mount(memory_unit))
			{
				char drive[UNTITLED_DRIVE_LENGTH] = "";
				char directory_path[MAXIMUM_SAVED_GAME_PATH_LENGTH] = "";

				if (XCreateSaveGame(wide_to_ascii(memory_unit_drives[memory_unit], drive, sizeof(drive)), game_display_name, CREATE_NEW, 0, directory_path, sizeof(directory_path)) == ERROR_SUCCESS)
				{
					char new_path[MAXIMUM_SAVED_GAME_PATH_LENGTH];

					switch (file.type)
					{
					default:
						match_assert(THIS_FILE, 828, !"unknown enumerated file type");
						success = FALSE;
						break;

					case _saved_game_file_type_playlist_profile:
						_snprintf(new_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "%s%s", directory_path, "blam.lst");
						new_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';
						success = CopyFileA(file.full_path, new_path, TRUE);
						break;

					case _saved_game_file_type_player_profile:
						_snprintf(new_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "%s%s", directory_path, "blam.sav");
						new_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';
						success = CopyFileA(file.full_path, new_path, TRUE);
						if (success == TRUE)
						{
							char old_game_state_persistant_storage_path[MAXIMUM_SAVED_GAME_PATH_LENGTH];
							char *filename;

							csstrncpy(old_game_state_persistant_storage_path, file.full_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1);
							old_game_state_persistant_storage_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';
							filename = strstr(old_game_state_persistant_storage_path, "blam.sav");
							if (filename)
							{
								char new_game_state_persistant_storage_path[MAXIMUM_SAVED_GAME_PATH_LENGTH];

								*filename = '\0';
								csstrncat(old_game_state_persistant_storage_path, game_state_get_persistent_storage_filename(), MAXIMUM_SAVED_GAME_PATH_LENGTH - 1);
								old_game_state_persistant_storage_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';
								_snprintf(new_game_state_persistant_storage_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "%s%s", directory_path, game_state_get_persistent_storage_filename());
								success = CopyFileA(old_game_state_persistant_storage_path, new_game_state_persistant_storage_path, TRUE);
							}
							else
							{
								success = FALSE;
							}
						}
						break;
					}

					if (success == TRUE)
					{
						if (XDeleteSaveGame(drive, file.display_name) != ERROR_SUCCESS)
						{
							error(_error_silent, "XDeleteSaveGame() failed to delete old saved game metadata in rename_metadata_display_name()");
						}
						csstrncpy(file.full_path, new_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1);
						file.full_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';
						ustrncpy(file.display_name, game_display_name, MAXIMUM_SAVED_GAME_NAME_LENGTH - 1);
						file.display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH - 1] = 0;
						if (!set_nth_entry_in_mapfile(memory_unit, (unsigned short)n, &file))
						{
							error(_error_silent, "failed to update memory unit mapfile after renaming saved game metadata");
						}
					}
					else if (!success)
					{
						if (XDeleteSaveGame(drive, game_display_name) != ERROR_SUCCESS)
						{
							error(_error_silent, "XDeleteSaveGame() failed to delete empty saved game metadata in rename_metadata_display_name()");
						}
					}
				}
				else
				{
					error(_error_silent, "XCreateSaveGame() failed in synchronize_metadata_display_name_with_profile_name() (maybe the name is already in use?)");
				}
			}
			else
			{
				error(_error_silent, "failed to mount memory unit #%d", memory_unit);
			}
		}
	}
	else
	{
		error(_error_silent, "get_nth_entry_in_mapfile() failed");
	}

	return success;
}

boolean saved_game_file_get_path_to_enclosing_directory(
	long index,
	char *full_path)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 902, full_path);

	full_path[0] = '\0';

	if (index != NONE)
	{
		long memory_unit = SAVED_GAME_FILE_INDEX_MEMORY_UNIT(index);
		long n = SAVED_GAME_FILE_INDEX_NUMBER(index);

		match_assert(THIS_FILE, 912, memory_unit==_memory_unit_hard_drive);

		if (memory_unit >= 0 && memory_unit < NUMBER_OF_MEMORY_UNITS
			&& n >= 0 && n < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
		{
			struct enumerated_saved_game_file file;

			if (get_nth_entry_in_mapfile(memory_unit, (unsigned short)n, &file))
			{
				char const *filename;
				char *end;

				if (file.type == _saved_game_file_type_player_profile)
				{
					filename = "blam.sav";
				}
				else if (file.type == _saved_game_file_type_playlist_profile)
				{
					filename = "blam.lst";
				}
				else
				{
					error(_error_silent, "unknown saved game file type");
					filename = NULL;
				}

				if (filename)
				{
					csstrncpy(full_path, file.full_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1);
					full_path[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = '\0';
					end = strstr(full_path, filename);
					if (end)
					{
						*end = '\0';
						success = TRUE;
					}
					else
					{
						error(_error_silent, "player profile pathname doesn't appear to be valid");
						full_path[0] = '\0';
					}
				}
			}
			else
			{
				error(_error_silent, "unable to locate the specified player profile file in memory unit mapfile");
			}
		}
		else
		{
			error(_error_silent, "invalid saved game file index");
		}
	}

	return success;
}

static short enumerate_default_profiles(
	void)
{
	short count = enumerate_default_playlist_profiles();

	return count + enumerate_default_player_profiles();
}

void saved_game_files_delete_all_custom_profiles(
	void)
{
	long count = 0;
	unsigned long memory_unit;

	for (memory_unit = 0; memory_unit <= _memory_unit_hard_drive; memory_unit++)
	{
		if (enumerate_saved_game_files_start(memory_unit))
		{
			if (memory_unit_mount(memory_unit))
			{
				char drive[UNTITLED_DRIVE_LENGTH] = "";
				XGAME_FIND_DATA find_data;
				HANDLE find_handle;

				find_handle = XFindFirstSaveGame(wide_to_ascii(memory_unit_drives[memory_unit], drive, sizeof(drive)), &find_data);
				if (find_handle != INVALID_HANDLE_VALUE)
				{
					do
					{
						if (count >= MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
						{
							break;
						}

						if (XDeleteSaveGame(drive, find_data.szSaveGameName) != ERROR_SUCCESS)
						{
							error(_error_silent, "XDeleteSaveGame() failed to delete profile");
						}
					}
					while ((boolean)XFindNextSaveGame(find_handle, &find_data));

					if (!XFindClose(find_handle))
					{
						error(_error_silent, "XFindClose() failed");
					}
				}

				count += enumerate_default_profiles();
			}

			enumerate_saved_game_files_end(memory_unit);
		}
	}
}

static void enumerate_memory_units(
	void)
{
	unsigned long memory_unit;
	long count;

	for (memory_unit = 0, count = 0; memory_unit <= _memory_unit_hard_drive; memory_unit++)
	{
		if (saved_game_files_take_mutex())
		{
			if (enumerate_saved_game_files_start(memory_unit))
			{
				if (memory_unit_mount(memory_unit))
				{
					char drive[UNTITLED_DRIVE_LENGTH] = "";
					XGAME_FIND_DATA find_data;
					HANDLE find_handle;

					find_handle = XFindFirstSaveGame(wide_to_ascii(memory_unit_drives[memory_unit], drive, sizeof(drive)), &find_data);
					if (find_handle != INVALID_HANDLE_VALUE)
					{
						do
						{
							if (count >= MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
							{
								break;
							}
							else
							{
								struct enumerated_saved_game_file file = { 0 };
								struct file_reference file_ref;
								unsigned short size;

								if (_snprintf(file.full_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "%s%s", find_data.szSaveGameDirectory, "blam.sav") > 0
									&& file_reference_create_from_path(&file_ref, file.full_path, FALSE)
									&& file_exists(&file_ref))
								{
									file.type = _saved_game_file_type_player_profile;
									size = sizeof(struct player_profile);
								}
								else if (_snprintf(file.full_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "%s%s", find_data.szSaveGameDirectory, "blam.lst") > 0
									&& file_reference_create_from_path(&file_ref, file.full_path, FALSE)
									&& file_exists(&file_ref))
								{
									file.type = _saved_game_file_type_playlist_profile;
									size = sizeof(struct game_variant);
								}
								else
								{
									wchar_t message[MAXIMUM_SAVED_GAME_PATH_LENGTH];

									usnprintf(message, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, L"random crap found by XFindNextSaveGame(): display name= '%s' path= '%hs'",
										find_data.szSaveGameName, find_data.wfd.cFileName);
									message[MAXIMUM_SAVED_GAME_PATH_LENGTH - 1] = 0;
									error(_error_silent, wide_to_ascii(message, (char *)message, sizeof(message)));
									file.type = NONE;
								}

								if (file.type != NONE)
								{
									ustrncpy(file.display_name, find_data.szSaveGameName, MAXIMUM_SAVED_GAME_NAME_LENGTH - 1);
									file.display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH - 1] = 0;

#ifdef DEBUG
									if (file_open(&file_ref, FLAG(0) | FLAG(1)))
#else
									if (file_open(&file_ref, FLAG(0)))
#endif
									{
										byte block[SAVED_GAME_FILE_BLOCK_SIZE];

										if (file_read(&file_ref, SAVED_GAME_FILE_BLOCK_SIZE, block))
										{
											byte checksum[SAVED_GAME_FILE_CHECKSUM_SIZE];

											saved_game_file_generate_checksum(block, size, checksum);
											if (!csmemcmp(checksum, block + size, SAVED_GAME_FILE_CHECKSUM_SIZE))
											{
												file.checksum_valid = TRUE;
											}
											else
											{
#ifdef DEBUG
												unsigned long crc;

#endif
												error(_error_silent, "checksum validation failed for '%s'", file.full_path);
#ifdef DEBUG
												crc_new(&crc);
												crc_checksum_buffer(&crc, block, size);
												if (!csmemcmp(&crc, block + size, sizeof(crc)))
												{
													error(_error_silent, "checksum validation matched old-style crc; updating saved game file '%s'", file.full_path);
													csmemcpy(block + size, checksum, SAVED_GAME_FILE_CHECKSUM_SIZE);
													if (file_set_position(&file_ref, 0) && file_write(&file_ref, SAVED_GAME_FILE_BLOCK_SIZE, block))
													{
														file.checksum_valid = TRUE;
													}
												}
#endif
											}
										}
										else
										{
											error(_error_silent, "failed to read saved game file to verify checksum");
										}

										if (!file_close(&file_ref))
										{
											error(_error_silent, "failed to close saved game file after verifying checksum");
										}
									}
									else
									{
										error(_error_silent, "failed to open saved game file to verify checksum");
									}

									if (!enumerate_saved_game_file(&file))
									{
										break;
									}

									count++;
								}
							}
						}
						while ((boolean)XFindNextSaveGame(find_handle, &find_data));

						if (!XFindClose(find_handle))
						{
							error(_error_silent, "XFindClose() failed");
						}
					}

					count += enumerate_default_profiles();
				}

				enumerate_saved_game_files_end(memory_unit);
			}

			saved_game_files_release_mutex();
		}
	}

	saved_game_files_globals.memory_units_changed = FALSE;
}

void saved_game_files_enumerate_available_to_local_player_index(
	short player_index,
	unsigned short saved_game_file_type,
	unsigned short *number_of_profiles,
	long *player_profile_indices,
	boolean include_default_profiles)
{
	short memory_unit = _memory_unit_hard_drive;
	long count;
	match_assert(THIS_FILE, 236, ((player_index==NONE) || ((player_index>=0) && (player_index<MAXIMUM_GAMEPADS))) && (saved_game_file_type<NUMBER_OF_SAVED_GAME_FILE_TYPES) && (number_of_profiles != NULL) && (player_profile_indices != NULL));

	if (saved_game_files_take_mutex())
	{
		long number_of_profiles_in_mapfile;

		if (saved_game_files_globals.memory_units_changed)
		{
			enumerate_memory_units();
		}

		number_of_profiles_in_mapfile = count_enumerated_profiles_in_mapfile(memory_unit);
		count = 0;

		if (saved_game_files_take_mapfile_mutex())
		{
			if (enumerate_mapfile_start(memory_unit))
			{
				long i;

				for (i = 0; count < *number_of_profiles && i < number_of_profiles_in_mapfile; i++)
				{
					struct enumerated_saved_game_file file;

					if (!enumerate_saved_game_file_from_mapfile(&file))
					{
						break;
					}

					if (file.type == saved_game_file_type && (include_default_profiles == TRUE || !file.default_file))
					{
						player_profile_indices[count++] = build_saved_game_file_index(saved_game_file_type, memory_unit, i, file.default_file, file.checksum_valid);
					}
				}

				enumerate_mapfile_end(memory_unit);
			}

			saved_game_files_release_mapfile_mutex();
		}
		else
		{
			error(_error_silent, "failed to take mapfile mutex");
		}

		saved_game_files_release_mutex();
	}
	else
	{
		error(_error_silent, "failed to take saved game files mutex");
	}

	*number_of_profiles = (unsigned short)count;
}

long create_enumerated_saved_game_file(
	unsigned short saved_game_file_type,
	short local_player_index,
	wchar_t const *display_name)
{
	long result = NONE;
	short status;

	match_assert(THIS_FILE, 332, (saved_game_file_type<NUMBER_OF_SAVED_GAME_FILE_TYPES) && ((local_player_index==NONE) || (local_player_index<MAXIMUM_GAMEPADS)) && (display_name != NULL));

	if (saved_game_files_globals.memory_units_changed)
	{
		enumerate_memory_units();
	}

	status = saved_game_perform_file_system_checks();
	switch (status)
	{
	case _file_system_check_too_many_files:
		display_error_abort_to_dashboard_deferred(34, TRUE);
		break;

	case _file_system_check_not_enough_space:
		display_error_abort_to_dashboard_deferred(33, TRUE);
		break;
	}

	if (status == _file_system_check_ok)
	{
		short memory_unit = _memory_unit_hard_drive;
		long count = count_enumerated_profiles_in_mapfile(memory_unit);

		if (count < MAXIMUM_ENUMERATED_SAVED_GAME_FILES_ANY_TYPE_PER_MEMORY_UNIT)
		{
			char drive[UNTITLED_DRIVE_LENGTH] = "";
			char directory_path[MAXIMUM_SAVED_GAME_PATH_LENGTH] = "";

			if (XCreateSaveGame(wide_to_ascii(memory_unit_drives[memory_unit], drive, sizeof(drive)), display_name, CREATE_NEW, 0, directory_path, sizeof(directory_path)) == ERROR_SUCCESS)
			{
				struct enumerated_saved_game_file file = { 0 };
				unsigned short size;
				boolean success = FALSE;

				ustrncpy(file.display_name, display_name, MAXIMUM_SAVED_GAME_NAME_LENGTH - 1);
				file.type = saved_game_file_type;
				file.display_name[MAXIMUM_SAVED_GAME_NAME_LENGTH - 1] = 0;
				file.index = (short)count;
				file.default_file = FALSE;
				file.checksum_valid = FALSE;

				switch (saved_game_file_type)
				{
				default:
					file.type = NONE;
					break;

				case _saved_game_file_type_playlist_profile:
					_snprintf(file.full_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "%s%s", directory_path, "blam.lst");
					size = sizeof(struct game_variant);
					break;

				case _saved_game_file_type_player_profile:
					_snprintf(file.full_path, MAXIMUM_SAVED_GAME_PATH_LENGTH - 1, "%s%s", directory_path, "blam.sav");
					size = sizeof(struct player_profile);
					game_state_create_persistent_storage(directory_path);
					break;
				}

				if (file.type != NONE)
				{
					struct file_reference file_ref;

					if (file_reference_create_from_path(&file_ref, file.full_path, FALSE) && file_create(&file_ref))
					{
						long profile_index;

						if (file_open(&file_ref, FLAG(1)))
						{
							byte block[SAVED_GAME_FILE_BLOCK_SIZE];

							csmemset(block, 0, sizeof(block));
							saved_game_file_generate_checksum(block, size, block + size);
							if (file_write(&file_ref, SAVED_GAME_FILE_BLOCK_SIZE, block))
							{
								file.checksum_valid = TRUE;
							}
							if (!file_close(&file_ref))
							{
								error(_error_silent, "file_close() failed in create_enumerated_saved_game_file()");
							}
						}
						else
						{
							error(_error_silent, "failed to write blank saved game file block to disk");
						}

						if (append_entry_to_mapfile(memory_unit, &file, &profile_index))
						{
							match_assert(THIS_FILE, 434, profile_index == file.index);
							result = build_saved_game_file_index(saved_game_file_type, memory_unit, file.index, file.default_file, file.checksum_valid);
							success = TRUE;
						}
						else
						{
							error(_error_silent, "append_entry_to_mapfile() failed; deleting newly created meta data");
						}
					}
					else
					{
						error(_error_silent, "failed to create empty saved game file '%s'", file.full_path);
					}
				}

				if (!success)
				{
					if (XDeleteSaveGame(wide_to_ascii(memory_unit_drives[memory_unit], drive, sizeof(drive)), display_name) != ERROR_SUCCESS)
					{
						error(_error_silent, "XDeleteSaveGame() failed... ghost meta data likely");
					}
				}
			}
			else
			{
				error(_error_silent, "XCreateSaveGame() failed to create meta data for a new saved game file");
			}
		}
		else
		{
			error(_error_silent, "failed to create new saved game file because there are already the maximum number of game files on the hard drive");
			display_error_deferred(36, NONE, TRUE, FALSE);
		}
	}

	return result;
}

void enumerate_memory_units_test(
	void)
{
	enumerate_memory_units();
}
