/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "camera/orbiting_camera.h"
#include "game/player_control.h"
#include "math/real_math.h"
#include "objects/objects.h"

/* ---------- constants */

#define ORBITING_CAMERA_MAXIMUM_PITCH (72.0f * _pi / 180.0f)
#define ORBITING_CAMERA_MINIMUM_DISTANCE 0.6f

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\orbiting_camera.c"

/* ---------- globals */

static real const orbiting_camera_field_of_view = 50.0f * _pi / 180.0f;
static real const orbiting_camera_latency = 0.5f;
static real const orbiting_camera_z_offset = 0.52f;

/* ---------- public code */

void orbiting_camera_new(struct orbiting_camera *camera, real distance, real_vector3d const *facing)
{
	camera->distance = distance;
	euler_angles2d_from_vector3d(&camera->orientation, facing);
}

void orbiting_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result)
{
	struct orbiting_camera *camera = (struct orbiting_camera *)camera_data;
	struct unit_camera_info camera_info;

	player_control_get_unit_camera_info(controls->local_player_index, &camera_info);
	result->focus_position = camera_info.unit_origin;

	if (controls->active)
	{
		camera->orientation.yaw -= controls->facing_delta.yaw;
		camera->orientation.pitch = PIN(camera->orientation.pitch - controls->facing_delta.pitch, -ORBITING_CAMERA_MAXIMUM_PITCH, ORBITING_CAMERA_MAXIMUM_PITCH);
		director_inhibit_input(controls->local_player_index);
	}

	camera->distance = MAX(camera->distance - controls->wheel_delta * (1.0f / 3.0f), ORBITING_CAMERA_MINIMUM_DISTANCE);

	if (camera_info.unit_index != NONE)
	{
		vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
		observer_up_from_forward(&result->forward, &result->up);
		object_get_velocities(camera_info.unit_index, &result->focus_velocity, NULL);
		result->focus_position.z += orbiting_camera_z_offset;
		result->flags = FLAG(_observer_command_valid_bit);
	}

	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = camera->distance;
	result->field_of_view = orbiting_camera_field_of_view;
	result->timer = orbiting_camera_latency;

	match_assert_valid_observer_command(THIS_FILE, 71, result);
}
