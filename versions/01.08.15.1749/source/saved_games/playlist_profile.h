#ifndef __PLAYLIST_PROFILE_H__
#define __PLAYLIST_PROFILE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct game_variant;

/* ---------- prototypes */

long playlist_profile_new(short local_player_index, wchar_t *name);
boolean playlist_profile_get(long saved_game_file_index, struct game_variant *variant);
void playlist_profile_delete(long saved_game_file_index);
void playlist_profiles_enumerate_available_to_local_player_index(short local_player_index, unsigned short *count, long *indices);
void playlist_profile_save(long saved_game_file_index, struct game_variant *variant);

boolean playlist_profile_is_default(long saved_game_file_index);
void playlist_profiles_initialize(void);
void playlist_profiles_dispose(void);
boolean playlist_profile_get_from_path(char const *full_path, struct game_variant *variant);
boolean playlist_profile_get_display_name(long profile_index, wchar_t *name);
short playlist_profile_number_of_default_profiles_on_disk(void);

#endif
