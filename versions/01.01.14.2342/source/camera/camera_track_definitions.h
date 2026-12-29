#ifndef __CAMERA_TRACK_DEFINITIONS_H__
#define __CAMERA_TRACK_DEFINITIONS_H__

/* ---------- headers */

#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define CAMERA_TRACK_TAG 'trak'

/* ---------- types */

struct camera_track_definition
{
	unsigned long flags;
	struct tag_block control_points;                     /* camera_track_control_point */
	long unused[8];
};

struct camera_track_control_point
{
	real_vector3d position;
	real_quaternion orientation;
	long unused[8];
};

#endif
