/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmap_group.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "main/main.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_cinematics.c"

/* ---------- types */

struct cinematic_screen_effect_globals
{
	struct rasterizer_screen_effect_parameters parameters;
	boolean has_control;
	boolean initialized;
	real convolution_radius[2];
	real convolution_time[2];
	real filter_light_enhancement_intensity[2];
	real filter_desaturation_intensity[2];
	real filter_time[2];
	real script_values[NUMBER_OF_SCRIPT_SCREEN_EFFECT_VALUES];
	real near_clip_distance;
};

/* ---------- globals */

static struct cinematic_screen_effect_globals *cinematic_screen_effect_globals;

/* ---------- public code */

static __inline real rasterizer_screen_effect_get_time(void)
{
	return game_time_get() * SECONDS_PER_TICK;
}

void rasterizer_screen_effects_initialize(void)
{
	cinematic_screen_effect_globals = game_state_malloc("screen effect filth", NULL, sizeof(struct cinematic_screen_effect_globals));
	match_assert(THIS_FILE, 54, cinematic_screen_effect_globals);
}

void rasterizer_screen_effects_initialize_for_new_map(void)
{
	if (cinematic_screen_effect_globals)
	{
		csmemset(cinematic_screen_effect_globals, 0, sizeof(struct cinematic_screen_effect_globals));
		cinematic_screen_effect_globals->script_values[0] = 1.0f;
		cinematic_screen_effect_globals->script_values[1] = 1.0f;
		cinematic_screen_effect_globals->script_values[2] = 1.0f;
		cinematic_screen_effect_globals->script_values[3] = 1.0f;
	}
}

void rasterizer_screen_effects_dispose_from_old_map(void)
{
}

void rasterizer_screen_effects_dispose(void)
{
}

void rasterizer_script_screen_effect_set_value(short index, real value)
{
	if (cinematic_screen_effect_globals && index >= 0 && index < NUMBER_OF_SCRIPT_SCREEN_EFFECT_VALUES)
	{
		cinematic_screen_effect_globals->script_values[index] = value;
	}
}

real rasterizer_script_screen_effect_get_value(short index)
{
	real value = 0.0f;

	if (cinematic_screen_effect_globals && index >= 0 && index < NUMBER_OF_SCRIPT_SCREEN_EFFECT_VALUES)
	{
		value = cinematic_screen_effect_globals->script_values[index];
	}

	return value;
}

void rasterizer_screen_effect_start(boolean clear)
{
	if (cinematic_screen_effect_globals)
	{
		if (clear || !cinematic_screen_effect_globals->initialized)
		{
			csmemset(&cinematic_screen_effect_globals->parameters, 0, sizeof(cinematic_screen_effect_globals->parameters));
			cinematic_screen_effect_globals->initialized = TRUE;
		}
		cinematic_screen_effect_globals->has_control = TRUE;
	}
}

void rasterizer_screen_effect_set_convolution(short convolution_extra_passes, short convolution_type, real convolution_radius_lower_bound, real convolution_radius_upper_bound, real convolution_time)
{
	if (cinematic_screen_effect_globals)
	{
		real current_time;

		cinematic_screen_effect_globals->parameters.video_on = FALSE;
		cinematic_screen_effect_globals->parameters.video_overbright_mode = _rasterizer_screen_effect_video_overbright_mode_none;
		cinematic_screen_effect_globals->parameters.video_scanline_map = NULL;
		cinematic_screen_effect_globals->parameters.video_noise_intensity = 0.0f;
		cinematic_screen_effect_globals->parameters.video_noise_map_scale = 0.0f;
		cinematic_screen_effect_globals->parameters.video_noise_map = NULL;
		cinematic_screen_effect_globals->parameters.convolution_extra_passes = convolution_extra_passes;
		cinematic_screen_effect_globals->parameters.convolution_type = convolution_type;
		cinematic_screen_effect_globals->convolution_radius[0] = convolution_radius_lower_bound;
		cinematic_screen_effect_globals->convolution_radius[1] = convolution_radius_upper_bound;
		current_time = rasterizer_screen_effect_get_time();

		cinematic_screen_effect_globals->convolution_time[0] = current_time;
		cinematic_screen_effect_globals->convolution_time[1] = current_time + convolution_time;
	}
}

void rasterizer_screen_effect_set_filter(real filter_light_enhancement_intensity_lower_bound, real filter_light_enhancement_intensity_upper_bound, real filter_desaturation_intensity_lower_bound, real filter_desaturation_intensity_upper_bound, boolean filter_desaturation_is_additive, real filter_time)
{
	if (cinematic_screen_effect_globals)
	{
		real current_time;

		cinematic_screen_effect_globals->parameters.video_on = FALSE;
		cinematic_screen_effect_globals->parameters.video_overbright_mode = _rasterizer_screen_effect_video_overbright_mode_none;
		cinematic_screen_effect_globals->parameters.video_scanline_map = NULL;
		cinematic_screen_effect_globals->parameters.video_noise_intensity = 0.0f;
		cinematic_screen_effect_globals->parameters.video_noise_map_scale = 0.0f;
		cinematic_screen_effect_globals->parameters.video_noise_map = NULL;
		cinematic_screen_effect_globals->filter_light_enhancement_intensity[0] = filter_light_enhancement_intensity_lower_bound;
		cinematic_screen_effect_globals->filter_light_enhancement_intensity[1] = filter_light_enhancement_intensity_upper_bound;
		cinematic_screen_effect_globals->filter_desaturation_intensity[0] = filter_desaturation_intensity_lower_bound;
		cinematic_screen_effect_globals->filter_desaturation_intensity[1] = filter_desaturation_intensity_upper_bound;
		current_time = rasterizer_screen_effect_get_time();

		cinematic_screen_effect_globals->filter_time[0] = current_time;
		cinematic_screen_effect_globals->filter_time[1] = current_time + filter_time;
		cinematic_screen_effect_globals->parameters.filter_desaturation_is_additive = filter_desaturation_is_additive;
		cinematic_screen_effect_globals->parameters.filter_light_enhancement_uses_convolution_mask = FALSE;
		cinematic_screen_effect_globals->parameters.filter_desaturation_uses_convolution_mask = FALSE;
	}
}

void rasterizer_screen_effect_set_filter_desaturation_tint(real red, real green, real blue)
{
	if (cinematic_screen_effect_globals)
	{
		cinematic_screen_effect_globals->parameters.filter_desaturation_tint.red = red;
		cinematic_screen_effect_globals->parameters.filter_desaturation_tint.green = green;
		cinematic_screen_effect_globals->parameters.filter_desaturation_tint.blue = blue;
	}
}

void rasterizer_screen_effect_set_video(short video_overbright_mode, real video_noise_intensity)
{
	if (cinematic_screen_effect_globals)
	{
		match_assert(THIS_FILE, 225, global_rasterizer_data);

		if (global_rasterizer_data->screen_effect_video_scanline_map.index != NONE && global_rasterizer_data->screen_effect_video_noise_map.index != NONE)
		{
			csmemset(&cinematic_screen_effect_globals->parameters, 0, sizeof(cinematic_screen_effect_globals->parameters));
			cinematic_screen_effect_globals->convolution_radius[0] = 0.0f;
			cinematic_screen_effect_globals->convolution_radius[1] = 0.0f;
			cinematic_screen_effect_globals->convolution_time[0] = 0.0f;
			cinematic_screen_effect_globals->convolution_time[1] = 0.0f;
			cinematic_screen_effect_globals->filter_light_enhancement_intensity[0] = 0.0f;
			cinematic_screen_effect_globals->filter_light_enhancement_intensity[1] = 0.0f;
			cinematic_screen_effect_globals->filter_desaturation_intensity[0] = 0.0f;
			cinematic_screen_effect_globals->filter_desaturation_intensity[1] = 0.0f;
			cinematic_screen_effect_globals->filter_time[0] = 0.0f;
			cinematic_screen_effect_globals->filter_time[1] = 0.0f;
			cinematic_screen_effect_globals->parameters.video_on = TRUE;
			cinematic_screen_effect_globals->parameters.video_overbright_mode = video_overbright_mode;
			cinematic_screen_effect_globals->parameters.video_scanline_map = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(global_rasterizer_data->screen_effect_video_scanline_map.index)->bitmaps, 0, struct bitmap_data);
			cinematic_screen_effect_globals->parameters.video_noise_intensity = video_noise_intensity;
			cinematic_screen_effect_globals->parameters.video_noise_map_scale = 1.0f;
			cinematic_screen_effect_globals->parameters.video_noise_map = TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(global_rasterizer_data->screen_effect_video_noise_map.index)->bitmaps, 0, struct bitmap_data);
		}
		else
		{
			error(_error_silent, "### ERROR cinematics failed to set video mode; global bitmaps are not set");
		}
	}
}

void rasterizer_screen_effect_stop(void)
{
	if (cinematic_screen_effect_globals)
	{
		cinematic_screen_effect_globals->has_control = FALSE;
	}
}

struct rasterizer_screen_effect_parameters const *rasterizer_screen_effect_get_cinematic_parameters(struct rasterizer_screen_effect_parameters const *parameters)
{
	if (cinematic_screen_effect_globals && cinematic_screen_effect_globals->has_control)
	{
		real convolution_t;
		real filter_t;

		convolution_t = cinematic_screen_effect_globals->convolution_time[1] != cinematic_screen_effect_globals->convolution_time[0]
			? PIN((rasterizer_screen_effect_get_time() - cinematic_screen_effect_globals->convolution_time[0]) /
				(cinematic_screen_effect_globals->convolution_time[1] - cinematic_screen_effect_globals->convolution_time[0]), 0.0f, 1.0f)
			: 1.0f;
		filter_t = cinematic_screen_effect_globals->filter_time[1] != cinematic_screen_effect_globals->filter_time[0]
			? PIN((rasterizer_screen_effect_get_time() - cinematic_screen_effect_globals->filter_time[0]) /
				(cinematic_screen_effect_globals->filter_time[1] - cinematic_screen_effect_globals->filter_time[0]), 0.0f, 1.0f)
			: 1.0f;

		scalars_interpolate(cinematic_screen_effect_globals->convolution_radius[0], cinematic_screen_effect_globals->convolution_radius[1], convolution_t,
			&cinematic_screen_effect_globals->parameters.convolution_radius);
		scalars_interpolate_and_clamp_0_to_1(cinematic_screen_effect_globals->filter_light_enhancement_intensity[0], cinematic_screen_effect_globals->filter_light_enhancement_intensity[1], filter_t,
			&cinematic_screen_effect_globals->parameters.filter_light_enhancement_intensity);
		scalars_interpolate_and_clamp_0_to_1(cinematic_screen_effect_globals->filter_desaturation_intensity[0], cinematic_screen_effect_globals->filter_desaturation_intensity[1], filter_t,
			&cinematic_screen_effect_globals->parameters.filter_desaturation_intensity);

		if (csmemcmp(&cinematic_screen_effect_globals->parameters.filter_desaturation_tint, global_real_rgb_black, sizeof(real_rgb_color)) == 0)
		{
			cinematic_screen_effect_globals->parameters.filter_desaturation_tint = *global_real_rgb_green;
		}

		if (cinematic_screen_effect_globals->parameters.convolution_radius <= 0.0001f)
		{
			cinematic_screen_effect_globals->parameters.convolution_radius = 0.0f;
			cinematic_screen_effect_globals->parameters.convolution_type = _rasterizer_screen_effect_convolution_type_none;
			cinematic_screen_effect_globals->parameters.convolution_extra_passes = 0;
		}
		else if ((short)main_get_window_count() > 1)
		{
			match_vassert(THIS_FILE, 336, FALSE, "### FATAL_ERROR screen effects can't use convolution when main_get_window_count>1\r\nmaybe you forgot to turn off the cinematic screen effect?");
		}

		if (cinematic_screen_effect_globals->parameters.filter_light_enhancement_intensity <= 0.0001f &&
			cinematic_screen_effect_globals->parameters.filter_desaturation_intensity <= 0.0001f &&
			filter_t >= 1.0f)
		{
			cinematic_screen_effect_globals->parameters.filter_light_enhancement_intensity = 0.0f;
			cinematic_screen_effect_globals->parameters.filter_desaturation_intensity = 0.0f;
		}

		parameters = &cinematic_screen_effect_globals->parameters;
	}

	return parameters;
}

void rasterizer_set_near_clip_distance(real near_clip_distance)
{
	if (cinematic_screen_effect_globals)
	{
		cinematic_screen_effect_globals->near_clip_distance = near_clip_distance;
	}
}

real rasterizer_get_near_clip_distance(void)
{
	real near_clip_distance = rasterizer_global_defaults.z_near;

	if (cinematic_screen_effect_globals && cinematic_screen_effect_globals->near_clip_distance > 0.0f)
	{
		near_clip_distance = cinematic_screen_effect_globals->near_clip_distance;
	}

	return near_clip_distance;
}
