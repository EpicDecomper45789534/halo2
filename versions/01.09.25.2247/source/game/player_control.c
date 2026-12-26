/* ---------- headers */

#include "cseries/cseries.h"
#include "camera/director.h"
#include "cseries/profile.h"
#include "cutscene/cinematics.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/player_ui.h"
#include "items/weapons.h"
#include "main/main.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\game\\player_control.c"

/* input_blob.player_control_flags */
enum
{
	_player_control_rotate_weapons_bit = 0,
	_player_control_rotate_grenades_bit,
	_player_control_zoom_bit,
	_player_control_accept_bit,
	_player_control_debug_next_unit_bit,
	_player_control_debug_ninja_rope_bit,
	NUMBER_OF_PLAYER_CONTROL_FLAGS
};

/* player_control_globals.control_flags */
enum
{
	_player_control_camera_off_bit = 0,
	NUMBER_OF_GLOBAL_PLAYER_CONTROL_FLAGS
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))
#define MAXIMUM_PLAYER_PITCH DEGREES_TO_RADIANS(85.5f)

#define valid_euler_angles2d(angles) \
	(valid_real((angles)->pitch) && (angles)->pitch <= MAXIMUM_PLAYER_PITCH && (angles)->pitch >= -MAXIMUM_PLAYER_PITCH && \
	valid_real((angles)->yaw) && (angles)->yaw <= (_pi * 2.0f) && (angles)->yaw >= 0.0f)

/* ---------- types */

struct input_blob
{
	real_vector2d throttle;
	real primary_trigger;
	real_euler_angles2d facing_delta;
	boolean accept;
	boolean back;
	unsigned long unit_control_flags;
	unsigned long player_control_flags;
};

/* ---------- prototypes */

static boolean player_control_camera_control_is_active(void);
static void clear_input_blob(struct input_blob *input);
static void player_control_action_test_check_reset_input_blob(struct input_blob *input);
static void get_local_player_input_blob(short local_player_index, real seconds_elapsed, struct input_blob *input);
static void player_control_modify_desired_angles(short local_player_index, real delta_yaw, real delta_pitch);
static void handle_one_player_input(short local_player_index, real seconds_elapsed);

/* ---------- globals */

boolean player_autoaim_flag = TRUE;
boolean player_magnetism_flag = TRUE;
boolean controls_swapped = TRUE;
real player_look_zoomed_scale = 0.5f;

static real const MOUSE_YAW_SCALE = _pi / 1000.0f;
static real const MOUSE_PITCH_SCALE = _pi / 1000.0f;

short debug_input_target;
real player_look_yaw_rate[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
real player_look_pitch_rate[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
boolean controls_enable_crouch;
boolean controls_enable_doubled_spin;
boolean controls_swap_doubled_spin_state;

static struct player_control_globals *player_control_globals;

/* ---------- code */

struct player_control *player_control_get(short local_player_index)
{
	match_assert(THIS_FILE, 177, local_player_index>=0 && local_player_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

	return &player_control_globals->players[local_player_index];
}

void player_control_initialize(void)
{
	player_control_globals = (struct player_control_globals *)game_state_malloc("player control globals", NULL, sizeof(struct player_control_globals));
}

void player_control_dispose(void)
{
}

void player_control_dispose_from_old_map(void)
{
}

static boolean player_control_camera_control_is_active(void)
{
	if (!TEST_FLAG(player_control_globals->control_flags, _player_control_camera_off_bit) && !game_time_get_paused())
	{
		return TRUE;
	}

	return FALSE;
}

boolean scripted_player_control_set_camera_control(boolean enabled)
{
	SET_FLAG(player_control_globals->control_flags, _player_control_camera_off_bit, !enabled);

	return enabled;
}

void player_control_inhibit_buttons(short local_player_index, unsigned short button_flags, boolean reset_when_released)
{
	struct player_control *player_control = player_control_get(local_player_index);

	player_control->inhibited_button_bit_vector |= button_flags;
	if (reset_when_released)
	{
		player_control->reset_button_when_released_bit_vector |= button_flags;
	}
}

real evaluate_piecewise_linear_function(short count, real *function, real x)
{
	boolean negative = x < 0.0f;
	real index = PIN(fabs(x) * (count - 1), 0.0, (real)count - 1.0f);
	short low_index = (short)PIN((short)index, 0, count - 1);
	short high_index = (short)MIN(low_index + 1, count - 1);
	real result;

	match_assert(THIS_FILE, 331, function && low_index>=0 && low_index<=high_index && high_index<count);

	result = (function[high_index] - function[low_index]) * (index - low_index) + function[low_index];

	return negative ? -result : result;
}

static void clear_input_blob(struct input_blob *input)
{
	csmemset(input, 0, sizeof(struct input_blob));
}

long player_control_get_aiming_unit_index(short local_player_index)
{
	struct player_control *player_control = player_control_get(local_player_index);

	return unit_get_aiming_unit_index(player_control->unit_index);
}

long player_control_get_target_object_index(short local_player_index)
{
	struct player_control *player_control = player_control_get(local_player_index);

	if (object_try_and_get_and_verify_type(player_control->target_object_index, _object_mask_all))
	{
		return player_control->target_object_index;
	}

	return NONE;
}

real player_control_get_field_of_view(short local_player_index)
{
	struct player_control *player_control = player_control_get(local_player_index);
	real field_of_view = DEGREES_TO_RADIANS(70.0f);

	if (player_control->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(player_control->unit_index);
		struct unit_definition *definition = unit_definition_get(unit->definition_index);
		long weapon_index = unit_inventory_get_weapon(player_control->unit_index, unit->unit.current_weapon_index);

		if (weapon_index != NONE)
		{
			field_of_view = weapon_get_field_of_view(weapon_index, definition->unit.camera_field_of_view, player_control->desired_zoom_level);
		}
		else
		{
			field_of_view = definition->unit.camera_field_of_view;
		}
	}

	return field_of_view;
}

void player_control_get_unit_camera_info(short local_player_index, struct unit_camera_info *camera_info)
{
	match_assert(THIS_FILE, 1026, camera_info);

	camera_info->unit_camera = NULL;
	camera_info->unit_index = player_control_get(local_player_index)->unit_index;
	camera_info->seat_index = NONE;

	if (camera_info->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(camera_info->unit_index);

		unit_get_camera_position(camera_info->unit_index, &camera_info->unit_origin);
		if (unit->object.parent_object_index != NONE)
		{
			struct vehicle_datum *vehicle = (struct vehicle_datum *)object_try_and_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);

			if (vehicle)
			{
				struct vehicle_definition *definition = vehicle_definition_get(vehicle->definition_index);
				struct unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

				camera_info->unit_index = unit->object.parent_object_index;
				camera_info->unit_camera = &seat->camera;
				camera_info->seat_index = unit->unit.parent_seat_index;
				unit = unit_get(camera_info->unit_index);
			}
		}

		if (camera_info->seat_index == NONE)
		{
			camera_info->unit_camera = &unit_definition_get(unit->definition_index)->unit.camera;
		}
	}
}

long player_control_get_unit_index(short local_player_index)
{
	return player_control_get(local_player_index)->unit_index;
}

long player_control_get_desired_weapon(short local_player_index, long unit_index)
{
	struct player_control *player_control = player_control_get(local_player_index);
	long weapon_index = NONE;

	if (player_control->unit_index == unit_index)
	{
		weapon_index = unit_inventory_get_weapon(unit_index, player_control->desired_weapon_index);
	}

	if (weapon_index == NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		weapon_index = unit_inventory_get_weapon(unit_index, unit->unit.current_weapon_index);
	}

	return weapon_index;
}

real player_control_get_autoaim_level(short local_player_index)
{
	return player_control_get(local_player_index)->autoaim_level;
}

short unit_get_local_player_index(long unit_index)
{
	struct unit_datum *unit = unit_get(unit_index);

	if (unit->unit.player_index != NONE)
	{
		return player_get(unit->unit.player_index)->local_player_index;
	}

	return NONE;
}

void players_unzoom_all(void)
{
	short local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		player_control_get(local_player_index)->desired_zoom_level = NONE;
	}
}

void player_control_unzoom(long unit_index)
{
	short local_player_index = unit_get_local_player_index(unit_index);

	if (local_player_index != NONE)
	{
		player_control_get(local_player_index)->desired_zoom_level = NONE;
	}
}

short player_control_get_zoom_level(short local_player_index)
{
	short zoom_level = NONE;

	if (local_player_index != NONE)
	{
		zoom_level = player_control_get(local_player_index)->desired_zoom_level;
	}

	return zoom_level;
}

void player_control_action_test_reset(void)
{
	player_control_globals->action_test_flags = 0;
	player_control_globals->testing_for_action_flags = 0;
}

boolean player_control_action_test_accept(void)
{
	SET_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_accept_bit, TRUE);
	SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit, TRUE);

	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_accept_bit);
}

boolean player_control_action_test_back(void)
{
	SET_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_back_bit, TRUE);
	SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_back_bit, TRUE);

	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_back_bit);
}

boolean player_control_action_test_action(void)
{
	SET_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_action_bit, TRUE);
	SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_action_bit, TRUE);

	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_action_bit);
}

boolean player_control_action_test_jump(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_jump_bit);
}

boolean player_control_action_test_primary_trigger(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_primary_trigger_bit);
}

boolean player_control_action_test_grenade_trigger(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_grenade_trigger_bit);
}

boolean player_control_action_test_zoom(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_zoom_bit);
}

boolean player_control_action_test_move_relative_all_directions(void)
{
	unsigned long flags = FLAG(_player_control_action_test_move_relative_forward_bit) | FLAG(_player_control_action_test_move_relative_backward_bit) | FLAG(_player_control_action_test_move_relative_left_bit) | FLAG(_player_control_action_test_move_relative_right_bit);

	return (~player_control_globals->action_test_flags & flags) == 0;
}

boolean player_control_action_test_look_relative_all_directions(void)
{
	unsigned long flags = FLAG(_player_control_action_test_look_relative_up_bit) | FLAG(_player_control_action_test_look_relative_down_bit) | FLAG(_player_control_action_test_look_relative_left_bit) | FLAG(_player_control_action_test_look_relative_right_bit);

	return (~player_control_globals->action_test_flags & flags) == 0;
}

boolean player_control_action_test_look_relative_left(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_relative_left_bit);
}

boolean player_control_action_test_look_relative_right(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_relative_right_bit);
}

boolean player_control_action_test_look_relative_up(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_relative_up_bit);
}

boolean player_control_action_test_look_relative_down(void)
{
	return TEST_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_relative_down_bit);
}

static void player_control_action_test_check_reset_input_blob(struct input_blob *input)
{
	if (input->accept && cinematic_can_be_skipped())
	{
		main_skip_cinematic();
	}

	if (TEST_FLAG(input->unit_control_flags, 6))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_action_bit, TRUE);
	}
	if (TEST_FLAG(input->unit_control_flags, 1))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_jump_bit, TRUE);
	}
	if (input->accept)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_accept_bit, TRUE);
	}
	if (input->back)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_back_bit, TRUE);
	}
	if (input->primary_trigger > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_primary_trigger_bit, TRUE);
	}
	if (TEST_FLAG(input->unit_control_flags, 13))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_grenade_trigger_bit, TRUE);
	}
	if (TEST_FLAG(input->player_control_flags, _player_control_zoom_bit))
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_zoom_bit, TRUE);
	}

	if (input->facing_delta.pitch > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_relative_up_bit, TRUE);
	}
	else if (input->facing_delta.pitch < 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_relative_down_bit, TRUE);
	}
	if (input->facing_delta.yaw > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_relative_left_bit, TRUE);
	}
	else if (input->facing_delta.yaw < 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_look_relative_right_bit, TRUE);
	}
	if (input->throttle.i > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_move_relative_forward_bit, TRUE);
	}
	else if (input->throttle.i < 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_move_relative_backward_bit, TRUE);
	}
	if (input->throttle.j > 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_move_relative_left_bit, TRUE);
	}
	else if (input->throttle.j < 0.0f)
	{
		SET_FLAG(player_control_globals->action_test_flags, _player_control_action_test_move_relative_right_bit, TRUE);
	}

	if (TEST_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_action_bit) || TEST_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_action_bit))
	{
		SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_action_bit, TEST_FLAG(input->unit_control_flags, 6));
		SET_FLAG(input->unit_control_flags, 6, FALSE);
	}

	if (!controls_swapped)
	{
		if (TEST_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_accept_bit) || TEST_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit))
		{
			SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit, TEST_FLAG(input->unit_control_flags, 6));
			SET_FLAG(input->unit_control_flags, 6, FALSE);
		}
		if (TEST_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_back_bit) || TEST_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_back_bit))
		{
			SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_back_bit, TEST_FLAG(input->player_control_flags, 0));
			SET_FLAG(input->player_control_flags, 0, FALSE);
		}
	}
	else
	{
		if (TEST_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_accept_bit) || TEST_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit))
		{
			SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit, TEST_FLAG(input->unit_control_flags, 1));
			SET_FLAG(input->unit_control_flags, 1, FALSE);
		}
		if (TEST_FLAG(player_control_globals->testing_for_action_flags, _player_control_action_test_back_bit) || TEST_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit))
		{
			SET_FLAG(player_control_globals->inhibit_button_flags, _player_control_action_test_accept_bit, TEST_FLAG(input->player_control_flags, 1));
			SET_FLAG(input->player_control_flags, 1, FALSE);
		}
	}
}

void player_control_set_facing(short local_player_index, real_vector3d const *forward)
{
	struct player_control *player_control = player_control_get(local_player_index);

	euler_angles2d_from_vector3d(&player_control->desired_angles, forward);
	match_assert_valid_real(THIS_FILE, 187, player_control->desired_angles.pitch);
	match_assert_valid_real(THIS_FILE, 188, player_control->desired_angles.yaw);

	if (player_control->desired_angles.yaw < 0.0f)
	{
		player_control->desired_angles.yaw += _pi * 2.0f;
	}
}

void player_control_new_unit(short local_player_index, long unit_index)
{
	struct player_control *player_control = player_control_get(local_player_index);

	csmemset(player_control, 0, sizeof(struct player_control));
	player_control->unit_index = unit_index;
	player_control->desired_weapon_index = NONE;
	player_control->desired_grenade_index = NONE;
	player_control->desired_zoom_level = NONE;
	player_control->use_autolevel = FALSE;
	player_control->target_object_index = NONE;
	player_control->pitch_maximum = MAXIMUM_PLAYER_PITCH;
	player_control->pitch_minimum = -MAXIMUM_PLAYER_PITCH;
	player_control->inhibited_button_bit_vector = 0;
	player_control->reset_button_when_released_bit_vector = 0;

	if (unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(unit_index);

		euler_angles2d_from_vector3d(&player_control->desired_angles, &unit->unit.desired_facing_vector);
		if (player_control->desired_angles.yaw < 0.0f)
		{
			player_control->desired_angles.yaw += _pi * 2.0f;
		}

		player_control->desired_weapon_index = unit->unit.desired_weapon_index;
		player_control->desired_grenade_index = unit->unit.desired_grenade_index;
		player_control->desired_zoom_level = unit->unit.desired_zoom_level;
	}
}

static void get_local_player_input_blob(short local_player_index, real seconds_elapsed, struct input_blob *input)
{
	long player_index = local_player_get_player_index(local_player_index);

	clear_input_blob(input);

	if (player_index != NONE)
	{
		struct player_control *player_control = player_control_get(local_player_index);
		struct player_datum *player = player_get(player_index);
		short gamepad_index = player->local_player_index;
		boolean debug_target = gamepad_index == debug_input_target;

		if (gamepad_index != NONE && input_has_gamepad(gamepad_index))
		{
			struct game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, struct game_globals_player_control);
			struct gamepad_state const *gamepad = input_get_gamepad_state(gamepad_index);
			struct game_input_state const *state = input_abstraction_get_input_state(gamepad_index);
			real yaw_rate = 0.0f;
			real pitch_rate = 0.0f;
			real abs_pitch;
			real abs_yaw;
			real scale;
			real yaw_fraction;
			real pitch_fraction;

			if (player->unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(player->unit_index);

				yaw_rate = DEGREES_TO_RADIANS(player_look_yaw_rate[local_player_index]) * SECONDS_PER_TICK;
				pitch_rate = DEGREES_TO_RADIANS(player_look_pitch_rate[local_player_index]) * SECONDS_PER_TICK;

				if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
				{
					struct unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
					struct unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
					struct unit_seat *parent_seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

					if (parent_seat->yaw_rate > 0.0f)
					{
						yaw_rate = DEGREES_TO_RADIANS(parent_seat->yaw_rate) * SECONDS_PER_TICK;
					}

					if (parent_seat->pitch_rate > 0.0f)
					{
						pitch_rate = DEGREES_TO_RADIANS(parent_seat->pitch_rate) * SECONDS_PER_TICK;
					}
				}
			}

			input->throttle.i = state->forward_movement;
			input->throttle.j = state->strafe;

			abs_pitch = (real)fabs(state->pitch);
			abs_yaw = (real)fabs(state->yaw);
			scale = 1.0f;

			if (abs_pitch > 0.1f && abs_yaw > 0.1f)
			{
				if (abs_pitch > abs_yaw)
				{
					abs_yaw /= abs_pitch;
					abs_pitch = 1.0f;
				}
				else
				{
					abs_pitch /= abs_yaw;
					abs_yaw = 1.0f;
				}

				scale = (real)sqrt(abs_pitch * abs_pitch + abs_yaw * abs_yaw);
			}

			yaw_fraction = PIN(scale * state->yaw, -1.0f, 1.0f);
			pitch_fraction = PIN(scale * state->pitch, -1.0f, 1.0f);

			if (player_control_camera_control_is_active())
			{
				real pitch_multiplier = (real)(long)((state->button_frames[_button_scope_zoom] && controls_enable_doubled_spin ? !controls_swap_doubled_spin_state : controls_swap_doubled_spin_state) + 1);
				real yaw_multiplier = (real)(long)((state->button_frames[_button_scope_zoom] && controls_enable_doubled_spin ? !controls_swap_doubled_spin_state : controls_swap_doubled_spin_state) + 1);
				real yaw;
				real pitch;
				real_euler_angles2d target_position;
				real_euler_angles2d target_velocity;

				match_assert(THIS_FILE, 456, constants->look_function.count>1);

				yaw = evaluate_piecewise_linear_function((short)constants->look_function.count, (real *)constants->look_function.address, yaw_fraction) * yaw_multiplier * yaw_rate;
				pitch = evaluate_piecewise_linear_function((short)constants->look_function.count, (real *)constants->look_function.address, pitch_fraction) * pitch_multiplier * pitch_rate;

				if (player->unit_index != NONE && player_control->desired_zoom_level != NONE)
				{
					real magnification_scale = 1.0f / unit_get_zoom_magnification(player->unit_index, player_control->desired_zoom_level);

					yaw *= magnification_scale;
					pitch *= magnification_scale;
				}

				if (player->unit_index != NONE)
				{
					struct game_globals_player_information *player_information = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_information, 0, struct game_globals_player_information);
					struct unit_datum *unit = unit_get(player->unit_index);
					real stun_multiplier = 1.0f - unit->unit.body_stun * player_information->stun_turning_penalty;

					yaw *= stun_multiplier;
					pitch *= stun_multiplier;
				}

				match_assert(THIS_FILE, 483, constants->look_acceleration_time>0.0f);
				if (fabs(yaw_fraction) >= constants->look_pegging_threshold)
				{
					real acceleration_time_fraction = player_control->look_acceleration_time / constants->look_acceleration_time;

					yaw *= (constants->look_acceleration_scale - 1.0f) * PIN(acceleration_time_fraction, 0.0f, 1.0f) + 1.0f;
					player_control->look_acceleration_time += seconds_elapsed;
				}
				else
				{
					player_control->look_acceleration_time = 0.0f;
				}

				player_control->target_object_index = local_player_aim_assist(local_player_index, &player_control->autoaim_level, &player_control->magnetism_level, &target_position, &target_velocity);

				if (player_magnetism_flag && player_control->magnetism_level > 0.0f
					&& (fabs(yaw_fraction) > 0.0001f || fabs(pitch_fraction) > 0.0001f || fabs(input->throttle.i) > 0.0001f || fabs(input->throttle.j) > 0.0001f))
				{
					real time_scale = game_time_get_speed();
					real friction_fraction = 1.0f - PIN(constants->magnetism_friction, 0.0f, 1.0f) * player_control->magnetism_level;
					real adhesion_fraction = PIN(constants->magnetism_adhesion, 0.0f, 1.0f) * player_control->magnetism_level;

					if (game_players_are_double_speed())
					{
						time_scale *= 0.5f;
					}

					target_velocity.yaw *= time_scale;
					target_velocity.pitch *= time_scale;
					target_velocity.yaw = PIN(target_velocity.yaw, -DEGREES_TO_RADIANS(6.0f), DEGREES_TO_RADIANS(6.0f));
					target_velocity.pitch = PIN(target_velocity.pitch, -DEGREES_TO_RADIANS(3.0f), DEGREES_TO_RADIANS(3.0f));

					yaw = target_velocity.yaw * adhesion_fraction + friction_fraction * yaw;
					pitch = target_velocity.pitch * adhesion_fraction + friction_fraction * pitch;
				}

				input->facing_delta.yaw = seconds_elapsed * TICKS_PER_SECOND * yaw;
				input->facing_delta.pitch = seconds_elapsed * TICKS_PER_SECOND * pitch;
			}
			else
			{
				input->facing_delta.yaw = 0.0f;
				input->facing_delta.pitch = 0.0f;
			}

			{
				byte button_frames[NUMBER_OF_CONTROL_BUTTONS] = { 0 };
				word inhibited;
				short button_index;

				inhibited = player_control->reset_button_when_released_bit_vector & player_control->inhibited_button_bit_vector;
				if (inhibited)
				{
					for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
					{
						if (TEST_FLAG(inhibited, button_index) && !state->button_frames[button_index])
						{
							SET_FLAG(player_control->inhibited_button_bit_vector, button_index, FALSE);
							SET_FLAG(player_control->reset_button_when_released_bit_vector, button_index, FALSE);
						}
					}
				}

				for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
				{
					if (!TEST_FLAG(player_control->inhibited_button_bit_vector, button_index))
					{
						button_frames[button_index] = state->button_frames[button_index];
					}
				}

				if (player->unit_index != NONE)
				{
					struct biped_datum *biped = (struct biped_datum *)object_try_and_get_and_verify_type(player->unit_index, _object_mask_biped);

					if (biped && (controls_enable_crouch || TEST_FLAG(biped->biped.flags, 0) || input->throttle.i * input->throttle.i + input->throttle.j * input->throttle.j < 0.98f * 0.98f))
					{
						SET_FLAG(input->unit_control_flags, 0, button_frames[_button_crouch]);
					}
				}

				input->primary_trigger = (real)state->button_frames[_button_fire] * (1.0f / 255.0f);
				SET_FLAG(input->unit_control_flags, 11, button_frames[_button_fire]);
				SET_FLAG(input->unit_control_flags, 13, button_frames[_button_throw_grenade]);
				SET_FLAG(input->unit_control_flags, 12, button_frames[_button_throw_grenade]);
				SET_FLAG(input->player_control_flags, _player_control_zoom_bit, button_frames[_button_scope_zoom] == 1);
				SET_FLAG(input->unit_control_flags, 6, button_frames[_button_action_reload]);
				SET_FLAG(input->unit_control_flags, 14, button_frames[_button_action_reload] >= constants->minimum_weapon_swap_ticks);
				SET_FLAG(input->unit_control_flags, 4, button_frames[_button_flashlight]);
				SET_FLAG(input->unit_control_flags, 1, button_frames[_button_jump]);
				SET_FLAG(input->unit_control_flags, 7, button_frames[_button_melee_attack]);
				SET_FLAG(input->player_control_flags, _player_control_rotate_weapons_bit, button_frames[_button_switch_weapon] == 1);
				SET_FLAG(input->player_control_flags, _player_control_rotate_grenades_bit, button_frames[_button_switch_grenade] == 1);

				if (!TEST_FLAG(player_control->inhibited_button_bit_vector, _button_back))
				{
					input->back = gamepad->button_frames[_gamepad_analog_button_b];
				}
				if (!TEST_FLAG(player_control->inhibited_button_bit_vector, _button_action_reload))
				{
					input->accept = gamepad->button_frames[_gamepad_analog_button_a];
				}
			}
		}
		else if (input_get_mouse_state() && debug_target)
		{
			struct mouse_state const *mouse = input_get_mouse_state();

			input->throttle.i = (real)((input_key_is_down(_key_w) != 0) - (input_key_is_down(_key_s) != 0));
			input->throttle.j = (real)((input_key_is_down(_key_a) != 0) - (input_key_is_down(_key_d) != 0));

			if (player_control_camera_control_is_active())
			{
				input->facing_delta.yaw = -(mouse->dx * MOUSE_YAW_SCALE);
				input->facing_delta.pitch = -(mouse->dy * MOUSE_PITCH_SCALE);
			}
			else
			{
				input->facing_delta.yaw = 0.0f;
				input->facing_delta.pitch = 0.0f;
			}

			SET_FLAG(input->unit_control_flags, 8, input_key_is_down(_key_shift));
			SET_FLAG(input->unit_control_flags, 9, input_key_is_down(_key_alt));
			SET_FLAG(input->unit_control_flags, 0, input_key_is_down(_key_control));
			SET_FLAG(input->unit_control_flags, 1, input_key_is_down(_key_space));
			SET_FLAG(input->unit_control_flags, 6, input_key_is_down(_key_q));
			SET_FLAG(input->unit_control_flags, 4, input_key_is_down(_key_x));
			SET_FLAG(input->unit_control_flags, 10, input_key_is_down(_key_r));
			SET_FLAG(input->unit_control_flags, 11, mouse->button_frames[_mouse_button_left]);
			SET_FLAG(input->unit_control_flags, 13, mouse->button_frames[_mouse_button_right]);
			SET_FLAG(input->player_control_flags, _player_control_zoom_bit, input_key_is_down(_key_z) == 1);
			SET_FLAG(input->player_control_flags, _player_control_rotate_weapons_bit, input_key_is_down(_key_e) == 1);

			input->primary_trigger = TEST_FLAG(input->unit_control_flags, 11) ? 1.0f : 0.0f;

			SET_FLAG(input->player_control_flags, _player_control_accept_bit, input_key_is_down(_key_backslash) == 1);
			SET_FLAG(input->player_control_flags, _player_control_debug_next_unit_bit, input_key_is_down(_key_right_bracket) == 1);
			SET_FLAG(input->player_control_flags, _player_control_debug_ninja_rope_bit, input_key_is_down(_key_left_bracket) == 1);
			SET_FLAG(input->unit_control_flags, 2, input_key_is_down(_key_1) == 1);
			SET_FLAG(input->unit_control_flags, 3, input_key_is_down(_key_2) == 1);

			limit2d(&input->throttle, 1.0f);
		}
	}

	player_control_action_test_check_reset_input_blob(input);

	match_assert_valid_real(THIS_FILE, 694, input->primary_trigger);
}

real_euler_angles2d *player_control_get_facing_angles(short local_player_index)
{
	struct player_control *player = player_control_get(local_player_index);

	match_assert(THIS_FILE, 960, valid_euler_angles2d(&player->desired_angles));

	return &player->desired_angles;
}

real_vector3d *player_control_get_facing_direction(short local_player_index, real_vector3d *forward)
{
	player_aiming_vector_from_facing(local_player_get_player_index(local_player_index), forward, player_control_get_facing_angles(local_player_index));

	return forward;
}

void player_control_set_desired_weapon(long unit_index, short desired_weapon_index)
{
	short local_player_index = unit_get_local_player_index(unit_index);

	if (local_player_index != NONE)
	{
		player_control_get(local_player_index)->desired_weapon_index = desired_weapon_index;
	}
}

static void player_control_modify_desired_angles(short local_player_index, real delta_yaw, real delta_pitch)
{
	struct player_control *player = player_control_get(local_player_index);
	struct game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, struct game_globals_player_control);
	real pitch_minimum = -MAXIMUM_PLAYER_PITCH;
	real pitch_maximum = MAXIMUM_PLAYER_PITCH;
	struct unit_camera_info camera_info;

	match_assert(THIS_FILE, 1172, valid_euler_angles2d(&player->desired_angles));

	player_control_get_unit_camera_info(local_player_index, &camera_info);
	player->desired_angles.yaw += delta_yaw;

	if (camera_info.seat_index != NONE)
	{
		struct unit_datum *unit = unit_get(camera_info.unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		struct unit_seat *seat_definition = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, camera_info.seat_index, struct unit_seat);

		if (seat_definition->yaw_minimum != 0.0f || seat_definition->yaw_maximum != 0.0f)
		{
			struct object_marker seat_marker;
			real_euler_angles2d seat_facing;
			real minimum;
			real maximum;
			real range;
			real maximum_error;
			real minimum_error;

			object_get_marker_by_name(camera_info.unit_index, seat_definition->marker_name, &seat_marker, 1);
			euler_angles2d_from_vector3d(&seat_facing, &seat_marker.matrix.forward);
			minimum = seat_facing.yaw + seat_definition->yaw_minimum;
			maximum = seat_facing.yaw + seat_definition->yaw_maximum;
			range = signed_angular_difference(minimum, maximum);
			maximum_error = signed_angular_difference(player->desired_angles.yaw, maximum);
			minimum_error = signed_angular_difference(minimum, player->desired_angles.yaw);

			if (range < 0.0f)
			{
				range += _pi * 2.0f;
			}

			if ((maximum_error >= 0.0f && maximum_error < range) || (minimum_error >= 0.0f && minimum_error < range))
			{
			}
			else if (fabs(minimum_error) < fabs(maximum_error))
			{
				player->desired_angles.yaw = minimum;
			}
			else
			{
				player->desired_angles.yaw = maximum;
			}
		}
	}

	while (player->desired_angles.yaw < 0.0f)
	{
		player->desired_angles.yaw += _pi * 2.0f;
	}

	while (player->desired_angles.yaw > _pi * 2.0f)
	{
		player->desired_angles.yaw -= _pi * 2.0f;
	}

	if (camera_info.unit_camera)
	{
		struct unit_datum *unit = unit_get(camera_info.unit_index);
		real autolevel = camera_info.unit_camera->pitch_autolevel;

		if (camera_info.unit_camera->pitch_maximum != 0.0f || camera_info.unit_camera->pitch_minimum != 0.0f)
		{
			pitch_minimum = camera_info.unit_camera->pitch_minimum;
			pitch_maximum = camera_info.unit_camera->pitch_maximum;

			if (camera_info.seat_index != NONE && unit->object.up.k > 0.2f)
			{
				real_euler_angles2d facing_angle;
				real_vector3d facing;
				real tilt;

				facing_angle.yaw = player->desired_angles.yaw;
				facing_angle.pitch = 0.0f;
				vector3d_from_euler_angles2d(&facing, &facing_angle);
				tilt = _pi / 2.0f - angle_between_vectors3d(&facing, &unit->object.up);
				pitch_minimum -= tilt;
				pitch_maximum -= tilt;
				autolevel -= tilt;
			}

			pitch_minimum = PIN(pitch_minimum, -MAXIMUM_PLAYER_PITCH, MAXIMUM_PLAYER_PITCH);
			pitch_maximum = PIN(pitch_maximum, -MAXIMUM_PLAYER_PITCH, MAXIMUM_PLAYER_PITCH);
		}

		if (autolevel != 0.0f || player->use_autolevel)
		{
			real const one_over_quarter_circle = 2.0f / _pi;
			real pitch_error = (real)(fabs(player->desired_angles.pitch - autolevel) * one_over_quarter_circle);

			match_assert_valid_real(THIS_FILE, 1266, player->desired_angles.pitch);

			if (autolevel != 0.0f)
			{
				interpolate_scalar(&player->desired_angles.pitch, autolevel, pitch_error * 0.08f * magnitude3d(&unit->object.translational_velocity));
			}
			else
			{
				interpolate_scalar(&player->desired_angles.pitch, autolevel, constants->look_autolevel_scale * pitch_error * magnitude3d(&unit->object.translational_velocity));
			}

			match_assert_valid_real(THIS_FILE, 1277, player->desired_angles.pitch);
		}
	}

	interpolate_scalar(&player->pitch_minimum, pitch_minimum, _pi * 2.0f / 512.0f);
	interpolate_scalar(&player->pitch_maximum, pitch_maximum, _pi * 2.0f / 512.0f);
	player->desired_angles.pitch += delta_pitch;
	player->desired_angles.pitch = PIN(player->desired_angles.pitch, player->pitch_minimum, player->pitch_maximum);
}

void player_control_initialize_for_new_map(void)
{
	short local_player_index;

	player_control_globals->testing_for_action_flags = 0;
	player_control_globals->action_test_flags = 0;
	player_control_globals->inhibit_button_flags = 0;
	player_control_globals->control_flags = 0;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, struct game_globals_player_control);

		player_control_new_unit(local_player_index, NONE);

		if (player_look_pitch_rate[local_player_index] == 0.0f)
		{
			player_look_pitch_rate[local_player_index] = constants->look_default_pitch_rate;
		}
		if (player_look_yaw_rate[local_player_index] == 0.0f)
		{
			player_look_yaw_rate[local_player_index] = constants->look_default_yaw_rate;
		}
	}
}

static void handle_one_player_input(short local_player_index, real seconds_elapsed)
{
	struct player_control *player = player_control_get(local_player_index);
	struct game_globals_player_control *constants = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->player_control, 0, struct game_globals_player_control);
	struct input_blob input;

	csmemset(&input, 0xfa, sizeof(input));
	get_local_player_input_blob(local_player_index, seconds_elapsed, &input);

	if (local_player_get_player_index(local_player_index) != NONE)
	{
		match_assert_valid_real(THIS_FILE, 718, player->desired_angles.pitch);
		match_assert_valid_real(THIS_FILE, 719, player->desired_angles.yaw);
	}

	if (director_inhibited_input(local_player_index))
	{
		csmemset(&input, 0, sizeof(input));
	}

	if (game_connection() == _game_connection_local)
	{
		if (TEST_FLAG(input.player_control_flags, _player_control_accept_bit) || TEST_FLAG(input.player_control_flags, _player_control_debug_next_unit_bit))
		{
			long unit_index = TEST_FLAG(input.player_control_flags, _player_control_debug_next_unit_bit) ? units_debug_get_next_unit(player->unit_index) : units_debug_get_closest_unit(player->unit_index);

			if (unit_index != NONE)
			{
				players_set_local_player_unit(local_player_index, unit_index);
			}
		}

		if (TEST_FLAG(input.player_control_flags, _player_control_debug_ninja_rope_bit) && player->unit_index != NONE)
		{
			unit_debug_ninja_rope(player->unit_index);
		}
	}

	if (player->unit_index != NONE)
	{
		struct unit_datum *unit = unit_get(player->unit_index);
		struct unit_definition *definition = unit_definition_get(unit->definition_index);
		long weapon_index = unit_inventory_get_weapon(player->unit_index, unit->unit.current_weapon_index);

		if (player->desired_weapon_index == NONE || unit_inventory_get_weapon(player->unit_index, player->desired_weapon_index) == NONE)
		{
			player->desired_weapon_index = unit->unit.desired_weapon_index;
		}

		if (TEST_FLAG(input.player_control_flags, _player_control_rotate_weapons_bit) || unit_inventory_get_weapon(player->unit_index, player->desired_weapon_index) == NONE || player->desired_weapon_index == NONE)
		{
			player->desired_weapon_index = unit_inventory_next_weapon(player->unit_index, player->desired_weapon_index, TEST_FLAG(input.player_control_flags, _player_control_rotate_weapons_bit));
			player->desired_zoom_level = NONE;
		}

		{
			short must_be_readied_weapon_index = unit_inventory_get_must_be_readied_weapon(player->unit_index);

			if (must_be_readied_weapon_index != NONE && player->desired_weapon_index != must_be_readied_weapon_index)
			{
				player->desired_weapon_index = must_be_readied_weapon_index;
				player->desired_zoom_level = NONE;
			}
		}

		if (player->desired_grenade_index == NONE || !unit_get_grenade_count(player->unit_index, player->desired_grenade_index))
		{
			player->desired_grenade_index = unit->unit.desired_grenade_index;
		}

		if (TEST_FLAG(input.player_control_flags, _player_control_rotate_grenades_bit) || !unit_get_grenade_count(player->unit_index, player->desired_grenade_index) || player->desired_grenade_index == NONE)
		{
			player->desired_grenade_index = unit_inventory_next_grenade(player->unit_index, player->desired_grenade_index, 1);
		}

		if (TEST_FLAG(input.player_control_flags, _player_control_zoom_bit) && player_control_camera_control_is_active() && weapon_index != NONE && !cinematic_in_progress())
		{
			player->desired_zoom_level = weapon_rotate_zoom_level(weapon_index, player->desired_zoom_level);
		}

		if (!director_inhibited_facing(local_player_index))
		{
			player_control_modify_desired_angles(local_player_index, input.facing_delta.yaw, input.facing_delta.pitch);
		}

		if (unit->object.parent_object_index == NONE)
		{
			if (player_ui_autolevel_enabled(local_player_index) && fabs(player->throttle.i) > 0.5f && input.facing_delta.pitch < 0.0001f && player->magnetism_level < 0.0001f)
			{
				player->autolevel_ticks = (char)PIN(player->autolevel_ticks + 1, 0, 127);
				player->use_autolevel = player->autolevel_ticks > constants->minimum_autolevel_enabled_ticks;
			}
			else
			{
				player->autolevel_ticks = 0;
				player->use_autolevel = FALSE;
			}
		}
		else
		{
			player->use_autolevel = FALSE;
		}
	}

	player->control_flags = input.unit_control_flags;
	player->throttle = input.throttle;
	player->primary_trigger = input.primary_trigger;
	match_assert_valid_real(THIS_FILE, 849, player->primary_trigger);

	if (local_player_get_player_index(local_player_index) != NONE)
	{
		struct player_action action;

		match_assert_valid_real(THIS_FILE, 861, player->desired_angles.pitch);
		match_assert_valid_real(THIS_FILE, 862, player->desired_angles.yaw);
		match_assert_valid_real(THIS_FILE, 863, player->primary_trigger);

		action.desired_facing = player->desired_angles;
		action.control_flags = player->control_flags;
		action.desired_weapon_index = player->desired_weapon_index;
		action.desired_grenade_index = player->desired_grenade_index;
		action.desired_zoom_level = player->desired_zoom_level;
		action.throttle = player->throttle;
		action.primary_trigger = player->primary_trigger;

		match_assert_valid_real(THIS_FILE, 873, action.desired_facing.pitch);
		match_assert_valid_real(THIS_FILE, 874, action.desired_facing.yaw);

		update_client_queue(&action);
	}
}

boolean player_control_update(real seconds_elapsed)
{
	static struct profile_section profile_section_player_control_update = { "player_control_update", NONE, TRUE };
	short local_player_index;

	profile_enter(profile_section_player_control_update);
#ifdef DEBUG
	collision_log_begin_period(_collision_period_player_input);
#endif
	update_client_queue_push();

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		handle_one_player_input(local_player_index, seconds_elapsed);
	}

#ifdef DEBUG
	collision_log_end_period();
#endif
	profile_exit(profile_section_player_control_update);

	return FALSE;
}

void player_control_permanent_impulse(short local_player_index, real_euler_angles2d const *delta)
{
	match_assert(THIS_FILE, 1127, delta);

	player_control_modify_desired_angles(local_player_index, delta->yaw, delta->pitch);
}
