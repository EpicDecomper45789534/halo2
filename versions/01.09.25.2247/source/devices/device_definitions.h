#ifndef __DEVICE_DEFINITIONS_H__
#define __DEVICE_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DEVICE_DEFINITION_TAG 'devi'

/* _device_definition.flags */
enum
{
	_device_position_loops_bit = 0,
	_device_position_animation_not_interpolated_bit,
	NUMBER_OF_DEVICE_DEFINITION_FLAGS
};

/* _device_definition.function_modes */
enum
{
	_device_function_none = 0,
	_device_function_power,
	_device_function_change_in_power,
	_device_function_position,
	_device_function_change_in_position,
	_device_function_locked,
	_device_function_delay,
	NUMBER_OF_DEVICE_FUNCTION_MODES
};

/* animation_graph_device_animations.animations */
enum
{
	_device_animation_position = 0,
	_device_animation_power,
	NUMBER_OF_DEVICE_ANIMATIONS
};

/* ---------- types */

struct _device_definition
{
	unsigned long flags;
	real power_transition_time;
	real power_acceleration_time;
	real powered_position_transition_time;
	real powered_position_acceleration_time;
	real depowered_position_transition_time;
	real depowered_position_acceleration_time;
	short function_modes[4];
	struct tag_reference positive_start_effect;
	struct tag_reference negative_start_effect;
	struct tag_reference positive_stop_effect;
	struct tag_reference negative_stop_effect;
	struct tag_reference depowered_effect;
	struct tag_reference repowered_effect;
	real delay_time;
	unsigned long delay_unused[2];
	struct tag_reference delay_effect;
	real automatic_activation_radius;
	unsigned long unused[21];
	real runtime_maximum_power_acceleration;
	real runtime_maximum_power_velocity;
	real runtime_maximum_depowered_position_acceleration;
	real runtime_maximum_depowered_position_velocity;
	real runtime_maximum_powered_position_acceleration;
	real runtime_maximum_powered_position_velocity;
	real runtime_delay_ticks;
};

struct device_definition
{
	struct _object_definition object;
	struct _device_definition device;
};

/* ---------- macros */

#define device_definition_get(index) ((struct device_definition *)tag_get(DEVICE_DEFINITION_TAG, index))

#endif
