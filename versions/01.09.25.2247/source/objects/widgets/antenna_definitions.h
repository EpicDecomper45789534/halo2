#ifndef __ANTENNA_DEFINITIONS_H__
#define __ANTENNA_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define ANTENNA_DEFINITION_TAG 'ant!'

enum
{
	MAXIMUM_NUMBER_OF_ANTENNA_VERTICES = 20
};

/* ---------- types */

struct antenna_definition
{
	char attachment_marker[32];
	struct tag_reference texture;
	struct tag_reference physics;
	long reference_unused[20];
	real spring_coefficient;
	real falloff_pixels;
	real cutoff_pixels;
	real runtime_total_length;
	long unused[9];
	struct tag_block vertices;                    /* antenna_vertex */
};

struct antenna_vertex
{
	real spring_coefficient;
	long physics_unused[6];
	real_euler_angles2d angle_to_next;
	real length_to_next;
	short sequence_index;
	word pad;
	real_argb_color color;
	real_argb_color lod_color;
	long unused[10];
	real_vector3d vector_to_next;
};

#endif
