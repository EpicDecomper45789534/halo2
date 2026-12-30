/*
INPUT_ABSTRACTION.C
*/

/* ---------- headers */

#include <math.h>

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/player_ui.h"
#include "interface/ui_widget.h"
#include "interface/virtual_keyboard.h"
#include "math/real_math.h"
#include "networking/network_game_globals.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\input\\input_abstraction.c"

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.017453292f)

enum
{
	MAXIMUM_NUMBER_OF_INPUT_DEVICES = MAXIMUM_NUMBER_OF_LOCAL_PLAYERS,
	INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS = 2000,
	DEVICE_INSERTION_FLAGS = 0xfff000
};

/* ---------- types */

struct input_abstraction_globals
{
	struct gamepad_input_preferences player_controller_settings[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	struct game_input_state input_state[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	unsigned long device_enumeration_startup_timer;
	boolean controller_available[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	boolean initialized;
};

/* ---------- prototypes */

static boolean local_player_is_piloting_aircraft(short controller_index);
static void input_abstraction_initialize_player_controller_settings_to_default(struct gamepad_input_preferences *preferences);

/* ---------- globals */

static struct input_abstraction_globals input_abstraction_globals;

/* ---------- public code */

void input_abstraction_initialize(void)
{
	long controller_index;

	csmemset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));

	for (controller_index = 0; controller_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; controller_index++)
	{
		input_abstraction_initialize_player_controller_settings_to_default(&input_abstraction_globals.player_controller_settings[controller_index]);
		input_abstraction_globals.controller_available[controller_index] = input_has_gamepad((short)controller_index);
	}

	input_abstraction_reset_controller_detection_timer();
	input_abstraction_globals.initialized = TRUE;
}

void input_abstraction_dispose(void)
{
	csmemset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));
}

void input_abstraction_reset_controller_detection_timer(void)
{
	input_abstraction_globals.device_enumeration_startup_timer = system_milliseconds();
}

void input_abstraction_update(void)
{
	long local_player_index;
	struct game_globals_player_control *player_control = TAG_BLOCK_GET_ELEMENT(
		&scenario_get_game_globals()->player_control, 0, struct game_globals_player_control);

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct gamepad_state const *gamepad = input_get_gamepad_state((short)local_player_index);

		if (gamepad)
		{
			static real const one_over_short_max = 1.0f / SHORT_MAX;
			static real const reference_values[4] = { _pi / 4.0f, 3.0f * _pi / 4.0f, -_pi / 4.0f, -3.0f * _pi / 4.0f };
			struct game_input_state *input;
			real left_angle;
			real right_angle;
			real_point2d left_stick;
			real_point2d right_stick;
			boolean invert_pitch;

			player_look_yaw_rate[local_player_index] = input_abstraction_globals.player_controller_settings[local_player_index].yaw_rate;
			player_look_pitch_rate[local_player_index] = input_abstraction_globals.player_controller_settings[local_player_index].pitch_rate;
			input = &input_abstraction_globals.input_state[local_player_index];

			{
				point2d const *stick_position = &gamepad->sticks[_gamepad_stick_left];
				real ooscale;

				left_angle = arctangent(stick_position->y, stick_position->x);
				ooscale = 1.0f / MAX(fabs(sine(left_angle)), fabs(cosine(left_angle)));
				left_stick.x = PIN(stick_position->x * one_over_short_max * ooscale, -1.0f, 1.0f);
				left_stick.y = PIN(stick_position->y * one_over_short_max * ooscale, -1.0f, 1.0f);
			}

			{
				point2d const *stick_position = &gamepad->sticks[_gamepad_stick_right];
				real ooscale;

				right_angle = arctangent(stick_position->y, stick_position->x);
				ooscale = 1.0f / MAX(fabs(sine(right_angle)), fabs(cosine(right_angle)));
				right_stick.x = PIN(stick_position->x * one_over_short_max * ooscale, -1.0f, 1.0f);
				right_stick.y = PIN(stick_position->y * one_over_short_max * ooscale, -1.0f, 1.0f);
			}

			{
				long button_index;

				for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
				{
					input->button_frames[button_index] = gamepad->button_frames[input_abstraction_globals.player_controller_settings[local_player_index].control_to_gamepad_button_mapping[button_index]];
				}
			}

			if (input_abstraction_globals.player_controller_settings[local_player_index].joystick_controls == _joystick_preset_legacy || input_abstraction_globals.player_controller_settings[local_player_index].joystick_controls == _joystick_preset_legacy_south_paw)
			{
				real dead_zone_angle = DEGREES_TO_RADIANS(10.0f);
				real live_zone_angle = _pi / 4.0f - dead_zone_angle;
				short left_quadrant = (left_stick.x < 0.0f ? 1 : 0) | (left_stick.y < 0.0f ? 2 : 0);
				short right_quadrant = (right_stick.x < 0.0f ? 1 : 0) | (right_stick.y < 0.0f ? 2 : 0);
				real left_error = left_angle - reference_values[left_quadrant];
				real right_error = right_angle - reference_values[right_quadrant];
				real left_scale = magnitude2d((real_vector2d const *)&left_stick);
				real right_scale = magnitude2d((real_vector2d const *)&right_stick);

				if (fabs(left_error) < live_zone_angle)
				{
					real abs_angle = fabs(left_angle);

					if (abs_angle < _pi / 4.0f || abs_angle > 3.0f * _pi / 4.0f)
					{
						left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * left_scale;
						left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * left_scale * (1.0f - fabs(left_error) / live_zone_angle);
					}
					else
					{
						left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * left_scale;
						left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * left_scale * (1.0f - fabs(left_error) / live_zone_angle);
					}
				}
				else if (fabs(left_stick.x) > fabs(left_stick.y))
				{
					left_stick.x = (left_stick.x < 0.0f ? -1 : 1) * left_scale;
					left_stick.y = 0.0f;
				}
				else
				{
					left_stick.y = (left_stick.y < 0.0f ? -1 : 1) * left_scale;
					left_stick.x = 0.0f;
				}

				if (fabs(right_error) < dead_zone_angle)
				{
					real abs_angle = fabs(right_angle);

					if (abs_angle < _pi / 4.0f || abs_angle > 3.0f * _pi / 4.0f)
					{
						right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * right_scale;
						right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * right_scale * (1.0f - fabs(right_error) / live_zone_angle);
					}
					else
					{
						right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * right_scale;
						right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * right_scale * (1.0f - fabs(right_error) / live_zone_angle);
					}
				}
				else if (fabs(right_stick.x) > fabs(right_stick.y))
				{
					right_stick.x = (right_stick.x < 0.0f ? -1 : 1) * right_scale;
					right_stick.y = 0.0f;
				}
				else
				{
					right_stick.y = (right_stick.y < 0.0f ? -1 : 1) * right_scale;
					right_stick.x = 0.0f;
				}
			}

			invert_pitch = input_abstraction_globals.player_controller_settings[local_player_index].invert_look;
			if (!invert_pitch && input_abstraction_globals.player_controller_settings[local_player_index].invert_aircraft_control)
			{
				invert_pitch = local_player_is_piloting_aircraft((short)local_player_index);
			}

			switch (input_abstraction_globals.player_controller_settings[local_player_index].joystick_controls)
			{
			case _joystick_preset_standard:
				if (gamepad->button_frames[_gamepad_binary_button_dpad_left])
				{
					input->strafe = 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_right])
				{
					input->strafe = -1.0f;
				}
				else
				{
					input->strafe = -left_stick.x;
				}
				if (gamepad->button_frames[_gamepad_binary_button_dpad_up])
				{
					input->forward_movement = 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_down])
				{
					input->forward_movement = -1.0f;
				}
				else
				{
					input->forward_movement = left_stick.y;
				}
				input->yaw = -right_stick.x;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * right_stick.y;
				break;

			case _joystick_preset_south_paw:
				if (gamepad->button_frames[_gamepad_binary_button_dpad_left])
				{
					input->yaw = 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_right])
				{
					input->yaw = -1.0f;
				}
				else
				{
					input->yaw = -left_stick.x;
				}
				if (gamepad->button_frames[_gamepad_binary_button_dpad_up])
				{
					input->pitch = invert_pitch ? -1.0f : 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_down])
				{
					input->pitch = invert_pitch ? 1.0f : -1.0f;
				}
				else
				{
					input->pitch = (invert_pitch ? -1.0f : 1.0f) * left_stick.y;
				}
				input->strafe = -right_stick.x;
				input->forward_movement = right_stick.y;
				break;

			case _joystick_preset_legacy:
				if (gamepad->button_frames[_gamepad_binary_button_dpad_left])
				{
					input->yaw = 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_right])
				{
					input->yaw = -1.0f;
				}
				else
				{
					input->yaw = -left_stick.x;
				}
				if (gamepad->button_frames[_gamepad_binary_button_dpad_up])
				{
					input->forward_movement = 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_down])
				{
					input->forward_movement = -1.0f;
				}
				else
				{
					input->forward_movement = left_stick.y;
				}
				input->strafe = -right_stick.x;
				input->pitch = (invert_pitch ? -1.0f : 1.0f) * right_stick.y;
				break;

			case _joystick_preset_legacy_south_paw:
				if (gamepad->button_frames[_gamepad_binary_button_dpad_left])
				{
					input->strafe = 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_right])
				{
					input->strafe = -1.0f;
				}
				else
				{
					input->strafe = -left_stick.x;
				}
				if (gamepad->button_frames[_gamepad_binary_button_dpad_up])
				{
					input->pitch = invert_pitch ? -1.0f : 1.0f;
				}
				else if (gamepad->button_frames[_gamepad_binary_button_dpad_down])
				{
					input->pitch = invert_pitch ? 1.0f : -1.0f;
				}
				else
				{
					input->pitch = (invert_pitch ? -1.0f : 1.0f) * left_stick.y;
				}
				input->yaw = -right_stick.x;
				input->forward_movement = right_stick.y;
				break;

			default:
				error(_error_silent, "unknown joystick preset");
				break;
			}

			input_abstraction_globals.controller_available[local_player_index] = TRUE;
		}
		else if (input_abstraction_globals.controller_available[local_player_index])
		{
			long controller_index = local_player_index;
			boolean display = FALSE;
			boolean pause_game_time;
			short error_index;

			if (main_menu_is_active())
			{
				long controller_count = 0;
				long i = 0;

				do
				{
					if (input_abstraction_globals.controller_available[i])
					{
						controller_count++;
					}
					i++;
				}
				while (i < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS);

				pause_game_time = FALSE;
				error_index = _error_controller_unplugged;

				if (controller_count >= 2)
				{
					display = TRUE;
					if (player_ui_get_single_player_local_player_controller(0) != local_player_index &&
						player_ui_get_single_player_local_player_controller(1) != local_player_index &&
						player_ui_get_single_player_local_player_controller(2) != local_player_index &&
						player_ui_get_single_player_local_player_controller(3) != local_player_index &&
						!player_ui_local_player_wants_to_play_multiplayer((short)local_player_index))
					{
						display = FALSE;
					}
				}
				else
				{
					if (player_ui_get_single_player_local_player_controller(0) != local_player_index &&
						player_ui_get_single_player_local_player_controller(1) != local_player_index &&
						player_ui_get_single_player_local_player_controller(2) != local_player_index &&
						player_ui_get_single_player_local_player_controller(3) != local_player_index &&
						!player_ui_local_player_wants_to_play_multiplayer((short)local_player_index))
					{
						controller_index = NONE;
					}
					display = TRUE;
				}
			}
			else
			{
				if (global_network_game_client_get())
				{
					pause_game_time = FALSE;
					error_index = _error_controller_unplugged;
					if (local_player_exists(local_player_index) == TRUE)
					{
						display = TRUE;
					}
				}
				else
				{
					pause_game_time = TRUE;
					error_index = _error_controller_unplugged_start_to_continue;
					if (local_player_exists(local_player_index) == TRUE)
					{
						display = TRUE;
					}
				}
			}

			if (display)
			{
				if (virtual_keyboard_active())
				{
					virtual_keyboard_close();
				}
				display_error_deferred(error_index, (short)controller_index, pause_game_time, pause_game_time);
			}

			input_abstraction_globals.controller_available[local_player_index] = FALSE;
		}
	}
}

void input_abstraction_get_local_player_preferences(short local_player_index, struct gamepad_input_preferences *preferences)
{
	match_assert(THIS_FILE, 495, (local_player_index>=0) && (local_player_index<MAXIMUM_GAMEPADS));
	match_assert(THIS_FILE, 496, preferences);

	csmemcpy(preferences, &input_abstraction_globals.player_controller_settings[local_player_index], sizeof(struct gamepad_input_preferences));
}

void input_abstraction_update_local_player_preferences(short controller_index, struct gamepad_input_preferences const *preferences)
{
	match_assert(THIS_FILE, 507, (controller_index>=0) && (controller_index<MAXIMUM_GAMEPADS));
	match_assert(THIS_FILE, 508, preferences);
	match_vassert(THIS_FILE, 511,
		preferences->control_to_gamepad_button_mapping[_button_start] == _gamepad_binary_button_start &&
		preferences->control_to_gamepad_button_mapping[_button_back] == _gamepad_binary_button_back,
		"invalid controller preferences; can't remap start & back buttons");

	csmemcpy(&input_abstraction_globals.player_controller_settings[controller_index], preferences, sizeof(struct gamepad_input_preferences));
}

struct game_input_state const *input_abstraction_get_input_state(short local_player_index)
{
	match_assert(THIS_FILE, 521, (local_player_index>=0) && (local_player_index<MAXIMUM_GAMEPADS));

	return &input_abstraction_globals.input_state[local_player_index];
}

void input_abstraction_update_device_changes(unsigned long device_change_flags)
{
	static unsigned long time_of_first_device_insertion = 0;

	if (input_abstraction_globals.initialized)
	{
		if (device_change_flags &&
			(system_milliseconds() - input_abstraction_globals.device_enumeration_startup_timer >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS ||
			(time_of_first_device_insertion && system_milliseconds() - time_of_first_device_insertion >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS)))
		{
			error(_error_silent, "stopping bink playback to due to change in input devices");
			bink_playback_stop();
		}

		if ((device_change_flags & DEVICE_INSERTION_FLAGS) && !time_of_first_device_insertion)
		{
			time_of_first_device_insertion = system_milliseconds();
		}
	}
}

/* ---------- private code */

static boolean local_player_is_piloting_aircraft(short controller_index)
{
	long player_index;
	boolean result = FALSE;

	match_assert(THIS_FILE, 569, (controller_index>=0) && (controller_index<MAXIMUM_NUMBER_OF_LOCAL_PLAYERS));

	player_index = local_player_get_player_index(controller_index);

	if (player_index != NONE)
	{
		struct player_datum const *player = (struct player_datum const *)datum_try_and_get(player_data, player_index);

		if (player)
		{
			struct unit_datum const *unit = unit_try_and_get(player->unit_index);

			if (unit && unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
			{
				struct unit_datum const *parent = (struct unit_datum const *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
				struct vehicle_definition const *parent_definition = (struct vehicle_definition const *)tag_get(VEHICLE_DEFINITION_TAG, parent->definition_index);

				if (parent_definition->vehicle.type == _vehicle_type_human_plane || parent_definition->vehicle.type == _vehicle_type_alien_fighter)
				{
					struct unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&parent_definition->unit.seats, unit->unit.parent_seat_index, struct unit_seat);

					if (TEST_FLAG(seat->flags, _unit_seat_is_driver_bit))
					{
						result = TRUE;
					}
				}
			}
		}
	}

	return result;
}

static void input_abstraction_initialize_player_controller_settings_to_default(struct gamepad_input_preferences *preferences)
{
	preferences->pitch_rate = 60.0f;
	preferences->yaw_rate = 120.0f;
	preferences->control_to_gamepad_button_mapping[_button_jump] = _gamepad_analog_button_a;
	preferences->control_to_gamepad_button_mapping[_button_switch_grenade] = _gamepad_analog_button_black;
	preferences->control_to_gamepad_button_mapping[_button_action_reload] = _gamepad_analog_button_x;
	preferences->control_to_gamepad_button_mapping[_button_switch_weapon] = _gamepad_analog_button_y;
	preferences->control_to_gamepad_button_mapping[_button_melee_attack] = _gamepad_analog_button_b;
	preferences->control_to_gamepad_button_mapping[_button_flashlight] = _gamepad_analog_button_white;
	preferences->control_to_gamepad_button_mapping[_button_throw_grenade] = _gamepad_analog_button_left_trigger;
	preferences->control_to_gamepad_button_mapping[_button_fire] = _gamepad_analog_button_right_trigger;
	preferences->control_to_gamepad_button_mapping[_button_start] = _gamepad_binary_button_start;
	preferences->control_to_gamepad_button_mapping[_button_back] = _gamepad_binary_button_back;
	preferences->control_to_gamepad_button_mapping[_button_crouch] = _gamepad_binary_button_left_thumb;
	preferences->control_to_gamepad_button_mapping[_button_scope_zoom] = _gamepad_binary_button_right_thumb;
	preferences->joystick_controls = _joystick_preset_standard;
	preferences->invert_look = FALSE;
	preferences->invert_aircraft_control = FALSE;
}
