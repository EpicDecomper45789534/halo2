#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render_layers.h"
#include "shaders/shaders.h"
#ifdef TAG_BUILD
#include "shaders/pixel_shader_processing/pixel_shader_builder.h"
#endif
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\shaders\\shaders.cpp"

enum e_shader_component
{
	_shader_component_x_bit = 0,
	_shader_component_y_bit,
	_shader_component_z_bit,
	_shader_component_w_bit,
	k_shader_component_count
};

/* ---------- code */

long shader_postprocess_layer_to_render_layer(long postprocess_layer)
{
	long render_layer = NONE;

	switch (postprocess_layer)
	{
	case _shader_postprocess_layer_texture_accumulate: render_layer = _render_layer_texaccum; break;
	case _shader_postprocess_layer_environment_map: render_layer = _render_layer_environment_map; break;
	case _shader_postprocess_layer_self_illumination: render_layer = _render_layer_selfillumination; break;
	case _shader_postprocess_layer_overlay: render_layer = _render_layer_overlay; break;
	case _shader_postprocess_layer_transparent: render_layer = _render_layer_transparent; break;
	case _shader_postprocess_layer_lightmap_indirect: render_layer = _render_layer_lightmap_indirect; break;
	case _shader_postprocess_layer_spherical_harmonics_prt: render_layer = _render_layer_sh_prt; break;
	case _shader_postprocess_layer_water_edge_blend: render_layer = _render_layer_water_alpha; break;
	case _shader_postprocess_layer_diffuse: render_layer = _render_layer_lightaccum_diffuse; break;
	case _shader_postprocess_layer_specular: render_layer = _render_layer_lightaccum_specular; break;
	case _shader_postprocess_layer_light_albedo: render_layer = _render_layer_lightaccum_albedo; break;
	case _shader_postprocess_layer_shadow_generate: render_layer = _render_layer_shadow_buffer_generate; break;
	case _shader_postprocess_layer_shadow_apply: render_layer = _render_layer_shadow_buffer_apply; break;
	case _shader_postprocess_layer_boom: render_layer = _render_layer_selfibloomination; break;
	case _shader_postprocess_layer_fog: render_layer = _render_layer_fog; break;
	case _shader_postprocess_layer_active_camo: render_layer = _render_layer_active_camo; break;
	case _shader_postprocess_layer_active_camo_stencil_modulate: render_layer = _render_layer_active_camo_stencil_modulate; break;
	case _shader_postprocess_layer_decal: render_layer = _render_layer_decal; break;
	case _shader_postprocess_layer_hologram: render_layer = _render_layer_hologram; break;
	default: match_unreachable(THIS_FILE, 105);
	}

	return render_layer;
}

#ifdef TAG_BUILD

/* The tags are loaded only for the answer. */

#endif
