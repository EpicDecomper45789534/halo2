/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\dead_camera.c"

/* ---------- prototypes */

static boolean player_has_allies(long player_index);
static long player_get_next_player_with_a_unit(long player_index, long old_player_index, boolean match_team);

/* ---------- globals */

static real const dead_camera_timer = 3.0f;
static real const multiplayer_switch_timer = 15.0f;
static real const singleplayer_switch_timer = 3.0f;

/* ---------- public code */

void dead_camera_new(struct dead_camera *camera, short local_player_index, long unit_index)
{
	struct observer_result const *observer = observer_get_camera(local_player_index);

	match_assert(THIS_FILE, 23, camera);

	camera->position = observer->position;
	camera->field_of_view = 70.0f * _pi / 180.0f;
	camera->distance = real_local_random_range(2.0f, 6.0f);
	camera->orientation.yaw = real_local_random_range(0.0f, 2.0f * _pi);
	camera->orientation.pitch = -real_local_random_range(0.15f * _pi, 0.35f * _pi);
	camera->timer = dead_camera_timer;
	camera->switch_timer = unit_index != NONE ? FLT_MAX : (game_engine_running() ? multiplayer_switch_timer : singleplayer_switch_timer);
	camera->player_index = local_player_get_player_index(local_player_index);
	camera->unit_index = unit_index == NONE ? player_get(camera->player_index)->dead_unit_index : unit_index;
	camera->current_player_index = camera->player_index;
}

void dead_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result)
{
	struct dead_camera *camera = (struct dead_camera *)camera_data;
	struct object_datum *object = camera->unit_index != NONE ? object_try_and_get(camera->unit_index) : NULL;

	if (object)
	{
		result->focus_position = object->object.bounding_sphere_center;
	}
	else
	{
		result->focus_position = camera->position;
	}

	result->focus_distance = camera->distance;
	vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
	observer_up_from_forward(&result->forward, &result->up);
	result->field_of_view = camera->field_of_view;
	result->focus_offset = *global_zero_vector3d;
	result->focus_velocity = *global_zero_vector3d;
	result->flags = FLAG(_observer_command_valid_bit);
	result->timer = MAX(0.0f, camera->timer);
	result->position_timer = 0.0f;
	result->position_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);

	if (camera->timer == dead_camera_timer)
	{
		result->focus_distance = 0.5f;
		result->distance_timer = 0.0f;
		result->distance_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
	}

	camera->timer -= controls->seconds_elapsed;
	camera->switch_timer = MAX(0.0f, camera->switch_timer - controls->seconds_elapsed);

	if (0.0f == camera->switch_timer && !game_time_get_paused())
	{
		long unit_index;

		camera->current_player_index = player_get_next_player_with_a_unit(camera->player_index, camera->current_player_index, player_has_allies(camera->player_index));
		if (camera->current_player_index != NONE)
		{
			unit_index = player_get(camera->current_player_index)->unit_index;
		}

		if (unit_index != camera->unit_index && unit_index != NONE)
		{
			camera->timer = dead_camera_timer;
			camera->unit_index = unit_index;
		}

		camera->switch_timer = game_engine_running() ? multiplayer_switch_timer : singleplayer_switch_timer;
	}

	match_assert_valid_observer_command(THIS_FILE, 158, result);
}

/* ---------- private code */

static boolean player_has_allies(long player_index)
{
	long team_index = player_get(player_index)->team_index;
	boolean has_allies = FALSE;
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);
	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (iterator.index != player_index && player->team_index == team_index)
		{
			has_allies = TRUE;
			break;
		}
	}

	return has_allies;
}

static long player_get_next_player_with_a_unit(long player_index, long old_player_index, boolean match_team)
{
	long team_index = match_team ? player_get(player_index)->team_index : NONE;
	long found_player_index = NONE;
	struct data_iterator iterator;
	struct player_datum *player;

	data_iterator_new(&iterator, player_data);
	while ((player = (struct player_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (iterator.index != player_index && player->unit_index != NONE && (!match_team || player->team_index == team_index))
		{
			if (found_player_index == NONE)
			{
				found_player_index = iterator.index;
			}
			else if (DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.index) > DATUM_INDEX_TO_ABSOLUTE_INDEX(old_player_index))
			{
				found_player_index = iterator.index;
				break;
			}
		}
	}

	if (found_player_index == NONE)
	{
		found_player_index = old_player_index;
	}

	return found_player_index;
}
