#ifndef __SKY_DEFINITIONS_H__
#define __SKY_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- types */

struct sky_atmospheric_fog
{
	real_rgb_color color;
	long unused[2];
	real maximum_density;
	real start_distance;
	real opaque_distance;
};

struct sky
{
	struct tag_reference model;
	struct tag_reference animation_graph;
	long unused[6];
	real_rgb_color radiosity_indoor_ambient_color;
	real radiosity_indoor_ambient_power;
	real_rgb_color radiosity_outdoor_ambient_color;
	real radiosity_outdoor_ambient_power;
	struct sky_atmospheric_fog outdoor_fog;
	struct sky_atmospheric_fog indoor_fog;
	struct tag_reference indoor_fog_plane;               /* fog_definition */
	long unused2[1];
	struct tag_block shader_functions;
	struct tag_block animations;
	struct tag_block lights;
};

struct sky_shader_function
{
	word pad;
	short runtime_global_function_index;
	char global_function_name[32];
};

struct sky_animation
{
	short animation_index;
	word pad;
	real period;
	long unused[7];
};

struct sky_radiosity_light
{
	unsigned long flags;
	real_rgb_color color;
	real power;
	real test_distance;
	long unused;
	real_euler_angles2d direction;
	real diameter;
};

struct sky_light
{
	struct tag_reference lens_flare;
	char lens_flare_marker_name[32];
	long unused[7];
	struct sky_radiosity_light radiosity;
};

#endif
