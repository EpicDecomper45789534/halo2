#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render_layers.h"
#include "shaders/shaders.h"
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

/* ---------- prototypes */

void shader_add_bitmap_tag_index(long bitmap_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices);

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

void shader_add_bitmap_tag_index(long bitmap_index, long maximum_bitmap_count, long *bitmap_count, long *bitmap_indices)
{
	bool found = false;

	match_assert(THIS_FILE, 1322, bitmap_count);
	match_assert(THIS_FILE, 1323, bitmap_indices);

	for (long index = 0; index < *bitmap_count; index++)
	{
		if (bitmap_indices[index] == bitmap_index)
		{
			found = true;
			break;
		}
	}

	if (!found && *bitmap_count < maximum_bitmap_count)
	{
		bitmap_indices[*bitmap_count] = bitmap_index;
		*bitmap_count = *bitmap_count + 1;
	}
}

long shader_runtime_bitmap_type_from_texture_extern(long texture_extern)
{
	long bitmap_type = NONE;

	switch (texture_extern)
	{
	case _shader_texture_extern_none:
		bitmap_type = NONE;
		break;
	case _shader_texture_extern_vector_normalization:
		bitmap_type = _bitmap_type_cube_map;
		break;
	case _shader_texture_extern_bump_accumulation:
	case _shader_texture_extern_target_texture_accumulate:
	case _shader_texture_extern_utility_buffer:
	case _shader_texture_extern_target_frame_buffer:
	case _shader_texture_extern_target_z:
	case _shader_texture_extern_front_buffer:
	case _shader_texture_extern_target_shadow:
	case _shader_texture_extern_light_gel:
	case _shader_texture_extern_lightmap:
	case _shader_texture_extern_gradient_separate:
	case _shader_texture_extern_gradient_product:
	case _shader_texture_extern_hud_bitmap:
	case _shader_texture_extern_active_camo:
	case _shader_texture_extern_texture_camera:
	case _shader_texture_extern_water_reflection:
	case _shader_texture_extern_water_refraction:
	case _shader_texture_extern_auxiliary1:
	case _shader_texture_extern_auxiliary2:
	case _shader_texture_extern_particle_distortion:
	case _shader_texture_extern_convolution1:
	case _shader_texture_extern_convolution2:
	case _shader_texture_extern_active_camo_bump:
	case _shader_texture_extern_first_person_scope:
		bitmap_type = _bitmap_type_2d;
		break;
	case _shader_texture_extern_light_falloff:
	case _shader_texture_extern_shadow_buffer:
		bitmap_type = _bitmap_type_3d;
		break;
	case _shader_texture_extern_light_falloff_or_gel:
		match_vassert(THIS_FILE, 1386, false, "filthy hobbitses are eating the E3 light taco, bleeeach!!");
		__analysis_assume(false);
	default:
		match_unreachable(THIS_FILE, 1389);
	}

	return bitmap_type;
}
