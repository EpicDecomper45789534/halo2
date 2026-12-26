/* ---------- headers */

#include <xtl.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_frame_statistics.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_profile.h"
#include "render/render.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\xbox\\rasterizer_xbox_shadows.c"

/* ---------- globals */

static boolean local_shadow_target_cleared= FALSE;
static struct rasterizer_model_begin_parameters const *local_model_parameters= NULL;
static boolean local_shadow_model_drawn= FALSE;

/* ---------- public code */

void _rasterizer_environment_shadows_begin(
	void)
{
	rasterizer_profile_begin(4);
}

void _rasterizer_environment_shadow_model_begin(
	struct rasterizer_model_begin_parameters const *parameters)
{
	match_assert(THIS_FILE, 239, global_d3d_device);

	if (!global_window_parameters.rasterizer_target && rasterizer_debug_options.draw_environment_shadows)
	{
		match_assert(THIS_FILE, 245, parameters);

		rasterizer_set_model_skinning(&parameters->skinning);
		local_model_parameters= parameters;
		local_shadow_model_drawn= TRUE;

		if (rasterizer_debug_options.statistics_mode==2)
		{
			rasterizer_frame_statistics.unknown_F4++;
		}
	}
}

void _rasterizer_environment_shadow_model_end(
	void)
{
	local_model_parameters= NULL;
}

void _rasterizer_environment_shadow_end(
	void)
{
	match_assert(THIS_FILE, 563, global_d3d_device);

	if (!global_window_parameters.rasterizer_target && rasterizer_debug_options.draw_environment_shadows)
	{
		if (!local_shadow_model_drawn)
		{
			error(_error_silent, "### WARNING empty shadow has been cast");
		}

		if (!local_shadow_target_cleared)
		{
			rasterizer_set_target(global_window_parameters.rasterizer_target, 0, 0, 0, TRUE);
			local_shadow_target_cleared= TRUE;
		}
	}
}

void _rasterizer_environment_shadows_end(
	void)
{
	rasterizer_profile_end(4);
}
