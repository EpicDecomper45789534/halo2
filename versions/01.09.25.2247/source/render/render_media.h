#ifndef __RENDER_MEDIA_H__
#define __RENDER_MEDIA_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	MAXIMUM_LEVELS_OF_DETAIL = 6
};

/* ---------- types */

struct frame_level_of_detail
{
	short number_of_lods;
	real wave_amplitude_scales[MAXIMUM_LEVELS_OF_DETAIL];
	real normal_scales[MAXIMUM_LEVELS_OF_DETAIL];
	real pixel_thresholds[MAXIMUM_LEVELS_OF_DETAIL];
	real x_wave_frequency;
	real y_wave_frequency;
};

/* ---------- prototypes */

void render_media_initialize_for_new_map(void);
void render_media_dispose_from_old_map(void);
boolean render_media_build_render_target(long unknown0, long unknown1);
void render_media(long unknown0);

/* ---------- globals */

extern real const media_wave_amplitude;
extern struct frame_level_of_detail standard_frame_level_of_detail;
extern struct frame_level_of_detail render_target_frame_level_of_detail;

#endif
