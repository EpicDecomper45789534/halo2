/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "camera/static_camera.h"
#include "math/real_math.h"

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\static_camera.c"

/* ---------- public code */

void static_camera_new(struct static_camera *camera, real_point3d const *position, real focus_distance, real_vector3d const *forward, real_vector3d const *up, real field_of_view, long time, unsigned long flags)
{
	camera->position = *position;
	camera->focus_distance = focus_distance;
	camera->forward = *forward;
	camera->up = *up;
	camera->field_of_view = field_of_view;
	camera->time = time;
	camera->command_issued = FALSE;
	camera->flags = flags;
}

void static_camera_update(void *camera_data, struct camera_control const *action, struct observer_command *result)
{
	struct static_camera *camera = (struct static_camera *)camera_data;

	match_assert(THIS_FILE, 36, camera);
	match_assert(THIS_FILE, 37, action);
	match_assert(THIS_FILE, 38, result);

	if (!camera->command_issued)
	{
		result->focus_position = camera->position;
		result->forward = camera->forward;
		result->up = camera->up;
		result->field_of_view = camera->field_of_view;
		result->timer = (real)camera->time;
		result->focus_velocity.i = result->focus_velocity.j = result->focus_velocity.k = 0.0f;
		result->flags = camera->flags | FLAG(_observer_command_valid_bit);
		result->focus_offset = *global_zero_vector3d;
		camera->command_issued = TRUE;

		match_assert_valid_observer_command(THIS_FILE, 53, result);
	}
}
