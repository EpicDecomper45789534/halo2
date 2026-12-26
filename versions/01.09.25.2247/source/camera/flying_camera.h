#ifndef __FLYING_CAMERA_H__
#define __FLYING_CAMERA_H__

/* ---------- headers */

#include "math/real_math_types.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct flying_camera
{
	real_point3d position;
	real_euler_angles2d orientation;
	real roll;
	real field_of_view;
};

/* ---------- prototypes */

void flying_camera_new(struct flying_camera *camera);
void flying_camera_new_from_point_and_vector(struct flying_camera *camera, real_point3d const *position, real_vector3d const *forward);
void flying_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);

#endif
