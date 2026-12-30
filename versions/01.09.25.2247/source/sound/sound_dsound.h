#ifndef __SOUND_DSOUND_H__
#define __SOUND_DSOUND_H__

/* ---------- headers */

#include <math.h>
#include "cseries/cseries.h"

/* ---------- inline code */

static __inline long dsound_volume_from_gain(real gain, long maximum)
{
	long volume;

	match_assert("c:\\halo\\source\\sound\\sound_dsound.h", 35, gain>=0.f && gain<=1.f);

	if (gain==0.f)
	{
		volume = DSBVOLUME_MIN;
	}
	else
	{
		volume = (long)(log10(gain)*2000.0 + maximum);
		volume = PIN(volume, DSBVOLUME_MIN, maximum);
	}

	return volume;
}

__inline long dsound_frequency_from_pitch(long samples_per_second, real pitch)
{
	match_assert("c:\\halo\\source\\sound\\sound_dsound.h", 54, samples_per_second==22050 || samples_per_second==44100);

	return (long)PIN(samples_per_second*pitch, DSSTREAMFREQUENCY_MIN, DSSTREAMFREQUENCY_MAX);
}

static __inline long dsound_angle_from_angle(real angle)
{
	return (long)(angle*57.29578f);
}

static __inline long dsound_occlusion_from_occlusion(real occlusion)
{
	return dsound_volume_from_gain(1.f - occlusion, 0);
}

static __inline long dsound_obstruction_from_obstruction(real obstruction)
{
	return dsound_volume_from_gain(1.f - obstruction, 0);
}

#endif
