/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include "bungie_net/common/thread_win32.h"
#include "cseries/errors.h"
#include "game/game.h"
#include "interface/player_ui.h"
#include "main/main.h"
#include "math/random_math.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\saved games\\player_profile.c"

enum
{
	NUMBER_OF_DEFAULT_PROFILES = 2,
	PLAYER_PROFILE_BLOCK_SIZE = 512,
	PLAYER_PROFILE_CHECKSUM_SIZE = 20,
	_saved_game_file_type_player_profile = 0
};

/* ---------- types */

struct player_profile_block
{
	struct player_profile profile;
	byte checksum[PLAYER_PROFILE_CHECKSUM_SIZE];
	byte unused[PLAYER_PROFILE_BLOCK_SIZE - sizeof(struct player_profile) - PLAYER_PROFILE_CHECKSUM_SIZE];
};

struct player_profile_write_internal_input
{
	long index;
	struct player_profile profile;
};

struct player_profile_globals
{
	struct player_profile default_profile;
	struct player_profile_write_internal_input write_input;
	struct thread *write_thread;
	boolean initialized;
};

/* ---------- prototypes */

static void build_default_profile(long i, struct player_profile *profile);
static boolean player_profile_read(long profile_index, struct player_profile *profile);
static unsigned long __stdcall player_profile_write_thread_proc(void *parameter);
static void player_profile_create_default_profiles_on_disk(void);
static void player_profile_write(long profile_index, struct player_profile *profile);

/* ---------- globals */

struct player_profile_globals player_profile_globals;

static long const player_profile_colors[NUMBER_OF_PLAYER_PROFILE_COLORS] =
{
	0xffffff, 0x000000, 0xfe0000, 0x0201e3, 0x707e71, 0xffff01,
	0x00ff01, 0xff56b9, 0xab10f4, 0x01ffff, 0x6493ed, 0xff7f00,
	0x1ecc91, 0x006401, 0x603814, 0xc69c6c, 0x9d0b0e, 0xf5999e
};

/* ---------- code */

static __forceinline void player_profile_initialize(
	struct player_profile *profile)
{
	csmemset(profile, 0, sizeof(struct player_profile));
	profile->primary_color_index = NONE;
	profile->controller_settings.look_sensitivity = 3;
	profile->controller_settings.invert_look = 0;
	profile->controller_settings.flight_stick_aircraft_controls = 0;
	profile->controller_settings.unknown_07 = 0;
	profile->controller_settings.vibration_disabled = 0;
	profile->last_single_player_map_played = 0;
	profile->controller_settings.button_preset = 0;
	profile->controller_settings.joystick_preset = 0;
	profile->flags = 0;
}

static __inline void player_profile_check_solo_level(
	byte flags,
	short level_index,
	short *level,
	short *difficulty)
{
	if (flags)
	{
		if (TEST_FLAG(flags, 3))
		{
			*level = level_index;
			*difficulty = 3;
		}
		else if (TEST_FLAG(flags, 2))
		{
			*level = level_index;
			*difficulty = 2;
		}
		else if (TEST_FLAG(flags, 1))
		{
			*level = level_index;
			*difficulty = 1;
		}
		else if (TEST_FLAG(flags, 0))
		{
			*level = level_index;
			*difficulty = 0;
		}
	}
}

void player_profiles_dispose(
	void)
{
	if (player_profile_globals.write_thread)
	{
		error(_error_silent, "waiting for asynchronous player profile writes to finish...");
		while (!thread_has_exited(player_profile_globals.write_thread));
		dispose_thread(player_profile_globals.write_thread);
		player_profile_globals.write_thread = NULL;
	}

	csmemset(&player_profile_globals, 0, sizeof(player_profile_globals));
}

void player_profiles_enumerate_available_to_local_player_index(
	short local_player_index,
	unsigned short *count,
	long *profile_indices,
	boolean include_default_profiles)
{
	saved_game_files_enumerate_available_to_local_player_index(local_player_index, _saved_game_file_type_player_profile, count, profile_indices, include_default_profiles);
}

void player_profile_delete(
	long profile_index)
{
	if (profile_index != NONE && !delete_enumerated_saved_game_file(profile_index))
	{
		error(_error_silent, "player_profile_delete() failed (profile index= #0x%lX)", profile_index);
	}
}

boolean player_profile_get_from_path(
	char const *full_path,
	struct player_profile *profile)
{
	boolean success = FALSE;
	struct file_reference file;
	struct player_profile_block block;
	byte checksum[PLAYER_PROFILE_CHECKSUM_SIZE];

	match_assert(THIS_FILE, 216, full_path && profile);

	if (file_reference_create_from_path(&file, full_path, FALSE) && file_open(&file, FLAG(0)))
	{
		if (file_read(&file, PLAYER_PROFILE_BLOCK_SIZE, &block))
		{
			saved_game_file_generate_checksum(&block, sizeof(struct player_profile), checksum);
			if (!csmemcmp(checksum, block.checksum, PLAYER_PROFILE_CHECKSUM_SIZE))
			{
				csmemcpy(profile, &block, sizeof(struct player_profile));
				success = TRUE;
			}
			else
			{
				error(_error_silent, "checksum failed on player profile file");
			}
		}
		else
		{
			error(_error_silent, "failed to read player profile");
		}

		file_close(&file);
	}
	else
	{
		error(_error_silent, "failed to open player profile file");
	}

	return success;
}

short player_profile_number_of_available_primary_colors(
	void)
{
	return NUMBER_OF_PLAYER_PROFILE_COLORS;
}

real_rgb_color player_profile_get_rgb_color(
	long color_index)
{
	real_rgb_color color;
	long packed_color;

	color_index = color_index < NUMBER_OF_PLAYER_PROFILE_COLORS - 1 ? color_index : NUMBER_OF_PLAYER_PROFILE_COLORS - 1;
	color_index = color_index < 0 ? 0 : color_index;
	packed_color = player_profile_colors[color_index];

	color.red = (real)((packed_color >> 16) & 0xff) * (1.0f / 255.0f);
	color.green = (real)((packed_color >> 8) & 0xff) * (1.0f / 255.0f);
	color.blue = (real)(packed_color & 0xff) * (1.0f / 255.0f);

	return color;
}

void player_profile_get_highest_completed_solo_level(
	struct player_profile *profile,
	short *level,
	short *difficulty)
{
	match_assert(THIS_FILE, 440, profile && level && difficulty);

	*level = NONE;
	*difficulty = 1;

	player_profile_check_solo_level(profile->single_player_map_flags[0], 0, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[1], 1, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[2], 2, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[3], 3, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[4], 4, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[5], 5, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[6], 6, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[7], 7, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[8], 8, level, difficulty);
	player_profile_check_solo_level(profile->single_player_map_flags[9], 9, level, difficulty);
}

boolean player_profile_get_enclosing_directory_path(
	long profile_index,
	char *path)
{
	return saved_game_file_get_path_to_enclosing_directory(profile_index, path);
}

static void build_default_profile(
	long i,
	struct player_profile *profile)
{
	match_assert(THIS_FILE, 567, (profile != NULL) && (i>=0) && (i<NUMBER_OF_DEFAULT_PROFILES));

	csmemset(profile, 0, sizeof(struct player_profile));
	profile->primary_color_index = NONE;
	profile->controller_settings.look_sensitivity = 3;
	profile->controller_settings.invert_look = 0;
	profile->controller_settings.flight_stick_aircraft_controls = 0;
	profile->controller_settings.unknown_07 = 0;
	profile->flags |= (i << 8) | FLAG(0);
	profile->controller_settings.vibration_disabled = 0;
	profile->last_single_player_map_played = 0;

	switch (i)
	{
	case 1:
		profile->controller_settings.invert_look = 1;
	case 0:
		profile->controller_settings.button_preset = 0;
		profile->controller_settings.joystick_preset = 0;
		break;

	default:
		match_vassert(THIS_FILE, 594, FALSE, "unknown default profile configuration requested");
		break;
	}
}

static boolean player_profile_read(
	long profile_index,
	struct player_profile *profile)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 609, profile);

	if (player_profile_globals.write_thread)
	{
		error(_error_silent, "waiting for asynchronous player profile io to finish...");
		while (!thread_has_exited(player_profile_globals.write_thread));
		dispose_thread(player_profile_globals.write_thread);
		player_profile_globals.write_thread = NULL;
	}

	if (TEST_FLAG(profile_index, _saved_game_file_index_checksum_valid_bit))
	{
		if (saved_game_files_take_mutex())
		{
			struct file_reference file;

			if (saved_game_file_open(&file, profile_index))
			{
				struct player_profile default_profile;
				byte checksum[PLAYER_PROFILE_CHECKSUM_SIZE];
				struct player_profile_block block;

				if (file_read(&file, PLAYER_PROFILE_BLOCK_SIZE, &block))
				{
					saved_game_file_generate_checksum(&block, sizeof(struct player_profile), checksum);
					if (!csmemcmp(checksum, block.checksum, PLAYER_PROFILE_CHECKSUM_SIZE))
					{
						csmemcpy(profile, &block, sizeof(struct player_profile));
					}
					else
					{
						error(_error_silent, "checksum failed on player profile file, sanitizing memory resident version...");
						player_profile_initialize(&default_profile);
						ustrncpy(default_profile.player_name, saved_game_file_get_display_name(profile_index), MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
						default_profile.player_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
						csmemcpy(profile, &default_profile, sizeof(struct player_profile));
					}
					success = TRUE;
				}
				else
				{
					error(_error_silent, "failed to read player profile from file");
				}

				saved_game_file_close(&file, profile_index);
			}
			else
			{
				error(_error_silent, "failed to open player profile file");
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
		struct player_profile default_profile;

		error(_error_silent, "checksum failed on player profile file, sanitizing memory resident version...");
		player_profile_initialize(&default_profile);
		ustrncpy(default_profile.player_name, saved_game_file_get_display_name(profile_index), MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
		default_profile.player_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;
		csmemcpy(profile, &default_profile, sizeof(struct player_profile));
		success = TRUE;
	}

	return success;
}

static unsigned long __stdcall player_profile_write_thread_proc(
	void *parameter)
{
	struct player_profile_write_internal_input *input = parameter;

	match_assert(THIS_FILE, 727, input);

	error(_error_silent, "begin player profile write");

	if (saved_game_files_take_mutex())
	{
		long profile_index = input->index;
		struct file_reference file;
		boolean failed = FALSE;
		struct player_profile *profile = &input->profile;

		if (saved_game_file_open(&file, profile_index))
		{
			struct player_profile_block block;

			csmemcpy(&block, profile, sizeof(struct player_profile));
			saved_game_file_generate_checksum(&block, sizeof(struct player_profile), block.checksum);

			if (!(file_set_position(&file, 0) && file_write(&file, PLAYER_PROFILE_BLOCK_SIZE, &block)))
			{
				error(_error_silent, "failed to write player profile to file");
				failed = TRUE;
			}

			if (saved_game_file_close(&file, profile_index))
			{
				if (!synchronize_metadata_display_name_with_profile_name(profile_index, profile->player_name))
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
			error(_error_silent, "failed to open player profile file");
		}

		saved_game_files_release_mutex();
	}
	else
	{
		error(_error_silent, "failed to get saved game files mutex; perhaps another operation is in progress?");
	}

	error(_error_silent, "end player profile write");

	return 0;
}

long player_profile_new(
	short local_player_index,
	wchar_t *name)
{
	long profile_index = create_enumerated_saved_game_file(_saved_game_file_type_player_profile, local_player_index, name);

	if (profile_index != NONE)
	{
		struct file_reference file;

		if (saved_game_file_open(&file, profile_index))
		{
			char block[PLAYER_PROFILE_BLOCK_SIZE] = "";
			struct player_profile *profile = (struct player_profile *)block;
#ifdef DEBUG
			long level_index;
			long difficulty;
#endif

			player_profile_initialize(profile);
			ustrncpy(profile->player_name, name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
			profile->player_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;

#ifdef DEBUG
			error(_error_silent, "### DEBUG unlocking all solo levels for newly created profile");
			for (level_index = 0; level_index < NUMBER_OF_SINGLE_PLAYER_LEVELS; level_index++)
			{
				difficulty = 0;
				do
				{
					profile->single_player_map_flags[level_index] |= FLAG(difficulty);
					difficulty++;
				}
				while (difficulty < NUMBER_OF_GAME_DIFFICULTY_LEVELS);
			}
#endif

			saved_game_file_generate_checksum(block, sizeof(struct player_profile), block + sizeof(struct player_profile));

			if (!(file_set_position(&file, 0) && file_write(&file, PLAYER_PROFILE_BLOCK_SIZE, block)))
			{
				error(_error_silent, "failed to initialize newly created player profile");
				delete_enumerated_saved_game_file(profile_index);
				profile_index = NONE;
			}

			saved_game_file_close(&file, profile_index);
		}
		else
		{
			error(_error_silent, "failed to open newly created player profile");
			delete_enumerated_saved_game_file(profile_index);
			profile_index = NONE;
		}
	}
	else
	{
		error(_error_silent, "failed to create new player profile");
	}

	return profile_index;
}

boolean player_profile_get(
	long profile_index,
	struct player_profile *profile)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 194, profile);

	if (profile_index == NONE)
	{
		csmemcpy(profile, &player_profile_globals.default_profile, sizeof(struct player_profile));
	}
	else
	{
		success = player_profile_read(profile_index, profile);
	}

	return success;
}

real_argb_color player_profile_get_argb_color(
	long color_index)
{
	real_argb_color color;

	color.rgb = player_profile_get_rgb_color(color_index);
	color.alpha = 1.0f;

	return color;
}

long player_profile_get_random_good_color(
	void)
{
	return local_random_range(0, 3);
}

long player_profile_get_random_color(
	void)
{
	return local_random_range(0, NUMBER_OF_PLAYER_PROFILE_COLORS - 1);
}

static void player_profile_create_default_profiles_on_disk(
	void)
{
	long i;

	for (i = 0; i < NUMBER_OF_DEFAULT_PROFILES; i++)
	{
		struct player_profile_block block;
		char path[256];
		struct file_reference file;
		boolean success = FALSE;

		build_default_profile(i, &block.profile);
		_snprintf(path, 255, "z:\\saved\\player_profiles\\default_profile\\%02d.sav", i);

		if (file_reference_create_from_path(&file, path, FALSE))
		{
			saved_game_file_generate_checksum(&block, sizeof(struct player_profile), block.checksum);

			if (file_create(&file) && file_open(&file, FLAG(1)) && file_set_position(&file, 0))
			{
				success = file_write(&file, PLAYER_PROFILE_BLOCK_SIZE, &block);

				if (!file_close(&file))
				{
					error(_error_silent, "failed to close default player profile file '%s'", path);
				}
			}
		}

		if (!success)
		{
			error(_error_silent, "failed to create/update default player profile file '%s' on disk", path);
		}
	}
}

static void player_profile_write(
	long profile_index,
	struct player_profile *profile)
{
	match_assert(THIS_FILE, 704, profile);

	if (player_profile_globals.write_thread)
	{
		error(_error_silent, "waiting for asynchronous player profile io to finish...");
		while (!thread_has_exited(player_profile_globals.write_thread));
		dispose_thread(player_profile_globals.write_thread);
		player_profile_globals.write_thread = NULL;
	}

	player_profile_globals.write_input.index = profile_index;
	csmemcpy(&player_profile_globals.write_input.profile, profile, sizeof(struct player_profile));
	create_thread(0, player_profile_write_thread_proc, &player_profile_globals.write_input, &player_profile_globals.write_thread);
}

void player_profiles_initialize(
	void)
{
	csmemset(&player_profile_globals, 0, sizeof(player_profile_globals));
	player_profile_globals.initialized = TRUE;
	player_profile_create_default_profiles_on_disk();
}

void player_profile_save(
	long profile_index,
	struct player_profile *profile)
{
	match_assert(THIS_FILE, 256, profile);

	if (profile_index != NONE)
	{
		player_profile_write(profile_index, profile);
	}
}

void player_profile_save_last_level_played(
	short local_player_index)
{
	short level = main_get_current_solo_level();

	match_assert(THIS_FILE, 378, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	if (level != NONE)
	{
		long profile_index;

		match_assert(THIS_FILE, 381, (level>=0) && (level<NUMBER_OF_SINGLE_PLAYER_LEVELS));

		profile_index = player_ui_get_active_player_profile_index(local_player_index);
		if (profile_index != NONE)
		{
			struct player_profile profile;

			player_ui_get_active_player_profile(local_player_index, &profile);
			if (profile.last_single_player_map_played != level)
			{
				profile.last_single_player_map_played = level;
				player_profile_save(profile_index, &profile);
			}
			player_ui_set_active_player_profile(local_player_index, profile_index, &profile);
		}
	}
}

void player_profile_save_level_completed(
	short local_player_index)
{
	short level;
	short difficulty;
	long profile_index;

	match_assert(THIS_FILE, 407, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	level = main_get_current_solo_level();
	difficulty = game_difficulty_level_get();

	match_assert(THIS_FILE, 413, (level>=0) && (level<NUMBER_OF_SINGLE_PLAYER_LEVELS) && (difficulty >= 0) && (difficulty < NUMBER_OF_GAME_DIFFICULTY_LEVELS));

	profile_index = player_ui_get_active_player_profile_index(local_player_index);
	if (profile_index != NONE)
	{
		struct player_profile profile;

		player_ui_get_active_player_profile(local_player_index, &profile);
		profile.single_player_map_flags[level] |= FLAG(difficulty);
		player_profile_save(profile_index, &profile);
		player_ui_set_active_player_profile(local_player_index, profile_index, &profile);
	}
	else
	{
		error(_error_silent, "failed to save player's current level as being completed because the player profile was not found");
	}
}
