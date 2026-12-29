#ifndef __PLAYER_RUMBLE_H__
#define __PLAYER_RUMBLE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct vibrate_definition;

void rumble_initialize(void);
void rumble_dispose(void);
void rumble_initialize_for_new_map(void);
void rumble_dispose_from_old_map(void);
void rumble_player_set_scripted_values(real left, real right);
void rumble_player_set_scale(real scale);
void rumble_player_impulse(short local_player_index, struct vibrate_definition const *rumble_definition, real scale, real time_scale);
void rumble_player_clear(short local_player_index);
void rumble_clear_all_now(void);
void rumble_player_continuous(short local_player_index, real low_frequency_strength, real high_frequency_strength);
void rumble_update(void);

#endif
