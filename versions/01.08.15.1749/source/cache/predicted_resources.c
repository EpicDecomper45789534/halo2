/*
PREDICTED_RESOURCES.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/predicted_resources.h"
#include "cache/xbox_sound_cache.h"
#include "cache/xbox_texture_cache.h"
#include "bitmaps/bitmap_group.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	_predicted_resource_bitmap = 0,
	_predicted_resource_sound
};

/* ---------- types */

struct predicted_resource
{
	short type;
	short resource_index;
	long tag_index;
};

/* ---------- prototypes */

static void predicted_resources_sound_precache(long sound_index);

/* ---------- public code */

void predicted_resources_precache(
	struct tag_block *predicted_resources)
{
	short index;

	for (index = 0; index < predicted_resources->count; index++)
	{
		struct predicted_resource *resource = TAG_BLOCK_GET_ELEMENT(predicted_resources, index, struct predicted_resource);

		switch (resource->type)
		{
		case _predicted_resource_bitmap:
			_texture_cache_bitmap_get_hardware_format(
				TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(resource->tag_index)->bitmaps, resource->resource_index, struct bitmap_data),
				FALSE, TRUE);
			break;

		case _predicted_resource_sound:
			predicted_resources_sound_precache(resource->tag_index);
			break;
		}
	}

	return;
}

/* ---------- private code */

static void predicted_resources_sound_precache(
	long sound_index)
{
	struct sound_definition *sound = sound_definition_get(sound_index);
	short pitch_range_index;

	for (pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
	{
		struct sound_pitch_range *pitch_range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, struct sound_pitch_range);
		short permutation_index;

		for (permutation_index = 0; permutation_index < pitch_range->actual_permutation_count; permutation_index++)
		{
			_sound_cache_sound_request(TAG_BLOCK_GET_ELEMENT(&pitch_range->permutations, permutation_index, struct sound_permutation),
				FALSE, TRUE, FALSE);
		}
	}

	return;
}
