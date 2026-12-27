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
