#include "shell/halo_guid.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_file_header.h"
#include "memory/wrapped_arrays.h"
#include "tag_files/files.h"
#include "saved_games/game_state_procs.h"
#include "memory/crc.h"
#include "memory/memory_pool.h"
#include "cseries/cseries.h"
#include "saved_games/game_state_reference.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/game_state.h"

void *c_gamestate_allocation::allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name)
{
	return game_state_malloc(name, type, size);
}

void c_gamestate_allocation::deallocate(void *pointer, char const *file, long line)
{
}

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\saved_games\\game_state.cpp"

enum { k_game_state_size = 0x3FE000, k_game_state_cpu_size = k_game_state_size };

typedef struct _iobuf FILE;
extern c_normal_allocation *g_normal_allocation;

enum { NUMBER_OF_SAVED_GAME_FILES = 2 };

enum _game_state_test_option
{
	GAME_STATE_TEST_OPTION_DEFAULT = 0,
	GAME_STATE_TEST_OPTION_REPRO,
	GAME_STATE_TEST_OPTION_STRESS,
	k_game_state_test_option_count
};

/* The launch data and player constructors also occur in main_game.cpp. */
struct s_mcc_game_options_pad_3f8
{
	unsigned char data[0x220];

	s_mcc_game_options_pad_3f8(void)
	{
		memset(data, 0, sizeof(data));
	}
};

struct s_main_game_launch_data
{
	unsigned char data[0x408];

	s_main_game_launch_data(void);
};

struct s_game_options_player
{
	unsigned char data[0xd4];

	s_game_options_player(void);
};

struct s_mcc_game_variant_header
{
	unsigned char pad_00[0x04];
	wchar_t name[32]; // +0x04
	long game_engine_index; // +0x44
	unsigned char pad_48[0x0c];
	long round_time_limit; // +0x54
	unsigned char pad_58[0xdc];
};

struct game_options
{
	alignas(8) long game_mode;
	byte game_simulation;
	byte game_network_type;
	byte unknown6[0x80 - 6];
	s_halo_guid campaign_id;
	s_halo_guid map_id;
	long local_campaign_id;
	long local_map_id;
	wchar_t scenario_path[260];
	short initial_bsp_index;
	byte unknown2B2[2];
	bool load_level_only;
	char dump_machine_index;
	bool dump_object_log;
	bool dump_random_seeds;
	bool playtest_mode;
	byte unknown2B9;
	short game_playback;
	bool unknown2BC;
	short campaign_difficulty;
	bool campaign_is_cooperative;
	bool campaign_allow_persistent_storage;
	s_mcc_game_variant_header game_variant;
	s_mcc_game_options_pad_3f8 pad_3f8;
	s_main_game_launch_data launch;
	byte machine_options[0x9C];
	s_game_options_player players[16];
	long unknown17FC;
};

static_assert(sizeof(game_options) == 0x1800);

struct game_state_header
{
	dword allocation_size_checksum;
	char map_name[256];
	char build_number[32];
	dword cache_file_checksum;
	short structure_bsp_index;
	bool unknown12A;
	game_options options;
};

static_assert(sizeof(game_state_header) == 0x1930);

struct s_game_state_backup_buffer
{
	void *address;
	size_t size;

	void *begin() const
	{
		return address;
	}

	void allocate(long line, char const *name)
	{
		address = g_normal_allocation->c_normal_allocation::allocate(k_game_state_size, THIS_FILE, line, NULL, NULL, name);
		size = k_game_state_size;
	}

	void dispose()
	{
		if (size)
		{
			g_normal_allocation->deallocate(address, WRAPPED_ARRAYS_H, 1011);
			address = NULL;
			size = 0;
		}
	}
};

struct s_game_state_globals
{
	bool initialized;
	bool locked;
	bool saved_game_valid;
	bool fallback_valid;
	short current_saved_game_index;
	game_state_header saved_game_headers[NUMBER_OF_SAVED_GAME_FILES];
	unsigned long game_time_at_last_save;
	short number_of_bad_reverts;
	byte *base_address;
	long cpu_allocation_size;
	dword allocation_size_checksum;
	long revert_time;
	game_state_header *header;
	bool loaded_from_persistent_storage;
	bool unknown3291;
	s_game_state_backup_buffer game_state_backup_recent_buffer;
	s_game_state_backup_buffer game_state_backup_old_buffer;
	long last_recent_backup_time;
	long last_old_backup_time;
	bool upload_game_state_to_debug_server_periodic;
	bool currently_uploading_periodic_game_state_to_debug_server;
	long last_upload_to_debug_server_time;
	long periodic_debug_server_upload_count;
	bool currently_uploading_immediate_game_state_to_debug_server;
	bool upload_game_state_to_debug_server_immediatly;
	bool upload_game_state_recent_backup_complete;
	bool upload_game_state_old_backup_complete;
	_game_state_test_option game_state_test_option;
	FILE *allocation_stream;
	long buffer_size;
};

static_assert(sizeof(s_game_state_globals) == 0x32E8);

s_game_state_globals game_state_globals;

extern "C" int fprintf_s(FILE *, char const *, ...);
extern "C" __declspec(dllimport) int fclose(FILE *);
extern "C" size_t strlen(char const *);
extern "C" int strncmp_debug(char const *, char const *, size_t);
extern "C" int fprintf(FILE *, char const *, ...);
extern "C" __declspec(dllimport) int fopen_s(FILE **, char const *, char const *);
extern "C" __declspec(dllimport) int fflush(FILE *);

void determinism_debug_register_consumer(char const *consumer_name, void *address, long size);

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

void *s_game_state_reference::get() const
{
	return handle ? game_state_globals.base_address + handle : NULL;
}

void s_game_state_reference::set(void const *pointer)
{
	if (pointer)
	{
		handle = static_cast<byte const *>(pointer) - game_state_globals.base_address;
		match_assert(THIS_FILE, 250, handle > 0 && handle < k_game_state_size);
	}
	else
	{
		handle = 0;
	}
}

static void game_state_allocation_record(char const *name, char const *type, long size)
{
	if (!game_state_globals.allocation_stream)
	{
		c_report_directory directory;
		fopen_s(&game_state_globals.allocation_stream, directory.get_path("gamestate.txt"), "w");
	}
	if (game_state_globals.allocation_stream)
	{
		fprintf(game_state_globals.allocation_stream, "%s;%s;%d\n", name ? name : "null", type ? type : "null", size);
		fflush(game_state_globals.allocation_stream);
	}
}

dword game_state_crc_add_long(size_t allocation_size)
{
	match_assert(THIS_FILE, 260, !game_state_globals.locked);
	if (!game_state_globals.locked)
	{
		long size = allocation_size;
		crc_checksum_buffer(&game_state_globals.allocation_size_checksum, &size, sizeof(size));
	}
	return game_state_globals.allocation_size_checksum;
}

void *game_state_malloc(char const *name, char const *type, size_t unaligned_size)
{
	long size = (unaligned_size + 3) & ~3;
	match_assert(THIS_FILE, 458, !game_state_globals.locked);
	match_assert(THIS_FILE, 461, game_state_globals.cpu_allocation_size+size<=k_game_state_cpu_size);

	game_state_allocation_record(name, type, size);
	void *address = game_state_globals.base_address + game_state_globals.cpu_allocation_size;
	game_state_globals.cpu_allocation_size += size;
	game_state_crc_add_long(size);
	determinism_debug_register_consumer(name, address, size);
	return address;
}

void *game_state_malloc_aligned(char const *name, char const *type, size_t in_size, long alignment_bits)
{
	match_display_assert(THIS_FILE, 486, alignment_bits > 2, "trying to align by hand on boundries of 4 bytes or less is unnessesary", true);
	match_display_assert(THIS_FILE, 487, alignment_bits < 6, "trying to align by hand on boundries greater than 32bytes is silly", true);

	size_t request_size = in_size + (size_t(1) << alignment_bits);
	match_assert(THIS_FILE, 492, request_size >= in_size);
	void *address = game_state_malloc(name, type, request_size);
	size_t mask = long((size_t(1) << alignment_bits) - 1);
	return (void *)(((size_t)address + mask) & ~mask);
}

s_memory_pool *game_state_memory_pool_new(char const *name, size_t size)
{
	long allocation_size = memory_pool_allocation_size((dword)size);
	s_memory_pool *pool = (s_memory_pool *)game_state_malloc(name, "memory pool", allocation_size);
	memory_pool_initialize(pool, name, size, NULL);
	return pool;
}

void const *game_state_get_buffer_address(long *buffer_size)
{
	match_assert(THIS_FILE, 1089, buffer_size);
	*buffer_size = k_game_state_size;
	return game_state_globals.base_address;
}

bool game_is_server(void);
bool game_is_distributed(void);
void console_printf(char const *, ...);
void game_state_upload_to_debug_server(char const *name);
void bug_notify_core_creation(char const *name, bool success);

template<long k_maximum_count>
class c_static_string
{
public:
	c_static_string()
	{
		m_string[0] = '\0';
	}

	char const *print(char const *format, ...);

	char const *get_string() const
	{
		return m_string;
	}

private:
	char m_string[k_maximum_count];
};

void game_state_get_core_file_reference(char const *core_name, s_file_reference *file)
{
	c_static_string<1024> filename;

	match_assert(THIS_FILE, 1442, core_name);
	match_assert(THIS_FILE, 1443, file);

	if (string_is_absolute_path(core_name))
	{
		filename.print("%s.bin", core_name);
	}
	else
	{
		filename.print("core\\%s.bin", core_name);
	}
	file_reference_create_from_path(file, filename.get_string(), false);
}

__declspec(noinline) bool game_state_write_core(char const *name, void *buffer, unsigned long buffer_size)
{
	bool success = false;
	s_file_reference core_file;
	unsigned long file_error_code;

	game_state_get_core_file_reference(name, &core_file);
	file_create_parent_directories_if_not_present(&core_file);
	if (!file_exists(&core_file))
	{
		file_create(&core_file);
	}
	if (file_open(&core_file, FLAG(_permission_write_bit), &file_error_code))
	{
		success = file_write(&core_file, buffer_size, buffer);
		file_close(&core_file);
	}

	return success;
}

bool game_state_read_core(char const *name, void *buffer, unsigned long buffer_size)
{
	bool success = false;
	s_file_reference core_file;
	unsigned long file_error_code;

	game_state_get_core_file_reference(name, &core_file);
	if (file_open(&core_file, FLAG(_permission_read_bit), &file_error_code))
	{
		success = file_read(&core_file, buffer_size, false, buffer);
		file_close(&core_file);
	}

	return success;
}

void game_state_save_core(char const *name)
{
	unsigned long gamestate_proc_flags = 0;
	bool core_creation_success = false;

	if (!game_is_server() && !game_is_distributed())
	{
		gamestate_proc_flags = FLAG(_doesnt_effect_location_after_death_bit) | FLAG(_dont_cancel_pending_game_save_bit) | FLAG(_dont_rebuild_havok_bit);
	}

	game_state_call_before_save_procs(gamestate_proc_flags);
	core_creation_success = game_state_write_core(name, game_state_globals.base_address, k_game_state_size);
	if (core_creation_success)
	{
		console_printf("saved '%s'", name);
		game_state_upload_to_debug_server(name);
	}
	else
	{
		console_printf("error writing '%s'", name);
	}
	bug_notify_core_creation(name, core_creation_success);
	game_state_call_after_save_procs(gamestate_proc_flags);
}

void game_state_dispose_from_old_map(void)
{
}

void game_state_dispose_from_old_structure_bsp(void)
{
}

void *game_state_allocate_buffer(long size);
void game_state_free_buffer();
void game_state_create_or_open_file();
void game_state_close_file();
void game_state_set_buffer_protection(void *buffer, long size);
void game_state_write_to_file(short index);
bool game_state_header_valid(game_state_header *header);
bool game_state_header_matches(game_state_header const *current_header, game_state_header *file_header);
void game_state_verify();

game_options const *game_options_get();
s_cache_file_header const *cache_files_get_header();
dword cache_files_get_checksum();
short global_structure_bsp_index_get();
long game_time_get();
void game_time_set_paused(bool paused);
long main_time_get_native_tick_rate();
bool campaign_cinematic_in_progress();
bool game_is_campaign();
bool game_is_cooperative();
float game_ticks_to_seconds(float ticks);
void console_warning(char const *, ...);
void *shell_get_game_engine();

extern bool debug_game_save;
extern game_state_header load_from_persistent_storage_origin_header;

char const *k_game_state_test_option_description[k_game_state_test_option_count] = { "default", "repro", "stress" };

inline void *operator new(size_t, void *pointer) noexcept
{
	return pointer;
}

void game_state_initialize()
{
	if (!game_state_globals.initialized)
	{
		crc_new(&game_state_globals.allocation_size_checksum);

		game_state_globals.base_address = (byte *)game_state_allocate_buffer(k_game_state_cpu_size);
		game_state_globals.buffer_size = k_game_state_size;
		match_assert(THIS_FILE, 289, game_state_globals.base_address);
		csmemset(game_state_globals.base_address, 0, k_game_state_size);
		game_state_create_or_open_file();

		game_state_globals.header = (game_state_header *)game_state_malloc("header", NULL, sizeof(game_state_header));
		match_assert(THIS_FILE, 297, game_state_globals.header == (game_state_header *) game_state_globals.base_address);

		game_state_globals.game_state_backup_recent_buffer.allocate(301, "game state backup recent");
		game_state_globals.game_state_backup_old_buffer.allocate(303, "game state backup old");

		/* Re-read the old buffer after the recent-buffer assertion handler. */
		void *old_buffer = game_state_globals.game_state_backup_old_buffer.begin();
		if (!game_state_globals.game_state_backup_recent_buffer.begin())
		{
			display_assert("game_state_globals.game_state_backup_recent_buffer.begin()", THIS_FILE, 305, true);
			match_assert_action(true)
			old_buffer = game_state_globals.game_state_backup_old_buffer.begin();
		}
		match_vassert(THIS_FILE, 306, old_buffer, "game_state_globals.game_state_backup_old_buffer.begin()");

		game_state_globals.last_recent_backup_time = 0;
		game_state_globals.last_old_backup_time = 0;
		game_state_globals.last_upload_to_debug_server_time = 0;
		game_state_globals.periodic_debug_server_upload_count = 0;
		game_state_globals.upload_game_state_to_debug_server_periodic = false;
		game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
		game_state_globals.currently_uploading_immediate_game_state_to_debug_server = false;
		game_state_globals.upload_game_state_to_debug_server_immediatly = false;
		game_state_globals.upload_game_state_recent_backup_complete = false;
		game_state_globals.upload_game_state_old_backup_complete = false;
		game_state_globals.game_state_test_option = GAME_STATE_TEST_OPTION_DEFAULT;
		game_state_globals.unknown3291 = false;
		game_state_globals.initialized = true;

		g_gamestate_allocation = (c_gamestate_allocation *)game_state_malloc("gamestate allocation", NULL, sizeof(c_gamestate_allocation));
		new (g_gamestate_allocation) c_gamestate_allocation(true);
	}
}

static void game_state_close_allocation_stream()
{
	if (game_state_globals.allocation_stream)
	{
		fclose(game_state_globals.allocation_stream);
		game_state_globals.allocation_stream = NULL;
	}
}

void game_state_dispose()
{
	game_state_close_allocation_stream();
	if (game_state_globals.initialized)
	{
		game_state_free_buffer();
		game_state_close_file();
		game_state_globals.game_state_backup_recent_buffer.dispose();
		game_state_globals.game_state_backup_old_buffer.dispose();
		csmemset(&game_state_globals, 0, sizeof(game_state_globals));
	}
}

void game_state_reset_mapping(long game_state_proc_flags)
{
	game_state_set_buffer_protection(game_state_globals.base_address, k_game_state_cpu_size);
}

void game_state_initialize_for_new_map()
{
	game_state_reset_mapping(0);

	game_state_globals.locked = true;
	game_state_globals.saved_game_valid = false;
	game_state_globals.fallback_valid = false;
	csmemset(game_state_globals.saved_game_headers, 0, sizeof(game_state_globals.saved_game_headers));
	game_state_globals.revert_time = NONE;

	csmemset(game_state_globals.header, 0, sizeof(game_state_header));
	game_state_globals.header->allocation_size_checksum = game_state_globals.allocation_size_checksum;
	char const *tag_path = (char const *)cache_files_get_header()->unknownD0;
	csstrnzcpy(game_state_globals.header->map_name, tag_path, sizeof(game_state_globals.header->map_name));
	csstrnzcpy(game_state_globals.header->build_number, "untracked version", sizeof(game_state_globals.header->build_number));
	game_state_globals.header->cache_file_checksum = cache_files_get_checksum();
	csmemcpy(&game_state_globals.header->options, game_options_get(), sizeof(game_state_globals.header->options));
	match_assert(THIS_FILE, 398, game_state_header_valid(game_state_globals.header));

	game_state_globals.last_recent_backup_time = 0;
	game_state_globals.last_old_backup_time = 0;
	game_state_globals.last_upload_to_debug_server_time = 0;
	game_state_globals.loaded_from_persistent_storage = false;

	if (game_state_globals.allocation_stream)
	{
		fprintf_s(game_state_globals.allocation_stream, "final size %d, remaining size %d, alloc crc 0x%08X\n", game_state_globals.cpu_allocation_size,
			game_state_globals.buffer_size - game_state_globals.cpu_allocation_size, game_state_globals.header->allocation_size_checksum);
		fclose(game_state_globals.allocation_stream);
		game_state_globals.allocation_stream = NULL;
	}
}

void game_state_initialize_for_new_structure_bsp(void)
{
	game_state_globals.header->structure_bsp_index = global_structure_bsp_index_get();
}

bool game_state_is_blocking_due_to_shitty_hard_drive(void)
{
	bool blocking = false;

	return blocking;
}

bool game_state_can_save_to_persistent_storage(void)
{
	return game_is_campaign() && !game_is_cooperative();
}

class c_game_state_host
{
public:
	virtual void reserved0();
	virtual void reserved1();
	virtual void reserved2();
	virtual void reserved3();
	virtual void reserved4();
	virtual void save_game_state(void *buffer, long size);
};

void game_state_save(bool save_both, bool notify_host)
{
	game_state_call_before_save_procs(0);

	game_state_globals.number_of_bad_reverts = 0;
	game_state_globals.game_time_at_last_save = game_time_get();
	game_state_globals.fallback_valid = game_state_globals.saved_game_valid;
	game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % NUMBER_OF_SAVED_GAME_FILES;
	game_state_write_to_file(game_state_globals.current_saved_game_index);
	game_state_globals.saved_game_valid = true;
	csmemcpy(&game_state_globals.saved_game_headers[game_state_globals.current_saved_game_index], game_state_globals.header, sizeof(game_state_header));

	if (save_both)
	{
		game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % NUMBER_OF_SAVED_GAME_FILES;
		game_state_write_to_file(game_state_globals.current_saved_game_index);
		csmemcpy(&game_state_globals.saved_game_headers[game_state_globals.current_saved_game_index], game_state_globals.header, sizeof(game_state_header));
	}

	if (notify_host)
	{
		c_game_state_host *engine = (c_game_state_host *)shell_get_game_engine();
		if (engine)
		{
			engine->save_game_state(game_state_globals.base_address, k_game_state_size);
		}
	}
	game_state_call_after_save_procs(0);
}

void game_state_prepare_for_revert(void)
{
	if (game_state_globals.saved_game_valid && game_state_globals.fallback_valid
		&& game_ticks_to_seconds((float)(game_time_get() - game_state_globals.game_time_at_last_save)) < 8.0f)
	{
		game_state_globals.number_of_bad_reverts += 1;
		if (debug_game_save)
		{
			console_printf("the player died right after saving %d time(s).", game_state_globals.number_of_bad_reverts);
		}

		if (game_state_globals.number_of_bad_reverts >= 5)
		{
			if (game_state_globals.fallback_valid)
			{
				if (debug_game_save)
				{
					console_warning("too many bad reverts; falling back to previous save!!!");
				}

				game_state_globals.current_saved_game_index = (game_state_globals.current_saved_game_index + 1) % NUMBER_OF_SAVED_GAME_FILES;
				game_state_globals.saved_game_valid = true;
				game_state_globals.fallback_valid = false;
			}
			else
			{
				game_state_globals.saved_game_valid = false;
			}
		}
	}
	else
	{
		game_state_globals.number_of_bad_reverts = 0;
		if (debug_game_save)
		{
			console_printf("reverted successfully to previous saved game");
		}
	}
}

bool game_state_reverted(void)
{
	bool just_reverted = game_state_globals.revert_time == game_time_get();
	bool reverted = just_reverted;

	if (campaign_cinematic_in_progress() && main_time_get_native_tick_rate() > 30)
	{
		bool reverted_last_tick = game_state_globals.revert_time >= 0 && game_state_globals.revert_time == game_time_get() - 1;

		reverted = reverted || reverted_last_tick;
	}

	return reverted;
}

void game_state_set_revert_time(long game_state_proc_flags)
{
	game_state_globals.revert_time = game_time_get();
	game_time_set_paused(false);
	game_state_globals.last_old_backup_time = game_state_globals.revert_time;
	game_state_globals.last_recent_backup_time = game_state_globals.revert_time;
	game_state_globals.last_upload_to_debug_server_time = game_state_globals.revert_time;
}

void game_state_toggle_periodic_uploading_to_debug_server(bool upload_core)
{
	game_state_globals.upload_game_state_to_debug_server_periodic = upload_core;
	game_state_globals.last_upload_to_debug_server_time = 0;
	game_state_globals.currently_uploading_periodic_game_state_to_debug_server = false;
	console_printf("Uploading cores to debug server %s\n", upload_core ? "enabled" : "disabled");
}

char const *game_state_get_test_option_string(void)
{
	return k_game_state_test_option_description[game_state_globals.game_state_test_option];
}

void game_state_set_test_options(char const *test_option)
{
	if (test_option != NULL)
	{
		unsigned long option_index = 0;

		for (option_index = 0; option_index < k_game_state_test_option_count; option_index++)
		{
			char const *option_description = k_game_state_test_option_description[option_index];

			if (option_description != NULL && strncmp_debug(test_option, option_description, strlen(option_description)) == 0)
			{
				game_state_globals.game_state_test_option = (_game_state_test_option)option_index;
				console_printf("game state test option set to %s\n", option_description);
				break;
			}
		}
	}
}

extern bool recover_saved_games_hack;
bool shell_build_string_is_compatible(char const *build_string);
bool game_options_match(game_options const *current, game_options const *other);
bool game_options_verify(game_options const *options);
extern "C" char const *strchr(char const *string, int character);

bool game_state_header_valid(game_state_header *header)
{
	bool valid = false;

	if (recover_saved_games_hack)
	{
		valid = true;
	}
	else if (!shell_build_string_is_compatible(header->build_number))
	{
		error(_error_silent, "savegame error: build '%s' isn't compatible with current build '%s'", header->build_number, "untracked version");
	}
	else if (header->allocation_size_checksum != game_state_globals.allocation_size_checksum)
	{
		error(_error_silent, "savegame error: gamestate code checksum mismatch %08X!=%08X (allocations have changed)",
			header->allocation_size_checksum, game_state_globals.allocation_size_checksum);
	}
	else if (strlen(header->map_name) <= 0 || strchr(header->map_name, '\\') == NULL)
	{
		error(_error_silent, "savegame error: map name \"%s\" is invalid", header->map_name);
	}
	else if (!game_options_verify(&header->options))
	{
		error(_error_silent, "savegame error: game options are invalid");
	}
	else
	{
		valid = true;
	}

	return valid;
}

bool game_state_header_matches(game_state_header const *current_header, game_state_header *file_header)
{
	bool matches = false;

	if (recover_saved_games_hack)
	{
		matches = true;
	}
	else if (!game_state_header_valid(file_header))
	{
		error(_error_silent, "savegame error: file header is invalid");
	}
	else if (strcmp_debug(current_header->map_name, file_header->map_name) != 0)
	{
		error(_error_silent, "savegame error: map \"%s\" doesn't match current map \"%s\"", file_header->map_name, current_header->map_name);
	}
	else if (current_header->cache_file_checksum != file_header->cache_file_checksum)
	{
		error(_error_silent, "savegame error: map file checksum doesn't match %08X!=%08X (tags have changed)",
			file_header->cache_file_checksum, current_header->cache_file_checksum);
	}
	else if (!game_options_match(&current_header->options, &file_header->options))
	{
		error(_error_silent, "savegame error: game options don't match");
	}
	else if (current_header->structure_bsp_index != file_header->structure_bsp_index)
	{
		error(_error_silent, "savegame error: active structure bsp index doesn't match %d!=%d",
			file_header->structure_bsp_index, current_header->structure_bsp_index);
	}
	else
	{
		matches = true;
	}

	return matches;
}

void game_state_finish_load_from_persistent_storage()
{
	game_state_verify();
	match_assert(THIS_FILE, 667, game_state_header_matches(&load_from_persistent_storage_origin_header, game_state_globals.header));
	match_assert(THIS_FILE, 1886, game_state_globals.initialized);
	game_state_globals.unknown3291 = true;
	game_state_save(false, false);
	game_state_globals.loaded_from_persistent_storage = true;
}

void main_save_core_name(char const *name);

void game_state_upload_core_name(char const *core_name)
{
	if (!game_state_globals.currently_uploading_immediate_game_state_to_debug_server)
	{
		main_save_core_name(core_name);
		game_state_globals.upload_game_state_to_debug_server_immediatly = true;
	}
	else
	{
		error(_error_silent, "Currently uploading a core, cannot queue another!");
	}
}

void game_state_upload_core(void)
{
	game_state_upload_core_name("core");
}
bool user_interface_storage_io_in_progress();
void texture_cache_free(void *block, char const *file, long line);
void async_yield_until_done(bool volatile *done, bool yield);

void game_state_persistent_save_termination_proc(void *block, void *user_data)
{
	if (!user_interface_storage_io_in_progress())
	{
		texture_cache_free(block, THIS_FILE, 794);
	}
}

enum e_campaign_difficulty_level : int;
enum { k_maximum_game_state_header_size = 0x1C00 };

struct s_saved_game_io_completion
{
	bool volatile done;
	bool volatile cancel;
	bool success;
	long error;
	char full_path[2048];
	float volatile progress;
};

bool saved_game_file_read_auxilary_data_nonblocking(long index, void *header, long header_size, void *data, long data_size, s_saved_game_io_completion *completion);
bool game_state_read_header_from_persistent_storage_nonblocking(long index, void *header, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion);
bool game_state_write_to_persistent_storage_nonblocking(long index, void *buffer, unsigned long header_size, unsigned long buffer_size, s_saved_game_io_completion *completion);
bool game_state_write_to_persistent_storage_blocking(long index, void *buffer, unsigned long header_size, unsigned long buffer_size);

bool game_state_read_persistent_storage_header_nonblocking(long saved_game_file_index, byte (&header_storage)[k_maximum_game_state_header_size], s_saved_game_io_completion *completion)
{
	match_assert(THIS_FILE, 853, completion);
	match_assert(THIS_FILE, 854, header_storage);

	return game_state_read_header_from_persistent_storage_nonblocking(saved_game_file_index, header_storage, sizeof(game_state_header), k_game_state_size, completion);
}

bool game_state_query_persistent_storage_header(byte const (&header_storage)[k_maximum_game_state_header_size], s_halo_guid *out_map_id, e_campaign_difficulty_level *out_difficulty)
{
	match_assert(THIS_FILE, 864, header_storage);
	match_assert(THIS_FILE, 866, out_map_id);
	match_assert(THIS_FILE, 867, out_difficulty);

	game_state_header const *header = (game_state_header const *)header_storage;

	*out_map_id = header->options.map_id;
	*out_difficulty = (e_campaign_difficulty_level)header->options.campaign_difficulty;

	return true;
}

void game_state_restore_internal(long game_state_proc_flags)
{
	new(g_gamestate_allocation) c_gamestate_allocation(false);
}

bool game_state_make_valid_persistent_storage(long saved_game_file_index)
{
	return game_state_write_to_persistent_storage_blocking(saved_game_file_index, NULL, sizeof(game_state_header), k_game_state_size);
}

bool game_state_read_header_from_persistent_storage_blocking(long saved_game_file_index, void *header, unsigned long header_size, unsigned long buffer_size)
{
	bool success = false;
	s_saved_game_io_completion completion;

	if (game_state_read_header_from_persistent_storage_nonblocking(saved_game_file_index, header, header_size, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
		success = completion.success;
	}

	return success;
}

void game_state_read_from_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long buffer_size)
{
	s_saved_game_io_completion completion;

	match_assert(THIS_FILE, 1833, buffer);

	if (saved_game_file_read_auxilary_data_nonblocking(saved_game_file_index, NULL, 0, buffer, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
	}
}

bool game_state_write_to_persistent_storage_blocking(long saved_game_file_index, void *buffer, unsigned long header_size, unsigned long buffer_size)
{
	bool success = false;
	s_saved_game_io_completion completion;

	if (game_state_write_to_persistent_storage_nonblocking(saved_game_file_index, buffer, header_size, buffer_size, &completion))
	{
		async_yield_until_done(&completion.done, true);
		success = completion.success;
	}

	return success;
}

bool game_in_progress();
short game_get_active_structure_bsp_index();

void game_state_verify(void)
{
	match_assert(THIS_FILE, 1600, game_in_progress());
	game_state_header *header = game_state_globals.header;
	if (!header)
	{
		display_assert("game_state_globals.header", THIS_FILE, 1601, true);
		match_assert_action(true)
		header = game_state_globals.header;
	}
	game_options const *options = game_options_get();
	match_vassert(THIS_FILE, 1603, game_options_match(options, &header->options),
		"game_options_match(game_options_get(), &game_state_globals.header->options)");
	match_assert(THIS_FILE, 1604, global_structure_bsp_index_get()==game_state_globals.header->structure_bsp_index);
	match_assert(THIS_FILE, 1605, game_get_active_structure_bsp_index()==game_state_globals.header->structure_bsp_index);
}

enum { _game_simulation_local = 1 };

void network_life_cycle_end();
bool main_game_change_immediate(game_options const *options);
bool scenario_switch_structure_bsp(short structure_bsp_index);
void game_save_immediate();
void main_menu_launch();
void main_reset_map();
bool game_state_read_from_file(short save_index);

bool game_state_header_prepare_to_load(game_state_header *header, bool allow_networking, bool allow_change_maps, bool *out_changed_maps)
{
	bool success = true;

	if (!allow_networking)
	{
		network_life_cycle_end();
	}

	header->options.game_simulation = _game_simulation_local;
	game_state_globals.header->options.game_simulation = _game_simulation_local;

	if (game_in_progress() && game_options_match(game_options_get(), &header->options))
	{
	}
	else if (allow_change_maps)
	{
		if (out_changed_maps != NULL)
		{
			*out_changed_maps = true;
		}
		success = main_game_change_immediate(&header->options);
	}
	else
	{
		success = false;
	}

	success = success && scenario_switch_structure_bsp(header->structure_bsp_index);
	if (success)
	{
		game_state_verify();
		match_assert(THIS_FILE, 1587, game_options_match(&game_state_globals.header->options, &header->options));
		match_assert(THIS_FILE, 1588, game_state_globals.header->structure_bsp_index==header->structure_bsp_index);
	}

	return success;
}

void game_state_load_core(char const *name)
{
	game_state_header header;
	bool success = false;
	bool changed_maps = false;

	if (game_state_read_core(name, &header, sizeof(header)))
	{
		if (game_state_header_valid(&header))
		{
			if (game_state_header_prepare_to_load(&header, false, true, &changed_maps))
			{
				if (game_state_header_matches(game_state_globals.header, &header))
				{
					game_state_call_before_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));
					if (game_state_read_core(name, game_state_globals.base_address, k_game_state_size))
					{
						console_printf("loaded '%s'", name);
					}
					else
					{
						match_vassert(THIS_FILE, 1001, false, "game state has been corrupted (thank you, come again)");
					}
					game_state_call_after_load_procs(FLAG(_flush_networking_bit) | FLAG(_rebuild_players_bit));

					if (game_state_globals.game_state_test_option == GAME_STATE_TEST_OPTION_STRESS)
					{
						game_save_immediate();
					}
					success = true;
				}
				else
				{
					error(_error_silent, "unable to load core '%s' due to header mismatch!", name);
				}
			}
			else
			{
				error(_error_silent, "unable to load game/map for core '%s'!", name);
			}
		}
		else
		{
			error(_error_silent, "invalid core '%s'!", name);
		}
	}
	else
	{
		error(_error_silent, "unable to read core '%s'!", name);
	}

	if (!success && changed_maps)
	{
		main_menu_launch();
	}
}


enum
{
	_game_state_revert_by_scripting_bit = 0,
	_game_state_revert_keep_playing_cinematic_outros_bit = 1
};

void game_state_revert(unsigned long revert_flags)
{
	bool success = false;

	if (game_state_globals.saved_game_valid)
	{
		game_state_header header;
		header = game_state_globals.saved_game_headers[game_state_globals.current_saved_game_index];

		if (game_state_header_valid(&header)
			&& game_state_header_prepare_to_load(&header, true, false, NULL)
			&& game_state_header_matches(game_state_globals.header, &header))
		{
			game_state_header origin_header = *game_state_globals.header;
			long game_state_flags = 0;

			bool reverted_by_scripting = (revert_flags & FLAG(_game_state_revert_by_scripting_bit)) != 0;
			bool keep_playing_outros = (revert_flags & FLAG(_game_state_revert_keep_playing_cinematic_outros_bit)) != 0;

			if (reverted_by_scripting)
				game_state_flags |= FLAG(_restored_by_scripting_bit);
			if (keep_playing_outros)
				game_state_flags |= FLAG(_keep_playing_cinematic_outros_bit);

			game_state_call_before_load_procs(game_state_flags);
			while (true)
			{
				bool done = game_state_read_from_file(game_state_globals.current_saved_game_index);
				match_vassert(THIS_FILE, 628, done, "failed to read the gamestate, we are toast");
				if (game_state_header_matches(game_state_globals.header, &header))
					break;
				match_vassert(THIS_FILE, 630, false, "whoops, mismatched saved game files on the utility drive, we're butterred");
			}
			game_state_call_after_load_procs(game_state_flags);

			game_state_verify();
			match_assert(THIS_FILE, 640, game_state_header_matches(&origin_header, game_state_globals.header));
			success = true;
		}
	}

	if (!success)
	{
		main_reset_map();
	}
}
