/*
HUD_SOUNDS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/hud_definitions.h"
#include "interface/hud_sounds.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\hud_sounds.c"

/* ---------- code */

void hud_play_sound(short local_player_index, long type_flags, struct tag_block *sounds, long *sound_handles, unsigned short *sound_flags)
{
	short sound_index;

	for (sound_index = 0; sound_index < sounds->count; sound_index++)
	{
		struct sound_hud_element_definition *sound = TAG_BLOCK_GET_ELEMENT(sounds, sound_index, struct sound_hud_element_definition);

		if (type_flags & sound->type_flags)
		{
			switch (sound->sound.group_tag)
			{
			case LOOPING_SOUND_DEFINITION_TAG:
				if (sound_handles[sound_index] == NONE)
				{
					sound_handles[sound_index] = unattached_looping_sound_start(sound->sound.index, NONE, sound->scale);
				}
				break;
			case SOUND_DEFINITION_TAG:
				if (sound_handles[sound_index] == NONE || !TEST_FLAG(*sound_flags, sound_index))
				{
					if (sound_handles[sound_index] != NONE)
					{
						sound_stop_impulse(sound_handles[sound_index]);
					}

					sound_handles[sound_index] = unspatialized_impulse_sound_new(sound->sound.index, sound->scale);
				}
				break;
			default:
				match_unreachable(THIS_FILE, 47);
				break;
			}

			SET_FLAG(*sound_flags, sound_index, TRUE);
		}
		else if (sound_handles[sound_index] != NONE)
		{
			switch (sound->sound.group_tag)
			{
			case LOOPING_SOUND_DEFINITION_TAG:
				unattached_looping_sound_stop(sound_handles[sound_index]);
				break;
			case SOUND_DEFINITION_TAG:
				break;
			default:
				match_unreachable(THIS_FILE, 64);
				break;
			}

			sound_handles[sound_index] = NONE;
			SET_FLAG(*sound_flags, sound_index, FALSE);
		}
	}

	return;
}
