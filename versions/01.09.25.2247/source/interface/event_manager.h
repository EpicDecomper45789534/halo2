#ifndef __EVENT_MANAGER_H__
#define __EVENT_MANAGER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"

/* ---------- constants */

enum
{
	_event_type_none = 0,
	_event_type_left_analog_stick,
	_event_type_right_analog_stick,
	_event_type_button,
	NUMBER_OF_EVENT_TYPES
};

/* ---------- types */

struct event_record
{
	short type;
	short controller_index;
	union
	{
		long value;
		point2d stick;
		struct
		{
			byte code;
			byte frames;
		} button;
	} data;
};

/* ---------- prototypes */

void event_manager_initialize(void);
void event_manager_dispose(void);
void event_manager_flush(void);
void event_manager_suppress(boolean suppress);
boolean get_next_event(struct event_record *event, short local_player_index);
unsigned long event_manager_time_of_last_event(void);
void event_manager_update(void);

#endif
