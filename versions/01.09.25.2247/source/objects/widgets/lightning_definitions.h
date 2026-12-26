#ifndef __LIGHTNING_DEFINITIONS_H__
#define __LIGHTNING_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define LIGHTNING_DEFINITION_TAG 'elec'

/* lightning_marker_definition.flags */
enum
{
	_lightning_marker_not_connected_to_next_marker_bit = 0,
	NUMBER_OF_LIGHTNING_MARKER_FLAGS
};

/* ---------- types */

struct lightning_definition
{
	word flags;
	short count;
	long unused1[4];
	real near_fade_distance;
	real far_fade_distance;
	long unused2[4];
	short jitter_scale_source;
	short thickness_scale_source;
	short tint_modulation_source;
	short brightness_scale_source;
	struct tag_reference map;
	long unused3[21];
	struct tag_block markers;                     /* lightning_marker_definition */
	struct tag_block shaders;
	long unused4[22];
};

struct lightning_marker_definition
{
	char attachment_marker[32];
	word flags;
	short type;
	short octaves_to_next_marker;
	word pad;
	long unused1[19];
	real_vector3d random_position_bounds;
	real random_jitter_offset;
	real thickness;
	real_argb_color tint;
	long unused2[19];
};

#endif
