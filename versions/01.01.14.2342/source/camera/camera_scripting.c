/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/camera_scripting.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/first_person_camera.h"
#include "camera/observer.h"
#include "cseries/errors.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_scripted_camera_point = 0,
	_scripted_camera_animation,
	_scripted_camera_first_person,
	_scripted_camera_dead
};

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\camera_scripting.c"

/* ---------- structures */

struct scripted_camera_globals
{
	boolean enabled;
	boolean changed;
	short mode;
	short camera_point_index;
	real time;
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real field_of_view;
	long object_index;
	long animation_graph_index;
	short animation_index;
};

/* ---------- globals */

static struct scripted_camera_globals scripted_camera_globals;

/* ---------- public code */

void scripted_camera_enable(boolean enabled)
{
	scripted_camera_globals.enabled = enabled;
	scripted_camera_globals.changed = TRUE;
}

void scripted_camera_set_animation(long animation_graph_index, char const *name)
{
	if (animation_graph_index != NONE)
	{
		struct animation_graph *graph = (struct animation_graph *)tag_get('antr', animation_graph_index);

		if (graph->nodes.count == 1)
		{
			short animation_index;

			for (animation_index = 0; animation_index < graph->animations.count; animation_index++)
			{
				struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, animation_index, struct animation);

				if (!stricmp(name, animation->name))
				{
					scripted_camera_globals.camera_point_index = NONE;
					scripted_camera_globals.object_index = NONE;
					scripted_camera_globals.mode = _scripted_camera_animation;
					scripted_camera_globals.changed = TRUE;
					scripted_camera_globals.animation_index = animation_index;
					scripted_camera_globals.animation_graph_index = animation_graph_index;
					scripted_camera_globals.field_of_view = 70.0f * _pi / 180.0f;
					scripted_camera_globals.time = (real)(animation->frame_count / TICKS_PER_SECOND);
					break;
				}
			}
		}
	}
}

void scripted_camera_set_first_person(long object_index)
{
	if (object_index != NONE)
	{
		scripted_camera_globals.mode = _scripted_camera_first_person;
		scripted_camera_globals.changed = TRUE;
		scripted_camera_globals.object_index = object_index;
	}
	else
	{
		error(_error_silent, "cannot set first person camera on a nonexistent unit");
	}
}

void scripted_camera_set_dead(long object_index)
{
	if (object_index != NONE)
	{
		scripted_camera_globals.mode = _scripted_camera_dead;
		scripted_camera_globals.changed = TRUE;
		scripted_camera_globals.object_index = object_index;
	}
	else
	{
		error(_error_silent, "cannot set first person camera on a nonexistent unit");
	}
}

long scripted_camera_object_is_first_person_camera(long object_index)
{
	return scripted_camera_globals.enabled
		&& scripted_camera_globals.mode == _scripted_camera_first_person
		&& scripted_camera_globals.object_index == object_index;
}

void scripted_camera_set(short camera_point_index, short ticks, long object_index)
{
	struct scenario_cutscene_camera_point *camera_point = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_camera_points, camera_point_index, struct scenario_cutscene_camera_point);
	long seconds = ticks / TICKS_PER_SECOND;

	scripted_camera_globals.mode = _scripted_camera_point;
	scripted_camera_globals.changed = TRUE;
	scripted_camera_globals.camera_point_index = camera_point_index;
	scripted_camera_globals.position = camera_point->position;
	vectors3d_from_euler_angles3d(&scripted_camera_globals.forward, &scripted_camera_globals.up, &camera_point->orientation);
	scripted_camera_globals.field_of_view = camera_point->field_of_view != 0.0f ? camera_point->field_of_view : 70.0f * _pi / 180.0f;
	scripted_camera_globals.time = (real)seconds;
	scripted_camera_globals.object_index = object_index;
	director_update(0.0f);
	observer_update(0.0001f);
}

void scripted_camera_set_absolute(short camera_point_index, short ticks)
{
	scripted_camera_set(camera_point_index, ticks, NONE);
}

void scripted_camera_set_camera_point_relative(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view, short ticks, long object_index)
{
	scripted_camera_globals.mode = _scripted_camera_point;
	scripted_camera_globals.camera_point_index = NONE;
	scripted_camera_globals.position = *position;
	scripted_camera_globals.forward = *forward;
	scripted_camera_globals.up = *up;
	scripted_camera_globals.field_of_view = field_of_view != 0.0f ? field_of_view : 70.0f * _pi / 180.0f;
	scripted_camera_globals.time = (real)(ticks / TICKS_PER_SECOND);
	scripted_camera_globals.object_index = object_index;
	director_update(0.0f);
	observer_update(0.0001f);
}

void scripted_camera_set_camera_point_absolute(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view, short ticks)
{
	scripted_camera_set_camera_point_relative(position, forward, up, field_of_view, ticks, NONE);
}

short scripted_camera_next_camera_point(void)
{
	return scripted_camera_globals.camera_point_index;
}

long scripted_camera_object_relative_to(void)
{
	return scripted_camera_globals.object_index;
}

short scripted_camera_time(void)
{
	return (short)(scripted_camera_globals.time * TICKS_PER_SECOND);
}

void scripted_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result)
{
	real_point3d position = *global_origin3d;
	real speed = game_time_get_speed();

	result->flags = FLAG(_observer_command_force_time_bit);
	SET_FLAG(result->flags, _observer_command_freeze_camera_bit, game_time_get_paused());

	switch (scripted_camera_globals.mode)
	{
	case _scripted_camera_point:
		if (scripted_camera_globals.object_index != NONE)
		{
			struct object_datum *object = object_try_and_get(scripted_camera_globals.object_index);

			if (!object)
			{
				break;
			}
			position = object->object.bounding_sphere_center;
		}

		result->timer = speed != 0.0f ? scripted_camera_globals.time / speed : 0.0f;
		result->field_of_view = scripted_camera_globals.field_of_view;
		result->forward = scripted_camera_globals.forward;
		result->up = scripted_camera_globals.up;

		if (scripted_camera_globals.object_index != NONE)
		{
			real facing = arctangent(result->forward.j, result->forward.i);
			real distance = dot_product3d((real_vector3d const *)&scripted_camera_globals.position, &result->forward);
			real_vector3d offset;

			distance = MIN(distance, 0.0f);
			result->focus_distance = -distance;
			result->focus_position = position;
			offset.i = scripted_camera_globals.position.x - distance * result->forward.i;
			offset.j = scripted_camera_globals.position.y - distance * result->forward.j;
			offset.k = scripted_camera_globals.position.z - distance * result->forward.k;
			result->position_timer = 0.0f;
			result->position_flags = FLAG(_observer_time_valid_bit);
			result->flags |= FLAG(_observer_command_valid_bit);
			{
				real sine_facing = sine(facing);
				real cosine_facing = cosine(facing);

				result->focus_offset.i = offset.i * cosine_facing + sine_facing * offset.j;
				result->focus_offset.j = cosine_facing * offset.j - sine_facing * offset.i;
				result->focus_offset.k = offset.k;
			}
		}
		else
		{
			result->focus_position = scripted_camera_globals.position;
			result->flags |= FLAG(_observer_command_valid_bit);
		}
		break;

	case _scripted_camera_animation:
		{
			struct animation_graph *graph = (struct animation_graph *)tag_get('antr', scripted_camera_globals.animation_graph_index);
			struct animation *animation = TAG_BLOCK_GET_ELEMENT(&graph->animations, scripted_camera_globals.animation_index, struct animation);
			short frame_index = (short)(animation->frame_count - scripted_camera_globals.time * TICKS_PER_SECOND);
			real_matrix4x3 matrix;

			animation_get_root_matrix(NULL, animation, (short)PIN(frame_index, 0, animation->frame_count - 1), &matrix);
			result->forward = matrix.forward;
			result->up = matrix.up;
			result->focus_position = matrix.position;
			result->focus_distance = 0.0f;
			result->timer = 0.0f;
			result->field_of_view = 70.0f * _pi / 180.0f;
			result->flags |= FLAG(_observer_command_valid_bit);
		}
		break;

	case _scripted_camera_first_person:
		if (object_try_and_get_and_verify_type(scripted_camera_globals.object_index, _object_mask_unit))
		{
			first_person_camera_fake(scripted_camera_globals.object_index, result);
		}
		break;

	case _scripted_camera_dead:
		if (object_try_and_get_and_verify_type(scripted_camera_globals.object_index, _object_mask_unit))
		{
			if (scripted_camera_globals.changed)
			{
				dead_camera_new((struct dead_camera *)camera_data, controls->local_player_index, scripted_camera_globals.object_index);
			}
			dead_camera_update(camera_data, controls, result);
		}
		break;
	}

	scripted_camera_globals.time = MAX(0.0f, scripted_camera_globals.time - speed * controls->seconds_elapsed);
	scripted_camera_globals.changed = FALSE;

	match_assert_valid_observer_command(THIS_FILE, 370, result);
}
