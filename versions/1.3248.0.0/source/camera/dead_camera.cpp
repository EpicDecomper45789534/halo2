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
