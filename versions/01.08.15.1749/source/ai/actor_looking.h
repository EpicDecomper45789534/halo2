#ifndef __ACTOR_LOOKING_H__
#define __ACTOR_LOOKING_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_secondary_look_none = 0
};

enum
{
	_direction_specification_none = 0,
	_direction_specification_prop,
	_direction_specification_point = 3,
	_direction_specification_object = 6
};

enum
{
	_direction_specification_movement = 0,
	_direction_specification_target = 2,
	_direction_specification_vector = 4,
	_direction_specification_danger
};

enum
{
	_secondary_look_communicating_prop = 7,
	_secondary_look_communicated_direction,
	_secondary_look_scripted = 12
};

/* ---------- types */

struct direction_specification
{
	short type;
	union
	{
		long prop_index;
		long object_index;
		real_point3d point;
		real_vector3d vector;
	};
};

struct actor_look_orders
{
	short primary_priority;
	struct direction_specification primary_direction;
	short idle_look_type;
};

/* ---------- prototypes */

void actor_look_secondary_stop(long actor_index);
real actor_look_compute_prop_interest(long actor_index, long prop_ref_index);
boolean actor_look_secondary(long actor_index, short type, short priority, struct direction_specification *direction);
void actor_looking_test_validity(long actor_index, real_vector3d *direction, boolean *valid_aim, boolean *valid_look);
void actor_look_update(long actor_index);
void actor_look_affect_movement(long actor_index);

#endif // __ACTOR_LOOKING_H__
