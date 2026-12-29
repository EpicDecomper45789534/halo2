#ifndef __PLATFORM_SOUND_H__
#define __PLATFORM_SOUND_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "sound/sound_definitions.h"
#include "sound/sound_manager.h"

/* ---------- forward declarations */

struct sound_preferences;
struct sound_permutation;

/* ---------- constants */

enum
{
	MAXIMUM_SOUND_CHANNELS = 256
};

enum
{
	_sound_channel_type_mono_adpcm_22k = 0,
	_sound_channel_type_stereo_adpcm_22k,
	_sound_channel_type_stereo_adpcm_44k,
	NUMBER_OF_SOUND_CHANNEL_TYPES
};

/* ---------- types */

struct platform_sound_listener_properties
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real_vector3d translational_velocity;
	struct sound_environment const *environment;
};

struct platform_sound_channel_properties
{
	real minimum_distance;
	real maximum_distance;
	real pitch;
	real gain;
	real inner_cone_angle;
	real outer_cone_angle;
	real outer_cone_gain;
	real reverb_damping_factor;
};

struct platform_sound_manager_definition
{
	short platform_code;
	boolean (*initialize)(struct sound_preferences *preferences);
	void (*dispose)(void);
	void (*set_listener_properties)(struct platform_sound_listener_properties const *properties);
	void (*end_scene)(void);
	void (*queue_sound_to_channel)(short channel_index, struct sound_permutation *permutation);
	void (*update_channel)(short channel_index);
	void (*stop_channel)(short channel_index);
	short (*get_channel_state)(short channel_index);
	void (*set_channel_location)(short channel_index, boolean spatialize, struct sound_location const *location, real obstruction, real occlusion);
	void (*set_channel_properties)(short channel_index, struct platform_sound_channel_properties const *properties, boolean update);
};

/* ---------- globals */

extern boolean debug_sound_channels;

/* ---------- inline code */

__inline boolean sound_valid_for_channel(
	short compression,
	short encoding,
	short sample_rate,
	short channel_type)
{
	boolean result = FALSE;

	switch (channel_type)
	{
		case _sound_channel_type_mono_adpcm_22k:
			if (encoding==_sound_encoding_mono && sample_rate==_sound_sample_rate_22k && compression==1)
			{
				result = TRUE;
			}
			break;

		case _sound_channel_type_stereo_adpcm_22k:
			if (encoding==_sound_encoding_stereo && sample_rate==_sound_sample_rate_22k && compression==1)
			{
				result = TRUE;
			}
			break;

		case _sound_channel_type_stereo_adpcm_44k:
			if (encoding==_sound_encoding_stereo && sample_rate==_sound_sample_rate_44k && compression==1)
			{
				result = TRUE;
			}
			break;

		default:
			match_halt("c:\\halo\\source\\sound\\platform_sound.h", 121);
	}

	return result;
}

#endif
