#ifndef __RASTERIZER_LIGHTS_H__
#define __RASTERIZER_LIGHTS_H__

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "math/color_math.h"

/* ---------- constants */

enum
{
	MAXIMUM_RASTERIZER_LIGHTS= 128
};

/* rasterizer_lens_flare_submit_parameters.compressed_window_index */
enum
{
	_lens_flare_first_person_bit= 0x80,
	_lens_flare_window_index_mask= ~_lens_flare_first_person_bit
};

/* ---------- types */

struct rasterizer_light_submit_parameters
{
	struct light_definition *definition;
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	real_rgb_color color;
	real radius;
};

struct rasterizer_lens_flare_submit_parameters
{
	struct lens_flare_definition *definition;
	real_point3d position;
	unsigned long compressed_direction;
	unsigned long compressed_up;
	unsigned long compressed_light_color;
	short light_identifier;
	short light_index;
	short lens_flare_index;
	byte compressed_window_index;
	byte compressed_light_scale;
	long internal__occlusion_pixels;
};

struct rasterizer_lights
{
	long light_count;
	struct rasterizer_light_submit_parameters lights[MAXIMUM_RASTERIZER_LIGHTS];
	long fixed_function_d3d_light_count;
};

/* ---------- globals */

extern struct rasterizer_lights rasterizer_lights;

extern short debug_rasterizer_light_count;

/* ---------- prototypes */

void rasterizer_lights_reset_for_new_map(void);
void rasterizer_lights_begin_for_new_frame(void);

void rasterizer_lights_begin(void);
long rasterizer_light_submit(struct rasterizer_light_submit_parameters const *light);
void rasterizer_lights_end(void);
void rasterizer_lens_flare_submit(struct rasterizer_lens_flare_submit_parameters const *lens_flare);
void rasterizer_lens_flare_submit_for_cluster(short cluster_index);
boolean screenshot_in_progress(void);

#endif
