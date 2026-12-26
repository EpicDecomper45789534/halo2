#ifndef __ORBITING_CAMERA_H__
#define __ORBITING_CAMERA_H__

/* ---------- headers */

#include "math/real_math_types.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct orbiting_camera
{
	real_euler_angles2d orientation;
	real distance;
};

/* ---------- prototypes */

void orbiting_camera_new(struct orbiting_camera *camera, real distance, real_vector3d const *facing);
void orbiting_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);

#endif
