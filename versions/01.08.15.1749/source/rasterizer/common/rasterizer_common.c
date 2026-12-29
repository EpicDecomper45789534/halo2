/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_globals.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_main.h"
#include "rasterizer/rasterizer_text.h"
#include "scenario/scenario.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\common\\rasterizer_common.c"

/* ---------- globals */

struct game_globals_rasterizer_data *global_rasterizer_data;

/* ---------- public code */

void rasterizer_initialize_for_new_map(void)
{
	struct game_globals *game_globals = scenario_get_game_globals();

	match_assert(THIS_FILE, 23, game_globals);
	global_rasterizer_data = game_globals->rasterizer_data.count ? TAG_BLOCK_GET_ELEMENT(&game_globals->rasterizer_data, 0, struct game_globals_rasterizer_data) : NULL;
	match_assert(THIS_FILE, 25, global_rasterizer_data);

	rasterizer_lights_reset_for_new_map();
	rasterizer_text_cache_flush();
	rasterizer_screen_effects_initialize_for_new_map();

	if (global_rasterizer_model_ambient_reflection_tint)
	{
		csmemset(global_rasterizer_model_ambient_reflection_tint, 0, sizeof(*global_rasterizer_model_ambient_reflection_tint));
	}

	rasterizer_set_near_clip_distance(0.0f);
}

void rasterizer_dispose_from_old_map(void)
{
	rasterizer_screen_effects_dispose_from_old_map();
	rasterizer_text_cache_flush();
	global_rasterizer_data = NULL;
}

void rasterizer_frame_update(real dt)
{
	global_frame_parameters.dt = dt;
}
