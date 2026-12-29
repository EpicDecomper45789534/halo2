/*
INPUT_XBOX.C
*/

/* ---------- headers */

#include <stdio.h>
#include <xtl.h>
#define DEBUG_KEYBOARD
#include <xkbd.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "game/game_time.h"
#include "input/HaloAutoTest.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/player_ui.h"
#include "main/console.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\input\\input_xbox.c"

enum
{
	NUMBER_OF_VIRTUAL_CODES = 256,
	NUMBER_OF_ASCII_CODES = 128,
	MAXIMUM_BUFFERED_KEYSTROKES = 64,
	KEY_REPEAT_DELAY = 500,
	KEY_REPEAT_INTERVAL = 100,
	GAMEPAD_STICK_DEAD_ZONE = 9000,
	ANALOG_BUTTON_DOWN = 64,
	ANALOG_BUTTON_UP = 32,
	INPUT_THREAD_STACK_SIZE = 0x4000
};

/* ---------- types */

struct rumble_state
{
	word left_speed;
	word right_speed;
};

struct input_globals
{
	boolean suppressed;
	boolean rumble_thread_resumed;
	HANDLE gamepad_handles[MAXIMUM_GAMEPADS];
	struct gamepad_state gamepad_states[MAXIMUM_GAMEPADS];
	struct gamepad_state suppressed_gamepad_state;
	struct rumble_state rumble_states[MAXIMUM_GAMEPADS];
	HANDLE rumble_thread;
	HANDLE rumble_event;
	boolean rumble_toggle;
#ifdef DEBUG
	boolean frame_in_progress;
#endif
#ifdef DEBUG
	long unknown_F8;
#endif
	HANDLE keyboard_handle;
	byte key_ticks[NUMBER_OF_KEYS];
	boolean key_latches[NUMBER_OF_KEYS];
	short buffered_key_read_index;
	short buffered_key_write_index;
	struct key_stroke buffered_keys[MAXIMUM_BUFFERED_KEYSTROKES];
};

/* ---------- prototypes */

static void update_threshold(byte *threshold, boolean down, byte current_value);
static void acquire_input_mutex(void);
static void release_input_mutex(void);
static void input_update_gamepads(void);
static void input_update_gamepads_rumble(void);
static void input_update_keyboard(void);
static DWORD WINAPI input_update_thread_proc(void);

/* ---------- globals */

static byte const analog_button_table[NUMBER_OF_GAMEPAD_ANALOG_BUTTONS] =
{
	XINPUT_GAMEPAD_A,
	XINPUT_GAMEPAD_B,
	XINPUT_GAMEPAD_X,
	XINPUT_GAMEPAD_Y,
	XINPUT_GAMEPAD_BLACK,
	XINPUT_GAMEPAD_WHITE,
	XINPUT_GAMEPAD_LEFT_TRIGGER,
	XINPUT_GAMEPAD_RIGHT_TRIGGER
};

static byte const binary_button_table[NUMBER_OF_GAMEPAD_BUTTONS - FIRST_GAMEPAD_BINARY_BUTTON] =
{
	XINPUT_GAMEPAD_DPAD_UP,
	XINPUT_GAMEPAD_DPAD_DOWN,
	XINPUT_GAMEPAD_DPAD_LEFT,
	XINPUT_GAMEPAD_DPAD_RIGHT,
	XINPUT_GAMEPAD_START,
	XINPUT_GAMEPAD_BACK,
	XINPUT_GAMEPAD_LEFT_THUMB,
	XINPUT_GAMEPAD_RIGHT_THUMB
};

static short const virtual_to_key_table[NUMBER_OF_VIRTUAL_CODES] =
{
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_backspace,
	_key_tab,
	NONE,
	NONE,
	NONE,
	_key_return,
	NONE,
	NONE,
	_key_shift,
	_key_control,
	_key_left_alt,
	_key_pause,
	_key_caps_lock,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_escape,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_space,
	_key_page_up,
	_key_page_down,
	_key_end,
	_key_home,
	_key_left_arrow,
	_key_up_arrow,
	_key_right_arrow,
	_key_down_arrow,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_insert,
	_key_delete,
	NONE,
	_key_0,
	_key_1,
	_key_2,
	_key_3,
	_key_4,
	_key_5,
	_key_6,
	_key_7,
	_key_8,
	_key_9,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_a,
	_key_b,
	_key_c,
	_key_d,
	_key_e,
	_key_f,
	_key_g,
	_key_h,
	_key_i,
	_key_j,
	_key_k,
	_key_l,
	_key_m,
	_key_n,
	_key_o,
	_key_p,
	_key_q,
	_key_r,
	_key_s,
	_key_t,
	_key_u,
	_key_v,
	_key_w,
	_key_x,
	_key_y,
	_key_z,
	_key_left_windows,
	_key_right_windows,
	_key_menu,
	NONE,
	NONE,
	_keypad_0,
	_keypad_1,
	_keypad_2,
	_keypad_3,
	_keypad_4,
	_keypad_5,
	_keypad_6,
	_keypad_7,
	_keypad_8,
	_keypad_9,
	_keypad_multiply,
	_keypad_add,
	NONE,
	_keypad_subtract,
	_keypad_decimal,
	_keypad_divide,
	_key_f1,
	_key_f2,
	_key_f3,
	_key_f4,
	_key_f5,
	_key_f6,
	_key_f7,
	_key_f8,
	_key_f9,
	_key_f10,
	_key_f11,
	_key_f12,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_keypad_num_lock,
	_key_scroll_lock,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_semicolon,
	_key_equal,
	_key_comma,
	_key_dash,
	_key_period,
	_key_forwardslash,
	_key_backquote,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_left_bracket,
	_key_backslash,
	_key_right_bracket,
	_key_apostrophe,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE
};

static short const ascii_to_key_table[NUMBER_OF_ASCII_CODES] =
{
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	_key_space,
	_key_1,
	_key_apostrophe,
	_key_3,
	_key_4,
	_key_5,
	_key_7,
	_key_apostrophe,
	_key_9,
	_key_0,
	_key_8,
	_key_equal,
	_key_comma,
	_key_dash,
	_key_period,
	_key_forwardslash,
	_key_0,
	_key_1,
	_key_2,
	_key_3,
	_key_4,
	_key_5,
	_key_6,
	_key_7,
	_key_8,
	_key_9,
	_key_semicolon,
	_key_semicolon,
	_key_comma,
	_key_equal,
	_key_period,
	_key_forwardslash,
	_key_2,
	_key_a,
	_key_b,
	_key_c,
	_key_d,
	_key_e,
	_key_f,
	_key_g,
	_key_h,
	_key_i,
	_key_j,
	_key_k,
	_key_l,
	_key_m,
	_key_n,
	_key_o,
	_key_p,
	_key_q,
	_key_r,
	_key_s,
	_key_t,
	_key_u,
	_key_v,
	_key_w,
	_key_x,
	_key_y,
	_key_z,
	_key_left_bracket,
	_key_backslash,
	_key_right_bracket,
	_key_6,
	_key_dash,
	_key_backquote,
	_key_a,
	_key_b,
	_key_c,
	_key_d,
	_key_e,
	_key_f,
	_key_g,
	_key_h,
	_key_i,
	_key_j,
	_key_k,
	_key_l,
	_key_m,
	_key_n,
	_key_o,
	_key_p,
	_key_q,
	_key_r,
	_key_s,
	_key_t,
	_key_u,
	_key_v,
	_key_w,
	_key_x,
	_key_y,
	_key_z,
	_key_left_bracket,
	_key_backslash,
	_key_right_bracket,
	_key_backquote,
	_key_delete
};

static XINPUT_FEEDBACK feedback_states[MAXIMUM_GAMEPADS];
#ifdef DEBUG
static point2d raw_sticks[MAXIMUM_GAMEPADS][NUMBER_OF_GAMEPAD_STICKS];
#endif
static struct input_globals input_globals;

/* ---------- public code */

__inline short fix_dead_zone(short value, short dead_zone)
{
	if (value > dead_zone)
	{
		return (value - dead_zone) * SHORT_MAX / (SHORT_MAX - dead_zone);
	}

	if (value < -dead_zone)
	{
		return (value + dead_zone) * SHORT_MIN / (SHORT_MIN + dead_zone);
	}

	return 0;
}

__inline void update_ticks(byte *ticks, boolean down)
{
	*ticks = down ? MIN(*ticks + 1, UNSIGNED_CHAR_MAX) : 0;
}

static void update_threshold(byte *threshold, boolean down, byte current_value)
{
	if (down)
	{
		byte new_threshold = current_value < ANALOG_BUTTON_UP ? 0 : current_value - ANALOG_BUTTON_UP;

		if (new_threshold > *threshold)
		{
			*threshold = new_threshold;
		}
	}
	else
	{
		byte new_threshold = current_value > UNSIGNED_CHAR_MAX - ANALOG_BUTTON_DOWN ? UNSIGNED_CHAR_MAX : current_value + ANALOG_BUTTON_DOWN;

		if (new_threshold < *threshold)
		{
			*threshold = new_threshold;
		}
	}
}

void input_dispose(void)
{
	short gamepad_index;

	HATCleanup();

	if (input_globals.keyboard_handle)
	{
		XInputClose(input_globals.keyboard_handle);
		input_globals.keyboard_handle = NULL;
	}

	for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
	{
		if (input_globals.gamepad_handles[gamepad_index])
		{
			XInputClose(input_globals.gamepad_handles[gamepad_index]);
			input_globals.gamepad_handles[gamepad_index] = NULL;
		}
	}
}

void input_activate(void)
{
}

void input_deactivate(void)
{
}

void input_flush(void)
{
	csmemset(input_globals.gamepad_states, 0, sizeof(input_globals.gamepad_states));
	csmemset(input_globals.key_ticks, 0, sizeof(input_globals.key_ticks));
	csmemset(input_globals.key_latches, 0, sizeof(input_globals.key_latches));
	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;
	csmemset(input_globals.buffered_keys, 0, sizeof(input_globals.buffered_keys));
}

byte input_key_is_down(short key_code)
{
	byte down = 0;

	if (!input_globals.suppressed)
	{
		switch (key_code)
		{
		case _key_shift:
			down = MAX(input_globals.key_ticks[_key_left_shift], input_globals.key_ticks[_key_right_shift]);
			break;
		case _key_control:
			down = MAX(input_globals.key_ticks[_key_left_control], input_globals.key_ticks[_key_right_control]);
			break;
		case _key_windows:
			down = MAX(input_globals.key_ticks[_key_left_windows], input_globals.key_ticks[_key_right_windows]);
			break;
		case _key_alt:
			down = MAX(input_globals.key_ticks[_key_left_alt], input_globals.key_ticks[_key_right_alt]);
			break;
		default:
			match_assert(THIS_FILE, 296, key_code>=0 && key_code<NUMBER_OF_KEYS);
			down = input_globals.key_ticks[key_code];
			break;
		}
	}

	return down;
}

boolean input_get_key(struct key_stroke *key)
{
	boolean success = FALSE;

	if (input_globals.buffered_key_read_index < input_globals.buffered_key_write_index)
	{
		match_assert(THIS_FILE, 316, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);

		*key = input_globals.buffered_keys[input_globals.buffered_key_read_index];
		input_globals.buffered_key_read_index++;
		success = TRUE;
	}

	return success;
}

struct mouse_state const *input_get_mouse_state(void)
{
	return NULL;
}

void input_suppress(void)
{
	input_globals.suppressed = TRUE;
}

byte input_mouse_button_is_down(short button_index)
{
	return 0;
}

boolean input_has_gamepad(short gamepad_index)
{
	match_assert(THIS_FILE, 351, gamepad_index>=0 && gamepad_index<MAXIMUM_GAMEPADS);

	return input_globals.gamepad_handles[gamepad_index] != NULL;
}

struct gamepad_state const *input_get_gamepad_state(short gamepad_index)
{
	struct gamepad_state const *gamepad = NULL;

	match_assert(THIS_FILE, 361, gamepad_index>=0 && gamepad_index<MAXIMUM_GAMEPADS);

	if (input_globals.gamepad_handles[gamepad_index])
	{
		if (input_globals.suppressed)
		{
			gamepad = &input_globals.suppressed_gamepad_state;
		}
		else
		{
			gamepad = &input_globals.gamepad_states[gamepad_index];
		}
	}

	return gamepad;
}

void input_set_gamepad_rumbler_state(short gamepad_index, word left_speed, word right_speed)
{
	match_assert(THIS_FILE, 390, gamepad_index>=0 && gamepad_index<MAXIMUM_GAMEPADS);

	if (!player_ui_rumble_disabled(gamepad_index))
	{
		input_globals.rumble_states[gamepad_index].left_speed = left_speed;
		input_globals.rumble_states[gamepad_index].right_speed = right_speed;
	}
}

void input_vertical_blank_interrupt(void)
{
	if (input_globals.rumble_toggle)
	{
		SetEvent(input_globals.rumble_event);
	}

	input_globals.rumble_toggle = !input_globals.rumble_toggle;
}

/* ---------- private code */

static void acquire_input_mutex(void)
{
}

static void release_input_mutex(void)
{
}

static void input_update_gamepads(void)
{
	unsigned long device_change_flags = 0;
	DWORD connected_mus, disconnected_mus;
	short gamepad_index;

	acquire_input_mutex();

	{
		DWORD connected_gamepads, disconnected_gamepads;

	if (XGetDeviceChanges(XDEVICE_TYPE_GAMEPAD, &connected_gamepads, &disconnected_gamepads))
	{
		for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
		{
			if (disconnected_gamepads & FLAG(gamepad_index))
			{
				match_assert(THIS_FILE, 505, input_globals.gamepad_handles[gamepad_index]);
				XInputClose(input_globals.gamepad_handles[gamepad_index]);
				input_globals.gamepad_handles[gamepad_index] = NULL;
			}

			if (connected_gamepads & FLAG(gamepad_index))
			{
				match_assert(THIS_FILE, 512, input_globals.gamepad_handles[gamepad_index]==NULL);
				input_globals.gamepad_handles[gamepad_index] = XInputOpen(XDEVICE_TYPE_GAMEPAD, gamepad_index, XDEVICE_NO_SLOT, NULL);

				if (!input_globals.gamepad_handles[gamepad_index])
				{
					error(_error_silent, "XInputOpen (gamepad) failed (#%d) during input_update()", GetLastError());
				}
			}
		}

		if (disconnected_gamepads & XDEVICE_PORT0_MASK)
		{
			device_change_flags |= FLAG(0);
		}

		if (disconnected_gamepads & XDEVICE_PORT1_MASK)
		{
			device_change_flags |= FLAG(1);
		}

		if (disconnected_gamepads & XDEVICE_PORT2_MASK)
		{
			device_change_flags |= FLAG(2);
		}

		if (disconnected_gamepads & XDEVICE_PORT3_MASK)
		{
			device_change_flags |= FLAG(3);
		}

		if (connected_gamepads & XDEVICE_PORT0_MASK)
		{
			device_change_flags |= FLAG(12);
		}

		if (connected_gamepads & XDEVICE_PORT1_MASK)
		{
			device_change_flags |= FLAG(13);
		}

		if (connected_gamepads & XDEVICE_PORT2_MASK)
		{
			device_change_flags |= FLAG(14);
		}

		if (connected_gamepads & XDEVICE_PORT3_MASK)
		{
			device_change_flags |= FLAG(15);
		}
	}

	}

	if (XGetDeviceChanges(XDEVICE_TYPE_MEMORY_UNIT, &connected_mus, &disconnected_mus))
	{
		if (disconnected_mus & XDEVICE_PORT0_TOP_MASK)
		{
			device_change_flags |= FLAG(4);
		}

		if (disconnected_mus & XDEVICE_PORT0_BOTTOM_MASK)
		{
			device_change_flags |= FLAG(5);
		}

		if (disconnected_mus & XDEVICE_PORT1_TOP_MASK)
		{
			device_change_flags |= FLAG(6);
		}

		if (disconnected_mus & XDEVICE_PORT1_BOTTOM_MASK)
		{
			device_change_flags |= FLAG(7);
		}

		if (disconnected_mus & XDEVICE_PORT2_TOP_MASK)
		{
			device_change_flags |= FLAG(8);
		}

		if (disconnected_mus & XDEVICE_PORT2_BOTTOM_MASK)
		{
			device_change_flags |= FLAG(9);
		}

		if (disconnected_mus & XDEVICE_PORT3_TOP_MASK)
		{
			device_change_flags |= FLAG(10);
		}

		if (disconnected_mus & XDEVICE_PORT3_BOTTOM_MASK)
		{
			device_change_flags |= FLAG(11);
		}

		if (connected_mus & XDEVICE_PORT0_TOP_MASK)
		{
			device_change_flags |= FLAG(16);
		}

		if (connected_mus & XDEVICE_PORT0_BOTTOM_MASK)
		{
			device_change_flags |= FLAG(17);
		}

		if (connected_mus & XDEVICE_PORT1_TOP_MASK)
		{
			device_change_flags |= FLAG(18);
		}

		if (connected_mus & XDEVICE_PORT1_BOTTOM_MASK)
		{
			device_change_flags |= FLAG(19);
		}

		if (connected_mus & XDEVICE_PORT2_TOP_MASK)
		{
			device_change_flags |= FLAG(20);
		}

		if (connected_mus & XDEVICE_PORT2_BOTTOM_MASK)
		{
			device_change_flags |= FLAG(21);
		}

		if (connected_mus & XDEVICE_PORT3_TOP_MASK)
		{
			device_change_flags |= FLAG(22);
		}

		if (connected_mus & XDEVICE_PORT3_BOTTOM_MASK)
		{
			device_change_flags |= FLAG(23);
		}
	}

	input_abstraction_update_device_changes(device_change_flags);

	for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
	{
		if (input_globals.gamepad_handles[gamepad_index])
		{
			XINPUT_STATE state;
			HRESULT result = XInputGetState(input_globals.gamepad_handles[gamepad_index], &state);

			if (SUCCEEDED(result))
			{
				struct gamepad_state *gamepad = &input_globals.gamepad_states[gamepad_index];
				short button_index;

				for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_ANALOG_BUTTONS; button_index++)
				{
					gamepad->analog_buttons[button_index] = state.Gamepad.bAnalogButtons[analog_button_table[button_index]];
					update_ticks(&gamepad->button_frames[button_index], gamepad->analog_buttons[button_index] > gamepad->analog_button_thresholds[button_index]);
					update_threshold(&gamepad->analog_button_thresholds[button_index], gamepad->button_frames[button_index] != 0, gamepad->analog_buttons[button_index]);
				}

				for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS - FIRST_GAMEPAD_BINARY_BUTTON; button_index++)
				{
					update_ticks(&gamepad->button_frames[FIRST_GAMEPAD_BINARY_BUTTON + button_index], (state.Gamepad.wButtons & binary_button_table[button_index]) != 0);
				}

#ifdef DEBUG
				raw_sticks[gamepad_index][_gamepad_stick_left].x = state.Gamepad.sThumbLX;
				raw_sticks[gamepad_index][_gamepad_stick_left].y = state.Gamepad.sThumbLY;
				raw_sticks[gamepad_index][_gamepad_stick_right].x = state.Gamepad.sThumbRX;
				raw_sticks[gamepad_index][_gamepad_stick_right].y = state.Gamepad.sThumbRY;
#endif
				gamepad->sticks[_gamepad_stick_left].x = fix_dead_zone(state.Gamepad.sThumbLX, GAMEPAD_STICK_DEAD_ZONE);
				gamepad->sticks[_gamepad_stick_left].y = fix_dead_zone(state.Gamepad.sThumbLY, GAMEPAD_STICK_DEAD_ZONE);
				gamepad->sticks[_gamepad_stick_right].x = fix_dead_zone(state.Gamepad.sThumbRX, GAMEPAD_STICK_DEAD_ZONE);
				gamepad->sticks[_gamepad_stick_right].y = fix_dead_zone(state.Gamepad.sThumbRY, GAMEPAD_STICK_DEAD_ZONE);
			}
			else
			{
				error(_error_silent, "XGetState (gamepad) failed (#%d) during input_update()", result);
			}
		}
	}

	release_input_mutex();
}

static void input_update_gamepads_rumble(void)
{
	boolean suppress_rumble = input_globals.suppressed || console_is_active() || game_time_get_paused() || !game_in_progress();
	short gamepad_index;

	for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
	{
		if (input_globals.gamepad_handles[gamepad_index])
		{
			DWORD status = feedback_states[gamepad_index].Header.dwStatus;

			if (status == ERROR_SUCCESS)
			{
				feedback_states[gamepad_index].Rumble.wLeftMotorSpeed = suppress_rumble ? 0 : input_globals.rumble_states[gamepad_index].left_speed;
				feedback_states[gamepad_index].Rumble.wRightMotorSpeed = suppress_rumble ? 0 : input_globals.rumble_states[gamepad_index].right_speed;
				XInputSetState(input_globals.gamepad_handles[gamepad_index], &feedback_states[gamepad_index]);
			}
			else if (status != ERROR_IO_PENDING)
			{
				feedback_states[gamepad_index].Header.dwStatus = ERROR_SUCCESS;
			}
		}
	}
}

static void input_update_keyboard(void)
{
	{
		DWORD connected_keyboard, disconnected_keyboard;

		if (XGetDeviceChanges(XDEVICE_TYPE_DEBUG_KEYBOARD, &connected_keyboard, &disconnected_keyboard))
		{
			short port;

			for (port = 0; port < LONG_BITS; port++)
			{
				if (disconnected_keyboard & FLAG(port))
				{
					match_assert(THIS_FILE, 703, input_globals.keyboard_handle);
					XInputClose(input_globals.keyboard_handle);
					input_globals.keyboard_handle = NULL;
				}

				if (connected_keyboard & FLAG(port))
				{
					match_assert(THIS_FILE, 710, input_globals.keyboard_handle==NULL);
					input_globals.keyboard_handle = XInputOpen(XDEVICE_TYPE_DEBUG_KEYBOARD, port, XDEVICE_NO_SLOT, NULL);

					if (!input_globals.keyboard_handle)
					{
						error(_error_silent, "XInputOpen (keyboard) failed (#%d) during input_update()", GetLastError());
					}
				}
			}
		}
	}

	{
		short key_index;

		for (key_index = 0; key_index < NUMBER_OF_KEYS; key_index++)
		{
			update_ticks(&input_globals.key_ticks[key_index], input_globals.key_latches[key_index]);
		}
	}

	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;

	{
		XINPUT_DEBUG_KEYSTROKE keystroke;

		while (XInputDebugGetKeystroke(&keystroke) == ERROR_SUCCESS)
		{
			struct key_stroke key;

			key.modifier_flags = 0;
			SET_FLAG(key.modifier_flags, _key_modifier_shift_bit, keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_SHIFT);
			SET_FLAG(key.modifier_flags, _key_modifier_control_bit, keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_CTRL);
			SET_FLAG(key.modifier_flags, _key_modifier_alt_bit, keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_ALT);

			match_assert(THIS_FILE, 751, keystroke.Ascii>=0 && keystroke.Ascii<NUMBER_OF_ASCII_CODES);
			key.ascii_code = ascii_to_key_table[keystroke.Ascii] != NONE ? keystroke.Ascii : NONE;

			match_assert(THIS_FILE, 754, keystroke.VirtualKey>=0 && keystroke.VirtualKey<NUMBER_OF_VIRTUAL_CODES);
			key.key_code = virtual_to_key_table[keystroke.VirtualKey];

			if (key.key_code != NONE)
			{
				match_assert(THIS_FILE, 760, key.key_code>=0 && key.key_code<NUMBER_OF_KEYS);

				if (keystroke.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_KEYUP)
				{
					input_globals.key_latches[key.key_code] = FALSE;

					if (input_globals.key_ticks[key.key_code] > 1)
					{
						input_globals.key_ticks[key.key_code] = 0;
					}
				}
				else
				{
					if (input_globals.buffered_key_write_index < MAXIMUM_BUFFERED_KEYSTROKES)
					{
						input_globals.buffered_keys[input_globals.buffered_key_write_index] = key;
						input_globals.buffered_key_write_index++;
					}

					input_globals.key_latches[key.key_code] = TRUE;

					if (!input_globals.key_ticks[key.key_code])
					{
						input_globals.key_ticks[key.key_code] = 1;
					}
				}
			}
		}
	}
}

void input_get_raw_data_string(char *buffer, short size)
{
#ifdef DEBUG
	match_assert(THIS_FILE, 789, buffer);
	match_assert(THIS_FILE, 790, size>0);

	if (buffer && size > 0)
	{
		short length = _snprintf(buffer, size, "|n|n|n|ngamepad|tleft stick|tright stick|t|n");
		short gamepad_index;

		for (gamepad_index = 0; gamepad_index < MAXIMUM_GAMEPADS; gamepad_index++)
		{
			if (input_globals.gamepad_handles[gamepad_index])
			{
				length += _snprintf(&buffer[length], size - length, "gamepad %d|t(%d, %d)|t(%d, %d)|n",
					gamepad_index,
					raw_sticks[gamepad_index][_gamepad_stick_left].x,
					raw_sticks[gamepad_index][_gamepad_stick_left].y,
					raw_sticks[gamepad_index][_gamepad_stick_right].x,
					raw_sticks[gamepad_index][_gamepad_stick_right].y);
			}
		}
	}
#else
	*buffer = 0;
#endif
}

void input_update(void)
{
	input_globals.suppressed = FALSE;

	if (!input_globals.rumble_thread_resumed)
	{
		ResumeThread(input_globals.rumble_thread);
		input_globals.rumble_thread_resumed = TRUE;
	}

	input_update_keyboard();
	HATRun(&input_globals.gamepad_states[0]);
	HATRun(&input_globals.gamepad_states[1]);
	HATRun(&input_globals.gamepad_states[2]);
	HATRun(&input_globals.gamepad_states[3]);
}

void input_frame_begin(void)
{
	input_update_gamepads();
#ifdef DEBUG
	input_globals.frame_in_progress = TRUE;
#endif
}

void input_frame_end(void)
{
#ifdef DEBUG
	input_globals.frame_in_progress = FALSE;
#endif
}

static DWORD WINAPI input_update_thread_proc(void)
{
	for (;;)
	{
		WaitForSingleObject(input_globals.rumble_event, INFINITE);
		input_update_gamepads_rumble();
	}
}

boolean input_initialize(void)
{
	XINPUT_DEBUG_KEYQUEUE_PARAMETERS keyboard_parameters;
	HRESULT result;
	XDEVICE_PREALLOC_TYPE device_types[] =
	{
		{ XDEVICE_TYPE_GAMEPAD, MAXIMUM_GAMEPADS },
		{ XDEVICE_TYPE_DEBUG_KEYBOARD, 1 },
		{ XDEVICE_TYPE_MEMORY_UNIT, 2 * MAXIMUM_GAMEPADS }
	};

	csmemset(&input_globals, 0, sizeof(input_globals));
	XInitDevices(NUMBEROF(device_types), device_types);

	input_globals.rumble_toggle = TRUE;
	input_globals.rumble_event = CreateEventA(NULL, FALSE, FALSE, NULL);
	input_globals.rumble_thread = CreateThread(NULL, INPUT_THREAD_STACK_SIZE, (LPTHREAD_START_ROUTINE)input_update_thread_proc, NULL, CREATE_SUSPENDED, NULL);
	SetThreadPriority(input_globals.rumble_thread, THREAD_PRIORITY_HIGHEST);
	input_globals.rumble_thread_resumed = TRUE;
#ifdef DEBUG
	input_globals.unknown_F8 = 0;
#endif

	keyboard_parameters.dwFlags = XINPUT_DEBUG_KEYQUEUE_FLAG_KEYDOWN | XINPUT_DEBUG_KEYQUEUE_FLAG_KEYREPEAT | XINPUT_DEBUG_KEYQUEUE_FLAG_KEYUP;
	keyboard_parameters.dwQueueSize = MAXIMUM_BUFFERED_KEYSTROKES;
	keyboard_parameters.dwRepeatDelay = KEY_REPEAT_DELAY;
	keyboard_parameters.dwRepeatInterval = KEY_REPEAT_INTERVAL;
	result = XInputDebugInitKeyboardQueue(&keyboard_parameters);
	if (FAILED(result))
	{
		error(_error_silent, "XInputDebugInitKeyboardQueue failed (#%d) during input_initialize()", result);
	}

	HATInit();
	input_update_gamepads();
	input_update();
	input_globals.rumble_thread_resumed = FALSE;

	return TRUE;
}
