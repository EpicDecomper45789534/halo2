#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_files_windows.h"
#ifndef TAG_BUILD
#include "cache/cache_file_verification.h"
#include "cache/map_file_validation.h"
#include "cache/tnp_cache_engine.h"
#endif
#include "cache/texture_cache.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#ifndef TAG_BUILD
#include "game/game.h"
#endif
#include "main/console.h"
#include "main/game_preferences.h"
#ifndef TAG_BUILD
#include "main/levels.h"
#include "main/main.h"
#include "main/map_manager.h"
#include "main/multiplayer_map_names.h"
#include "math/crypto_windows.h"
#endif
#include "memory/crc.h"
#ifndef TAG_BUILD
#include "networking/logic/network_session_interface.h"
#endif
#include "networking/network_event.h"
#ifndef TAG_BUILD
#include "networking/online/online_cheater.h"
#endif
#include "shell/shell.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\cache_files_windows.cpp"

enum
{
	k_cache_file_multiplayer_maximum_size = 0x5000000,
	k_cache_file_single_player_maximum_size = 0x40000000,
	k_cache_file_ui_maximum_size = 0x6400000,
	k_cache_file_multiplayer_shared_maximum_size = 0xDC00000,
	k_cache_file_single_player_shared_maximum_size = 0x40000000
};

#ifndef TAG_BUILD

enum
{
	CACHE_FILE_PAGE_SIZE = 128,
	CACHE_FILE_PAGE_SIZE_MASK = CACHE_FILE_PAGE_SIZE - 1,

	k_current_map_geometry_max_size = 0x4000000,
	k_shared_map_geometry_alignment = 8192,

	k_maximum_failed_maps_count = 8,
	k_copy_polls_before_next_file = 10
};

/* the maps whose resources others use; they stay open. The names of all shared_map_file functions are ours. */
enum e_shared_map_file_index
{
	_shared_map_file_multiplayer = 0,
	_shared_map_file_single_player,
	_shared_map_file_ui,
	k_shared_map_files_count,
	k_no_shared_map_file_index = NONE
};

enum e_cache_copy_state
{
	_cache_copy_state_idle = 0,
	_cache_copy_state_create_source_file,
	_cache_copy_state_verify_create_source_file,
	_cache_copy_state_read_dvd_header,
	_cache_copy_state_verify_read_dvd_header,
	_cache_copy_state_get_dvd_file_size,
	_cache_copy_state_verify_get_dvd_file_size,
	_cache_copy_state_create_dest_temp_file,
	_cache_copy_state_verify_create_dest_temp_file,
	_cache_copy_state_flush_dest_temp_file,
	_cache_copy_state_start_copying_map_data,
	_cache_copy_state_copy_map_data,
	_cache_copy_state_verify_copy_map_data,
	_cache_copy_state_flush_after_copy,
	_cache_copy_state_write_header,
	_cache_copy_state_verify_write_header,
	_cache_copy_state_mark_file_as_loaded,
	_cache_copy_state_halt,
	_cache_copy_state_close_source_file,
	_cache_copy_state_close_dest_file,
	_cache_copy_state_finish,
	k_number_of_cache_copy_states
};

enum e_cache_copy_finish_reason
{
	_cache_copy_finish_reason_invalid = 0,
	_cache_copy_finish_reason_copied,
	_cache_copy_finish_reason_canceled,
	_cache_copy_finish_reason_failed
};

/* ---------- types */

struct s_failed_map
{
	c_static_string<256> map_name;
	long time_in_milliseconds;
	long count;
};

// The map handle is the initial member of the MCC cache state.
struct s_cache_file_globals
{
	s_file_handle hOpenMapFile;
};

struct s_cache_copy_request
{
	c_static_string<256> map_name;
	e_cache_file_load_action action;
};

struct s_cache_file_copy_globals
{
	s_cache_file_header copy_file_header;
	long copy_bytes_transferred;
	long intended_copy_bytes_transferred;
	long total_copy_bytes_transferred;
	unsigned long volatile source_file_size;
	long copy_task_id;
	e_cache_copy_state copy_state;
	e_cache_copy_finish_reason finish_reason;
	bool volatile copy_task_is_done;
	s_file_handle dest_file_handle;
	s_file_handle source_file_handle;
	void *buffer;
	long buffer_size;
	bool release_buffer;
	c_static_string<256> copying_map_file_path;
	wchar_t copying_map_file_wide_path[260];
	c_static_string<256> file_path;                /* the source file first, then the temporary one */
	wchar_t file_wide_path[260];
	c_static_string<256> source_file_path;
	wchar_t source_file_wide_path[260];
	s_cache_copy_request current_request;
	s_cache_copy_request pending_request;
	unsigned long running_realtime_checksum;
};

/* for the thread that hashes a custom map */
struct s_map_file_hash_data
{
	HANDLE *file;
	crypto_hash *hash;
	bool done;
	bool success;
};

struct s_map_file_hash_task
{
	s_map_file_hash_data *data;
};

/* ---------- prototypes */

e_map_id network_session_interface_get_current_map_id();
HANDLE cache_file_create_handle(char const *path);
bool cache_file_copy_do_action(void);

/* ---------- globals */

bool display_precache_progress = false;
bool g_log_precache_progress = false;

static e_async_priority const k_action_to_async_priority[k_cache_file_load_action_count] =
{
	_async_priority_background_loading,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking,
	_async_priority_important_non_blocking
};

static long const k_action_to_copy_buffer_size[k_cache_file_load_action_count] =
{
	256 * 1024,
	MEG,
	MEG,
	MEG,
	MEG,
	MEG,
	MEG
};

extern s_cache_file_globals cache_file_globals;
static s_cache_file_copy_globals cache_file_copy_globals;

/* ---------- code */

/* reopen: the header has been read already, only the handle is replaced */
bool cache_file_open_handle(wchar_t const *cache_file_path, s_cache_file_header *header, s_file_handle *out_file_handle, bool reopen);

/* a custom map whose signature is right */

bool cache_file_open_scenario(char const *scenario_name, void *void_header);

/* The first call has index 0 and starts to hash the map; the following ones wait for that. */
bool cache_file_open_secure(s_map_id const *secure_map_id, void *void_header, long index, bool *done);

bool cache_file_get_size(s_file_handle const *file_handle, long *out_size_high, unsigned long *out_size_low);

long cache_file_read_from_file(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	return cache_file_read_ex(file_handle, tag_index, offset, size, buffer, NULL, completion_flag_reference, category, priority, false);
}

long cache_file_read_ex(s_file_handle const *file_handle, long tag_index, long offset, long size, void *buffer, long volatile *bytes_read, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority, bool blocking);

bool cache_file_read_geometry(long tag_index, long offset, long size, void *buffer, bool *geometry_available);

long cache_file_read(long tag_index, long offset, long size, void *buffer, bool volatile *completion_flag_reference, e_async_category category, e_async_priority priority)
{
	bool geometry_available;
	if (category == _async_category_cache_file_geometry && cache_file_read_geometry(tag_index, offset, size, buffer, &geometry_available))
	{
		*completion_flag_reference = true;
		return NONE;
	}

	return cache_file_read_ex(&cache_file_globals.hOpenMapFile, tag_index, offset, size, buffer, NULL, completion_flag_reference, category, priority, false);
}

long cache_file_round_up_read_size(long size)
{
	long rounded_size = size;

	if ((size & (CACHE_FILE_PAGE_SIZE - 1)) != 0)
	{
		rounded_size = (size | (CACHE_FILE_PAGE_SIZE - 1)) + 1;
	}

	return rounded_size;
}

e_cache_file_status cache_files_get_secure_file_status(s_map_id const *map_id)
{
	match_assert(THIS_FILE, 812, map_id != nullptr);
	match_assert(THIS_FILE, 813, ustrlen(map_id->map_name) > 0);

	e_cache_file_status file_status;
	map_descriptor *map_details = NULL;

	if (g_map_manager.get_map_details(map_id, &map_details))
	{
		match_assert(THIS_FILE, 819, map_details!=NULL);

		if (GetFileAttributesW(map_details->file_path) != INVALID_FILE_ATTRIBUTES)
		{
			file_status = _cache_file_loaded;
		}
		else
		{
			error(_error_silent, "cache file load status: map no longer present on disk");
			file_status = _cache_file_failed_to_load;
		}
	}
	else
	{
		error(_error_silent, "cache file load status: map details could not be fetched from repository.");
		file_status = _cache_file_failed_to_load;
	}

	return file_status;
}

void cache_files_copy_do_work(void)
{
}

void cache_files_copy_halt(void)
{
}

bool cache_files_copy_in_progress(void)
{
	return false;
}

bool cache_files_copy_next_map(char const *map_name, e_cache_file_load_action action)
{
	return false;
}

void cache_files_copy_stop(char const *map_name)
{
}

e_cache_file_status cache_files_get_file_status(char const *map_name)
{
	return _cache_file_loaded;
}

e_cache_file_load_action cache_files_get_load_action(char const *map_name)
{
	return _cache_file_load_action_none;
}

real cache_files_individual_map_progress(char const *map_name)
{
	return 1.0f;
}

// The name of the host callback and the path types are inferred from its two calls.
enum e_cache_map_path_type
{
	_cache_map_path_ugc,
	_cache_map_path_builtin
};

struct s_cache_file_host;

struct s_cache_file_host_vtable
{
	void *unused[48];
	void (*prepare_map)(s_cache_file_host *host, e_cache_map_path_type type, char *path, long capacity);
};

struct s_cache_file_host
{
	s_cache_file_host_vtable const *vtable;

	void prepare_map(e_cache_map_path_type type, char *path, long capacity)
	{
		vtable->prepare_map(this, type, path, capacity);
	}
};

void *shell_get_game_engine(void);
char const *shell_get_data_directory(void);
char const *cache_get_map_directory(void);
bool levels_path_is_ugc(char const *name);

static inline s_cache_file_host *shell_get_external_host(void)
{
	return static_cast<s_cache_file_host *>(shell_get_game_engine());
}

long cache_files_get_moved_file_count(void)
{
	return 0;
}

void canonicalize_map_path(char const *map_name, c_static_string<256> *path)
{
	if (levels_path_is_ugc(map_name))
	{
		match_assert(THIS_FILE, 1755, shell_get_external_host());
		char map_path[256];
		csstrnzcpy(map_path, map_name, NUMBEROF(map_path));
		shell_get_external_host()->prepare_map(_cache_map_path_ugc, map_path, NUMBEROF(map_path));
		path->set(map_path);
	}
	else if (string_is_absolute_path(map_name))
	{
		path->set(map_name);
	}
	else
	{
		char const *stripped_source = tag_name_strip_path(map_name);
		char stripped[256];
		csstrtok_data token_data;
		csstrnzcpy(stripped, stripped_source, NUMBEROF(stripped));
		csstrtok(stripped, ".", true, &token_data);
		csstrnlwr(stripped, NUMBEROF(stripped));
		path->print("%s%s%s.map", shell_get_data_directory(), cache_get_map_directory(), stripped);
		shell_get_external_host()->prepare_map(_cache_map_path_builtin, const_cast<char *>(path->get_string()), 256);
	}
}

bool cache_files_copy_map(char const *map_name, e_cache_file_load_action action)
{
	c_static_string<256> path;
	canonicalize_map_path(map_name, &path);
	return true;
}

#endif // TAG_BUILD
