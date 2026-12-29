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

enum
{
	MAXIMUM_NUMBER_OF_INPUT_DEVICES = MAXIMUM_NUMBER_OF_LOCAL_PLAYERS,
	INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS = 1000,
	DEVICE_INSERTION_FLAGS = 0xfff000
};

/* ---------- types */

struct input_abstraction_globals
{
	struct gamepad_input_preferences player_controller_settings[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	struct game_input_state input_state[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	boolean controller_available[MAXIMUM_NUMBER_OF_LOCAL_PLAYERS];
	boolean initialized;
};

/* ---------- prototypes */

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

	input_abstraction_globals.initialized = TRUE;
}

void input_abstraction_dispose(void)
{
	csmemset(&input_abstraction_globals, 0, sizeof(input_abstraction_globals));
}

void input_abstraction_update(void)
{
	long local_player_index;

	for (local_player_index = 0; local_player_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; local_player_index++)
	{
		struct gamepad_state const *gamepad = input_get_gamepad_state((short)local_player_index);

		if (gamepad)
		{
			static real const one_over_short_max = 1.0f / SHORT_MAX;
			struct game_input_state *input = &input_abstraction_globals.input_state[local_player_index];
			struct gamepad_input_preferences *preferences = &input_abstraction_globals.player_controller_settings[local_player_index];
			long button_index;

			for (button_index = 0; button_index < NUMBER_OF_CONTROL_BUTTONS; button_index++)
			{
				input->button_frames[button_index] = gamepad->button_frames[preferences->control_to_gamepad_button_mapping[button_index]];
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
				input->forward_movement = gamepad->sticks[_gamepad_stick_left].y * one_over_short_max;
			}

			if (preferences->joystick_controls != _joystick_preset_standard)
			{
				input->strafe = -gamepad->sticks[_gamepad_stick_right].x;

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
					input->yaw = -gamepad->sticks[_gamepad_stick_left].x * one_over_short_max;
				}
			}
			else
			{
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
					input->strafe = -gamepad->sticks[_gamepad_stick_left].x * one_over_short_max;
				}

				input->yaw = -gamepad->sticks[_gamepad_stick_right].x * one_over_short_max;
			}

			input->pitch = (preferences->invert_look ? -1 : 1) * gamepad->sticks[_gamepad_stick_right].y * one_over_short_max;

			input_abstraction_globals.controller_available[local_player_index] = TRUE;
		}
		else if (input_abstraction_globals.controller_available[local_player_index])
		{
			boolean pause_game_time;
			short error_index;

			if (!global_network_game_client_get())
			{
				pause_game_time = TRUE;
				error_index = _error_controller_unplugged_start_to_continue;
			}
			else
			{
				pause_game_time = FALSE;
				error_index = _error_controller_unplugged;
			}

			if (main_menu_is_active() || local_player_exists(local_player_index))
			{
				if (virtual_keyboard_active())
				{
					virtual_keyboard_close();
				}

				display_error(error_index, (short)local_player_index, TRUE, pause_game_time);
			}

			input_abstraction_globals.controller_available[local_player_index] = FALSE;
		}
	}
}

void input_abstraction_get_local_player_preferences(short local_player_index, struct gamepad_input_preferences *preferences)
{
	match_assert(THIS_FILE, 166, (local_player_index>=0) && (local_player_index<MAXIMUM_GAMEPADS));
	match_assert(THIS_FILE, 167, preferences);

	csmemcpy(preferences, &input_abstraction_globals.player_controller_settings[local_player_index], sizeof(struct gamepad_input_preferences));
}

void input_abstraction_update_local_player_preferences(short local_player_index, struct gamepad_input_preferences const *preferences)
{
	match_assert(THIS_FILE, 178, (local_player_index>=0) && (local_player_index<MAXIMUM_GAMEPADS));
	match_assert(THIS_FILE, 179, preferences);
	match_vassert(THIS_FILE, 182,
		preferences->control_to_gamepad_button_mapping[_button_start] == _gamepad_binary_button_start &&
		preferences->control_to_gamepad_button_mapping[_button_back] == _gamepad_binary_button_back,
		"invalid controller preferences; can't remap start & back buttons");

	csmemcpy(&input_abstraction_globals.player_controller_settings[local_player_index], preferences, sizeof(struct gamepad_input_preferences));
}

struct game_input_state const *input_abstraction_get_input_state(short local_player_index)
{
	match_assert(THIS_FILE, 192, (local_player_index>=0) && (local_player_index<MAXIMUM_GAMEPADS));

	return &input_abstraction_globals.input_state[local_player_index];
}

void input_abstraction_update_device_changes(unsigned long device_change_flags)
{
	static unsigned long time_of_first_device_insertion = 0;

	if (input_abstraction_globals.initialized)
	{
		if (device_change_flags &&
			time_of_first_device_insertion &&
			system_milliseconds() - time_of_first_device_insertion >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS)
		{
			bink_playback_stop();
		}

		if ((device_change_flags & DEVICE_INSERTION_FLAGS) && !time_of_first_device_insertion)
		{
			time_of_first_device_insertion = system_milliseconds();
		}
	}
}

/* ---------- private code */

static void input_abstraction_initialize_player_controller_settings_to_default(struct gamepad_input_preferences *preferences)
{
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
}
