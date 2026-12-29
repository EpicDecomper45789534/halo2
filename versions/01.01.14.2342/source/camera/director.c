/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/camera_scripting.h"
#include "camera/dead_camera.h"
#include "camera/director.h"
#include "camera/editor_flying_camera.h"
#include "camera/first_person_camera.h"
#include "camera/flying_camera.h"
#include "camera/following_camera.h"
#include "camera/observer.h"
#include "camera/orbiting_camera.h"
#include "editor/editor_stubs.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/input.h"
#include "main/console.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

#include <stdio.h>

/* ---------- constants */

#define CAMERA_FILE_NAME "d:\\camera.txt"

enum
{
	_camera_following = 0,
	_camera_orbiting,
	_camera_flying,
	_camera_editor,
	_camera_first_person,
	NUMBER_OF_DIRECTOR_CAMERAS
};

enum
{
	_variable_height = 0,
	_variable_roll,
	_variable_forward,
	_variable_right,
	NUMBER_OF_DIRECTOR_VARIABLES
};

enum
{
	_camera_control_forward_bit = 0,
	_camera_control_reverse_bit,
	_camera_control_left_bit,
	_camera_control_right_bit,
	_camera_control_up_bit,
	_camera_control_down_bit,
	_camera_control_roll_left_bit,
	_camera_control_roll_right_bit,
	NUMBER_OF_CAMERA_CONTROL_FLAGS
};

enum
{
	NUMBER_OF_DIRECTOR_GAME_CAMERA_MODES = 3,
	NUMBER_OF_DIRECTOR_SCRIPT_CAMERA_RECORD_CAMERA_MODES = 4
};

/* ---------- macros */

#define THIS_FILE "c:\\halo\\SOURCE\\camera\\director.c"

/* ---------- structures */

struct director_variable_definition
{
	short negative_bit;
	short positive_bit;
	short reset_bit;
	real scale;
	real initial_value;
	real minimum;
	real maximum;
	boolean has_hyper_scale;
};

struct director_variable_instance
{
	real value;
	real velocity;
	real delta;
};

struct director
{
	short camera_mode_index;
	real camera_change_pause;
	camera_update_proc camera_proc;
	byte camera_data[DIRECTOR_CAMERA_DATA_SIZE];
	long bored_time;
	boolean bored;
	boolean inhibited_facing;
	boolean inhibited_input;
	short seat_state;
	short perspective;
	struct observer_command command;
	boolean debug_controls;
	real debug_input_scale;
	struct director_variable_instance debug_variables[NUMBER_OF_DIRECTOR_VARIABLES];
};

struct director_globals
{
	real dtime;
	short game_mode;
	boolean initialize_camera;
	struct director directors[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
};

/* ---------- prototypes */

static struct director *director_get(short local_player_index);
static void director_set_camera(short local_player_index, camera_update_proc camera_proc, boolean interpolate);
static void director_initialize_variables(short local_player_index);
static void director_process_variables(short local_player_index, long control_bits, real speed_delta);
static void director_rotate_cameras(short local_player_index, short const *cameras, short camera_count);
static void director_choose_game_perspective(short local_player_index, boolean force);
static void director_choose_camera_game(short local_player_index, boolean initialize, boolean key);
static void director_choose_camera_editor(short local_player_index, boolean initialize, boolean key);
static void director_choose_camera_script_camera_record(short local_player_index, boolean initialize, boolean key);
static boolean director_update_controls(short local_player_index, struct camera_control *controls);
static void director_choose_camera(short local_player_index, boolean initialize, boolean key);

/* ---------- globals */

boolean *director_camera_scripted;
boolean director_camera_switch_fast = FALSE;

static struct director_globals director_globals;

static short const director_game_camera_modes[NUMBER_OF_DIRECTOR_GAME_CAMERA_MODES] =
{
	_camera_first_person,
	_camera_flying,
	_camera_following
};

static short const director_script_camera_record_camera_modes[NUMBER_OF_DIRECTOR_SCRIPT_CAMERA_RECORD_CAMERA_MODES] =
{
	_camera_first_person,
	_camera_flying,
	_camera_following,
	_camera_orbiting
};

static real const friction = 5.0f;
static real const acceleration_scale = 25.0f;
static real const camera_speed_base = 1.3f;

static char const *director_camera_mode_names[NUMBER_OF_DIRECTOR_CAMERAS] =
{
	"following",
	"orbiting",
	"flying",
	"editor",
	"first person"
};

static struct director_variable_definition variables[NUMBER_OF_DIRECTOR_VARIABLES] =
{
	{ _camera_control_down_bit, _camera_control_up_bit, NONE, 0.15f, 0.0f, -FLT_MAX, FLT_MAX, TRUE },
	{ _camera_control_roll_left_bit, _camera_control_roll_right_bit, NONE, 0.075f, 0.0f, -FLT_MAX, FLT_MAX, FALSE },
	{ _camera_control_reverse_bit, _camera_control_forward_bit, NONE, 0.075f, 0.0f, -FLT_MAX, FLT_MAX, TRUE },
	{ _camera_control_right_bit, _camera_control_left_bit, NONE, 0.075f, 0.0f, -FLT_MAX, FLT_MAX, TRUE }
};

/* ---------- public code */

static struct director *director_get(short local_player_index)
{
	match_assert(THIS_FILE, 179, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	return &director_globals.directors[local_player_index];
}

void director_initialize(void)
{
	director_camera_scripted = (boolean *)game_state_malloc("director scripting", NULL, sizeof(long));
	*director_camera_scripted = FALSE;
}

void director_dispose(void)
{
}

void director_inhibit_facing(short local_player_index)
{
	director_get(local_player_index)->inhibited_facing = TRUE;
}

void director_inhibit_input(short local_player_index)
{
	director_get(local_player_index)->inhibited_input = TRUE;
}

boolean director_inhibited_facing(short local_player_index)
{
	return director_get(local_player_index)->inhibited_facing;
}

boolean director_inhibited_input(short local_player_index)
{
	return director_get(local_player_index)->inhibited_input;
}

void director_set_mode(short mode)
{
	match_assert(THIS_FILE, 384, mode>=0 && mode<NUMBER_OF_DIRECTOR_GAME_MODES);

	if (director_globals.game_mode != mode)
	{
		director_globals.game_mode = mode;
		director_globals.initialize_camera = TRUE;
	}
}

void director_save_camera(void)
{
	FILE *camera_file = fopen(CAMERA_FILE_NAME, "w");

	if (camera_file)
	{
		struct observer_result const *observer = observer_get_camera(0);

		fprintf(camera_file, "%f %f %f\n", observer->position.x, observer->position.y, observer->position.z);
		fprintf(camera_file, "%f %f %f\n", observer->forward.i, observer->forward.j, observer->forward.k);
		fprintf(camera_file, "%f %f %f\n", observer->up.i, observer->up.j, observer->up.k);
		fprintf(camera_file, "%f\n", observer->field_of_view);
		fclose(camera_file);
	}
}

short director_get_perspective(short local_player_index)
{
	struct director *director = director_get(local_player_index);

	if (director->camera_proc == first_person_camera_update)
	{
		if (director->camera_change_pause == 0.0f)
		{
			director->perspective = _director_perspective_first_person;
		}
	}
	else if (director->camera_proc == following_camera_update)
	{
		director->perspective = _director_perspective_third_person;
	}
	else if (director->camera_proc == scripted_camera_update)
	{
		director->perspective = _director_perspective_scripted;
	}
	else
	{
		director->perspective = _director_perspective_neutral;
	}

	return director->perspective;
}

short director_desired_perspective(long unit_index, short *seat_state)
{
	short perspective = _director_perspective_first_person;

	*seat_state = _not_in_seat;
	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		if (unit->object.parent_object_index != NONE)
		{
			struct object_datum *parent_object = object_get(unit->object.parent_object_index);
			boolean third_person_on_enter = FALSE;

			if (TEST_FLAG(_object_mask_unit, parent_object->object.type))
			{
				struct unit_datum *parent_unit = (struct unit_datum *)parent_object;
				struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition_get(parent_unit->definition_index)->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

				third_person_on_enter = TEST_FLAG(seat->flags, _unit_seat_third_person_on_enter_bit);
				if (TEST_FLAG(seat->flags, _unit_seat_has_third_person_camera_bit))
				{
					perspective = _director_perspective_third_person;
				}
			}

			if (third_person_on_enter && unit->unit.animation.state == _unit_state_entering_seat)
			{
				*seat_state = _entering_seat;
			}
			else if (third_person_on_enter && unit->unit.animation.state == _unit_state_exiting_seat)
			{
				*seat_state = _exiting_seat;
			}
			else
			{
				*seat_state = _seat_idle;
			}
		}
	}

	if (*seat_state == _entering_seat || *seat_state == _exiting_seat)
	{
		perspective = _director_perspective_third_person;
	}

	return perspective;
}

static void director_set_camera(short local_player_index, camera_update_proc camera_proc, boolean interpolate)
{
	struct director *director = director_get(local_player_index);

	director->camera_proc = camera_proc;
	director->debug_input_scale = 1.0f;
	director->debug_controls = FALSE;

	if (interpolate)
	{
		director->camera_change_pause = 1.0f;
	}
}

static void director_initialize_variables(short local_player_index)
{
	struct director *director = director_get(local_player_index);
	short variable_index;

	for (variable_index = 0; variable_index < NUMBER_OF_DIRECTOR_VARIABLES; variable_index++)
	{
		director->debug_variables[variable_index].value = variables[variable_index].initial_value;
		director->debug_variables[variable_index].delta = 0.0f;
		director->debug_variables[variable_index].velocity = 0.0f;
	}
}

static void director_process_variables(short local_player_index, long control_bits, real speed_delta)
{
	struct director *director = director_get(local_player_index);
	short variable_index;

	director->debug_input_scale *= pow(camera_speed_base, speed_delta);
	director->debug_input_scale = PIN(director->debug_input_scale, 0.01f, 50.0f);

	for (variable_index = 0; variable_index < NUMBER_OF_DIRECTOR_VARIABLES; variable_index++)
	{
		struct director_variable_definition const *variable_definition = &variables[variable_index];
		struct director_variable_instance *debug_variable = &director->debug_variables[variable_index];
		real scale = variables[0].has_hyper_scale ? director->debug_input_scale : 1.0f;
		real velocity_scale = 1.0f - PIN(friction * director_globals.dtime, 0.0f, 1.0f);
		boolean negative = variable_definition->negative_bit != NONE && TEST_FLAG(control_bits, variable_definition->negative_bit);
		boolean positive = variable_definition->positive_bit != NONE && TEST_FLAG(control_bits, variable_definition->positive_bit);
		boolean reset = variable_definition->reset_bit != NONE && TEST_FLAG(control_bits, variable_definition->reset_bit);

		debug_variable->velocity *= velocity_scale;
		if (negative && !positive)
		{
			debug_variable->velocity += -variable_definition->scale * scale * director_globals.dtime * acceleration_scale;
		}
		else if (positive && !negative)
		{
			debug_variable->velocity += variable_definition->scale * scale * director_globals.dtime * acceleration_scale;
		}
		else if (game_in_editor())
		{
			debug_variable->velocity = 0.0f;
		}

		debug_variable->delta = debug_variable->velocity * director_globals.dtime;
		if (reset)
		{
			debug_variable->value = variable_definition->initial_value;
		}
		else
		{
			debug_variable->value += debug_variable->delta;
		}
		debug_variable->value = PIN(debug_variable->value, variable_definition->minimum, variable_definition->maximum);
	}
}

void director_dispose_from_old_map(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		director_set_camera(local_player_index, NULL, FALSE);
	}

	*director_camera_scripted = FALSE;
}

void director_load_camera(void)
{
	FILE *camera_file = fopen(CAMERA_FILE_NAME, "r");

	if (camera_file)
	{
		real_point3d position;
		real_vector3d forward;
		real_vector3d up;
		real field_of_view;
		struct director *director;
		struct flying_camera *camera;
		real_vector3d default_up;
		real_vector3d cross;

		fscanf(camera_file, "%f %f %f\n", &position.x, &position.y, &position.z);
		fscanf(camera_file, "%f %f %f\n", &forward.i, &forward.j, &forward.k);
		fscanf(camera_file, "%f %f %f\n", &up.i, &up.j, &up.k);
		fscanf(camera_file, "%f\n", &field_of_view);
		fclose(camera_file);

		director = director_get(0);
		camera = (struct flying_camera *)director->camera_data;

		flying_camera_new_from_point_and_vector(camera, &position, &forward);
		observer_up_from_forward(&forward, &default_up);
		camera->roll = angle_between_vectors3d(&up, &default_up);
		cross_product3d(&up, &default_up, &cross);
		if (dot_product3d(&cross, &forward) > 0.0f)
		{
			camera->roll = -camera->roll;
		}
		camera->field_of_view = field_of_view;

		director_set_camera(0, flying_camera_update, FALSE);
		director->camera_mode_index = _camera_flying;
	}
}

static void director_rotate_cameras(short local_player_index, short const *cameras, short camera_count)
{
	struct director *director = director_get(local_player_index);

	director->camera_mode_index = (director->camera_mode_index + 1) % camera_count;
	switch (cameras[director->camera_mode_index])
	{
	case _camera_following:
		following_camera_new((struct following_camera *)director->camera_data);
		director_set_camera(local_player_index, following_camera_update, TRUE);
		break;

	case _camera_orbiting:
		orbiting_camera_new((struct orbiting_camera *)director->camera_data, director->command.focus_distance, &director->command.forward);
		director_set_camera(local_player_index, orbiting_camera_update, TRUE);
		break;

	case _camera_flying:
		flying_camera_new_from_point_and_vector((struct flying_camera *)director->camera_data, &director->command.focus_position, &director->command.forward);
		director_set_camera(local_player_index, flying_camera_update, TRUE);
		break;

	case _camera_editor:
		break;

	case _camera_first_person:
		first_person_camera_new((struct first_person_camera *)director->camera_data);
		director_set_camera(local_player_index, first_person_camera_update, TRUE);
		break;

	default:
		match_halt(THIS_FILE, 512);
		break;
	}

	console_printf(FALSE, "%s camera", director_camera_mode_names[cameras[director->camera_mode_index]]);
}

short director_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward)
{
	short seat_state;
	short perspective = director_desired_perspective(unit_index, &seat_state);

	if (perspective == _director_perspective_first_person)
	{
		first_person_camera_deterministic(unit_index, position, forward);
	}
	else
	{
		following_camera_deterministic(unit_index, position, forward);
	}

	return perspective;
}

static void director_choose_game_perspective(short local_player_index, boolean force)
{
	struct director *director = director_get(local_player_index);
	long unit_index = player_control_get_unit_index(local_player_index);
	short seat_state;
	short desired_perspective = director_desired_perspective(unit_index, &seat_state);

	if (force || director->seat_state != seat_state)
	{
		if (desired_perspective == _director_perspective_third_person)
		{
			if (force || director->camera_proc == first_person_camera_update)
			{
				following_camera_new((struct following_camera *)director->camera_data);
				director_set_camera(local_player_index, following_camera_update, !force);
			}
		}
		else if (force || director->camera_proc == following_camera_update)
		{
			first_person_camera_new((struct first_person_camera *)director->camera_data);
			director_set_camera(local_player_index, first_person_camera_update, !force);
		}

		director->seat_state = seat_state;
	}
}

void director_script_camera(boolean enabled)
{
	short local_player_index;

	*director_camera_scripted = enabled;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct director *director = director_get(local_player_index);

		if (enabled)
		{
			director_set_camera(local_player_index, scripted_camera_update, FALSE);
		}
		else
		{
			director_choose_game_perspective(local_player_index, TRUE);
		}

		scripted_camera_enable(enabled);
	}
}

static void director_choose_camera_game(short local_player_index, boolean initialize, boolean key)
{
	struct director *director = director_get(local_player_index);

	if (initialize)
	{
		first_person_camera_new((struct first_person_camera *)director->camera_data);
		director_set_camera(local_player_index, first_person_camera_update, FALSE);
	}
	else
	{
		struct player_datum *player = player_get(local_player_get_player_index(local_player_index));
		boolean dead = player->unit_index == NONE && player->statistics.deaths > 0;

		if (key)
		{
			director_rotate_cameras(local_player_index, director_game_camera_modes, NUMBER_OF_DIRECTOR_GAME_CAMERA_MODES);
		}

		if (!*director_camera_scripted)
		{
			director_choose_game_perspective(local_player_index, initialize);
			if (dead)
			{
				if (director->camera_proc != dead_camera_update)
				{
					dead_camera_new((struct dead_camera *)director->camera_data, local_player_index, NONE);
					director_set_camera(local_player_index, dead_camera_update, TRUE);
				}
			}
			else if (director->camera_proc == dead_camera_update)
			{
				director_choose_game_perspective(local_player_index, TRUE);
			}
		}
	}
}

static void director_choose_camera_editor(short local_player_index, boolean initialize, boolean key)
{
	struct director *director = director_get(local_player_index);

	if (initialize || director->camera_proc != editor_camera_update)
	{
		editor_camera_new((struct flying_camera *)director->camera_data, local_player_index);
		director_set_camera(local_player_index, editor_camera_update, FALSE);
	}
}

static void director_choose_camera_script_camera_record(short local_player_index, boolean initialize, boolean key)
{
	if (initialize)
	{
		struct director *director = director_get(local_player_index);

		first_person_camera_new((struct first_person_camera *)director->camera_data);
		director_set_camera(local_player_index, first_person_camera_update, FALSE);
	}
	else if (key)
	{
		director_rotate_cameras(local_player_index, director_script_camera_record_camera_modes, NUMBER_OF_DIRECTOR_SCRIPT_CAMERA_RECORD_CAMERA_MODES);
	}
}

static boolean director_update_controls(short local_player_index, struct camera_control *controls)
{
	boolean change_cameras = FALSE;
	struct director *director = director_get(local_player_index);
	long control_bits = 0;
	long gamepad_index;

	csmemset(controls, 0, sizeof(struct camera_control));
	controls->local_player_index = local_player_index;
	controls->seconds_elapsed = director_globals.dtime;

	gamepad_index = player_get(local_player_get_player_index(local_player_index))->local_player_index;

	if (gamepad_index != NONE && input_has_gamepad(gamepad_index))
	{
		struct gamepad_state const *gamepad = input_get_gamepad_state(gamepad_index);

		if (director_camera_switch_fast)
		{
			change_cameras = gamepad->button_frames[_gamepad_analog_button_black] == 1;
		}
		else
		{
			change_cameras = gamepad->button_frames[_gamepad_analog_button_black] > 0 && gamepad->button_frames[_gamepad_analog_button_black] % 30 == 0;
		}

		if (director->camera_proc != first_person_camera_update && director->camera_proc != following_camera_update)
		{
			if (gamepad->button_frames[_gamepad_binary_button_right_thumb] == 1)
			{
				director->debug_controls = !director->debug_controls;
			}

			if (director->debug_controls)
			{
				SET_FLAG(control_bits, _camera_control_up_bit, gamepad->button_frames[_gamepad_analog_button_right_trigger]);
				SET_FLAG(control_bits, _camera_control_down_bit, gamepad->button_frames[_gamepad_analog_button_left_trigger]);
				controls->wheel_delta = ((gamepad->button_frames[_gamepad_binary_button_dpad_up] > 1) - (gamepad->button_frames[_gamepad_binary_button_dpad_down] > 1)) * 0.4f;
				director_process_variables(local_player_index, control_bits, controls->wheel_delta);
				controls->facing_delta.yaw = gamepad->sticks[_gamepad_stick_right].x * director_globals.dtime * (-_pi / 80000.0f);
				controls->facing_delta.pitch = gamepad->sticks[_gamepad_stick_right].y * director_globals.dtime * (_pi / 160000.0f);
				controls->position_delta.i = gamepad->sticks[_gamepad_stick_left].y * director->debug_input_scale * director_globals.dtime * 0.00005f;
				controls->position_delta.j = gamepad->sticks[_gamepad_stick_left].x * director->debug_input_scale * director_globals.dtime * -0.00005f;
				controls->position_delta.k += director->debug_variables[_variable_height].delta;
				controls->active = TRUE;
				director_inhibit_input(local_player_index);
				director_inhibit_facing(local_player_index);
			}
		}
	}
	else if (input_get_mouse_state())
	{
		struct mouse_state const *mouse = input_get_mouse_state();

		change_cameras = input_key_is_down(_key_backspace) == 1;
		if ((director->camera_proc != first_person_camera_update && mouse->button_frames[_mouse_button_middle]) || input_key_is_down(_key_tab))
		{
			SET_FLAG(control_bits, _camera_control_forward_bit, input_key_is_down(_key_w));
			SET_FLAG(control_bits, _camera_control_reverse_bit, input_key_is_down(_key_s));
			SET_FLAG(control_bits, _camera_control_left_bit, input_key_is_down(_key_a));
			SET_FLAG(control_bits, _camera_control_right_bit, input_key_is_down(_key_d));
			SET_FLAG(control_bits, _camera_control_up_bit, input_key_is_down(_key_r));
			SET_FLAG(control_bits, _camera_control_down_bit, input_key_is_down(_key_f));
			SET_FLAG(control_bits, _camera_control_roll_left_bit, input_key_is_down(_key_t));
			SET_FLAG(control_bits, _camera_control_roll_right_bit, input_key_is_down(_key_g));
			director_process_variables(local_player_index, control_bits, (real)mouse->dw);
			controls->facing_delta.yaw = mouse->dx * (-_pi / 1000.0f);
			controls->facing_delta.pitch = mouse->dy * (-_pi / 1000.0f);
			controls->facing_delta.roll += director->debug_variables[_variable_roll].delta;
			controls->wheel_delta = (real)mouse->dw;
			controls->position_delta.i += director->debug_variables[_variable_forward].delta;
			controls->position_delta.j += director->debug_variables[_variable_right].delta;
			controls->position_delta.k += director->debug_variables[_variable_height].delta;
			controls->active = TRUE;
			director_inhibit_input(local_player_index);
			director_inhibit_facing(local_player_index);
		}
	}

	return change_cameras;
}

static void director_choose_camera(short local_player_index, boolean initialize, boolean key)
{
	switch (director_globals.game_mode)
	{
	case _director_mode_game:
	case _director_mode_netgame:
		director_choose_camera_game(local_player_index, initialize, key);
		break;

	case _director_mode_editor:
		director_choose_camera_editor(local_player_index, initialize, key);
		break;

	case _director_mode_script_camera_record:
		director_choose_camera_script_camera_record(local_player_index, initialize, key);
		break;
	}
}

void director_initialize_for_new_map(void)
{
	short local_player_index;

	director_globals.game_mode = game_in_editor() ? _director_mode_editor : _director_mode_game;
	director_globals.initialize_camera = FALSE;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct director *director = director_get(local_player_index);

		director->bored = FALSE;
		director->bored_time = 0;
		director->camera_change_pause = 0.0f;
		director_choose_camera(local_player_index, TRUE, FALSE);
		director_initialize_variables(local_player_index);
	}
}

void director_update(real seconds_elapsed)
{
	short local_player_index;

	director_globals.dtime = seconds_elapsed;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		if (local_player_get_player_index(local_player_index) != NONE)
		{
			struct director *director = director_get(local_player_index);
			struct camera_control controls;
			struct observer_command command;
			boolean key;

			director->inhibited_facing = FALSE;
			director->inhibited_input = FALSE;

			key = director_update_controls(local_player_index, &controls);
			director_choose_camera(local_player_index, director_globals.initialize_camera, key);
			director_globals.initialize_camera = FALSE;

			csmemset(&command, 0, sizeof(command));

			if (director->camera_proc && (director->camera_proc != scripted_camera_update || local_player_index == local_player_get_next(NONE)))
			{
				director->camera_proc(director->camera_data, &controls, &command);
			}

			if (TEST_FLAG(command.flags, _observer_command_valid_bit))
			{
				if (director->camera_change_pause != 0.0f)
				{
					if (director->camera_change_pause < 0.2f && director->camera_proc == first_person_camera_update)
					{
						director->camera_change_pause = 0.0f;
						command.position_timer = 0.0f;
						command.position_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
						command.distance_timer = 0.0f;
						command.distance_flags = FLAG(_observer_time_valid_bit) | FLAG(_observer_time_force_bit);
					}
					else
					{
						command.timer = MAX(command.timer, director->camera_change_pause);
					}

					director->camera_change_pause = MAX(0.0f, director->camera_change_pause - seconds_elapsed);
				}

				director->command = command;
			}
			else
			{
				director->command.flags &= ~FLAG(_observer_command_valid_bit);
			}

			observer_set_camera(local_player_index, &director->command);
		}
	}
}

void director_initialize_for_saved_game(void)
{
	director_initialize_for_new_map();
	director_script_camera(*director_camera_scripted);
}
