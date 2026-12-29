#ifndef __PLAYER_PROFILE_H__
#define __PLAYER_PROFILE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"

/* ---------- types */

enum
{
	MAXIMUM_PLAYER_PROFILE_NAME_LENGTH = 11,
	NUMBER_OF_SINGLE_PLAYER_LEVELS = 10,
	NUMBER_OF_PLAYER_PROFILE_COLORS = 18
};

struct player_profile_controller_settings
{
	byte button_preset;
	byte joystick_preset;
	byte look_sensitivity;
	byte invert_look;
	byte vibration_disabled;
	byte flight_stick_aircraft_controls;
	byte autocenter;
	byte unknown_07;
};

struct player_profile
{
	wchar_t player_name[MAXIMUM_PLAYER_PROFILE_NAME_LENGTH+1];
	short primary_color_index;
	word flags;
	byte single_player_map_flags[NUMBER_OF_SINGLE_PLAYER_LEVELS];
	short last_single_player_map_played;
	struct player_profile_controller_settings controller_settings;
};

/* ---------- prototypes */

long player_profile_new(short local_player_index, wchar_t *name);
boolean player_profile_get(long saved_game_file_index, struct player_profile *profile);
void player_profile_delete(long saved_game_file_index);
short player_profile_number_of_available_primary_colors(void);
void player_profiles_enumerate_available_to_local_player_index(short local_player_index, unsigned short *count, long *indices, boolean include_create_new);
void player_profile_get_highest_completed_solo_level(struct player_profile *profile, short *level, short *difficulty);
void player_profile_save(long saved_game_file_index, struct player_profile *profile);
boolean player_profile_get_enclosing_directory_path(long saved_game_file_index, char *path);

void player_profiles_initialize(void);
void player_profiles_dispose(void);
boolean player_profile_get_from_path(char const *full_path, struct player_profile *profile);
real_rgb_color player_profile_get_rgb_color(long color_index);
real_argb_color player_profile_get_argb_color(long color_index);
long player_profile_get_random_good_color(void);
long player_profile_get_random_color(void);
void player_profile_save_last_level_played(short local_player_index);
void player_profile_save_level_completed(short local_player_index);

#endif
