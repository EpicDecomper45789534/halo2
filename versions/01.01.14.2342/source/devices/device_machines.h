#ifndef __DEVICE_MACHINES_H__
#define __DEVICE_MACHINES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "devices/device_definitions.h"
#include "devices/devices.h"
#include "objects/object_definitions.h"

/* ---------- constants */

#define MACHINE_DEFINITION_TAG 'mach'

/* machine_definition.machine.flags */
enum
{
	_machine_is_pathfinding_obstacle_bit = 0,
	_machine_is_not_pathfinding_obstacle_when_open_bit,
	_machine_is_elevator_bit,
	NUMBER_OF_MACHINE_FLAGS
};

/* machine_definition.machine.type */
enum
{
	_machine_type_door = 0,
	_machine_type_platform,
	_machine_type_gear,
	NUMBER_OF_MACHINE_TYPES
};

/* _machine_datum.flags */
enum
{
	_machine_does_not_operate_automatically_bit = 0,
	_machine_one_sided_bit,
	_machine_never_appears_locked_bit,
	_machine_opened_by_melee_attack_bit,
	NUMBER_OF_MACHINE_DATUM_FLAGS
};

/* ---------- types */

struct _machine_definition
{
	short type;
	word flags;
	real door_open_time;
	unsigned long unused1[20];
	short collision_response;
	short elevator_node_index;
	unsigned long unused2[13];
	long runtime_door_open_ticks;
};

struct machine_definition
{
	struct _object_definition object;
	struct _device_definition device;
	struct _machine_definition machine;
};

/* ---------- macros */

#define machine_definition_get(index) ((struct machine_definition *)tag_get(MACHINE_DEFINITION_TAG, index))

/* ---------- prototypes */

void machines_initialize(void);
void machines_dispose(void);
void machines_initialize_for_new_map(void);
void machines_dispose_from_old_map(void);
void machine_place(long machine_index, struct scenario_machine_datum *scenario_machine);
boolean machine_new(long machine_index);
void machine_delete(long machine_index);
void machine_bumped(long machine_index, long unit_index);
void machine_try_to_open_with_damage(long machine_index);
boolean machine_update(long machine_index);

#endif
