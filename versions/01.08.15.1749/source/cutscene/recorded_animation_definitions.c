/* ---------- headers */

#include "cseries/cseries.h"
#include "cutscene/recorded_animation_definitions.h"
#include "cutscene/recorded_animation_playback.h"
#include "cutscene/recorded_animation_playback_v1.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- prototypes */

static void byte_swap_recording(void *block_element, void *data, long size);

/* ---------- globals */

TAG_DATA_DEFINITION(recorded_animation_event_stream_data, 0, MAXIMUM_RECORDED_ANIMATION_DATA_SIZE, byte_swap_recording);

TAG_BLOCK(recorded_animation_block, MAXIMUM_RECORDED_ANIMATIONS_PER_MAP, sizeof(struct recorded_animation_definition), NULL, NULL, NULL, NULL)
{
	{ _field_string, "name^" },
	{ _field_char_integer, "version*" },
	{ _field_char_integer, "raw animation data*" },
	{ _field_char_integer, "unit control data version*" },
	FIELD_PAD(sizeof(byte)),
	{ _field_short_integer, "length of animation*:ticks" },
	FIELD_PAD(sizeof(word)),
	FIELD_PAD(sizeof(long)),
	{ _field_data, "recorded animation event stream*", &recorded_animation_event_stream_data },
	FIELD_TERMINATOR
};

/* ---------- code */

static void byte_swap_recording(void *block_element, void *data, long size)
{
	struct recorded_animation_definition const *animation = (struct recorded_animation_definition const *)block_element;

	switch (animation->version)
	{
	case _recorded_animation_version_1:
	case _recorded_animation_version_2:
	case _recorded_animation_version_3:
		byte_swap_recording_stream_v1(data, size, animation->unit_control_data_version);
		break;
	case _recorded_animation_version_4:
		byte_swap_recording_stream(data, size, animation->unit_control_data_version);
		break;
	}
}

short scenario_get_animation_by_name(struct scenario *scenario, char const *animation_name)
{
	short index = NONE;
	short animation_index;

	for (animation_index = 0; animation_index < scenario->recorded_animations.count; animation_index++)
	{
		struct recorded_animation_definition *animation = TAG_BLOCK_GET_ELEMENT(&scenario->recorded_animations, animation_index, struct recorded_animation_definition);

		if (_stricmp(animation->name, animation_name) == 0)
		{
			index = animation_index;
			break;
		}
	}

	return index;
}
