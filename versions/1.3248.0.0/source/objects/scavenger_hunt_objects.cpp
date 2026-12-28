#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_options.h"
#include "input/controllers.h"
#include "math/real_math.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "shell/halo_guid.h"
#include "tag_files/tag_groups.h"

/* The skulls and terminals that the collection counts. They lie in the scenario; the host of the game decides whether they
   appear, and is told when one is found. The names in this file are ours, except for those in the assertions. */

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\scavenger_hunt_objects.cpp"

enum
{
	k_maximum_scavenger_hunt_objects = 64
};

/* ---------- macros */

#define scavenger_hunt_object_get(index) \
	TAG_BLOCK_GET_ELEMENT(scavenger_hunt_objects_get_block(), index, s_scenario_scavenger_hunt_object)

/* ---------- types */

struct s_scenario_scavenger_hunt_object
{
	char name[32];
	short object_name_index;
	short pad;
};
static_assert(sizeof(s_scenario_scavenger_hunt_object) == 0x24);

struct s_map_and_insertion_point
{
	s_map_and_insertion_point(long map_id, long insertion_point) :
		map_id((short)map_id),
		insertion_point((short)insertion_point)
	{
	}

	short map_id;
	short insertion_point;
};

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

class c_game_event_listener : public c_unused_slots<127>
{
public:
	virtual void scavenger_hunt_object_found(unsigned __int64 xuid, wchar_t const *game_title, char const *object_name, long map_id, long difficulty) = 0;
};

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
namespace GameEngineHelpers
{
	wchar_t const *get_game_engine_name(void);
}
bool online_get_controller_xuid(e_controller_index controller_index, unsigned __int64 *xuid);

/* ---------- globals */

static long scavenger_hunt_object_indices[k_maximum_scavenger_hunt_objects];

/* ---------- inline code */

inline tag_block const *scavenger_hunt_objects_get_block(void)
{
	/* the last of the five blocks that the game of 2004 left unused */
	return &global_scenario_get()->cluster_palettes_unused[4];
}

/* the last eight bytes as one number; the loop is only here, everywhere else it is s_halo_guid::tail */
inline unsigned __int64 guid_get_tail(s_halo_guid const &guid)
{
	unsigned __int64 result = 0;

	for (long index = 0; index < 8; index++)
	{
		result = result << 8 | guid.data4[index];
	}

	return result;
}

/* the original has the code of it inline here */
inline bool s_halo_guid::IsBuiltInMapAndInsertionPointPair() const
{
	return data3 == 0x8888 && guid_get_tail(*this) == 0;
}

inline s_map_and_insertion_point map_and_insertion_point_from_guid(game_options const *options)
{
	return options->map_guid.IsBuiltInMapAndInsertionPointPair() ? s_map_and_insertion_point(options->map_guid.data1, options->map_guid.data2) : s_map_and_insertion_point(NONE, 0);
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

void scavenger_hunt_objects_handle_pickup(long scavenger_hunt_object_index)
{
	match_assert(THIS_FILE, 140, scavenger_hunt_object_index != NONE);

	if (game_is_campaign() && !game_is_playback())
	{
		c_game_host *engine = (c_game_host *)shell_get_game_engine();

		if (engine)
		{
			c_game_event_listener *listener = engine->get_listener();
			s_scenario_scavenger_hunt_object const *scavenger_hunt_object = scavenger_hunt_object_get(scavenger_hunt_object_index);
			s_map_and_insertion_point const &pair = map_and_insertion_point_from_guid(game_options_get());
			long map_id = pair.map_id;
			char difficulty = (char)game_options_get()->campaign_difficulty;

			if (map_id != NONE)
			{
				for (e_controller_index controller_index = first_controller(); controller_index != k_no_controller; controller_index = next_controller(controller_index))
				{
					unsigned __int64 xuid;

					if (online_get_controller_xuid(controller_index, &xuid))
					{
						listener->scavenger_hunt_object_found(xuid, GameEngineHelpers::get_game_engine_name(), scavenger_hunt_object->name, map_id, difficulty);
					}
				}
			}
		}
	}
}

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
