/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/camera_scripting.h"
#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "camera/flying_camera.h"
#include "camera/observer.h"
#include "game/player_control.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define ORBITING_CAMERA_MINIMUM_DISTANCE 0.6f

enum
{
	_translate_from = 0,
	_translate_to,
	NUMBER_OF_CAMERA_TRANSLATIONS
};

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\editor_flying_camera.c"

/* ---------- structures */

struct persisted_camera_data
{
	struct flying_camera camera_data;
	boolean saved;
};

typedef void (*editor_camera_update_proc)(struct flying_camera *camera, struct camera_control const *controls, struct observer_command *result);
typedef void (*editor_camera_translate_proc)(struct flying_camera *camera);

/* ---------- prototypes */

static void editor_camera_flying_update(struct flying_camera *camera, struct camera_control const *controls, struct observer_command *result);
static void editor_camera_orbiting_update(struct flying_camera *camera, struct camera_control const *controls, struct observer_command *result);
/* the names are the wrong way round: the first one leaves the orbiting camera, the second one enters it */
static void translate_orbiting_to_flying(struct flying_camera *camera);
static void translate_flying_to_orbiting(struct flying_camera *camera);

/* ---------- globals */

struct editor_custom_render_data *editor_custom_render;

static real speed = 1.0f;
static long unit_focus = NONE;

static editor_camera_update_proc update_funcs[NUMBER_OF_EDITOR_CAMERA_MODES] =
{
	editor_camera_flying_update,
	editor_camera_orbiting_update
};

static editor_camera_translate_proc translate_funcs[NUMBER_OF_EDITOR_CAMERA_MODES][NUMBER_OF_CAMERA_TRANSLATIONS] =
{
	{ NULL, NULL },
	{ translate_orbiting_to_flying, translate_flying_to_orbiting }
};

static long const speed_multiples[] = { 1, 5, 20, 40, 100 };
static real const orbiting_camera_field_of_view = 70.0f * _pi / 180.0f;
static real const orbiting_camera_latency = 0.5f;
static real const editor_camera_field_of_view[NUMBER_OF_EDITOR_CAMERA_MODES] =
{
	70.0f * _pi / 180.0f,
	70.0f * _pi / 180.0f
};

static boolean is_scripted;
static boolean use_roll;
static boolean initialized;
static struct editor_camera_focus_definition editor_camera_focus;
static struct flying_camera *editor_camera;
static boolean reset_all;
static real_vector3d unit_offset;
static short camera_mode;
static boolean last_scripted;
static struct persisted_camera_data persisted_cameras[NUMBER_OF_EDITOR_CAMERA_MODES];

/* ---------- public code */

void editor_camera_new(struct flying_camera *camera, short local_player_index)
{
	real_vector3d forward;

	if (!initialized)
	{
		if (global_scenario_get()->players.count && global_scenario_get()->players.address)
		{
			struct scenario_player const *player = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->players, 0, struct scenario_player);

			editor_camera_focus.position = player->position;
			editor_camera_focus.angles.yaw = player->facing;
		}
		else
		{
			csmemset(&editor_camera_focus, 0, sizeof(editor_camera_focus));
		}
	}
	initialized = TRUE;

	vector3d_from_euler_angles2d(&forward, &editor_camera_focus.angles);
	flying_camera_new_from_point_and_vector(camera, &editor_camera_focus.position, &forward);
	if (local_player_index == 0)
	{
		editor_camera = camera;
	}

	if (camera_mode != _editor_camera_flying)
	{
		translate_funcs[camera_mode][_translate_to](camera);
	}
}

void editor_camera_get_focus(real_point3d *position, real_euler_angles2d *angles)
{
	match_assert(THIS_FILE, 120, position);
	match_assert(THIS_FILE, 121, angles);

	*position = editor_camera_focus.position;
	*angles = editor_camera_focus.angles;
}

void editor_camera_set_focus(real_point3d const *position, real_euler_angles2d const *angles)
{
	match_assert(THIS_FILE, 129, position);
	match_assert(THIS_FILE, 130, angles);

	editor_camera_focus.position = *position;
	editor_camera_focus.angles = *angles;
}

void editor_camera_set_position(real_point3d const *point, real_euler_angles2d const *angles)
{
	match_assert(THIS_FILE, 148, point);
	match_assert(THIS_FILE, 149, angles);

	if (!editor_camera)
	{
		editor_camera_set_focus(point, angles);
		initialized = TRUE;
	}
	else
	{
		editor_camera->position = *point;
		editor_camera->orientation = *angles;
	}
}

void editor_camera_bump_speed(void)
{
	static unsigned long index = 0;

	index++;
	index %= NUMBEROF(speed_multiples);
	speed = (real)speed_multiples[index];
	terminal_printf(global_real_argb_white, "speed is now x%f", speed);
}

long editor_camera_get_speed(void)
{
	return (long)speed;
}

boolean editor_camera_use_roll(boolean new_use_roll)
{
	boolean old_use_roll = use_roll;

	use_roll = new_use_roll;
	if (!new_use_roll && editor_camera)
	{
		editor_camera->roll = 0.0f;
	}

	return old_use_roll;
}

long editor_camera_get_unit_focus(void)
{
	return unit_focus;
}

void editor_camera_set_mode(short mode)
{
	static char const *mode_str[NUMBER_OF_EDITOR_CAMERA_MODES] =
	{
		"flying camera",
		"orbiting camera"
	};

	if (editor_camera && camera_mode != mode)
	{
		if (camera_mode != _editor_camera_flying)
		{
			match_assert(THIS_FILE, 302, translate_funcs[camera_mode][_translate_from]);
			translate_funcs[camera_mode][_translate_from](editor_camera);
		}

		if (mode != _editor_camera_flying)
		{
			match_assert(THIS_FILE, 308, translate_funcs[mode][_translate_to]);
			translate_funcs[mode][_translate_to](editor_camera);
		}
	}

	camera_mode = mode;
	console_printf(FALSE, mode_str[mode]);
}

short editor_camera_get_mode(void)
{
	return camera_mode;
}

boolean editor_camera_get_scripted(void)
{
	return is_scripted;
}

static void translate_orbiting_to_flying(struct flying_camera *camera)
{
	static real const default_distance = 1.0f;

	persisted_cameras[_editor_camera_flying].camera_data = *camera;
	if (persisted_cameras[_editor_camera_orbiting].saved)
	{
		*camera = persisted_cameras[_editor_camera_orbiting].camera_data;
	}
	else
	{
		camera->position.x = 0.0f;
		camera->position.y = default_distance;
		camera->position.z = 0.0f;
		euler_angles2d_from_vector3d(&camera->orientation, &editor_custom_render->forward);
	}
}

real editor_camera_get_field_of_view(void)
{
	return editor_camera_field_of_view[camera_mode];
}

void editor_camera_move_to_point(real_point3d const *point)
{
	real_vector3d forward;

	match_assert(THIS_FILE, 139, point);

	vector3d_from_euler_angles2d(&forward, &editor_camera->orientation);
	editor_camera->position.x = point->x - forward.i * 2.5f;
	editor_camera->position.y = point->y - forward.j * 2.5f;
	editor_camera->position.z = point->z - forward.k * 2.5f;
}

void editor_camera_set_position_and_roll(real_point3d const *point, real_euler_angles3d const *angles)
{
	match_assert(THIS_FILE, 169, point);
	match_assert(THIS_FILE, 170, angles);

	if (!editor_camera)
	{
		editor_camera_set_focus(point, (real_euler_angles2d const *)angles);
		initialized = TRUE;
	}
	else
	{
		real_matrix4x3 matrix;
		real_vector3d forward;
		real_vector3d left;
		real_vector3d up;
		real_vector3d diff;
		real_euler_angles2d hack_angles;

		editor_camera->position = *point;
		matrix4x3_rotation_from_angles(&matrix, angles->yaw, angles->pitch, angles->roll);
		euler_angles2d_from_vector3d(&editor_camera->orientation, &matrix.forward);

		vector3d_from_euler_angles2d(&forward, &editor_camera->orientation);
		hack_angles = editor_camera->orientation;
		hack_angles.pitch += _pi / 2.0f;
		vector3d_from_euler_angles2d(&up, &hack_angles);
		normalize3d(&forward);
		normalize3d(&up);
		cross_product3d(&up, &forward, &left);
		cross_product3d(&up, &matrix.up, &diff);
		normalize3d(&diff);
		editor_camera->roll = angle_between_vectors3d(&up, &matrix.up) * dot_product3d(&diff, &forward);

		if (unit_focus != NONE)
		{
			unit_offset = *(real_vector3d const *)point;
		}
	}

	reset_all = TRUE;
}

void editor_camera_set_unit_focus(long unit_index)
{
	struct flying_camera *camera = editor_camera;

	unit_focus = unit_index;
	if (camera)
	{
		if (unit_index != NONE)
		{
			real_point3d const *center = &object_get(unit_index)->object.bounding_sphere_center;

			vector_from_points3d(center, &camera->position, &unit_offset);
		}
		else
		{
			unit_offset = *global_zero_vector3d;
		}
	}
}

void editor_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result)
{
	struct flying_camera *camera = (struct flying_camera *)camera_data;

	match_assert(THIS_FILE, 340, update_funcs[camera_mode]);

	if (is_scripted && !controls->active)
	{
		scripted_camera_update(NULL, controls, result);
	}
	else
	{
		if (is_scripted)
		{
			editor_camera->position = editor_custom_render->position;
			euler_angles2d_from_vector3d(&editor_camera->orientation, &editor_custom_render->forward);
			editor_camera_set_unit_focus(unit_focus);
			if (camera_mode != _editor_camera_flying)
			{
				match_assert(THIS_FILE, 356, translate_funcs[camera_mode][_translate_from]);
				translate_funcs[camera_mode][_translate_to](editor_camera);
			}
		}

		update_funcs[camera_mode](camera, controls, result);
		if (is_scripted)
		{
			result->timer = 0.0f;
			result->flags |= FLAG(_observer_command_valid_bit) | FLAG(_observer_command_force_time_bit);
		}
	}
}

void editor_camera_set_scripted(boolean scripted)
{
	static char const *str[2] =
	{
		"exiting",
		"entering"
	};

	if (scripted)
	{
		real_euler_angles2d angles;

		if (camera_mode != _editor_camera_flying)
		{
			match_assert(THIS_FILE, 387, translate_funcs[camera_mode][_translate_from]);
			translate_funcs[camera_mode][_translate_from](editor_camera);
		}

		euler_angles2d_from_vector3d(&angles, &editor_custom_render->forward);
		editor_camera_set_position(&editor_custom_render->position, &angles);
		if (unit_focus != NONE)
		{
			scripted_camera_set_camera_point_relative((real_point3d const *)&unit_offset, &editor_custom_render->forward, &editor_custom_render->up, 70.0f * _pi / 180.0f, 0, unit_focus);
		}
		else
		{
			scripted_camera_set_camera_point_relative(&editor_custom_render->position, &editor_custom_render->forward, &editor_custom_render->up, 70.0f * _pi / 180.0f, 0, NONE);
		}
	}
	else
	{
		editor_camera->position = editor_custom_render->position;
		euler_angles2d_from_vector3d(&editor_camera->orientation, &editor_custom_render->forward);
		editor_camera_set_unit_focus(unit_focus);
		if (camera_mode != _editor_camera_flying)
		{
			match_assert(THIS_FILE, 414, translate_funcs[camera_mode][_translate_from]);
			translate_funcs[camera_mode][_translate_to](editor_camera);
		}
	}

	last_scripted = is_scripted;
	is_scripted = scripted;
	console_printf(FALSE, "%s scripted camera mode", str[scripted]);
}

static void translate_flying_to_orbiting(struct flying_camera *camera)
{
	persisted_cameras[_editor_camera_orbiting].camera_data = *camera;
	persisted_cameras[_editor_camera_orbiting].saved = TRUE;
	camera->position = editor_custom_render->position;
	euler_angles2d_from_vector3d(&camera->orientation, &editor_custom_render->forward);
	editor_camera_set_unit_focus(unit_focus);
}

static void editor_camera_flying_update(struct flying_camera *camera, struct camera_control const *controls, struct observer_command *result)
{
	match_assert(THIS_FILE, 448, camera);
	match_assert(THIS_FILE, 449, controls);
	match_assert(THIS_FILE, 450, result);

	if (controls->active)
	{
		camera->orientation.yaw += controls->facing_delta.yaw;
		camera->orientation.pitch = PIN(camera->orientation.pitch + controls->facing_delta.pitch, -1.5676548f, 1.5676548f);
		if (use_roll)
		{
			camera->roll += controls->facing_delta.roll;
		}
		else
		{
			camera->roll = 0.0f;
		}
	}

	result->timer = 0.3f;
	vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
	{
		real_vector3d right;

		right.i = result->forward.j;
		right.j = -result->forward.i;
		right.k = 0.0f;
		if (normalize3d(&right) == 0.0f)
		{
			right.i = 1.0f;
			right.j = right.k = 0.0f;
		}
		cross_product3d(&right, &result->forward, &result->up);
		rotate_vector_about_axis(&result->up, &result->forward, sine(camera->roll), cosine(camera->roll));
	}

	{
		real_vector3d position_delta;
		real facing_cos = cosine(camera->orientation.yaw);
		real facing_sin = sine(camera->orientation.yaw);
		real_point3d new_position;

		position_delta.i = facing_cos * controls->position_delta.i - facing_sin * controls->position_delta.j;
		position_delta.j = facing_sin * controls->position_delta.i + facing_cos * controls->position_delta.j;
		position_delta.k = controls->position_delta.k;
		scale_vector3d(&position_delta, speed, &position_delta);

		if (unit_focus != NONE && object_try_and_get(unit_focus))
		{
			real_point3d const *center;

			unit_offset.i += position_delta.i;
			unit_offset.j += position_delta.j;
			unit_offset.k += position_delta.k;
			center = &object_get(unit_focus)->object.bounding_sphere_center;
			new_position.x = unit_offset.i + center->x;
			new_position.y = unit_offset.j + center->y;
			new_position.z = unit_offset.k + center->z;
		}
		else
		{
			new_position.x = position_delta.i + camera->position.x;
			new_position.y = position_delta.j + camera->position.y;
			new_position.z = position_delta.k + camera->position.z;
		}

		camera->position = new_position;
	}

	result->focus_position = camera->position;
	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = 0.0f;
	result->field_of_view = 70.0f * _pi / 180.0f;
	result->flags = FLAG(_observer_command_valid_bit);
	match_assert_valid_observer_command(THIS_FILE, 518, result);
}

static void editor_camera_orbiting_update(struct flying_camera *camera, struct camera_control const *controls, struct observer_command *result)
{
	struct unit_camera_info camera_info;

	player_control_get_unit_camera_info(controls->local_player_index, &camera_info);
	result->focus_position = camera_info.unit_origin;
	if (controls->active)
	{
		camera->orientation.yaw += controls->facing_delta.yaw;
		camera->orientation.pitch = PIN(camera->orientation.pitch + controls->facing_delta.pitch, -72.0f * _pi / 180.0f, 72.0f * _pi / 180.0f);
		director_inhibit_input(controls->local_player_index);
	}

	camera->position.y = MAX(camera->position.y - controls->wheel_delta * (1.0f / 3.0f), ORBITING_CAMERA_MINIMUM_DISTANCE);
	if (camera_info.unit_index != NONE)
	{
		vector3d_from_euler_angles2d(&result->forward, &camera->orientation);
		observer_up_from_forward(&result->forward, &result->up);
		object_get_velocities(camera_info.unit_index, &result->focus_velocity, NULL);
		result->flags = FLAG(_observer_command_valid_bit);
	}

	result->focus_offset = *global_zero_vector3d;
	result->focus_distance = camera->position.y;
	result->field_of_view = orbiting_camera_field_of_view;
	result->timer = orbiting_camera_latency;
	match_assert_valid_observer_command(THIS_FILE, 571, result);
}
