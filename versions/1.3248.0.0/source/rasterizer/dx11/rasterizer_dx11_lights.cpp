#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_lights.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit_new.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render_layers.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "rasterizer_dx11_constants.h"

/* ---------- constants */

enum
{
	VSH_CONSTANTS__LIGHT_START_INDEX = 31
};

/* ---------- public code */

void rasterizer_light_submit(void)
{
	rasterizer_debug_string_reset();
	rasterizer_shader_signal_new_light();
	g_vertex_shader_constants.set(VSH_CONSTANTS__LIGHT_START_INDEX, global_rasterizer_state.light.vertex_shader_constants, NUMBEROF(global_rasterizer_state.light.vertex_shader_constants));

	if (global_rasterizer_state.light.definition->shader.index != NONE &&
		global_rasterizer_state.light.definition->shader.index != 0 &&
		global_rasterizer_state.light.definition->shader.group_tag == SHADER_DEFINITION_TAG)
	{
		global_rasterizer_state.light_rendering_shader = true;
		rasterizer_shader_signal_new_extern_info(NULL);
		rasterizer_shader_submit_and_render_to_target(global_rasterizer_state.light.definition->shader.index, _render_layer_texaccum, NONE, 0, _rasterizer_target_auxiliary1, true);
		global_rasterizer_state.light_rendering_shader = false;
	}
}
