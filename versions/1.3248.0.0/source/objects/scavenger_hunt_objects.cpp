#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* The skulls and terminals that the collection counts. They lie in the scenario; the host of the game decides whether they
   appear, and is told when one is found. The names in this file are ours, except for those in the assertions. */

/* ---------- constants */

enum
{
	k_maximum_scavenger_hunt_objects = 64
};

/* ---------- types */

struct s_scenario_scavenger_hunt_object
{
	char name[32];
	short object_name_index;
	short pad;
};
static_assert(sizeof(s_scenario_scavenger_hunt_object) == 0x24);

/* Virtual functions of the host that this file does not use. */
template<long k_slot>
struct s_unused_slot
{
};

template<long k_count>
class c_unused_slots : public c_unused_slots<k_count - 1>
{
public:
	virtual void unused(s_unused_slot<k_count>) = 0;
};

template<>
class c_unused_slots<0>
{
};

class c_game_event_listener;

/* What the host wants to change about an object. */
struct s_scavenger_hunt_object_override
{
	s_scavenger_hunt_object_override() :
		visible(false),
		set_position(false),
		set_orientation(false),
		set_vitality(false),
		unknown4(NONE),
		x(0.0f),
		y(0.0f),
		z(0.0f),
		yaw(0.0f),
		pitch(0.0f),
		roll(0.0f),
		vitality(0.0f)
	{
	}

	bool visible;
	bool set_position;
	bool set_orientation;
	bool set_vitality;
	long unknown4;
	real x;
	real y;
	real z;
	real yaw;
	real pitch;
	real roll;
	real vitality;
};
static_assert(sizeof(s_scavenger_hunt_object_override) == 0x24);

class c_game_host_listener_access : public c_unused_slots<10>
{
public:
	virtual c_game_event_listener *get_listener(void) = 0;
};

template<long k_slot>
struct s_unused_host_slot
{
};

template<long k_count>
class c_unused_host_slots : public c_unused_host_slots<k_count - 1>
{
public:
	virtual void unused_host(s_unused_host_slot<k_count>) = 0;
};

template<>
class c_unused_host_slots<0> : public c_game_host_listener_access
{
};

class c_game_host : public c_unused_host_slots<97>
{
public:
	virtual void get_scavenger_hunt_object_override(char const *object_name, s_scavenger_hunt_object_override *object_override) = 0;
};

/* ---------- prototypes */

void *shell_get_game_engine(void);

/* ---------- globals */

static long scavenger_hunt_object_indices[k_maximum_scavenger_hunt_objects];

/* ---------- inline code */

inline tag_block const *scavenger_hunt_objects_get_block(void)
{
	/* the last of the five blocks that the game of 2004 left unused */
	return &global_scenario_get()->cluster_palettes_unused[4];
}

inline long scavenger_hunt_object_place(c_game_host *engine, s_scenario_scavenger_hunt_object const *scavenger_hunt_object)
{
	s_scavenger_hunt_object_override object_override;
	long object_index;

	engine->get_scavenger_hunt_object_override(scavenger_hunt_object->name, &object_override);

	if (scavenger_hunt_object->object_name_index == NONE)
	{
		return NONE;
	}

	object_index = object_index_from_name_index(scavenger_hunt_object->object_name_index);

	if (object_index == NONE)
	{
		return object_index;
	}

	if (!object_get(object_index))
	{
		return NONE;
	}

	if (object_override.visible)
	{
		if (object_override.set_position || object_override.set_orientation)
		{
			location object_location;
			real_point3d position;
			real_vector3d forward;
			real_vector3d up;

			object_get_location(object_index, &object_location);
			object_get_orientation(object_index, &forward, &up);
			object_get_origin(object_index, &position);

			if (object_override.set_position)
			{
				position = *(real_point3d const *)&object_override.x;
			}

			if (object_override.set_orientation)
			{
				real_matrix3x3 rotation;

				/* an original bug: the position in place of the forward vector */
				forward = *(real_vector3d const *)&object_override.x;
				matrix3x3_from_angles(&rotation, object_override.yaw, object_override.pitch, object_override.roll);
				matrix3x3_transform_vector(&rotation, &forward, &forward);
				matrix3x3_transform_vector(&rotation, &up, &up);
				normalize3d(&forward);
				normalize3d(&up);
			}

			object_set_position(object_index, &position, &forward, &up, &object_location);
		}

		if (object_override.set_vitality)
		{
			object_set_body_vitality(object_index, object_override.vitality, 0);
		}
	}
	else
	{
		object_delete(object_index);
	}

	return object_index;
}

/* ---------- code */

long scavenger_hunt_objects_get_index_from_object_index(long object_index)
{
	if (object_index != NONE && shell_get_game_engine())
	{
		tag_block const *scavenger_hunt_objects = scavenger_hunt_objects_get_block();

		for (long scavenger_hunt_object_index = 0; scavenger_hunt_object_index < scavenger_hunt_objects->count; scavenger_hunt_object_index++)
		{
			if (scavenger_hunt_object_indices[scavenger_hunt_object_index] == object_index)
			{
				return scavenger_hunt_object_index;
			}
		}
	}

	return NONE;
}

void shell_notify_structure_bsp_initialized(void)
{
	c_game_host *engine = (c_game_host *)shell_get_game_engine();

	if (engine)
	{
		scenario const *scenario = global_scenario_get();

		for (long scavenger_hunt_object_index = 0; scavenger_hunt_object_index < scenario->cluster_palettes_unused[4].count; scavenger_hunt_object_index++)
		{
			scavenger_hunt_object_indices[scavenger_hunt_object_index] = scavenger_hunt_object_place(engine, TAG_BLOCK_GET_ELEMENT(&scenario->cluster_palettes_unused[4], scavenger_hunt_object_index, s_scenario_scavenger_hunt_object));
		}
	}
}
