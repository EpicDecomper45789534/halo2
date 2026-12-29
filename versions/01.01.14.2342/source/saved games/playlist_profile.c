/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include "bungie_net/common/thread_win32.h"
#include "cseries/errors.h"
#include "game/game_engine.h"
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
	NUMBER_OF_DEFAULT_PLAYLIST_PROFILES = 26,
	PLAYLIST_PROFILE_BLOCK_SIZE = 512,
	PLAYLIST_PROFILE_CHECKSUM_SIZE = 20,
	_saved_game_file_type_playlist_profile = 1
};

/* ---------- types */

struct playlist_profile_block
{
	struct game_variant variant;
	byte checksum[PLAYLIST_PROFILE_CHECKSUM_SIZE];
	byte unused[PLAYLIST_PROFILE_BLOCK_SIZE - sizeof(struct game_variant) - PLAYLIST_PROFILE_CHECKSUM_SIZE];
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
	short number_of_default_profiles_on_disk;
	boolean initialized;
};

typedef struct game_variant (*playlist_profile_build_variant_proc)(void);

/* ---------- prototypes */

static void playlist_profile_create_default_profiles_on_disk(void);
static boolean playlist_profile_read(long profile_index, struct game_variant *variant);
static unsigned long __stdcall playlist_profile_write_thread_proc(void *parameter);
static void playlist_profile_write(long profile_index, struct game_variant *variant);

/* ---------- globals */

static struct playlist_profile_globals playlist_profile_globals;

static playlist_profile_build_variant_proc default_playlist_profile_build_procs[NUMBER_OF_DEFAULT_PLAYLIST_PROFILES] =
{
	build_game_variant_slayer,
	build_game_variant_slayer_pro,
	build_game_variant_elimination,
	build_game_variant_phantoms,
	build_game_variant_endurance,
	build_game_variant_rockets,
	build_game_variant_snipers,
	build_game_variant_oddball,
	build_game_variant_reverse_tag,
	build_game_variant_accumulation,
	build_game_variant_juggernaut,
	build_game_variant_stalker,
	build_game_variant_king,
	build_game_variant_king_pro,
	build_game_variant_crazy_king,
	build_game_variant_race,
	build_game_variant_rally,
	build_game_variant_ctf,
	build_game_variant_invasion,
	build_game_variant_iron_ctf,
	build_game_variant_ctf_pro,
	build_game_variant_team_race,
	build_game_variant_team_rally,
	build_game_variant_team_oddball,
	build_game_variant_team_king,
	build_game_variant_team_slayer
};

/* ---------- code */

void playlist_profiles_initialize(
	void)
{
	csmemset(&playlist_profile_globals, 0, sizeof(playlist_profile_globals));
	playlist_profile_globals.initialized = TRUE;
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
			struct game_variant default_variant;

			default_variant = build_game_variant_slayer();
			csmemcpy(block, &default_variant, sizeof(struct game_variant));
			SET_FLAG(variant->flags, 0, FALSE);
			game_engine_variant_cleanup(variant);
			ustrncpy(variant->human_readable_game_description, name, MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1);
			variant->human_readable_game_description[MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1] = 0;

			saved_game_file_generate_checksum(block, sizeof(struct game_variant), block + sizeof(struct game_variant));

			if (!(file_set_position(&file, 0) && file_write(&file, PLAYLIST_PROFILE_BLOCK_SIZE, block)))
			{
				error(_error_silent, "failed to initialize newly created playlist profile");
				delete_enumerated_saved_game_file(profile_index);
				profile_index = NONE;
			}

			saved_game_file_close(&file, profile_index);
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
	byte checksum[PLAYLIST_PROFILE_CHECKSUM_SIZE];

	match_assert(THIS_FILE, 243, full_path && variant);

	if (file_reference_create_from_path(&file, full_path, FALSE) && file_open(&file, FLAG(0)))
	{
		if (file_read(&file, PLAYLIST_PROFILE_BLOCK_SIZE, &block))
		{
			saved_game_file_generate_checksum(&block, sizeof(struct game_variant), checksum);
			if (!csmemcmp(checksum, block.checksum, PLAYLIST_PROFILE_CHECKSUM_SIZE))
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
	return playlist_profile_globals.number_of_default_profiles_on_disk;
}

static void playlist_profile_create_default_profiles_on_disk(
	void)
{
	long string_list_index = tag_loaded('ustr', "ui\\default_multiplayer_game_setting_names");

	if (string_list_index != NONE)
	{
		long i;

		for (i = 0; i < NUMBER_OF_DEFAULT_PLAYLIST_PROFILES; i++)
		{
			struct game_variant variant;
			char path[256];
			wchar_t const *name;
			struct playlist_profile_block block;
			struct file_reference file;
			boolean success = FALSE;

			variant = default_playlist_profile_build_procs[i]();

			_snprintf(path, 255, "z:\\saved\\playlists\\default_playlist\\%02d", i);
			path[255] = '\0';
			directory_create_or_delete_contents(path);
			csstrncat(path, "\\blam.lst", 255);
			path[255] = '\0';

			name = unicode_string_list_get_string(string_list_index, (short)i);
			csmemcpy(&block, &variant, sizeof(struct game_variant));
			ustrncpy(block.variant.human_readable_game_description, name, MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1);
			block.variant.human_readable_game_description[MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1] = 0;
			block.variant.flags |= i << 8;
			saved_game_file_generate_checksum(&block, sizeof(struct game_variant), block.checksum);

			if (file_reference_create_from_path(&file, path, FALSE)
				&& file_create(&file)
				&& file_open(&file, FLAG(1))
				&& file_set_position(&file, 0))
			{
				success = file_write(&file, PLAYLIST_PROFILE_BLOCK_SIZE, &block);
				file_close(&file);
			}

			if (success == TRUE)
			{
				playlist_profile_globals.number_of_default_profiles_on_disk++;
			}
			else
			{
				error(_error_silent, "failed to create default playlist profile file '%s' on disk", path);
			}
		}

		saved_game_files_notify_memory_units_changed();
	}
	else
	{
		error(_error_silent, "failed to load localized default variant names string list tag; no default game variants enumerated");
	}
}

static boolean playlist_profile_read(
	long profile_index,
	struct game_variant *variant)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 396, variant);

	if (playlist_profile_globals.write_thread)
	{
		error(_error_silent, "waiting for asynchronous playlist profile io to finish...");
		while (!thread_has_exited(playlist_profile_globals.write_thread));
		dispose_thread(playlist_profile_globals.write_thread);
		playlist_profile_globals.write_thread = NULL;
	}

	if (TEST_FLAG(profile_index, _saved_game_file_index_checksum_valid_bit))
	{
		if (saved_game_files_take_mutex())
		{
			struct file_reference file;

			if (saved_game_file_open(&file, profile_index))
			{
				struct game_variant default_variant;
				byte checksum[PLAYLIST_PROFILE_CHECKSUM_SIZE];
				struct playlist_profile_block block;

				if (file_read(&file, PLAYLIST_PROFILE_BLOCK_SIZE, &block))
				{
					saved_game_file_generate_checksum(&block, sizeof(struct game_variant), checksum);
					if (!csmemcmp(checksum, block.checksum, PLAYLIST_PROFILE_CHECKSUM_SIZE))
					{
						csmemcpy(variant, &block, sizeof(struct game_variant));
					}
					else
					{
						default_variant = build_game_variant_slayer();
						error(_error_silent, "checksum failed on playlist profile file, sanitizing memory resident version...");
						default_variant.flags = 0;
						ustrncpy(default_variant.human_readable_game_description, saved_game_file_get_display_name(profile_index), MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1);
						default_variant.human_readable_game_description[MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1] = 0;
						csmemcpy(variant, &default_variant, sizeof(struct game_variant));
					}
					success = TRUE;
				}
				else
				{
					error(_error_silent, "failed to read playlist profile from file");
				}

				saved_game_file_close(&file, profile_index);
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
	}
	else
	{
		struct game_variant default_variant;

		default_variant = build_game_variant_slayer();
		error(_error_silent, "checksum failed on playlist profile file, sanitizing memory resident version...");
		default_variant.flags = 0;
		ustrncpy(default_variant.human_readable_game_description, saved_game_file_get_display_name(profile_index), MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1);
		default_variant.human_readable_game_description[MAXIMUM_GAME_VARIANT_DESCRIPTION_LENGTH - 1] = 0;
		csmemcpy(variant, &default_variant, sizeof(struct game_variant));
		success = TRUE;
	}

	return success;
}

static unsigned long __stdcall playlist_profile_write_thread_proc(
	void *parameter)
{
	struct playlist_profile_write_internal_input *input = parameter;

	match_assert(THIS_FILE, 514, input);

	error(_error_silent, "begin playlist profile write");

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
			saved_game_file_generate_checksum(&block, sizeof(struct game_variant), block.checksum);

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

	error(_error_silent, "end playlist profile write");

	return 0;
}

void playlist_profiles_enumerate_available_to_local_player_index(
	short local_player_index,
	unsigned short *count,
	long *profile_indices)
{
	static boolean first_enumeration = TRUE;

	if (first_enumeration == TRUE)
	{
		playlist_profile_create_default_profiles_on_disk();
		first_enumeration = FALSE;
	}

	saved_game_files_enumerate_available_to_local_player_index(local_player_index, _saved_game_file_type_playlist_profile, count, profile_indices, TRUE);
}

boolean playlist_profile_get(
	long profile_index,
	struct game_variant *variant)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 217, variant);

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

static void playlist_profile_write(
	long profile_index,
	struct game_variant *variant)
{
	match_assert(THIS_FILE, 490, variant);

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
	match_assert(THIS_FILE, 305, variant);

	if (profile_index != NONE)
	{
		game_engine_variant_cleanup(variant);
		playlist_profile_write(profile_index, variant);
	}
}
