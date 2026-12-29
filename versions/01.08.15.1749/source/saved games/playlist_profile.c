/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include "bungie_net/common/thread_win32.h"
#include "cseries/errors.h"
#include "game/game_engine.h"
#include "memory/crc.h"
#include "saved_games/playlist_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/files.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\saved games\\playlist_profile.c"

enum
{
	NUMBER_OF_DEFAULT_PLAYLIST_PROFILES = 20,
	PLAYLIST_PROFILE_BLOCK_SIZE = 512,
	_saved_game_file_type_playlist_profile = 1
};

/* ---------- types */

struct playlist_profile_block
{
	struct game_variant variant;
	unsigned long checksum;
	byte unused[PLAYLIST_PROFILE_BLOCK_SIZE - sizeof(struct game_variant) - sizeof(unsigned long)];
};

struct playlist_profile_write_internal_input
{
	long index;
	struct game_variant variant;
};

struct playlist_profile_globals
{
	struct playlist_profile_write_internal_input write_input;
	struct thread *write_thread;
	boolean initialized;
};

typedef struct game_variant *(*playlist_profile_build_variant_proc)(void);

/* ---------- prototypes */

static void playlist_profile_create_default_profiles_on_disk(void);
static boolean playlist_profile_read(long profile_index, struct game_variant *variant);
static unsigned long __stdcall playlist_profile_write_thread_proc(void *parameter);
static void playlist_profile_write(long profile_index, struct game_variant *variant);

/* ---------- globals */

static struct game_variant *default_playlist_profiles[NUMBER_OF_DEFAULT_PLAYLIST_PROFILES];
static struct playlist_profile_globals playlist_profile_globals;

static playlist_profile_build_variant_proc default_playlist_profile_build_procs[NUMBER_OF_DEFAULT_PLAYLIST_PROFILES] =
{
	build_game_variant_darkstalker,
	build_game_variant_race,
	build_game_variant_team_race,
	build_game_variant_rally,
	build_game_variant_slayer,
	build_game_variant_team_slayer,
	build_game_variant_killer,
	build_game_variant_elimination,
	build_game_variant_hunter,
	build_game_variant_stalker,
	build_game_variant_team_oddball,
	build_game_variant_accumulation,
	build_game_variant_magic,
	build_game_variant_oddball,
	build_game_variant_crazyball,
	build_game_variant_assault,
	build_game_variant_ctf,
	build_game_variant_king,
	build_game_variant_team_king,
	build_game_variant_iron_ctf
};

/* ---------- code */

void playlist_profiles_initialize(
	void)
{
	long i;

	for (i = 0; i < NUMBER_OF_DEFAULT_PLAYLIST_PROFILES; i++)
	{
		default_playlist_profiles[i] = default_playlist_profile_build_procs[i]();
	}

	csmemset(&playlist_profile_globals, 0, sizeof(playlist_profile_globals));
	playlist_profile_globals.initialized = TRUE;
	playlist_profile_create_default_profiles_on_disk();
}

void playlist_profiles_dispose(
	void)
{
	if (playlist_profile_globals.write_thread)
	{
		error(_error_silent, "waiting for asynchronous playlist profile writes to finish...");
		while (!thread_has_exited(playlist_profile_globals.write_thread));
		dispose_thread(playlist_profile_globals.write_thread);
		playlist_profile_globals.write_thread = NULL;
	}

	csmemset(&playlist_profile_globals, 0, sizeof(playlist_profile_globals));
}

long playlist_profile_new(
	short local_player_index,
	wchar_t *name)
{
	long profile_index = create_enumerated_saved_game_file(_saved_game_file_type_playlist_profile, local_player_index, name);

	if (profile_index != NONE)
	{
		struct file_reference file;

		if (saved_game_file_open(&file, profile_index))
		{
			char block[PLAYLIST_PROFILE_BLOCK_SIZE] = "";
			struct game_variant *variant = (struct game_variant *)block;

			ustrncpy(variant->human_readable_game_description, name, MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1);
			variant->human_readable_game_description[MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1] = 0;

			crc_new((unsigned long *)(variant + 1));
			crc_checksum_buffer((unsigned long *)(variant + 1), block, sizeof(struct game_variant));

			if (!(file_set_position(&file, 0) && file_write(&file, PLAYLIST_PROFILE_BLOCK_SIZE, block)))
			{
				error(_error_silent, "failed to initialize newly created playlist profile");
				saved_game_file_close(&file, profile_index);
				delete_enumerated_saved_game_file(profile_index);
				profile_index = NONE;
			}
			else
			{
				saved_game_file_close(&file, profile_index);
			}
		}
		else
		{
			error(_error_silent, "failed to open newly created playlist profile");
			delete_enumerated_saved_game_file(profile_index);
			profile_index = NONE;
		}
	}

	return profile_index;
}

void playlist_profile_delete(
	long profile_index)
{
	if (profile_index != NONE && !delete_enumerated_saved_game_file(profile_index))
	{
		error(_error_silent, "playlist_profile_delete() failed (profile index= #0x%lX)", profile_index);
	}
}

boolean playlist_profile_get_from_path(
	char const *full_path,
	struct game_variant *variant)
{
	boolean success = FALSE;
	struct file_reference file;
	struct playlist_profile_block block;
	unsigned long checksum;

	match_assert(THIS_FILE, 235, full_path && variant);

	if (file_reference_create_from_path(&file, full_path, FALSE) && file_open(&file, FLAG(0)))
	{
		if (file_read(&file, PLAYLIST_PROFILE_BLOCK_SIZE, &block))
		{
			crc_new(&checksum);
			crc_checksum_buffer(&checksum, &block, sizeof(struct game_variant));
			if (checksum == block.checksum)
			{
				csmemcpy(variant, &block, sizeof(struct game_variant));
				success = TRUE;
			}
			else
			{
				error(_error_silent, "checksum failed on playlist profile file");
			}
		}
		else
		{
			error(_error_silent, "failed to read playlist profile");
		}

		file_close(&file);
	}
	else
	{
		error(_error_silent, "failed to open playlist profile file");
	}

	return success;
}

boolean playlist_profile_get_display_name(
	long profile_index,
	wchar_t *name)
{
	wchar_t const *display_name = saved_game_file_get_display_name(profile_index);

	if (display_name)
	{
		ustrncpy(name, display_name, 127);
		name[127] = 0;

		return TRUE;
	}

	return FALSE;
}

short playlist_profile_number_of_default_profiles_on_disk(
	void)
{
	return NUMBER_OF_DEFAULT_PLAYLIST_PROFILES;
}

static void playlist_profile_create_default_profiles_on_disk(
	void)
{
	unsigned long i;

	for (i = 0; i < NUMBER_OF_DEFAULT_PLAYLIST_PROFILES; i++)
	{
		char path[256];
		struct playlist_profile_block block;
		struct file_reference file;
		boolean success = FALSE;

		csmemcpy(&block, default_playlist_profiles[i], sizeof(struct game_variant));
		block.variant.human_readable_game_description[MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1] = 0;
		block.variant.flags |= i << 8;
		crc_new(&block.checksum);
		crc_checksum_buffer(&block.checksum, &block, sizeof(struct game_variant));

		_snprintf(path, 255, "t:\\saved\\playlists\\default_playlist\\%02d.lst", i);

		if (file_reference_create_from_path(&file, path, FALSE)
			&& file_create(&file)
			&& file_open(&file, FLAG(1)))
		{
			success = file_write(&file, PLAYLIST_PROFILE_BLOCK_SIZE, &block);
			file_close(&file);
		}

		if (!success)
		{
			error(_error_silent, "failed to create default playlist profile file '%s' on disk", path);
		}
	}
}

static boolean playlist_profile_read(
	long profile_index,
	struct game_variant *variant)
{
	boolean failed = FALSE;
	boolean success = FALSE;
	struct file_reference file;

	match_assert(THIS_FILE, 401, variant);

	if (saved_game_file_open(&file, profile_index))
	{
		unsigned long checksum;
		struct playlist_profile_block block;

		if (file_read(&file, PLAYLIST_PROFILE_BLOCK_SIZE, &block))
		{
			crc_new(&checksum);
			crc_checksum_buffer(&checksum, &block, sizeof(struct game_variant));
			if (checksum == block.checksum)
			{
				csmemcpy(variant, &block, sizeof(struct game_variant));
				success = TRUE;
			}
			else
			{
				error(_error_silent, "checksum failed on playlist profile file");
				failed = TRUE;
			}
		}
		else
		{
			error(_error_silent, "failed to read playlist profile from file");
			failed = TRUE;
		}

		saved_game_file_close(&file, profile_index);

		if (failed)
		{
			delete_enumerated_saved_game_file(profile_index);
		}
	}
	else
	{
		error(_error_silent, "failed to open playlist profile file");
	}

	return success;
}

static unsigned long __stdcall playlist_profile_write_thread_proc(
	void *parameter)
{
	struct playlist_profile_write_internal_input *input = parameter;

	match_assert(THIS_FILE, 475, input);

	if (saved_game_files_take_mutex())
	{
		long profile_index = input->index;
		struct file_reference file;
		boolean failed = FALSE;
		struct game_variant *variant = &input->variant;

		if (saved_game_file_open(&file, profile_index))
		{
			struct playlist_profile_block block;

			csmemcpy(&block, variant, sizeof(struct game_variant));
			crc_new(&block.checksum);
			crc_checksum_buffer(&block.checksum, &block, sizeof(struct game_variant));

			if (!(file_set_position(&file, 0) && file_write(&file, PLAYLIST_PROFILE_BLOCK_SIZE, &block)))
			{
				error(_error_silent, "failed to write playlist profile to file");
				failed = TRUE;
			}

			if (saved_game_file_close(&file, profile_index))
			{
				if (!synchronize_metadata_display_name_with_profile_name(profile_index, variant->human_readable_game_description))
				{
					error(_error_silent, "metadata name may not match game display name");
				}
			}

			if (failed)
			{
				delete_enumerated_saved_game_file(profile_index);
			}
		}
		else
		{
			error(_error_silent, "failed to open playlist profile file");
		}

		saved_game_files_release_mutex();
	}
	else
	{
		error(_error_silent, "failed to get saved game files mutex; perhaps another operation is in progress?");
	}

	return 0;
}

void playlist_profiles_enumerate_available_to_local_player_index(
	short local_player_index,
	unsigned short *count,
	long *profile_indices)
{
	saved_game_files_enumerate_available_to_local_player_index(local_player_index, _saved_game_file_type_playlist_profile, count, profile_indices);
}

boolean playlist_profile_get(
	long profile_index,
	struct game_variant *variant)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 209, variant);

	if (profile_index == NONE)
	{
		game_engine_playlist_next(NULL, NULL, 4);
	}
	else
	{
		success = playlist_profile_read(profile_index, variant);
	}

	return success;
}

boolean playlist_profile_is_default(
	long profile_index)
{
	boolean result = FALSE;

	if (profile_index == NONE)
	{
		result = TRUE;
	}
	else
	{
		struct game_variant variant;

		if (playlist_profile_get(profile_index, &variant))
		{
			result = TEST_FLAG(variant.flags, 0);
		}
	}

	return result;
}

static void playlist_profile_write(
	long profile_index,
	struct game_variant *variant)
{
	match_assert(THIS_FILE, 451, variant);

	if (playlist_profile_globals.write_thread)
	{
		error(_error_silent, "waiting for asynchronous playlist profile io to finish...");
		while (!thread_has_exited(playlist_profile_globals.write_thread));
		dispose_thread(playlist_profile_globals.write_thread);
		playlist_profile_globals.write_thread = NULL;
	}

	playlist_profile_globals.write_input.index = profile_index;
	csmemcpy(&playlist_profile_globals.write_input.variant, variant, sizeof(struct game_variant));
	create_thread(0, playlist_profile_write_thread_proc, &playlist_profile_globals.write_input, &playlist_profile_globals.write_thread);
}

void playlist_profile_save(
	long profile_index,
	struct game_variant *variant)
{
	match_assert(THIS_FILE, 298, variant);

	if (profile_index != NONE)
	{
		playlist_profile_write(profile_index, variant);
	}
}
