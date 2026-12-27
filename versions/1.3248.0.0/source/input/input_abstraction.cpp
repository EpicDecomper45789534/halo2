#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/cseries_windows.h"
#include "game/players.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "main/debug_keys.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "saved_games/player_profile.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "toolbox/file_parser.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\input_abstraction.cpp"

#define DEGREES_TO_RADIANS(degrees) ((degrees) * (_pi / 180.0f))

enum
{
	INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS = 2000,
	INPUT_INITIAL_ELAPSED_MSEC = 16,
	INPUT_MAXIMUM_ELAPSED_MSEC = 500,
	MAXIMUM_CONTROL_FILE_FIELD_LENGTH = 128,
	NUMBER_OF_KEY_CODES = 293,
	NUMBER_OF_LOCALIZED_KEY_LOCATIONS = 16,
	NUMBER_OF_SAVED_BUTTONS_PER_CONTROL = 5,
	NUMBER_OF_MOUSE_ACCELERATION_STEPS = 7,
	MAXIMUM_MOUSE_COUNTS = 10000,

	/* those of XINPUT */
	LEFT_THUMB_DEAD_ZONE = 7849,
	RIGHT_THUMB_DEAD_ZONE = 8689
};

/* what follows the buttons of the mouse in the control file */
enum
{
	_mouse_delta_x_left = NUMBER_OF_MOUSE_BUTTONS,
	_mouse_delta_x_right,
	_mouse_delta_y_up,
	_mouse_delta_y_down,
	_mouse_delta_w_forward,
	_mouse_delta_w_back
};

/* what follows the buttons of the gamepad in the control file */
enum
{
	_gamepad_left_stick_up = NUMBER_OF_GAMEPAD_BUTTONS,
	_gamepad_left_stick_down,
	_gamepad_left_stick_left,
	_gamepad_left_stick_right,
	_gamepad_right_stick_up,
	_gamepad_right_stick_down,
	_gamepad_right_stick_left,
	_gamepad_right_stick_right
};

/* the names are guesses after what they do */
enum
{
	_keyboard_preset_standard = 0,
	_keyboard_preset_alternate,
	_keyboard_preset_left_handed,
	_keyboard_preset_left_handed_alternate,
	k_keyboard_preset_custom
};

static real const k_mouse_yaw_rate_reduction = 30.0f;
static real const k_mouse_pitch_rate_reduction = 15.0f;
static real const k_default_mouse_acceleration = 0.7f;

#define MOUSE_ACCELERATION_PERIOD_MSEC 16.0f

/* the keys of the defaults that lie elsewhere on other keyboards; the tools only have those of the English one. The name is ours */
#define LOCALIZED_KEY(key) get_localized_key(language, (key))

/* ---------- types */

struct s_control_state
{
	real value;
	byte frames;
	word msec;
};

struct s_mouse_acceleration_step
{
	long counts;
	long unaccelerated_counts;
	real scale;
	real speed_factor;
};

struct s_input_strings
{
	char const **strings;
	long count;
};

struct _input_abstraction_globals
{
	gamepad_input_preferences player_controller_settings[k_number_of_controllers];
	s_control_state control_states[NUMBER_OF_EXTENDED_CONTROL_BUTTONS];
	game_input_state input_state[k_number_of_controllers];
	unsigned long device_enumeration_startup_timer;
	bool controller_available[k_number_of_controllers];
	bool initialized;
};

/* ---------- prototypes */

long unit_index_from_controller_index(e_controller_index controller_index);
long stick_from_gamepad_button(long button);
long get_localized_key(long language, long key_code);
bool controller_currently_used_to_pilot_aircraft(e_controller_index controller_index);

/* ---------- globals */

static char const *control_names[NUMBER_OF_EXTENDED_CONTROL_BUTTONS] =
{
	"jump",
	"trick",
	"brake",
	"switch_grenade",
	"switch_weapon",
	"melee_attack",
	"flashlight",
	"throw_grenade",
	"speed_boost",
	"e_brake",
	"fire",
	"start",
	"back",
	"crouch",
	"scope_zoom",
	"scope_zoom_in",
	"scope_zoom_out",
	"lean_left",
	"lean_right",
	"accept",
	"cancel",
	"banshee_bomb",
	"dual_wield_primary_fire",
	"dual_wield_secondary_fire",
	"vehicle_primary_fire",
	"vehicle_secondary_fire",
	"text_chat_toggle",
	"text_chat_team",
	"ui_scroll_up",
	"ui_scroll_down",
	"button team voice",
	"flip_vehicle",
	"touch_device",
	"enter_vehicle",
	"board_vehicle",
	"evict_from_vehicle",
	"trade_weapon",
	"pick_up_primary_weapon",
	"pick_up_primary_multiplayer_weapon",
	"pick_up_secondary_weapon",
	"pick_up_secondary_multiplayer_weapon",
	"put_away_secondary_weapon",
	"put_away_or_drop_secondary_weapon",
	"reload",
	"exit_vehicle",
	"move_forward",
	"move_backward",
	"strafe_left",
	"strafe_right",
	"mouse_yaw_left",
	"mouse_yaw_right",
	"mouse_pitch_forward",
	"mouse_pitch_backward",
	"gamepad_yaw_left",
	"gamepad_yaw_right",
	"gamepad_pitch_forward",
	"gamepad_pitch_backward"
};

static real last_mouse_acceleration = 1.0f;

/* the steps as they are and with the acceleration of the player: one array, the code reaches both from one pointer */
static s_mouse_acceleration_step mouse_acceleration_steps[2][NUMBER_OF_MOUSE_ACCELERATION_STEPS] =
{
	{
		{ 0, 0, 0.00075f, 0.4f },
		{ 2, 16, 0.001f, 0.4f },
		{ 8, 32, 0.001125f, 0.5f },
		{ 16, 64, 0.001125f, 0.6f },
		{ 32, 96, 0.00125f, 0.8f },
		{ 64, 128, 0.0015f, 1.0f },
		{ 10000, 10000, 0.0015f, 1.0f }
	},
	{
		{ 0, 0, 0.00075f, 0.4f },
		{ 2, 16, 0.001f, 0.4f },
		{ 8, 32, 0.001125f, 0.5f },
		{ 16, 64, 0.001125f, 0.6f },
		{ 32, 96, 0.00125f, 0.8f },
		{ 64, 128, 0.0015f, 1.0f },
		{ 10000, 10000, 0.0015f, 1.0f }
	}
};

static real mouse_speed = 1.0f;
static bool g_mouse_acceleration_enabled = true;

char const *mouse_input_strings[] =
{
	"mouse_button_left",
	"mouse_button_middle",
	"mouse_button_right",
	"mouse_button_4",
	"mouse_button_5",
	"mouse_button_6",
	"mouse_button_7",
	"mouse_button_8",
	"mouse_delta_x_left",
	"mouse_delta_x_right",
	"mouse_delta_y_up",
	"mouse_delta_y_down",
	"mouse_delta_w_forward",
	"mouse_delta_w_back"
};

static char const *gamepad_input_strings[] =
{
	"gamepad_analog_button_left_trigger",
	"gamepad_analog_button_right_trigger",
	"gamepad_binary_button_dpad_up",
	"gamepad_binary_button_dpad_down",
	"gamepad_binary_button_dpad_left",
	"gamepad_binary_button_dpad_right",
	"gamepad_binary_button_start",
	"gamepad_binary_button_back",
	"gamepad_binary_button_left_thumb",
	"gamepad_binary_button_right_thumb",
	"gamepad_binary_button_left_shoulder",
	"gamepad_binary_button_right_shoulder",
	"gamepad_binary_button_a",
	"gamepad_binary_button_b",
	"gamepad_binary_button_x",
	"gamepad_binary_button_y",
	"gamepad_analog_left_stick_up",
	"gamepad_analog_left_stick_down",
	"gamepad_analog_left_stick_left",
	"gamepad_analog_left_stick_right",
	"gamepad_analog_right_stick_up",
	"gamepad_analog_right_stick_down",
	"gamepad_analog_right_stick_left",
	"gamepad_analog_right_stick_right"
};

_input_abstraction_globals input_abstraction_globals;

/* ---------- public code */

void input_abstraction_reset_controller_detection_timer(void)
{
	input_abstraction_globals.device_enumeration_startup_timer = system_milliseconds();
}

long input_abstraction_get_primary_fire_button(long unit_index)
{
	if (unit_index != NONE && unit_is_in_vehicle(unit_index))
	{
		return _button_vehicle_primary_fire;
	}
	else if (unit_index != NONE && unit_is_dual_wielding(unit_index))
	{
		return _button_dual_wield_primary_fire;
	}
	else
	{
		return _button_fire;
	}
}

long input_abstraction_get_secondary_fire_button(long unit_index)
{
	if (unit_index != NONE && unit_is_in_vehicle(unit_index))
	{
		return _button_vehicle_secondary_fire;
	}
	else
	{
		return _button_dual_wield_secondary_fire;
	}
}

/* the faster the mouse moves, the more a count is worth */

long unit_index_from_controller_index(e_controller_index controller_index)
{
	long player_index = player_index_from_controller_index(controller_index);

	return player_index == NONE ? NONE : (DATUM_GET(player_data, player_index, player_datum))->unit_index;
}

long stick_from_gamepad_button(long button)
{
	if (button >= _gamepad_left_stick_up && button <= _gamepad_left_stick_right)
	{
		return _gamepad_stick_left;
	}
	else if (button >= _gamepad_right_stick_up && button <= _gamepad_right_stick_right)
	{
		return _gamepad_stick_right;
	}
	else
	{
		return NONE;
	}
}

/* an original bug: the strings of the gamepad stand where those of the keyboard should, and the gamepad has none */

long input_abstraction_get_localized_key(long key_code)
{
	e_language language = get_current_language();

	if (language == _language_french)
	{
		if (key_code == _key_c_cedilla)
		{
			return _key_9;
		}

		if (key_code == _key_caret)
		{
			return _key_right_bracket;
		}

		if (key_code == _key_semicolon)
		{
			return _key_period;
		}
	}

	if (language == _language_japanese && key_code == _key_semicolon)
	{
		return _key_plus;
	}

	if (language == _language_italian && key_code == _key_u_grave)
	{
		return _key_forwardslash;
	}

	return key_code;
}

bool control_is_text_chat(long game_control)
{
	bool result = false;

	result |= game_control == _button_text_chat_toggle;
	result |= game_control == _button_text_chat_team;

	return result;
}

bool control_is_reserved_for_interface(long game_control)
{
	bool result = false;

	result |= game_control == _button_ui_scroll_up;
	result |= game_control == _button_ui_scroll_down;
	result |= game_control == _button_accept;
	result |= game_control == _button_cancel;
	result |= game_control == _button_start;
	result |= game_control == _button_back;

	return result;
}

/* the key that lies on the keyboard of a language where the given one lies on the English keyboard */

void input_abstraction_update_device_changes(unsigned long device_change_flags)
{
	static unsigned long time_of_first_device_insertion = 0;

	if (input_abstraction_globals.initialized)
	{
		if (device_change_flags &&
			(system_milliseconds() - input_abstraction_globals.device_enumeration_startup_timer >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS ||
			(time_of_first_device_insertion && system_milliseconds() - time_of_first_device_insertion >= INPUT_DEVICE_ENUMERATION_TIME_MILLISECONDS)))
		{
			bink_playback_stop_due_to_input_device_change();
		}

		if (device_change_flags & DEVICES_REMOVED)
		{
			/* nothing happens when a device is removed */
		}

		if ((device_change_flags & DEVICES_INSERTED) && !time_of_first_device_insertion)
		{
			time_of_first_device_insertion = system_milliseconds();
		}
	}
}

/* ---------- private code */

bool controller_currently_used_to_pilot_aircraft(e_controller_index controller_index)
{
	long controlled_unit_index = unit_index_from_controller_index(controller_index);
	bool result = false;

	if (controlled_unit_index != NONE)
	{
		unit_datum const *unit = (unit_datum const *)object_get_and_verify_type(controlled_unit_index, _object_mask_unit);

		if (unit->object.parent_object_index != NONE && unit->unit.parent_seat_index != NONE)
		{
			unit_datum const *parent = (unit_datum const *)object_get_and_verify_type(unit->object.parent_object_index, _object_mask_vehicle);
			struct vehicle_definition *vehicle_definition = (struct vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, parent->definition_index);

			match_assert(THIS_FILE, 2848, vehicle_definition);

			if (vehicle_definition->vehicle.type == _vehicle_type_human_plane || vehicle_definition->vehicle.type == _vehicle_type_alien_fighter)
			{
				unit_seat const *seat = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2239, vehicle_definition)->unit.seats, unit->unit.parent_seat_index, unit_seat);

				if (seat->flags.test(_unit_seat_driver_bit))
				{
					result = true;
				}
			}
		}
	}

	return result;
}
