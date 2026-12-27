#pragma once

#include "input/input_abstraction.h"

struct s_input_preset_options
{
	bool swap;
	byte mode;
};

bool input_abstraction_get_default_preferences(gamepad_input_preferences *preferences, short joystick_preset, byte button_preset, byte keyboard_preset, s_input_preset_options const *options, long controller_index, bool caller_handles_failures);
