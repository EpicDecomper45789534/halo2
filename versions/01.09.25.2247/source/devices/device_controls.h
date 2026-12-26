#ifndef __DEVICE_CONTROLS_H__
#define __DEVICE_CONTROLS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_definitions.h"
#include "devices/devices.h"
#include "objects/object_definitions.h"

/* ---------- constants */

#define CONTROL_DEFINITION_TAG 'ctrl'

/* control_definition.control.type */
enum
{
	_control_type_toggle_switch = 0,
	_control_type_on_button,
	_control_type_off_button,
	_control_type_call_button,
	NUMBER_OF_CONTROL_TYPES
};

/* control_definition.control.trigger */
enum
{
	_control_trigger_touched = 0,
	_control_trigger_destroyed,
	NUMBER_OF_CONTROL_TRIGGERS
};

/* ---------- types */

struct _control_definition
{
	short type;
	short trigger;
	real call_value;
	unsigned long unused[20];
	struct tag_reference on_effect;
	struct tag_reference off_effect;
	struct tag_reference deny_effect;
};

struct control_definition
{
	struct _object_definition object;
	struct _device_definition device;
	struct _control_definition control;
};

/* ---------- macros */

#define control_definition_get(index) ((struct control_definition *)tag_get(CONTROL_DEFINITION_TAG, index))

/* ---------- prototypes */

void controls_initialize(void);
void controls_dispose(void);
void controls_initialize_for_new_map(void);
void controls_dispose_from_old_map(void);
void control_place(long control_index, struct scenario_control_datum *scenario_control);
boolean control_new(long control_index);
void control_delete(long control_index);
boolean control_update(long control_index);
void control_touched(long control_index, long unit_index);
void control_destroyed(long control_index);

#endif
