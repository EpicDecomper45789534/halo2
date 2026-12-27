#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/xbox/rasterizer_xbox_fullscreen_passes.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_shadowbuffer.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_primitive.h"
#include "shaders/shader_definitions.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_layers.cpp"

/* ---------- types */

struct s_layer_settings
{
	long layer;
	long rasterizer_target;
	long clear_flags;
	pixel32 clear_color;
	real clear_z;
	byte clear_stencil;
	long profile;
	long stipple_mode;
	long scene_type;
};

struct s_render_layer_globals
{
	long current_render_layer;
	long scene_type;
	c_render_primitive_list *primitive_list;
};

/* ---------- prototypes */

static bool render_layer_lightmap(bool begin);
static bool render_layer_selfibloomination(bool begin);
static bool render_layer_fog(bool begin);

/* ---------- globals */

/* The layers that are drawn from the primitive list of their scene. Without the braces the compiler would use the
   value instead of the variable. */
static unsigned long const g_primitive_list_layers =
{
	FLAG(_render_layer_texaccum) |
	FLAG(_render_layer_overlay) |
	FLAG(_render_layer_lightmap_indirect) |
	FLAG(_render_layer_sh_prt) |
	FLAG(_render_layer_water_alpha) |
	FLAG(_render_layer_selfillumination) |
	FLAG(_render_layer_environment_map) |
	FLAG(_render_layer_shadow_buffer_generate) |
	FLAG(_render_layer_shadow_buffer_apply) |
	FLAG(_render_layer_lightaccum_diffuse) |
	FLAG(_render_layer_lightaccum_specular) |
	FLAG(_render_layer_lightaccum_albedo) |
	FLAG(_render_layer_transparent) |
	FLAG(_render_layer_fog) |
	FLAG(_render_layer_selfibloomination) |
	FLAG(_render_layer_active_camo) |
	FLAG(_render_layer_active_camo_stencil_modulate) |
	FLAG(_render_layer_decal) |
	FLAG(_render_layer_hologram) |
	FLAG(_render_layer_debug_view)
};

static s_layer_settings const g_layer_settings[k_number_of_render_layers] =
{
	{ _render_layer_none, NONE, 0, 0, 0.0f, 0, NONE, _rasterizer_stipple_mode_disabled, NONE },
	{ _render_layer_texaccum, _rasterizer_target_texture_accumulate, FLAG(_rasterizer_clear_target_bit), 0, 0.0f, 0, _rasterizer_profile_texture_accumulate, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_overlay, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_overlay, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_lightmap_indirect, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_lightmap, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_lightmap_specular, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_lightmap, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_sh_prt, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_sh_prt, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_water_alpha, NONE, FLAG(_rasterizer_clear_target_alpha_bit), 0, 0.0f, 0, _rasterizer_profile_water_alpha, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_selfillumination, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_selfillumination, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_environment_map, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_environment_map, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_stencil_shadows, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_stencil, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_shadow_casting },
	{ _render_layer_shadow_buffer_generate, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_shadow_buffer_generate, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_shadow_casting },
	{ _render_layer_shadow_buffer_apply, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_shadow_buffer, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_lit },
	{ _render_layer_lightaccum_diffuse, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_lightaccum_diffuse, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_lit },
	{ _render_layer_lightaccum_specular, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_lightaccum_specular, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_lit },
	{ _render_layer_lightaccum_albedo, _rasterizer_target_texture_accumulate, 0, 0, 0.0f, 0, _rasterizer_profile_lightaccum_albedo, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_lit },
	{ _render_layer_transparent, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_transparent, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_fog, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_fog, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_selfibloomination, NONE, FLAG(_rasterizer_clear_target_alpha_bit), 0, 0.0f, 0, _rasterizer_profile_bloomination, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_active_camo, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_transparent, _rasterizer_stipple_mode_enabled, _render_primitive_list_type_visible },
	{ _render_layer_active_camo_stencil_modulate, _rasterizer_target_z, 0, 0, 0.0f, 0, _rasterizer_profile_transparent, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_decal, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_overlay, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_hologram, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_transparent, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_error_report, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_error, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_debug_view, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_debug, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible },
	{ _render_layer_hud, NONE, 0, 0, 0.0f, 0, _rasterizer_profile_interface_overlay, _rasterizer_stipple_mode_disabled, _render_primitive_list_type_visible }
};

static char const *g_render_layer_names[k_number_of_render_layers] =
{
	"",
	"texaccum",
	"overlay",
	"lightmap",
	"",
	"sh prt",
	"water alpha",
	"selfillumination",
	"environment_map",
	"stencil_shadow",
	"shadow_buffer_generate",
	"shadow_buffer_apply",
	"lightaccum_diffuse",
	"lightaccum_specular",
	"lightaccum_albedo",
	"transparent",
	"fog",
	"selfibloomination",
	"active_camo",
	"active_camo_stencil",
	"decal",
	"hologram",
	"error_report",
	"",
	""
};

static s_render_layer_globals g_render_layer_globals = { _render_layer_none, NONE, NULL };
static unsigned long g_render_layer_enabled_bits = 0xffffffff;
static unsigned long g_render_layer_multisample_bits;

/* ---------- code */

bool get_layer_stipple_enabled(long layer_index)
{
	match_assert(THIS_FILE, 198, layer_index>=0 && layer_index<k_number_of_render_layers);

	return g_layer_settings[layer_index].stipple_mode == _rasterizer_stipple_mode_enabled;
}

bool render_layer_enabled_bits(long layer, unsigned long enabled_bits)
{
	match_assert(THIS_FILE, 617, layer>=0 && layer<k_number_of_render_layers);

	return TEST_BIT(enabled_bits, layer);
}

void render_layer_enable_bits(char const *render_layer_name, bool enable, unsigned long *enabled_bits)
{
	if (render_layer_name)
	{
		for (long layer = 0; layer < NUMBEROF(g_render_layer_names); layer++)
		{
			if (strstr(g_render_layer_names[layer], render_layer_name))
			{
				SET_BIT(*enabled_bits, layer, enable);
			}
		}
	}
}

void render_layer_enable_all_bits(bool enable, unsigned long *enabled_bits)
{
	*enabled_bits = enable ? 0xffffffff : 0;
}

bool render_layer_enabled(long layer)
{
	return render_layer_enabled_bits(layer, g_render_layer_enabled_bits);
}

void render_layer_enable(char const *render_layer_name, bool enable)
{
	render_layer_enable_bits(render_layer_name, enable, &g_render_layer_enabled_bits);
}

void render_layer_enable_all(bool enable)
{
	render_layer_enable_all_bits(enable, &g_render_layer_enabled_bits);
}

bool render_layer_multisampled(long layer)
{
	return render_layer_enabled_bits(layer, g_render_layer_multisample_bits);
}
