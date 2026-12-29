/*
EVENT_MANAGER.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "input/input.h"
#include "interface/event_manager.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\event_manager.c"

enum
{
	MAXIMUM_QUEUED_EVENTS_PER_PLAYER = 8,

	ANALOG_STICK_THRESHOLD = 29490,
	ANALOG_STICK_REPEAT_MILLISECONDS = 250
};

/* ---------- structures */

struct event_manager_globals
{
	boolean initialized;
	boolean suppressed;
	unsigned long time_of_last_event;
	struct event_record queue[MAXIMUM_GAMEPADS][MAXIMUM_QUEUED_EVENTS_PER_PLAYER];
};

/* ---------- prototypes */

static void queue_event(struct event_record *event, short local_player_index);

/* ---------- globals */

static struct event_manager_globals event_manager_globals;

static unsigned long left_stick_time[MAXIMUM_GAMEPADS];
static unsigned long right_stick_time[MAXIMUM_GAMEPADS];
static long left_stick_x[MAXIMUM_GAMEPADS];
static long left_stick_y[MAXIMUM_GAMEPADS];
static long right_stick_x[MAXIMUM_GAMEPADS];
static long right_stick_y[MAXIMUM_GAMEPADS];

/* ---------- public code */

void event_manager_initialize(
	void)
{
	csmemset(&event_manager_globals, 0, sizeof(event_manager_globals));
	event_manager_globals.time_of_last_event = system_milliseconds();
	event_manager_globals.initialized = TRUE;
}

void event_manager_dispose(
	void)
{
	csmemset(&event_manager_globals, 0, sizeof(event_manager_globals));
}

void event_manager_flush(
	void)
{
	csmemset(event_manager_globals.queue, 0, sizeof(event_manager_globals.queue));
}

void event_manager_suppress(
	boolean suppress)
{
	event_manager_globals.suppressed = suppress;
}

boolean get_next_event(
	struct event_record *event,
	short local_player_index)
{
	boolean result = FALSE;

	match_assert(THIS_FILE, 211, event && ((local_player_index>=0 && local_player_index<MAXIMUM_GAMEPADS) || local_player_index==NONE));

	if (event_manager_globals.initialized)
	{
		if (local_player_index == NONE)
		{
			for (local_player_index = 0; !result && local_player_index < MAXIMUM_GAMEPADS; local_player_index++)
			{
				result = get_next_event(event, local_player_index);
			}
		}
		else
		{
			long event_index;

			for (event_index = MAXIMUM_QUEUED_EVENTS_PER_PLAYER - 1; event_index >= 0; event_index--)
			{
				if (event_manager_globals.queue[local_player_index][event_index].type != _event_type_none)
				{
					*event = event_manager_globals.queue[local_player_index][event_index];
					event_manager_globals.queue[local_player_index][event_index].type = _event_type_none;
					result = TRUE;
					break;
				}
			}
		}
	}

	return result;
}

unsigned long event_manager_time_of_last_event(
	void)
{
	return event_manager_globals.time_of_last_event;
}

void event_manager_update(
	void)
{
	if (event_manager_globals.initialized)
	{
		short controller_index;

		for (controller_index = 0; controller_index < MAXIMUM_GAMEPADS; controller_index++)
		{
			boolean queued_event = FALSE;

			if (input_has_gamepad(controller_index))
			{
				struct gamepad_state const *state = input_get_gamepad_state(controller_index);

				if (state)
				{
					struct event_record event;
					short button_index;

					if (state->sticks[_gamepad_stick_left].x || state->sticks[_gamepad_stick_left].y)
					{
						event.type = _event_type_left_analog_stick;
						event.data.stick = state->sticks[_gamepad_stick_left];
						queue_event(&event, controller_index);
						queued_event = TRUE;
					}

					if (state->sticks[_gamepad_stick_right].x || state->sticks[_gamepad_stick_right].y)
					{
						event.type = _event_type_right_analog_stick;
						event.data.stick = state->sticks[_gamepad_stick_right];
						queue_event(&event, controller_index);
						queued_event = TRUE;
					}

					for (button_index = 0; button_index < NUMBER_OF_GAMEPAD_BUTTONS; button_index++)
					{
						byte frames = state->button_frames[button_index];

						if (frames)
						{
							event.type = _event_type_button;
							event.data.button.code = (byte)button_index;
							event.data.button.frames = frames;
							queue_event(&event, controller_index);
							queued_event = TRUE;
						}
					}
				}
			}

			if (!queued_event)
			{
				struct event_record event = { _event_type_none };

				queue_event(&event, controller_index);
			}
		}
	}
}

/* ---------- private code */

static __forceinline boolean analog_stick_event_filter(
	struct event_record *event,
	short local_player_index,
	unsigned long time,
	unsigned long *last_time,
	long *last_x,
	long *last_y)
{
	boolean add_event = TRUE;
	long x = event->data.stick.x;
	long y = event->data.stick.y;

	if (ABS(x) < ANALOG_STICK_THRESHOLD && ABS(y) < ANALOG_STICK_THRESHOLD)
	{
		add_event = FALSE;
	}
	else if ((ABS(x) < ANALOG_STICK_THRESHOLD || ABS(last_x[local_player_index]) >= ANALOG_STICK_THRESHOLD)
		&& (ABS(y) < ANALOG_STICK_THRESHOLD || ABS(last_y[local_player_index]) >= ANALOG_STICK_THRESHOLD)
		&& time - last_time[local_player_index] < ANALOG_STICK_REPEAT_MILLISECONDS)
	{
		add_event = FALSE;
	}
	else
	{
		last_time[local_player_index] = time;
		add_event = TRUE;

		if (ABS(x) >= ANALOG_STICK_THRESHOLD)
		{
			switch (x >= 0 ? 1 : -1)
			{
			case 1:
				x = event->data.stick.x = SHORT_MAX;
				break;
			case -1:
				x = event->data.stick.x = SHORT_MIN;
				break;
			}
		}

		if (ABS(y) >= ANALOG_STICK_THRESHOLD)
		{
			switch (y >= 0 ? 1 : -1)
			{
			case 1:
				y = event->data.stick.y = SHORT_MAX;
				break;
			case -1:
				y = event->data.stick.y = SHORT_MIN;
				break;
			}
		}

		last_x[local_player_index] = x;
		last_y[local_player_index] = y;
	}

	return add_event;
}

static void queue_event(
	struct event_record *event,
	short local_player_index)
{
	if (!event_manager_globals.suppressed)
	{
		unsigned long time = system_milliseconds();
		boolean add_event = TRUE;

		if (event->type == _event_type_left_analog_stick)
		{
			add_event = analog_stick_event_filter(event, local_player_index, time, left_stick_time, left_stick_x, left_stick_y);
		}
		else if (event->type == _event_type_right_analog_stick)
		{
			add_event = analog_stick_event_filter(event, local_player_index, time, right_stick_time, right_stick_x, right_stick_y);
		}

		if (add_event)
		{
			event->controller_index = local_player_index;
			csmemmove(&event_manager_globals.queue[local_player_index][1], &event_manager_globals.queue[local_player_index][0],
				(MAXIMUM_QUEUED_EVENTS_PER_PLAYER - 1) * sizeof(struct event_record));
			event_manager_globals.queue[local_player_index][0] = *event;

			if (event->type != _event_type_none)
			{
				event_manager_globals.time_of_last_event = time;
			}
		}
	}
}
