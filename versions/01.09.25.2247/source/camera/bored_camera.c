/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/bored_camera.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "cseries/cseries_windows.h"
#include "game/player_control.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

enum
{
	MAXIMUM_BORED_CAMERA_COMMAND_COUNT = 3
};

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\bored_camera.c"

/* ---------- prototypes */

static long bored_camera_command_threshold(long command_count);
static long bored_camera_command_time(long command_count);

/* ---------- public code */

void bored_camera_new(struct bored_camera *camera)
{
	camera->command_count = 0;
	camera->last_time = system_milliseconds();
	camera->command_time = 0;
}

static long bored_camera_command_threshold(long command_count)
{
	return 1000 * MIN(command_count, MAXIMUM_BORED_CAMERA_COMMAND_COUNT);
}

static long bored_camera_command_time(long command_count)
{
	return 10000 * MIN(command_count + 1, MAXIMUM_BORED_CAMERA_COMMAND_COUNT);
}

boolean is_bored(void)
{
	return FALSE;
}

boolean is_still_bored(void)
{
	return FALSE;
}

void bored_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result)
{
	long time = system_milliseconds();
	struct bored_camera *camera = (struct bored_camera *)camera_data;

	match_assert(THIS_FILE, 51, camera);
	match_assert(THIS_FILE, 52, result);

	camera->command_time += camera->last_time - time;
	camera->last_time = time;

	if (camera->command_time < bored_camera_command_threshold(camera->command_count))
	{
		long unit_index = player_control_get_aiming_unit_index(controls->local_player_index);
		struct unit_camera_info camera_info;

		player_control_get_unit_camera_info(controls->local_player_index, &camera_info);
		result->focus_position = camera_info.unit_origin;

		if (unit_index != NONE)
		{
			struct unit_camera_track *unit_camera_track = camera_info.unit_camera->unit_camera_tracks.count != 0
				? TAG_BLOCK_GET_ELEMENT(&camera_info.unit_camera->unit_camera_tracks, 0, struct unit_camera_track)
				: NULL;
			real_euler_angles2d facing = *player_control_get_facing_angles(controls->local_player_index);
			real_point3d camera_position;
			long command_time;

			unit_get_camera_position(unit_index, &camera_position);
			facing.pitch = real_local_random_range(-0.35f * _pi, 0.125f * _pi);
			facing.yaw = real_local_random_range(-0.25f * _pi, 0.25f * _pi) + facing.yaw + _pi;
			vector3d_from_euler_angles2d(&result->forward, &facing);
			observer_up_from_forward(&result->forward, &result->up);
			result->field_of_view = real_local_random_range(30.0f * _pi / 180.0f, 1.3962634f);
			result->focus_distance = real_local_random_range(1.0f, 6.0f);
			result->focus_velocity = *global_zero_vector3d;
			command_time = bored_camera_command_time(camera->command_count);
			camera->command_time = command_time;
			result->flags = FLAG(_observer_command_valid_bit);
			result->timer = (real)command_time;
			camera->command_count++;

			match_assert_valid_observer_command(THIS_FILE, 95, result);
		}
	}
}
