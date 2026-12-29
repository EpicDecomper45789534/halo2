#ifndef __SOUND_PREFERENCES_H__
#define __SOUND_PREFERENCES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/platform_sound.h"

/* ---------- types */

struct sound_preferences
{
	short platform_code;
	short channel_count;
	short channel_types[MAXIMUM_SOUND_CHANNELS];
};

/* ---------- prototypes */

void read_sound_preferences(struct sound_preferences **preferences);
void write_sound_preferences(void);

#endif
