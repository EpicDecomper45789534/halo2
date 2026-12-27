#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/user_interface_guide.h"
#include "input/input_xbox.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\input\\input_windows.cpp"

#include <stdlib.h>

#undef memset
extern "C" void *memset(void *, int, size_t);
#define csmemset memset
#include "input/input_dx9_mouse_cursor.h"
#undef csmemset

bool shell_has_external_host(void);

#define VK_MENU 0x12
#define VK_CONTROL 0x11
#define VK_LWIN 0x5B

extern "C" __declspec(dllimport) unsigned int MapVirtualKeyA(unsigned int, unsigned int);
extern "C" __declspec(dllimport) short VkKeyScanW(wchar_t);
bool user_interface_controller_get_rumble_enabled(e_controller_index controller_index);

enum
{
	NUMBER_OF_VIRTUAL_CODES = 256,
	NUMBER_OF_REMAPPED_KEYS = 30,
	MAXIMUM_BUFFERED_KEYSTROKES = 64
};

/* what a stick may be off its center without being in use, the values are those of XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE ... */
#define LEFT_STICK_DEAD_ZONE 7849
#define RIGHT_STICK_DEAD_ZONE 8689

/* ---------- types */

struct s_key_remap
{
	short key;
	wchar_t character;
	unsigned long virtual_code;
};

struct s_virtual_code
{
	short key;
	bool valid;
	string_id name;
	word character;
};

struct s_gamepad
{
	bool connected;
	bool just_connected;
	bool just_disconnected;
	gamepad_state state;
};

struct s_gamepad_rumbler
{
	word left_motor_speed;
	word right_motor_speed;
	real left_trigger;
	real right_trigger;
};

typedef struct _GUID GUID;
struct IDirectInput8;
struct IDirectInputDevice8;
struct s_input_globals
{
	bool initialized;
	bool active;
	bool suppressed;
	bool feedback_suppressed;
	unsigned long last_update_time;
	long elapsed_msec;
	byte key_frames[NUMBER_OF_KEYS];
	word key_msec[NUMBER_OF_KEYS];
	bool key_consumed[NUMBER_OF_KEYS];
	short buffered_key_read_index;
	short buffered_key_write_index;
	key_stroke buffered_keys[MAXIMUM_BUFFERED_KEYSTROKES];
	bool mouse_shared;
	long mouse_wheel_granularity;
	mouse_state mouse;
	mouse_state suppressed_mouse;
	bool cursor_locked;
	point2d cursor_position;
	s_gamepad gamepads[k_number_of_controllers];
	gamepad_state suppressed_gamepad_state;
	s_gamepad_rumbler rumblers[k_number_of_controllers];
	long current_device_index;
	bool enumerate_devices;
	IDirectInput8 *direct_input;
	IDirectInputDevice8 *mouse_device;
	long cursor_state;
	c_dx9_mouse_cursor *mouse_cursor;
};

static_assert(sizeof(s_gamepad) == 0x40);
static_assert(sizeof(s_input_globals) == 0x800);

extern s_input_globals input_globals;
extern long g_simulated_controller_index;
extern s_key_remap g_key_remap[NUMBER_OF_REMAPPED_KEYS];
extern s_virtual_code virtual_code_table[NUMBER_OF_VIRTUAL_CODES];

static long input_get_simulated_gamepad_index(void);
byte key_code_to_virtual_code(short key_code);

long input_get_elapsed_msec(void)
{
	return input_globals.elapsed_msec;
}

bool input_gamepad_is_connected(long gamepad_index)
{
	return input_globals.gamepads[gamepad_index].connected;
}

bool input_is_active(void)
{
	return input_globals.active;
}

void input_request_device_enumeration(void)
{
	if (input_globals.initialized)
	{
		input_globals.enumerate_devices = true;
	}
}

void input_flush(void)
{
	memset(input_globals.key_frames, 0, sizeof(input_globals.key_frames));
	memset(input_globals.key_msec, 0, sizeof(input_globals.key_msec));
	input_globals.buffered_key_read_index = 0;
	input_globals.buffered_key_write_index = 0;
	memset(input_globals.buffered_keys, 0, sizeof(input_globals.buffered_keys));
	memset(&input_globals.mouse, 0, sizeof(input_globals.mouse));
	memset(input_globals.gamepads, 0, sizeof(input_globals.gamepads));
}

void input_suppress(void)
{
	input_globals.suppressed = true;
}

void input_feedback_suppress(bool suppress)
{
}

byte input_key_frames_down(short key_code)
{
	byte down = 0;

	if (!input_globals.suppressed)
	{
		switch (key_code)
		{
		case _key_shift:
			down = MAX(input_globals.key_frames[_key_left_shift], input_globals.key_frames[_key_right_shift]);
			break;
		case _key_control:
			down = MAX(input_globals.key_frames[_key_left_control], input_globals.key_frames[_key_right_control]);
			break;
		case _key_windows:
			down = MAX(input_globals.key_frames[_key_left_windows], input_globals.key_frames[_key_right_windows]);
			break;
		case _key_alt:
			down = MAX(input_globals.key_frames[_key_left_alt], input_globals.key_frames[_key_right_alt]);
			break;
		default:
			key_code = key_code_to_virtual_code((short)key_code);

			if (key_code != 0xff)
			{
				down = input_globals.key_frames[key_code];
			}
			break;
		}
	}

	return down;
}

word input_key_msec_down(short key_code)
{
	word down = 0;

	if (!input_globals.suppressed)
	{
		switch (key_code)
		{
		case _key_shift:
			down = MAX(input_globals.key_msec[_key_left_shift], input_globals.key_msec[_key_right_shift]);
			break;
		case _key_control:
			down = MAX(input_globals.key_msec[_key_left_control], input_globals.key_msec[_key_right_control]);
			break;
		case _key_windows:
			down = MAX(input_globals.key_msec[_key_left_windows], input_globals.key_msec[_key_right_windows]);
			break;
		case _key_alt:
			down = MAX(input_globals.key_msec[_key_left_alt], input_globals.key_msec[_key_right_alt]);
			break;
		default:
			key_code = key_code_to_virtual_code((short)key_code);

			if (key_code != 0xff)
			{
				down = input_globals.key_msec[key_code];
			}
			break;
		}
	}

	return down;
}

bool input_peek_key(key_stroke *key)
{
	bool success = false;

	if (input_globals.buffered_key_read_index < input_globals.buffered_key_write_index)
	{
		match_assert(THIS_FILE, 1166, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);

		*key = input_globals.buffered_keys[input_globals.buffered_key_read_index];
		success = true;
	}

	return success;
}

bool input_get_key(key_stroke *key)
{
	bool success = input_peek_key(key);

	if (success)
	{
		match_assert(THIS_FILE, 1182, input_globals.buffered_key_read_index>=0 && input_globals.buffered_key_read_index<MAXIMUM_BUFFERED_KEYSTROKES);
		input_globals.buffered_key_read_index += 1;
	}

	return success;
}

mouse_state const *input_get_mouse_state(void)
{
	mouse_state const *mouse = NULL;

	if (input_globals.initialized)
	{
		if (input_globals.suppressed)
		{
			mouse = &input_globals.suppressed_mouse;
		}
		else
		{
			mouse = &input_globals.mouse;
		}
	}

	return mouse;
}

byte input_mouse_button_ticks_down(short button_index)
{
	byte down = 0;

	match_assert(THIS_FILE, 1229, button_index>=0 && button_index<NUMBER_OF_MOUSE_BUTTONS);

	if (input_globals.initialized && !input_globals.suppressed)
	{
		down = input_globals.mouse.button_frames[button_index];
	}

	return down;
}

word input_mouse_button_msec_down(short button_index)
{
	word down = 0;

	match_assert(THIS_FILE, 1245, button_index>=0 && button_index<NUMBER_OF_MOUSE_BUTTONS);

	if (input_globals.initialized && !input_globals.suppressed)
	{
		down = input_globals.mouse.button_msec[button_index];
	}

	return down;
}

bool input_has_gamepad(short gamepad_index, bool *emulated)
{
	bool has_gamepad;

	match_assert(THIS_FILE, 1260, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (emulated)
	{
		*emulated = false;
	}

	has_gamepad = input_globals.gamepads[gamepad_index].connected;

	if (!has_gamepad && gamepad_index == (short)input_get_simulated_gamepad_index())
	{
		if (emulated)
		{
			*emulated = true;
		}

		has_gamepad = true;
	}

	return has_gamepad;
}

gamepad_state const *input_get_gamepad_state(short gamepad_index)
{
	gamepad_state const *gamepad = NULL;

	match_assert(THIS_FILE, 1287, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (input_has_gamepad(gamepad_index, NULL))
	{
		if (input_globals.suppressed)
		{
			gamepad = &input_globals.suppressed_gamepad_state;
		}
		else
		{
			gamepad = &input_globals.gamepads[gamepad_index].state;
		}
	}

	return gamepad;
}

e_gamepad_type input_get_gamepad_type(short gamepad_index)
{
	return (e_gamepad_type)0;
}

bool input_gamepad_has_memory_unit(e_memory_unit memory_unit, char *drive_letter)
{
	match_assert(THIS_FILE, 1314, drive_letter!=NULL);

	*drive_letter = memory_unit == _memory_unit_hard_drive ? 'C' : '\0';

	return memory_unit == _memory_unit_hard_drive;
}

void input_clear_all_rumblers(void)
{
	for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_has_gamepad((short)gamepad_index, NULL))
		{
			input_set_gamepad_rumbler_state((short)gamepad_index, 0, 0, 0.0f, 0.0f);
		}
	}
}

/* the tools leave the speeds away */
void input_set_gamepad_rumbler_state(short gamepad_index, word left_speed, word right_speed, real left_trigger, real right_trigger)
{
	match_assert(THIS_FILE, 1337, gamepad_index>=0 && gamepad_index<k_number_of_controllers);

	if (user_interface_controller_get_rumble_enabled((e_controller_index)gamepad_index))
	{
		input_globals.rumblers[gamepad_index].left_motor_speed = left_speed;
		input_globals.rumblers[gamepad_index].right_motor_speed = right_speed;
		input_globals.rumblers[gamepad_index].left_trigger = left_trigger;
		input_globals.rumblers[gamepad_index].right_trigger = right_trigger;
	}
	else
	{
		input_globals.rumblers[gamepad_index].left_motor_speed = 0;
		input_globals.rumblers[gamepad_index].right_motor_speed = 0;
		input_globals.rumblers[gamepad_index].left_trigger = 0.0f;
		input_globals.rumblers[gamepad_index].right_trigger = 0.0f;
	}
}

void input_get_raw_data_string(char *buffer, short size)
{
}

long input_get_memory_units_last_change_time(void)
{
	return 0;
}

static long input_get_simulated_gamepad_index(void)
{
	long simulated_gamepad_index = g_simulated_controller_index;

	for (long gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_globals.gamepads[gamepad_index].connected)
		{
			simulated_gamepad_index = NONE;
		}
	}

	return simulated_gamepad_index;
}

/* a button that is consumed counts as released until somebody presses it again */
void update_button(byte *frames, word *msec, bool *consumed, bool down, long elapsed_msec)
{
	if (down && (!consumed || !*consumed))
	{
		*frames = MIN(*frames + 1, UNSIGNED_CHAR_MAX);
		*msec = MIN(*msec + elapsed_msec, UNSIGNED_SHORT_MAX);
	}
	else
	{
		*frames = 0;
		*msec = 0;

		if (consumed && *consumed && !down)
		{
			*consumed = false;
		}
	}
}

void input_initialize_keys(void)
{
	long i;

	for (i = 0; i < NUMBER_OF_VIRTUAL_CODES; i++)
	{
		if (!virtual_code_table[i].valid)
		{
			word character = (word)MapVirtualKeyA(i, 2);

			if (character)
			{
				virtual_code_table[i].valid = true;
				virtual_code_table[i].character = character;
			}
		}
	}

	if (shell_has_external_host())
		return;

	for (i = 0; i < NUMBEROF(g_key_remap); i++)
	{
		match_assert(THIS_FILE, 1677, g_key_remap[i].key == i + FIRST_REMAPPED_KEY);

		g_key_remap[i].virtual_code = VkKeyScanW(g_key_remap[i].character) & 0xff;
		virtual_code_table[g_key_remap[i].virtual_code].key = g_key_remap[i].key;
	}
}

byte key_code_to_virtual_code(short key_code)
{
	byte virtual_code = NONE;

	if (key_code < NUMBER_OF_VIRTUAL_CODES)
	{
		virtual_code = (byte)key_code;
	}
	else if (key_code < 0x105)
	{
		switch (key_code)
		{
		case _key_control:
			virtual_code = VK_CONTROL;
			break;
		case _key_windows:
			virtual_code = VK_LWIN;
			break;
		case _key_alt:
			virtual_code = VK_MENU;
			break;
		default:
			match_vassert(THIS_FILE, 1714, false, "false");
			break;
		}
	}
	else if (key_code >= FIRST_REMAPPED_KEY && key_code < FIRST_REMAPPED_KEY + NUMBER_OF_REMAPPED_KEYS)
	{
		match_vassert(THIS_FILE, 1720, (key_code - FIRST_REMAPPED_KEY) >= 0 && (key_code - FIRST_REMAPPED_KEY) < NUMBEROF(g_key_remap),
			"(key_code - FIRST_REMAPPED_KEY) >= 0 && (key_code - FIRST_REMAPPED_KEY) < _countof( g_key_remap )");
		virtual_code = (byte)g_key_remap[key_code - FIRST_REMAPPED_KEY].virtual_code;
	}

	return virtual_code;
}

void input_set_key_consumed(short key_code, bool consumed)
{
	match_assert(THIS_FILE, 2220, key_code>=0 && key_code<NUMBER_OF_KEYS);

	input_globals.key_consumed[key_code] = consumed;
}

bool input_key_is_consumed(short key_code)
{
	match_assert(THIS_FILE, 2227, key_code>=0 && key_code<NUMBER_OF_KEYS);

	return input_globals.key_consumed[key_code];
}

void input_set_cursor_locked(bool locked)
{
	input_globals.cursor_locked = locked;
}

bool input_cursor_is_locked(void)
{
	return input_globals.cursor_locked;
}

void input_set_cursor_definition(mouse_cursor_definition *cursor_definition)
{
	if (input_globals.mouse_cursor)
	{
		input_globals.mouse_cursor->set_definition(cursor_definition);
	}
}

void input_refresh_cursor(void)
{
	if (input_globals.mouse_cursor)
	{
		input_globals.mouse_cursor->set_bitmap(input_globals.cursor_state);
		input_globals.mouse_cursor->show(input_globals.mouse_shared);
	}
}

void input_set_cursor_state(long state)
{
	match_vassert(THIS_FILE, 2342, state < k_maximum_cursor_bitmaps, "state < k_maximum_cursor_bitmaps");

	input_globals.cursor_state = state;
	input_refresh_cursor();
}

extern bool g_disable_virtual_key_remap;

short virtual_code_to_key_code(byte virtual_code)
{
	word key_code = virtual_code;

	if (g_disable_virtual_key_remap)
		return key_code;

	short remapped_key = virtual_code_table[key_code].key;
	if (remapped_key != NONE)
		key_code = remapped_key;

	return key_code;
}

struct input_device_state
{
	unsigned long packet_number;
	word buttons;
	byte left_trigger;
	byte right_trigger;
	short thumb_axes[4];
};

struct input_device_vibration
{
	word left_motor_speed;
	word right_motor_speed;
	word left_trigger;
	word right_trigger;
};

class input_device
{
public:
	virtual ~input_device() = default;
	virtual void acquire() = 0;
	virtual void unacquire() = 0;
	virtual void update() = 0;
	virtual unsigned long get_state(input_device_state *state) = 0;
	virtual void set_vibration(input_device_vibration *vibration) = 0;
	virtual void refresh() = 0;
};

class dinput_device_enumerator
{
	// Size recovered from the sized delete in input_dispose.
	byte state[0xA90];
public:
	void enumerate();
};

enum { k_maximum_dinput_devices = 16 };
extern dinput_device_enumerator *dinput_enumerator;
extern input_device *all_input_devices[k_number_of_controllers + k_maximum_dinput_devices];

__declspec(noinline) void input_update_gamepad_connections(void);
__declspec(noinline) void input_choose_current_device(void);

static void input_poll_devices(void)
{
	for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			all_input_devices[device_index]->update();
		}
	}
}

void input_update_devices(void)
{
	if (input_globals.initialized)
	{
		input_poll_devices();
		input_choose_current_device();
		input_update_gamepad_connections();
	}
}

__declspec(noinline) bool input_device_in_use(long index)
{
	bool in_use = false;

	match_assert(THIS_FILE, 593, index < NUMBEROF(all_input_devices));

	if (all_input_devices[index])
	{
		input_device_state state;
		unsigned long result = all_input_devices[index]->get_state(&state);

		if (result == 0)
		{
			if (state.left_trigger ||
				state.right_trigger ||
				abs(state.thumb_axes[0]) > LEFT_STICK_DEAD_ZONE ||
				abs(state.thumb_axes[1]) > LEFT_STICK_DEAD_ZONE ||
				abs(state.thumb_axes[2]) > RIGHT_STICK_DEAD_ZONE ||
				abs(state.thumb_axes[3]) > RIGHT_STICK_DEAD_ZONE ||
				state.buttons)
			{
				in_use = true;
			}
		}
	}

	return in_use;
}

/* another device takes over as soon as somebody uses it and nobody the current one */
void input_choose_current_device(void)
{
	if (!input_device_in_use(input_globals.current_device_index))
	{
		for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
		{
			if (device_index != input_globals.current_device_index && input_device_in_use(device_index))
			{
				input_device_vibration vibration_stop = {};
				all_input_devices[device_index]->set_vibration(&vibration_stop);
				input_globals.current_device_index = device_index;
				break;
			}
		}
	}
}

void input_enumerate_devices(void)
{
	if (input_globals.initialized)
	{
		match_assert(THIS_FILE, 663, dinput_enumerator!=NULL);

		dinput_enumerator->enumerate();

		for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
		{
			all_input_devices[device_index]->refresh();
		}
	}
}

extern void *g_external_gamepad;
enum { ERROR_SUCCESS = 0, ERROR_DEVICE_NOT_CONNECTED = 1167 };

void input_update_gamepad_connections(void)
{
	unsigned long device_change_flags = 0;
	s_gamepad *gamepads = input_globals.gamepads;
	short gamepad_index = 0;
	input_device_state InputState;
	unsigned long result = ERROR_DEVICE_NOT_CONNECTED;

	if (all_input_devices[input_globals.current_device_index])
	{
		result = all_input_devices[input_globals.current_device_index]->get_state(&InputState);
	}

	if (g_external_gamepad)
		result = ERROR_SUCCESS;

	if (result == ERROR_SUCCESS || result == ERROR_DEVICE_NOT_CONNECTED)
	{
		bool was_connected = gamepads[gamepad_index].connected;

		gamepads[gamepad_index].connected = result == ERROR_SUCCESS;
		gamepads[gamepad_index].just_connected = !was_connected && gamepads[gamepad_index].connected;
		gamepads[gamepad_index].just_disconnected = was_connected && !gamepads[gamepad_index].connected;
	}

	if (gamepads->just_disconnected)
	{
		device_change_flags |= FLAG(_device_change_controller0_removed_bit);
	}

	if (gamepads->just_connected)
	{
		device_change_flags |= FLAG(_device_change_controller1_inserted_bit);
	}

	input_abstraction_update_device_changes(device_change_flags);
}

struct IDirectInputDevice8
{
	virtual void unused_0() = 0;
	virtual void unused_1() = 0;
	virtual unsigned long Release() = 0;
	virtual void unused_3() = 0;
	virtual void unused_4() = 0;
	virtual void unused_5() = 0;
	virtual void unused_6() = 0;
	virtual void unused_7() = 0;
	virtual long Unacquire() = 0;
	virtual void unused_9() = 0;
	virtual void unused_10() = 0;
	virtual long SetDataFormat(struct DIDATAFORMAT const *format) = 0;
};
void input_error(long result, char const *format, ...);

void input_deactivate(void)
{
	if (input_globals.mouse_device)
	{
		long result = input_globals.mouse_device->Unacquire();

		if (result < 0)
		{
			input_error(result, "Unacquire (mouse)");
		}
	}

	for (long device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			all_input_devices[device_index]->unacquire();
		}
	}

	input_globals.active = false;
}

extern void *g_input_window;
extern "C" __declspec(dllimport) void *GetFocus(void);
extern "C" __declspec(dllimport) void *GetForegroundWindow(void);
bool main_time_is_throttled(void);
c_user_interface_guide_state_manager *user_interface_guide_get(void);

bool input_is_suspended(void)
{
	return user_interface_guide_get()->is_showing() ||
		(!shell_has_external_host() && (g_input_window != GetFocus() || g_input_window != GetForegroundWindow())) ||
		main_time_is_throttled();
}

struct IDirectInput8
{
	virtual void unused_0() = 0;
	virtual void unused_1() = 0;
	virtual unsigned long Release() = 0;
	virtual long CreateDevice(GUID const &guid, IDirectInputDevice8 **device, void *outer) = 0;
};
class dinput_device
{
public:
	static void set_dinput(IDirectInput8 *);
};
class xinput_device
{
public:
	static void unload(void);
};
extern "C" GUID const GUID_SysMouse;
extern "C" DIDATAFORMAT const c_dfDIMouse2;
bool input_set_mouse_cooperative_level(bool force);
void input_update_rumblers(void);
void input_dispose_mouse(void);

void input_dispose_mouse(void)
{
	if (input_globals.mouse_device)
	{
		input_globals.mouse_device->Unacquire();
		input_globals.mouse_device->Release();
		input_globals.mouse_device = NULL;
	}

	if (input_globals.mouse_cursor)
	{
		delete input_globals.mouse_cursor;
		input_globals.mouse_cursor = NULL;
	}
}

bool input_initialize_mouse(void)
{
	long result;

	if (shell_has_external_host())
		return false;

	match_vassert(THIS_FILE, 1756, g_input_window, "window_globals.hWnd");

	input_globals.cursor_state = 0;
	input_globals.mouse_cursor = new c_dx9_mouse_cursor();

	result = input_globals.direct_input->CreateDevice(GUID_SysMouse, &input_globals.mouse_device, NULL);
	if (result >= 0)
	{
		result = input_globals.mouse_device->SetDataFormat(&c_dfDIMouse2);
		if (result >= 0)
		{
			result = input_set_mouse_cooperative_level(true) ? 0 : (long)0x80004005;
			if (result >= 0)
			{
			}
			else
			{
				input_error(result, "SetCooperativeLevel (mouse)");
			}
		}
		else
		{
			input_error(result, "SetDataFormat (mouse)");
		}
	}
	else
	{
		input_error(result, "CreateDevice (mouse)");
	}

	if (result < 0)
	{
		input_dispose_mouse();
	}

	return true;
}

void input_unacquire_mouse(void)
{
	input_dispose_mouse();
}

void input_dispose(void)
{
	long device_index;
	short gamepad_index;

	for (device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			input_device_vibration vibration_stop = {};
			all_input_devices[device_index]->set_vibration(&vibration_stop);
		}
	}
	input_update_rumblers();

	for (device_index = 0; device_index < NUMBEROF(all_input_devices); device_index++)
	{
		if (all_input_devices[device_index])
		{
			delete all_input_devices[device_index];
			all_input_devices[device_index] = NULL;
		}
	}

	for (gamepad_index = 0; gamepad_index < k_number_of_controllers; gamepad_index++)
	{
		if (input_globals.gamepads[gamepad_index].connected)
		{
			input_globals.gamepads[gamepad_index].connected = false;
		}
	}

	delete dinput_enumerator;
	input_dispose_mouse();

	if (input_globals.direct_input)
	{
		dinput_device::set_dinput(NULL);
		input_globals.direct_input->Release();
		input_globals.direct_input = NULL;
	}

	xinput_device::unload();
}
