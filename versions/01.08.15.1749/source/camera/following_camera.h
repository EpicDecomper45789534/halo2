#ifndef __FOLLOWING_CAMERA_H__
#define __FOLLOWING_CAMERA_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct following_camera
{
	boolean initialized;
	boolean confined;
	boolean crouched;
	boolean zoomed;
	short zoom_level;
	long unit_index;
	short seat_index;
	real_euler_angles2d facing_offset;
	real distance_scale;
};

/* ---------- prototypes */

void following_camera_new(struct following_camera *camera);
void following_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward);
void following_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);

#endif
