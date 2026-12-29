#ifndef __OBJECT_SHADOWS_H__
#define __OBJECT_SHADOWS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- types */

struct object_shadow
{
	real bounding_radius;
	real_rectangle3d bounds;
	short model_count;
	short unknown_1E;
};

/* ---------- prototypes */

boolean object_build_shadow(long object_index, void *matrix, struct object_shadow *shadow);

#endif
