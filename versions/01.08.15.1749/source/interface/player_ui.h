#ifndef __PLAYER_UI_H__
#define __PLAYER_UI_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct game_variant;
struct player_profile;

/* ---------- prototypes */

short player_ui_get_single_player_local_player_controller(short index);
short player_ui_get_single_player_local_player_from_controller(short gamepad_index);
boolean player_ui_rumble_disabled(short local_player_index);
boolean player_ui_local_player_wants_to_play_multiplayer(short local_player_index);
struct game_variant *player_ui_get_edit_playlist_profile(void);
struct player_profile *player_ui_get_edit_player_profile(void);
void player_ui_begin_editing_profile(long saved_game_file_index);
void player_ui_end_editing_profile(void);
boolean player_ui_save_profile(void);
void player_ui_set_active_player_profile(short local_player_index, long saved_game_file_index, struct player_profile *profile);
void player_ui_get_active_player_profile(short local_player_index, struct player_profile *profile);
long player_ui_get_active_player_profile_index(short local_player_index);
void player_ui_set_game_variant(struct game_variant *variant);
void player_ui_local_player_joined_multiplayer_game(short local_player_index);
void player_ui_clear_multiplayer_joins(void);
void player_ui_clear_multiplayer_variant(void);
void player_ui_reset_single_player_local_player_controllers(void);
void player_ui_set_single_player_local_player_controller(short local_player_index, short controller_index);
boolean player_ui_get_path_to_local_player_profile_directory(short local_player_index, char *path);
void player_ui_initialize(void);
void player_ui_dispose(void);
boolean player_ui_game_variant_specified(struct game_variant *variant);
void player_ui_fast_setup_network_server(void);
void player_ui_activate_all_solo_levels(void);
void player0_look_invert_pitch(boolean invert);

#endif
