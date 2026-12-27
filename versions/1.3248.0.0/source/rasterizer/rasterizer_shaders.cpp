#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#ifndef TAG_BUILD
#include "interface/new_hud.h"
#endif
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/light_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_screen_effects.h"
#include "rasterizer/rasterizer_shaders.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario_fog.h"
#include "units/units.h"

/* ---------- constants */

/* What rasterizer_get_shader_value_extern can give a shader. */
enum e_shader_value_extern
{
	_shader_value_extern_none = 0,
	_shader_value_extern_unused2 = 2,
	_shader_value_extern_fog_planar_density,
	_shader_value_extern_fog_atmospheric_planar_blend,
	_shader_value_extern_fog_atmospheric_density = 10,
	_shader_value_extern_pad3_scale = 12,
	_shader_value_extern_pad_thai,
	_shader_value_extern_shadow_fade_clamped = 16,
	_shader_value_extern_shadow_fade,
	_shader_value_extern_fog_atmospheric_density_blended,
	_shader_value_extern_fog_planar_density_in_plane,
	_shader_value_extern_fog_planar_density_out_of_plane,
	_shader_value_extern_lightmap_specular_brightness,
	_shader_value_extern_lightmap_shadow_darkening,
	_shader_value_extern_lightmap_brightness,
	_shader_value_extern_render_fog_atmospheric_density,
	_shader_value_extern_render_fog_atmospheric_planar_blend,
	_shader_value_extern_render_fog_planar_density_blended,
	_shader_value_extern_render_fog_atmospheric_density_planar_blended,
	_shader_value_extern_render_fog_secondary_density,
	_shader_value_extern_render_fog_atmospheric_secondary_blend,
	_shader_value_extern_render_fog_secondary_density_blended,
	_shader_value_extern_render_fog_atmospheric_density_secondary_blended,
	_shader_value_extern_render_fog_sky_density,
	_shader_value_extern_render_fog_planar_density,
	_shader_value_extern_render_fog_planar_eye_density,
	_shader_value_extern_render_fog_planar_density_out_of_plane,
	_shader_value_extern_render_fog_planar_density_in_plane,
	_shader_value_extern_active_camo_amount,
	_shader_value_extern_unused38,
	_shader_value_extern_patchy_fog_offset,
	_shader_value_extern_hud_user_alpha,
	_shader_value_extern_screen_effect_input0,
	_shader_value_extern_screen_effect_input1
};

/* What rasterizer_get_shader_color_extern can give a shader. Directions are colors as well. */
enum e_shader_color_extern
{
	_shader_color_extern_camera_forward = 0,
	_shader_color_extern_change_color_primary = 3,
	_shader_color_extern_change_color_secondary,
	_shader_color_extern_light_diffuse,
	_shader_color_extern_light_specular,
	_shader_color_extern_lightmap_direct_direction = 14,
	_shader_color_extern_lightmap_direct_color,
	_shader_color_extern_lightmap_indirect_direction,
	_shader_color_extern_lightmap_indirect_color,
	_shader_color_extern_fog_atmospheric_color,
	_shader_color_extern_fog_planar_color,
	_shader_color_extern_change_color_tertiary = 21,
	_shader_color_extern_change_color_quaternary,
	_shader_color_extern_lightmap_specular_color,
	_shader_color_extern_lightmap_ambient_color,
	_shader_color_extern_render_fog_atmospheric_color,
	_shader_color_extern_render_fog_atmospheric_color_scaled,
	_shader_color_extern_render_fog_secondary_color,
	_shader_color_extern_render_fog_secondary_color_scaled,
	_shader_color_extern_render_fog_sky_color,
	_shader_color_extern_render_fog_sky_color_scaled,
	_shader_color_extern_render_fog_planar_color,
	_shader_color_extern_render_fog_planar_color_scaled,
	_shader_color_extern_hud_primary_color,
	_shader_color_extern_hud_secondary_color,
	_shader_color_extern_lightmap_specular_color_half,
	_shader_color_extern_hud_color0,
	_shader_color_extern_hud_color1,
	_shader_color_extern_hud_color2,
	_shader_color_extern_hud_color3,
	_shader_color_extern_active_camo_amount,
	_shader_color_extern_patchy_fog_plane
};

/* What rasterizer_get_shader_switch_extern can give a shader. */
enum e_shader_switch_extern
{
	_shader_switch_extern_light_overbrighten_scale = 0,
	_shader_switch_extern_light_overbrighten_scale2,
	_shader_switch_extern_light_diffuse_contrast,
	_shader_switch_extern_light_specular_mask,
	_shader_switch_extern_shader_specular_type,
	_shader_switch_extern_shader_lightmap_type,
	_shader_switch_extern_light_specular_enabled,
	_shader_switch_extern_light_has_specular
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_shaders.cpp"

/* ---------- prototypes */

static real get_active_camo_amount(long object_index);

/* ---------- code */

long rasterizer_get_shader_switch_extern(long extern_index, unsigned long available_layer_flags)
{
	long result = 0;

	switch (extern_index)
	{
	case _shader_switch_extern_light_overbrighten_scale:
	case _shader_switch_extern_light_overbrighten_scale2:
		result = global_rasterizer_state.light.overbrighten_scale;
		break;
	case _shader_switch_extern_light_diffuse_contrast:
		result = global_rasterizer_state.light.definition->falloff.diffuse_contrast;
		break;
	case _shader_switch_extern_light_specular_mask:
		result = global_rasterizer_state.light.definition->gel.specular_mask;
		break;
	case _shader_switch_extern_shader_specular_type:
		result = global_rasterizer_state.shader_specular_type;
		break;
	case _shader_switch_extern_shader_lightmap_type:
		result = global_rasterizer_state.shader_lightmap_type;
		break;
	case _shader_switch_extern_light_specular_enabled:
		result = !TEST_BIT(global_rasterizer_state.light.definition->flags, _light_no_specular_bit) && global_render_light_get_flag(_global_render_light_has_specular_bit) && TEST_BIT(available_layer_flags, _render_layer_lightaccum_specular);
		break;
	case _shader_switch_extern_light_has_specular:
		result = !TEST_BIT(global_rasterizer_state.light.definition->flags, _light_no_specular_bit);
		break;
	default:
		match_unreachable(THIS_FILE, 561);
		break;
	}

	match_assert(THIS_FILE, 564, result>=0);

	return result;
}
