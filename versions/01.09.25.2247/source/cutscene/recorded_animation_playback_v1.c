/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animation_initialize.h"
#include "cutscene/recorded_animation_playback_v1.h"
#include "math/real_math.h"
#include "memory/byte_swapping.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cutscene\\recorded_animation_playback_v1.c"

/* ---------- macros */

#define APPLY_EVENT(line, field) \
static void apply_##field(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream) \
{ \
	struct field##_set_event_v1 const *event = (struct field##_set_event_v1 const *)anim_event_v1; \
	\
	match_assert(THIS_FILE, line, control); \
	match_assert(THIS_FILE, line, anim_event_v1); \
	match_assert(THIS_FILE, line, anim_event_v1->type==_playback_v1_##field##_set); \
	match_assert(THIS_FILE, line, playback_stream); \
	\
	control->field = event->field; \
	*playback_stream += sizeof(struct field##_set_event_v1); \
}

/* ---------- types */

typedef void (*apply_event_v1_proc)(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);

/* ---------- prototypes */

static void apply_animation_state(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_aiming_speed(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_control_flags(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_weapon_index(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_throttle(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_facing_vector(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_aiming_vector(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_looking_vector(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_angle_vector(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);
static void apply_multi_vector(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream);

/* ---------- globals */

static apply_event_v1_proc apply_funcs[NUMBER_OF_PLAYBACK_V1_EVENTS] =
{
	NULL,
	NULL,
	apply_animation_state,
	apply_aiming_speed,
	apply_control_flags,
	apply_weapon_index,
	apply_throttle,
	NULL,
	NULL,
	apply_facing_vector,
	apply_aiming_vector,
	apply_looking_vector,
	apply_multi_vector,
	apply_multi_vector,
	apply_multi_vector,
	apply_multi_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector,
	apply_angle_vector
};

static byte_swap_code animation_event_v1_bs_codes[] =
{
	_2byte,
	_2byte
};

static struct byte_swap_definition animation_event_v1_bs_definition =
{
	"animation_event_v1",
	sizeof(struct animation_event_v1),
	animation_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code animation_state_set_event_v1_bs_codes[] =
{
	_1byte
};

static struct byte_swap_definition animation_state_set_event_v1_bs_definition =
{
	"animation_state_set_event_v1",
	sizeof(struct animation_state_set_event_v1),
	animation_state_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code aiming_speed_set_event_v1_bs_codes[] =
{
	_1byte
};

static struct byte_swap_definition aiming_speed_set_event_v1_bs_definition =
{
	"aiming_speed_set_event_v1",
	sizeof(struct aiming_speed_set_event_v1),
	aiming_speed_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code control_flags_set_event_v1_bs_codes[] =
{
	_2byte
};

static struct byte_swap_definition control_flags_set_event_v1_bs_definition =
{
	"control_flags_set_event_v1",
	sizeof(struct control_flags_set_event_v1),
	control_flags_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code weapon_index_set_event_v1_bs_codes[] =
{
	_2byte
};

static struct byte_swap_definition weapon_index_set_event_v1_bs_definition =
{
	"weapon_index_set_event_v1",
	sizeof(struct weapon_index_set_event_v1),
	weapon_index_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code throttle_set_event_v1_bs_codes[] =
{
	_4byte,
	_4byte
};

static struct byte_swap_definition throttle_set_event_v1_bs_definition =
{
	"throttle_set_event_v1",
	sizeof(struct throttle_set_event_v1),
	throttle_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code multi_vector_set_event_v1_bs_codes[] =
{
	_4byte,
	_4byte,
	_4byte
};

static struct byte_swap_definition multi_vector_set_event_v1_bs_definition =
{
	"multi_vector_set_event_v1",
	sizeof(struct multi_vector_set_event_v1),
	multi_vector_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

static byte_swap_code angle_vector_set_event_v1_bs_codes[] =
{
	_4byte,
	_4byte
};

static struct byte_swap_definition angle_vector_set_event_v1_bs_definition =
{
	"angle_vector_set_event_v1",
	sizeof(struct angle_vector_set_event_v1),
	angle_vector_set_event_v1_bs_codes,
	BYTE_SWAP_DEFINITION_SIGNATURE
};

/* ---------- code */

APPLY_EVENT(25, animation_state)
APPLY_EVENT(26, aiming_speed)
APPLY_EVENT(27, control_flags)
APPLY_EVENT(28, weapon_index)

static void apply_throttle(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream)
{
	struct throttle_set_event_v1 const *event_data = (struct throttle_set_event_v1 const *)anim_event_v1;

	match_assert(THIS_FILE, 33, control);
	match_assert(THIS_FILE, 34, anim_event_v1);
	match_assert(THIS_FILE, 35, anim_event_v1->type==_playback_v1_throttle_set);
	match_assert(THIS_FILE, 36, playback_stream);

	control->throttle.i = event_data->throttle.i;
	control->throttle.j = event_data->throttle.j;
	control->throttle.k = 0.0f;
	*playback_stream += sizeof(struct throttle_set_event_v1);
}

APPLY_EVENT(44, facing_vector)
APPLY_EVENT(45, aiming_vector)
APPLY_EVENT(46, looking_vector)

static void apply_angle_vector(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream)
{
	struct angle_vector_set_event_v1 const *event = (struct angle_vector_set_event_v1 const *)anim_event_v1;
	real_vector3d vector;

	match_assert(THIS_FILE, 56, control);
	match_assert(THIS_FILE, 57, anim_event_v1);
	match_assert(THIS_FILE, 58, anim_event_v1->type>=_playback_v1_facing_angles_set && anim_event_v1->type<=_playback_v1_facing_aiming_looking_angles_set);
	match_assert(THIS_FILE, 59, playback_stream);

	vector3d_from_euler_angles2d(&vector, &event->angles);

	/* an original bug: an event for one vector alone passes all three tests, so facing, aiming and looking are all turned to its angles */
	if (event->type != _playback_v1_aiming_looking_angles_set || event->type == _playback_v1_facing_angles_set)
	{
		control->facing_vector = vector;
	}

	if (event->type != _playback_v1_facing_looking_angles_set || event->type == _playback_v1_aiming_angles_set)
	{
		control->aiming_vector = vector;
	}

	if (event->type != _playback_v1_facing_aiming_angles_set || event->type == _playback_v1_looking_angles_set)
	{
		control->looking_vector = vector;
	}

	*playback_stream += sizeof(struct angle_vector_set_event_v1);
}

static void apply_multi_vector(struct unit_control_data *control, struct animation_event_v1 const *anim_event_v1, char const **playback_stream)
{
	struct multi_vector_set_event_v1 const *event = (struct multi_vector_set_event_v1 const *)anim_event_v1;

	match_assert(THIS_FILE, 86, control);
	match_assert(THIS_FILE, 87, anim_event_v1);
	match_assert(THIS_FILE, 88, anim_event_v1->type>=_playback_v1_facing_aiming_vector_set&&anim_event_v1->type<=_playback_v1_facing_aiming_looking_vector_set);
	match_assert(THIS_FILE, 89, playback_stream);

	if (event->type != _playback_v1_aiming_looking_vector_set)
	{
		control->facing_vector = event->vector;
	}

	if (event->type != _playback_v1_facing_looking_vector_set)
	{
		control->aiming_vector = event->vector;
	}

	if (event->type != _playback_v1_facing_aiming_vector_set)
	{
		control->looking_vector = event->vector;
	}

	*playback_stream += sizeof(struct multi_vector_set_event_v1);
}

void recorded_animation_initialize_event_stream_v1(struct animation_playback_controller *animation_state, struct unit_control_data *control, char const **playback_stream, unsigned char unit_control_version)
{
	recorded_animation_initialize_unit_control(control, playback_stream, unit_control_version);
}

boolean recorded_animation_apply_event_stream_v1(struct animation_playback_controller *animation_state, struct unit_control_data *control, long *ticks, char const **playback_stream)
{
	struct animation_event_v1 const *event;
	boolean success = TRUE;

	match_assert(THIS_FILE, 162, control);
	match_assert(THIS_FILE, 163, ticks);
	match_assert(THIS_FILE, 164, playback_stream);
	match_assert(THIS_FILE, 165, *playback_stream);

	event = (struct animation_event_v1 const *)*playback_stream;

	while (*ticks >= event->time_delta && event->type != _playback_v1_end)
	{
		if (apply_funcs[event->type])
		{
			apply_funcs[event->type](control, event, playback_stream);
		}
		else
		{
			*playback_stream += sizeof(struct animation_event_v1);
		}

		*ticks -= event->time_delta;
		event = (struct animation_event_v1 const *)*playback_stream;
	}

	success = !(event->type == _playback_v1_end && *ticks == event->time_delta);

	return success;
}

void byte_swap_recording_stream_v1(void *data, long size, unsigned char unit_control_version)
{
}
