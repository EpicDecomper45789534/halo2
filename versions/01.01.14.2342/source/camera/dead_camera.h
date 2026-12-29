#ifndef __DEAD_CAMERA_H__
#define __DEAD_CAMERA_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct dead_camera
{
	real_point3d position;
	real_euler_angles2d orientation;
	real distance;
	real field_of_view;
	real timer;
	long player_index;
	long current_player_index;
	long unit_index;
	real switch_timer;
};

/* ---------- prototypes */

void dead_camera_new(struct dead_camera *camera, short local_player_index, long unit_index);
void dead_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);

#endif
