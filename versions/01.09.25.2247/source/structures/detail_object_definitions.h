#ifndef __DETAIL_OBJECT_DEFINITIONS_H__
#define __DETAIL_OBJECT_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define DETAIL_OBJECT_COLLECTION_DEFINITION_TAG 'dobc'

enum
{
	DETAIL_OBJECT_CELL_SIZE = 8,
	MAXIMUM_DETAIL_OBJECT_TYPES_PER_COLLECTION = 16,
	MAXIMUM_DETAIL_OBJECT_FRAMES_PER_COLLECTION = 128
};

/* ---------- types */

struct detail_object_type_definition
{
	char name[32];
	byte sequence_index;
	byte flags;
	byte first_frame_index;
	byte frame_count;
	real color_override_factor;
	long unused1[2];
	real near_fade_distance;
	real far_fade_distance;
	real size_min;
	real size_max;
	real_rgb_color color_min;
	real_rgb_color color_max;
	long unused2[2];
};

struct detail_object_collection_definition
{
	short collection_type;
	word pad;
	real global_z_offset;
	long unused1[11];
	struct tag_reference map;
	struct tag_block type_definitions; /* detail_object_type_definition */
	long unused2[12];
};

struct scenario_detail_object_collection_palette_entry
{
	struct tag_reference reference;
	long unused[8];
};

#endif
