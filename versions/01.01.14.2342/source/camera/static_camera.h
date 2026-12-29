#ifndef __STATIC_CAMERA_H__
#define __STATIC_CAMERA_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct static_camera
{
	real_point3d position;
	real focus_distance;
	real_vector3d forward;
	real_vector3d up;
	real field_of_view;
	long time;
	unsigned long flags;
	boolean command_issued;
};

/* ---------- prototypes */

void static_camera_new(struct static_camera *camera, real_point3d const *position, real focus_distance, real_vector3d const *forward, real_vector3d const *up, real field_of_view, long time, unsigned long flags);
void static_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);

#endif
