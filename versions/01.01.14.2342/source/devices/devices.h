#ifndef __DEVICES_H__
#define __DEVICES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"

/* ---------- constants */

/* _device_datum.flags */
enum
{
	_device_position_reversed_bit = 0,
	_device_not_usable_bit,
	_device_position_changed_bit,
	NUMBER_OF_DEVICE_DATUM_FLAGS
};

/* device_group_datum.flags */
enum
{
	_device_group_can_change_only_once_bit = 0,
	_device_group_changed_once_bit,
	_device_group_runtime_bit,
	NUMBER_OF_DEVICE_GROUP_FLAGS
};

/* scenario_device_datum.flags */
enum
{
	_scenario_device_initially_open_bit = 0,
	_scenario_device_initially_off_bit,
	_scenario_device_changes_only_once_bit,
	_scenario_device_position_reversed_bit,
	_scenario_device_not_usable_bit,
	NUMBER_OF_SCENARIO_DEVICE_DATUM_FLAGS
};

/* scenario_device_group.flags */
enum
{
	_scenario_device_group_can_change_only_once_bit = 0,
	NUMBER_OF_SCENARIO_DEVICE_GROUP_FLAGS
};

enum
{
	MAXIMUM_DEVICE_GROUPS_PER_MAP = 1024
};

/* ---------- types */

struct _device_datum
{
	unsigned long flags;
	short power_group_index;
	real power;
	real power_velocity;
	short position_group_index;
	real position;
	real position_velocity;
	short delay_ticks;
};

struct device_datum
{
	long definition_index;
	struct _object_datum object;
	struct _device_datum device;
};

struct _control_datum
{
	unsigned long flags;
	short hud_override_index;
};

struct control_datum
{
	long definition_index;
	struct _object_datum object;
	struct _device_datum device;
	struct _control_datum control;
};

struct _light_fixture_datum
{
	real_rgb_color color;
	real intensity;
	real falloff_angle;
	real cutoff_angle;
};

struct light_fixture_datum
{
	long definition_index;
	struct _object_datum object;
	struct _device_datum device;
	struct _light_fixture_datum light_fixture;
};

struct _machine_datum
{
	unsigned long flags;
	long door_open_ticks;
	real_point3d elevator_position;
};

struct machine_datum
{
	long definition_index;
	struct _object_datum object;
	struct _device_datum device;
	struct _machine_datum machine;
};

struct device_group_datum
{
	short identifier;
	word flags;
	real desired_value;
};

struct scenario_device_datum
{
	short power_group_index;
	short position_group_index;
	unsigned long flags;
};

struct scenario_machine_datum
{
	struct scenario_object_datum object;
	struct scenario_device_datum device;
	unsigned long flags;
	unsigned long unused[3];
};

struct scenario_control_datum
{
	struct scenario_object_datum object;
	struct scenario_device_datum device;
	unsigned long flags;
	short hud_override_string_list_index;
	word pad;
	unsigned long unused[2];
};

struct scenario_light_fixture_datum
{
	struct scenario_object_datum object;
	struct scenario_device_datum device;
	real_rgb_color color;
	real intensity;
	real falloff_angle;
	real cutoff_angle;
	unsigned long unused[4];
};

/* ---------- prototypes */

void devices_initialize(void);
void devices_dispose(void);
void devices_initialize_for_new_map(void);
void devices_dispose_from_old_map(void);
boolean device_new(long device_index);
void device_delete(long device_index);
boolean device_update(long device_index);
void device_export_function_values(long device_index);
void device_preprocess_node_orientations(long device_index, real_orientation *node_orientations);
void device_render_debug(long device_index);
boolean device_set_desired_position(long device_index, real desired_value);
real device_get_position(long device_index);
void device_set_power(long device_index, real power);
real device_get_power(long device_index);
void device_group_set_actual_value(short group_index, real value);
void device_set_never_appears_locked(long device_index, boolean never_appears_locked);
void device_one_sided_set(long device_index, boolean one_sided);
void device_operates_automatically_set(long device_index, boolean operates_automatically);
void device_group_change_only_once_more_set(long device_group_index, boolean change_only_once);
real device_group_get_value(short group_index);
void device_touched(long device_index, long unit_index);
boolean device_can_change_position(long device_index);
boolean device_frontfacing(long device_index, real_point3d const *point, real_vector3d const *vector);
void device_add_scenario_information(long device_index, struct scenario_device_datum *scenario_device);
boolean device_group_set_desired_value(short group_index, real desired_value);
void device_set_actual_position(long device_index, real position);
void device_effect_new(long device_index, long definition_index);

/* ---------- globals */

extern struct data_array *device_groups_data;

/* ---------- macros */

#define device_get(index) ((struct device_datum *)object_get_and_verify_type(index, _object_mask_device))
#define control_try_and_get(index) ((struct control_datum *)object_try_and_get_and_verify_type(index, _object_mask_control))
#define machine_try_and_get(index) ((struct machine_datum *)object_try_and_get_and_verify_type(index, _object_mask_machine))
#define control_get(index) ((struct control_datum *)object_get_and_verify_type(index, _object_mask_control))
#define light_fixture_get(index) ((struct light_fixture_datum *)object_get_and_verify_type(index, _object_mask_light_fixture))
#define machine_get(index) ((struct machine_datum *)object_get_and_verify_type(index, _object_mask_machine))

#endif
