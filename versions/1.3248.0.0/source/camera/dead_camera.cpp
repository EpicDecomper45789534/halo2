#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\camera\\dead_camera.cpp"

static real const dead_timer = 3.0f;
static real const multiplayer_switch_timer = 15.0f;
static real const singleplayer_switch_timer = 3.0f;
static real const fast_switch_timer = 2.0f;
static real const falling_camera_delay = 0.33f;

/* ---------- prototypes */

static bool player_has_allies(long player_index);
static long player_get_next_player_with_a_unit(long player_index, long old_player_index, bool match_team);

/* ---------- code */

void dead_camera_new_fast_switch(s_dead_camera *camera, long user_index)
{
	dead_camera_new(camera, user_index, NONE);
	camera->switch_timer = fast_switch_timer;
}

void dead_camera_new(s_dead_camera *camera, long user_index, long unit_index)
{
	s_observer_result const *observer = observer_get_camera(user_index);

	match_assert(THIS_FILE, 53, camera);

	camera->position = observer->position;
	camera->field_of_view = observer_suggested_field_of_view();
	camera->distance = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 57, 2.0f, 6.0f);
	camera->orientation.yaw = _real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 58, 0.0f, 2.0f * _pi);
	camera->orientation.pitch = -(_real_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 59, 0.15f * _pi, 0.35f * _pi));
	camera->timer = dead_timer;
	camera->switch_timer = unit_index != NONE ? k_real_max : (game_is_multiplayer() ? multiplayer_switch_timer : singleplayer_switch_timer);
	camera->player_index = player_index_from_user_index(user_index);
	camera->current_player_index = camera->player_index;
	camera->unit_index = NONE;
	camera->falling_ticks = 0;
	camera->user_index = (char)user_index;

	if (camera->player_index != NONE)
	{
		player_datum const *player = player_get(camera->player_index);

		if (player->unit_index != NONE)
		{
			camera->unit_index = player->unit_index;
		}
		else if (player->dead_unit_index != NONE)
		{
			camera->unit_index = player->dead_unit_index;
		}
		else
		{
			dead_camera_advance(camera);
		}
	}
}

long find_an_object(void)
{
	long object_index = NONE;
	c_object_iterator<object_datum> object_iterator;
	unsigned long type_mask = FLAG(_object_type_scenery);

	object_iterator.begin(type_mask, 0);
	while (object_iterator.next())
	{
		object_datum const *object = object_iterator.get_datum();

		if (object->object.parent_object_index == NONE && object->object.location.cluster_index != NONE)
		{
			object_index = object_iterator.get_index();
		}
	}

	return object_index;
}

void dead_camera_advance(s_dead_camera *camera)
{
	long unit_index = NONE;
	bool has_teams = false;

	if (game_is_multiplayer())
	{
		has_teams = game_engine_has_teams();
	}
	else
	{
		has_teams = player_has_allies(camera->player_index);
	}

	camera->current_player_index = player_get_next_player_with_a_unit(camera->player_index, camera->current_player_index, has_teams);
	if (camera->current_player_index != NONE)
	{
		unit_index = player_get(camera->current_player_index)->unit_index;
	}

	if (unit_index != camera->unit_index && unit_index != NONE)
	{
		camera->timer = dead_timer;
		camera->unit_index = unit_index;
		camera->falling_ticks = 0;
	}

	camera->switch_timer = game_is_multiplayer() ? multiplayer_switch_timer : singleplayer_switch_timer;
}

static bool player_has_allies(long player_index)
{
	long team_index = player_get(player_index)->configuration.team_index;
	bool has_allies = false;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player_iterator.get_index() != player_index && player->configuration.team_index == team_index)
		{
			has_allies = true;
			break;
		}
	}

	return has_allies;
}

static long player_get_next_player_with_a_unit(long player_index, long old_player_index, bool match_team)
{
	long team_index = match_team ? player_get(player_index)->configuration.team_index : NONE;
	long found_player_index = NONE;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum const *player = player_iterator.get_datum();

		if (player_iterator.get_index() != player_index && player->unit_index != NONE && (!match_team || player->configuration.team_index == team_index))
		{
			if (found_player_index == NONE)
			{
				found_player_index = player_iterator.get_index();
			}
			else if (DATUM_INDEX_TO_ABSOLUTE_INDEX(player_iterator.get_index()) > DATUM_INDEX_TO_ABSOLUTE_INDEX(old_player_index))
			{
				found_player_index = player_iterator.get_index();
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
