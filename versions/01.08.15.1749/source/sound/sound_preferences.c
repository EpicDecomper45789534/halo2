/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_preferences.h"

/* ---------- globals */

static struct sound_preferences default_sound_preferences =
{
	0,
	{ 10, 51, 10, 10 },
	{ 9, 46, 9, 9 }
};

unsigned short sound_channel_type_flags[NUMBER_OF_SOUND_CHANNEL_TYPES] =
{
	FLAG(_sound_channel_compressed_bit),
	FLAG(_sound_channel_compressed_bit) | FLAG(_sound_channel_3d_bit),
	FLAG(_sound_channel_compressed_bit) | FLAG(_sound_channel_stereo_bit),
	FLAG(_sound_channel_compressed_bit) | FLAG(_sound_channel_44k_bit) | FLAG(_sound_channel_stereo_bit)
};

/* ---------- public code */

void read_sound_preferences(struct sound_preferences **preferences)
{
	*preferences = &default_sound_preferences;
}

void write_sound_preferences(void)
{
}
