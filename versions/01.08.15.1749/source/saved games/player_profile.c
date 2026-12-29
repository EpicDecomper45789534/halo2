/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include "bungie_net/common/thread_win32.h"
#include "cseries/errors.h"
#include "game/game.h"
#include "interface/player_ui.h"
#include "main/main.h"
#include "math/random_math.h"
#include "memory/crc.h"
#include "saved_games/player_profile.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/files.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\saved games\\player_profile.c"

enum
{
	NUMBER_OF_DEFAULT_PROFILES = 6,
	PLAYER_PROFILE_BLOCK_SIZE = 512,
	_saved_game_file_type_player_profile = 0
};

/* ---------- types */

struct player_profile_block
{
	struct player_profile profile;
	unsigned long checksum;
	byte unused[PLAYER_PROFILE_BLOCK_SIZE - sizeof(struct player_profile) - sizeof(unsigned long)];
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

static __inline void player_profile_check_solo_level(
	byte flags,
	short level_index,
	short *level,
	short *difficulty)
{
	if (flags)
	{
		if (TEST_FLAG(flags, 2))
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
	long *profile_indices)
{
	saved_game_files_enumerate_available_to_local_player_index(local_player_index, _saved_game_file_type_player_profile, count, profile_indices);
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
	unsigned long checksum;

	match_assert(THIS_FILE, 212, full_path && profile);

	if (file_reference_create_from_path(&file, full_path, FALSE) && file_open(&file, FLAG(0)))
	{
		if (file_read(&file, PLAYER_PROFILE_BLOCK_SIZE, &block))
		{
			crc_new(&checksum);
			crc_checksum_buffer(&checksum, &block, sizeof(struct player_profile));
			if (checksum == block.checksum)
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
	match_assert(THIS_FILE, 413, profile && level && difficulty);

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
	match_assert(THIS_FILE, 550, (profile != NULL) && (i>=0) && (i<NUMBER_OF_DEFAULT_PROFILES));

	csmemset(profile, 0, sizeof(struct player_profile));
	profile->primary_color_index = (short)i;
	profile->flags |= (i << 8) | FLAG(0);

	switch (i)
	{
	case 0:
		profile->controller_settings.button_preset = 0;
		profile->controller_settings.joystick_preset = 0;
		break;

	case 1:
		profile->controller_settings.button_preset = 1;
		profile->controller_settings.joystick_preset = 0;
		break;

	case 2:
		profile->controller_settings.button_preset = 2;
		profile->controller_settings.joystick_preset = 0;
		break;

	case 3:
		profile->controller_settings.button_preset = 0;
		profile->controller_settings.joystick_preset = 1;
		break;

	case 4:
		profile->controller_settings.button_preset = 1;
		profile->controller_settings.joystick_preset = 1;
		break;

	case 5:
		profile->controller_settings.button_preset = 2;
		profile->controller_settings.joystick_preset = 1;
		break;

	default:
		match_vassert(THIS_FILE, 590, FALSE, "unknown default profile configuration requested");
		break;
	}
}

static boolean player_profile_read(
	long profile_index,
	struct player_profile *profile)
{
	boolean failed = FALSE;
	boolean success = FALSE;
	struct file_reference file;

	match_assert(THIS_FILE, 605, profile);

	if (saved_game_file_open(&file, profile_index))
	{
		unsigned long checksum;
		struct player_profile_block block;

		if (file_read(&file, PLAYER_PROFILE_BLOCK_SIZE, &block))
		{
			crc_new(&checksum);
			crc_checksum_buffer(&checksum, &block, sizeof(struct player_profile));
			if (checksum == block.checksum)
			{
				csmemcpy(profile, &block, sizeof(struct player_profile));
				success = TRUE;
			}
			else
			{
				error(_error_silent, "checksum failed on player profile file");
				failed = TRUE;
			}
		}
		else
		{
			error(_error_silent, "failed to read player profile from file");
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
		error(_error_silent, "failed to open player profile file");
	}

	return success;
}

static unsigned long __stdcall player_profile_write_thread_proc(
	void *parameter)
{
	struct player_profile_write_internal_input *input = parameter;

	match_assert(THIS_FILE, 679, input);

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
			crc_new(&block.checksum);
			crc_checksum_buffer(&block.checksum, &block, sizeof(struct player_profile));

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

	return 0;
}

long player_profile_new(
	short local_player_index,
	wchar_t *name)
{
	long profile_index = create_enumerated_saved_game_file(_saved_game_file_type_player_profile, local_player_index, name);

	struct file_reference file;

	if (saved_game_file_open(&file, profile_index))
	{
		char block[PLAYER_PROFILE_BLOCK_SIZE] = "";
		struct player_profile *profile = (struct player_profile *)block;
		long level_index;

		ustrncpy(profile->player_name, name, MAXIMUM_PLAYER_PROFILE_NAME_LENGTH);
		profile->player_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH] = 0;

		error(_error_silent, "### DEBUG unlocking all solo levels for newly created profile");
		for (level_index = 0; level_index < NUMBER_OF_SINGLE_PLAYER_LEVELS; level_index++)
		{
			SET_FLAG(profile->single_player_map_flags[level_index], _game_difficulty_level_normal, TRUE);
			SET_FLAG(profile->single_player_map_flags[level_index], _game_difficulty_level_hard, TRUE);
			SET_FLAG(profile->single_player_map_flags[level_index], _game_difficulty_level_impossible, TRUE);
		}

		crc_new((unsigned long *)(profile + 1));
		crc_checksum_buffer((unsigned long *)(profile + 1), block, sizeof(struct player_profile));

		if (!(file_set_position(&file, 0) && file_write(&file, PLAYER_PROFILE_BLOCK_SIZE, block)))
		{
			error(_error_silent, "failed to initialize newly created player profile");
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
		error(_error_silent, "failed to open newly created player profile");
		delete_enumerated_saved_game_file(profile_index);
		profile_index = NONE;
	}

	return profile_index;
}

boolean player_profile_get(
	long profile_index,
	struct player_profile *profile)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 190, profile);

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
		struct player_profile profile;
		struct player_profile_block block;
		char path[256];
		struct file_reference file;
		boolean success;

		build_default_profile(i, &profile);
		_snprintf(path, 255, "t:\\saved\\player_profiles\\default_profile\\%02d.sav", i);

		if (file_reference_create_from_path(&file, path, FALSE))
		{
			csmemcpy(&block, &profile, sizeof(struct player_profile));
			crc_new(&block.checksum);
			crc_checksum_buffer(&block.checksum, &block, sizeof(struct player_profile));

			if (file_create(&file) && file_open(&file, FLAG(1)))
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
	match_assert(THIS_FILE, 655, profile);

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

boolean player_profile_is_default(
	long profile_index)
{
	if (profile_index != NONE)
	{
		struct player_profile profile;

		if (!player_profile_get(profile_index, &profile) || !TEST_FLAG(profile.flags, 0))
		{
			return FALSE;
		}
	}

	return TRUE;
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
	match_assert(THIS_FILE, 253, profile);

	if (profile_index != NONE)
	{
		player_profile_write(profile_index, profile);
	}
}

void player_profile_save_level_completed(
	short local_player_index)
{
	long level;
	long difficulty;

	match_assert(THIS_FILE, 374, (local_player_index>=0) && (local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	level = main_get_current_solo_level();
	difficulty = game_difficulty_level_get();

	if (level != NONE && difficulty >= 0 && difficulty < NUMBER_OF_GAME_DIFFICULTY_LEVELS)
	{
		long profile_index = player_ui_get_active_player_profile_index(player_ui_get_single_player_local_player_controller(local_player_index));

		if (profile_index == NONE)
		{
			error(_error_silent, "need to save level completed info to default profile(s) here");
		}
		else
		{
			struct player_profile profile;

			player_ui_get_active_player_profile(player_ui_get_single_player_local_player_controller(local_player_index), &profile);
			profile.single_player_map_flags[level] |= FLAG(difficulty);
			player_profile_save(profile_index, &profile);
		}
	}
	else
	{
		error(_error_silent, "unknown level/difficulty completed");
	}
}
