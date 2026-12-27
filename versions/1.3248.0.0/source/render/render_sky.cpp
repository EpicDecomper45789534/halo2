#include "mcc/vista.h"

/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/real_math.h"
#include "models/models.h"
#include "models/render_models.h"
#include "models/render_model_definitions.h"
#include "physics/havok_memory.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_sky.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_sky.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_sky.cpp"

enum
{
	MAXIMUM_NODES_PER_SKY_MODEL = 32,
	MAXIMUM_ANIMATIONS_PER_SKY = 8,
	MAXIMUM_SHADER_FUNCTIONS_PER_SKY = 8,
	k_maximum_lens_flares_per_sky = 64
};

/* ---------- types */

struct s_render_sky_globals
{
	real animation_states[MAXIMUM_ANIMATIONS_PER_SKY];
	bool node_matrices_valid;
	long node_matrix_count;
	real_matrix4x3 node_matrices[MAXIMUM_NODES_PER_SKY_MODEL];
};

/* ---------- globals */

static s_render_sky_globals render_sky_globals;

static profile_section profile_section_render_sky = { "render_sky", NONE, true };

/* ---------- private code */

/* so that the compiler does not warn about a variable that nothing reads; the name is a guess */

/* ---------- public code */

bool render_sky_visible(void)
{
	bool visible = render_sky_enabled && render.visible_sky_model && render.visible_sky_index != NONE && !render_debug_lost_camera();

	return visible;
}

real render_sky_get_scale(void)
{
	real scale = 1.0f;

	if (render_sky_visible())
	{
		s_sky_definition *sky = scenario_get_sky_definition((short)render.visible_sky_index, NULL);
		match_assert(THIS_FILE, 133, sky);

		scale = sky->render_model_scale;
	}

	return scale;
}
