#ifndef __GAME_ENGINE_MULTIPLAYER_SOUNDS_H__
#define __GAME_ENGINE_MULTIPLAYER_SOUNDS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void game_engine_intialize_queued_sounds(void);
void game_engine_update_multiplayer_sound(void);
void game_engine_play_multiplayer_sound(long index);

#endif
