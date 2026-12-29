#ifndef __SOUND_PREFERENCES_H__
#define __SOUND_PREFERENCES_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_sound_channel_type_mono_compressed_3d = 0,
	_sound_channel_type_mono_compressed,
	_sound_channel_type_stereo_compressed,
	_sound_channel_type_stereo_compressed_44k,
	NUMBER_OF_SOUND_CHANNEL_TYPES
};

enum
{
	_sound_channel_3d_bit = 0,
	_sound_channel_stereo_bit,
	_sound_channel_44k_bit,
	_sound_channel_compressed_bit,
	NUMBER_OF_SOUND_CHANNEL_TYPE_FLAGS
};

/* ---------- types */

struct sound_preferences
{
	short platform_code;
	short actual_channel_counts[NUMBER_OF_SOUND_CHANNEL_TYPES];
	short virtual_channel_counts[NUMBER_OF_SOUND_CHANNEL_TYPES];
};

/* ---------- globals */

extern unsigned short sound_channel_type_flags[NUMBER_OF_SOUND_CHANNEL_TYPES];

/* ---------- prototypes */

void read_sound_preferences(struct sound_preferences **preferences);
void write_sound_preferences(void);

#endif
