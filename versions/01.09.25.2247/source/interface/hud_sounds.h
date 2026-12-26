#ifndef __HUD_SOUNDS_H__
#define __HUD_SOUNDS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

void hud_play_sound(short local_player_index, long type_flags, struct tag_block *sounds, long *sound_handles, unsigned short *sound_flags);

#endif
