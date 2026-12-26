#ifndef __LENS_FLARE_DEFINITIONS_H__
#define __LENS_FLARE_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct lens_flare_definition
{
	real falloff_angle;
	real cutoff_angle;
	real runtime_cosine_falloff_angle;
	real runtime_cosine_cutoff_angle;
	real occlusion_radius;
	short occlusion_offset_direction;
	word occlusion_pad;
	byte unknown_18[0xD8];
};

#endif
