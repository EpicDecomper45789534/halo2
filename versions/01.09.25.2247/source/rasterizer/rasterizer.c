/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox.h"
#include "models/model_definitions.h"
#include "physics/collisions.h"
#include "physics/collision_usage.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer.c"

enum
{
	MAXIMUM_DEBUG_MODEL_VERTICES = 2048,
	MAXIMUM_DEBUG_MODEL_VERTEX_INDICES = 12
};

enum
{
	_triangle_buffer_type_triangle_list = 0,
	_triangle_buffer_type_precompiled_strip
};

/* ---------- types */

struct debug_model_vertex
{
	real_point3d position;
	short strip_indices[MAXIMUM_DEBUG_MODEL_VERTEX_INDICES];
	short vertex_indices[MAXIMUM_DEBUG_MODEL_VERTEX_INDICES];
	byte strip_index_count;
	byte vertex_index_count;
};

/* ---------- globals */

struct rasterizer_global_defaults const rasterizer_global_defaults = { 0.0625f, 1024.0f, 0.01171875f, 1024.0f };

struct rasterizer_globals rasterizer_globals =
{
	FALSE, 0, { 0 }, { 0 }, { 0 }, 0, 0,
	768, 0, FALSE, TRUE, FALSE, 0,
	0.0625f, 1024.0f, 0.01171875f, 1024.0f
};

struct rasterizer_debug_options rasterizer_debug_options;

real_argb_color *global_rasterizer_model_ambient_reflection_tint;

static long debug_model_object_index;

/* ---------- public code */

boolean rasterizer_initialize(void)
{
	global_rasterizer_model_ambient_reflection_tint = game_state_malloc("rasterizer model ambient reflection tint", NULL, sizeof(real_argb_color));
	match_assert(THIS_FILE, 289, global_rasterizer_model_ambient_reflection_tint);

	return _rasterizer_initialize();
}

void rasterizer_reset_state(void)
{
	_rasterizer_reset_state();
}

void rasterizer_frame_begin(struct rasterizer_frame_begin_parameters const *parameters)
{
	if (rasterizer_debug_options.draw_environment <= 1)
	{
		rasterizer_debug_options.draw_environment_fog_screen =
			rasterizer_debug_options.draw_environment_lightmaps =
			rasterizer_debug_options.draw_environment_diffuse_lights =
			rasterizer_debug_options.draw_environment_shadows =
			rasterizer_debug_options.draw_environment_textures =
			rasterizer_debug_options.draw_environment_decals =
			rasterizer_debug_options.draw_environment_specular_lights =
			rasterizer_debug_options.draw_environment_specular_lightmaps =
			rasterizer_debug_options.draw_environment_reflection_lightmap_masks =
			rasterizer_debug_options.draw_environment_reflection_mirrors =
			rasterizer_debug_options.draw_environment_reflections =
			rasterizer_debug_options.draw_environment_transparent_geometry =
			rasterizer_debug_options.draw_environment_fog = rasterizer_debug_options.draw_environment;
		rasterizer_debug_options.draw_environment = 2;
	}

	if (rasterizer_globals.z_near == 0.0f)
	{
		rasterizer_globals.z_near = rasterizer_global_defaults.z_near;
	}
	if (rasterizer_globals.z_far == 0.0f)
	{
		rasterizer_globals.z_far = rasterizer_global_defaults.z_far;
	}
	if (rasterizer_globals.z_near_first_person == 0.0f)
	{
		rasterizer_globals.z_near_first_person = rasterizer_global_defaults.z_near_first_person;
	}
	if (rasterizer_globals.z_far_first_person == 0.0f)
	{
		rasterizer_globals.z_far_first_person = rasterizer_global_defaults.z_far_first_person;
	}

	_rasterizer_frame_begin(parameters);
}

void rasterizer_windows_begin(void)
{
	_rasterizer_windows_begin();
}

boolean rasterizer_window_begin(struct rasterizer_window_begin_parameters const *parameters)
{
	return _rasterizer_window_begin(parameters);
}

void rasterizer_window_get_fog(struct render_fog *fog)
{
	_rasterizer_window_get_fog(fog);
}

void rasterizer_window_set_fog(struct render_fog const *fog)
{
	_rasterizer_window_set_fog(fog);
}

void rasterizer_window_end(void)
{
	_rasterizer_window_end();
}

void rasterizer_windows_end(void)
{
	_rasterizer_windows_end();
}

void rasterizer_frame_end(void)
{
	_rasterizer_frame_end();
}

void rasterizer_present(struct bitmap_data *screenshot_bitmap, long unknown)
{
	_rasterizer_present(screenshot_bitmap, unknown);
}

void rasterizer_dispose(void)
{
	_rasterizer_dispose();
}

void rasterizer_set_vblank_callback(void (__cdecl *callback)(void const *))
{
	_rasterizer_set_vblank_callback(callback);
}

void rasterizer_profile_enable(boolean enable)
{
	_rasterizer_profile_enable(enable);
}

long rasterizer_dynamic_triangles_new(long count)
{
	return _rasterizer_dynamic_triangles_new(count);
}

struct rasterizer_triangle *rasterizer_dynamic_triangles_lock(long dynamic_triangle_buffer_index)
{
	return _rasterizer_dynamic_triangles_lock(dynamic_triangle_buffer_index);
}

void rasterizer_dynamic_triangles_unlock(long dynamic_triangle_buffer_index)
{
	_rasterizer_dynamic_triangles_unlock(dynamic_triangle_buffer_index);
}

void rasterizer_dynamic_triangles_delete(long dynamic_triangle_buffer_index)
{
	_rasterizer_dynamic_triangles_delete(dynamic_triangle_buffer_index);
}

long rasterizer_dynamic_vertices_new(short type, long count)
{
	return _rasterizer_dynamic_vertices_new(type, count);
}

short rasterizer_dynamic_vertices_get_type(long dynamic_vertex_buffer_index)
{
	return _rasterizer_dynamic_vertices_get_type(dynamic_vertex_buffer_index);
}

void *rasterizer_dynamic_vertices_lock(long dynamic_vertex_buffer_index)
{
	return _rasterizer_dynamic_vertices_lock(dynamic_vertex_buffer_index);
}

void rasterizer_dynamic_vertices_unlock(long dynamic_vertex_buffer_index)
{
	_rasterizer_dynamic_vertices_unlock(dynamic_vertex_buffer_index);
}

void rasterizer_dynamic_vertices_delete(long dynamic_vertex_buffer_index)
{
	_rasterizer_dynamic_vertices_delete(dynamic_vertex_buffer_index);
}

void rasterizer_debug_immediate_begin(void)
{
	_rasterizer_debug_immediate_begin();
}

void rasterizer_debug_immediate_line(real_point3d const *p0, real_point3d const *p1, real_rgb_color const *color0, real_rgb_color const *color1)
{
	_rasterizer_debug_immediate_line(p0, p1, color0, color1);
}

void rasterizer_debug_immediate_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_rgb_color const *color0, real_rgb_color const *color1, real_rgb_color const *color2)
{
	_rasterizer_debug_immediate_triangle(p0, p1, p2, color0, color1, color2);
}

void rasterizer_debug_immediate_end(void)
{
	_rasterizer_debug_immediate_end();
}

void rasterizer_debug_immediate_begin_screenspace(void)
{
	_rasterizer_debug_immediate_begin_screenspace();
}

void rasterizer_debug_immediate_line_screenspace(point2d const *p0, point2d const *p1, real_rgb_color const *color0, real_rgb_color const *color1)
{
	_rasterizer_debug_immediate_line_screenspace(p0, p1, color0, color1);
}

void rasterizer_debug_immediate_linestrip_screenspace(point2d const *points, short point_count, real_rgb_color const *color)
{
	_rasterizer_debug_immediate_linestrip_screenspace(points, point_count, color);
}

void rasterizer_debug_immediate_end_screenspace(void)
{
	_rasterizer_debug_immediate_end_screenspace();
}

void rasterizer_decals_initialize(void)
{
	_rasterizer_decals_initialize();
}

void rasterizer_decals_update_function_pointers(void)
{
	_rasterizer_decals_update_function_pointers();
}

void rasterizer_decals_initialize_for_new_map(void)
{
	_rasterizer_decals_initialize_for_new_map();
}

void rasterizer_decals_dispose_from_old_map(void)
{
	_rasterizer_decals_dispose_from_old_map();
}

void rasterizer_decals_flush(void)
{
	_rasterizer_decals_flush();
}

void rasterizer_decals_dispose(void)
{
	_rasterizer_decals_dispose();
}

long rasterizer_decal_vertices_new(long cache_size)
{
	return _rasterizer_decal_vertices_new(cache_size);
}

void *rasterizer_decal_vertices_lock(long cache_index, long cache_size)
{
	return _rasterizer_decal_vertices_lock(cache_index, cache_size);
}

void rasterizer_decal_vertices_unlock(void)
{
	_rasterizer_decal_vertices_unlock();
}

void rasterizer_decal_vertices_delete(long cache_index)
{
	_rasterizer_decal_vertices_delete(cache_index);
}

void rasterizer_decals_begin(long layer)
{
	_rasterizer_decals_begin(layer);
}

void rasterizer_decals_draw(short cluster_index)
{
	_rasterizer_decals_draw(cluster_index);
}

void rasterizer_decals_end(void)
{
	_rasterizer_decals_end();
}

void rasterizer_detail_objects_begin(void)
{
	_rasterizer_detail_objects_begin();
}

void rasterizer_detail_objects_rebuild_vertices(struct detail_object_view_data const *detail_object_view_data)
{
	_rasterizer_detail_objects_rebuild_vertices(detail_object_view_data);
}

void rasterizer_detail_objects_draw(struct detail_object_view_data const *detail_object_view_data)
{
	_rasterizer_detail_objects_draw(detail_object_view_data);
}

void rasterizer_detail_objects_end(void)
{
	_rasterizer_detail_objects_end();
}

void rasterizer_screen_effect(struct rasterizer_screen_effect_parameters const *parameters)
{
	_rasterizer_screen_effect(parameters);
}

void rasterizer_screen_flash(void)
{
	_rasterizer_screen_flash();
}

boolean rasterizer_model_begin(struct rasterizer_model_begin_parameters const *parameters, boolean first_person)
{
	return _rasterizer_model_begin(parameters, first_person);
}

void rasterizer_model_draw(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer, long dynamic_triangle_buffer_index, long triangle_count, struct vertex_buffer const *vertex_buffer, long dynamic_vertex_buffer_index)
{
	_rasterizer_model_draw(shader, shader_permutation_index, triangle_buffer, dynamic_triangle_buffer_index, triangle_count, vertex_buffer, dynamic_vertex_buffer_index);
}

struct transparent_geometry_group *rasterizer_model_transparent_geometry_submit(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer, long dynamic_triangle_buffer_index, long triangle_count, struct vertex_buffer const *vertex_buffer, long dynamic_vertex_buffer_index, real_point3d const *centroid, struct render_sort_filth *sort_filth)
{
	return _rasterizer_model_transparent_geometry_submit(shader, shader_permutation_index, triangle_buffer, dynamic_triangle_buffer_index, triangle_count, vertex_buffer, dynamic_vertex_buffer_index, centroid, sort_filth);
}

void rasterizer_model_end(void)
{
	_rasterizer_model_end();
}

void rasterizer_models_end(void)
{
	_rasterizer_models_end();
}

void rasterizer_environment_lightmaps_begin(void)
{
	_rasterizer_environment_lightmaps_begin();
}

void rasterizer_environment_lightmap_begin(struct bitmap_data const *lightmap)
{
	_rasterizer_environment_lightmap_begin(lightmap);
}

void rasterizer_environment_lightmap_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffers)
{
	_rasterizer_environment_lightmap_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffers);
}

void rasterizer_environment_lightmap_end(void)
{
	_rasterizer_environment_lightmap_end();
}

void rasterizer_environment_lightmaps_end(void)
{
	_rasterizer_environment_lightmaps_end();
}

void rasterizer_environment_diffuse_lights_begin(void)
{
	_rasterizer_environment_diffuse_lights_begin();
}

void rasterizer_environment_diffuse_light_begin(long light_index)
{
	_rasterizer_environment_diffuse_light_begin(light_index);
}

void rasterizer_environment_diffuse_light_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_diffuse_light_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_diffuse_light_end(void)
{
	_rasterizer_environment_diffuse_light_end();
}

void rasterizer_environment_diffuse_lights_end(void)
{
	_rasterizer_environment_diffuse_lights_end();
}

void rasterizer_environment_shadows_begin(void)
{
	_rasterizer_environment_shadows_begin();
}

boolean rasterizer_environment_shadow_begin(long object_index, real_matrix4x3 const *shadow_matrix, real_rgb_color const *shadow_color, real object_bounding_radius, real *shadow_volume_bounding_radius)
{
	return _rasterizer_environment_shadow_begin(object_index, shadow_matrix, shadow_color, object_bounding_radius, shadow_volume_bounding_radius);
}

void rasterizer_environment_shadow_model_begin(struct rasterizer_model_begin_parameters const *parameters)
{
	_rasterizer_environment_shadow_model_begin(parameters);
}

void rasterizer_environment_shadow_model_draw(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_shadow_model_draw(shader, shader_permutation_index, triangle_buffer, vertex_buffer);
}

void rasterizer_environment_shadow_model_end(void)
{
	_rasterizer_environment_shadow_model_end();
}

void rasterizer_environment_shadow_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_shadow_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_shadow_end(void)
{
	_rasterizer_environment_shadow_end();
}

void rasterizer_environment_shadows_end(void)
{
	_rasterizer_environment_shadows_end();
}

void rasterizer_environment_diffuse_textures_begin(void)
{
	_rasterizer_environment_diffuse_textures_begin();
}

void rasterizer_environment_diffuse_texture_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_diffuse_texture_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_diffuse_textures_end(void)
{
	_rasterizer_environment_diffuse_textures_end();
}

void rasterizer_environment_specular_lights_begin(void)
{
	_rasterizer_environment_specular_lights_begin();
}

void rasterizer_environment_specular_light_begin(long light_index)
{
	_rasterizer_environment_specular_light_begin(light_index);
}

void rasterizer_environment_specular_light_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_specular_light_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_specular_light_end(void)
{
	_rasterizer_environment_specular_light_end();
}

void rasterizer_environment_specular_lights_end(void)
{
	_rasterizer_environment_specular_lights_end();
}

void rasterizer_environment_specular_lightmaps_begin(void)
{
	_rasterizer_environment_specular_lightmaps_begin();
}

void rasterizer_environment_specular_lightmap_begin(struct bitmap_data const *lightmap)
{
	_rasterizer_environment_specular_lightmap_begin(lightmap);
}

void rasterizer_environment_specular_lightmap_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_specular_lightmap_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_specular_lightmap_end(void)
{
	_rasterizer_environment_specular_lightmap_end();
}

void rasterizer_environment_specular_lightmaps_end(void)
{
	_rasterizer_environment_specular_lightmaps_end();
}

void rasterizer_environment_reflection_lightmap_masks_begin(void)
{
	_rasterizer_environment_reflection_lightmap_masks_begin();
}

void rasterizer_environment_reflection_lightmap_mask_begin(struct bitmap_data const *lightmap)
{
	_rasterizer_environment_reflection_lightmap_mask_begin(lightmap);
}

void rasterizer_environment_reflection_lightmap_mask_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_reflection_lightmap_mask_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_reflection_lightmap_mask_end(void)
{
	_rasterizer_environment_reflection_lightmap_mask_end();
}

void rasterizer_environment_reflection_lightmap_masks_end(void)
{
	_rasterizer_environment_reflection_lightmap_masks_end();
}

void rasterizer_environment_reflection_mirrors_begin(void)
{
	_rasterizer_environment_reflection_mirrors_begin();
}

void rasterizer_environment_reflection_mirror_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_reflection_mirror_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_reflection_mirrors_end(void)
{
	_rasterizer_environment_reflection_mirrors_end();
}

void rasterizer_environment_reflections_begin(void)
{
	_rasterizer_environment_reflections_begin();
}

void rasterizer_environment_reflection_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_reflection_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_reflections_end(void)
{
	_rasterizer_environment_reflections_end();
}

void rasterizer_environment_transparent_geometry_begin(void)
{
	_rasterizer_environment_transparent_geometry_begin();
}

void rasterizer_environment_transparent_geometry_submit(struct shader const *shader, short shader_permutation_index, struct bitmap_data const *lightmap, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffers, real_point3d const *centroid, real_plane3d const *plane, real_vector3d const *offset, struct render_lighting const *render_lighting, unsigned long geometry_flags)
{
	_rasterizer_environment_transparent_geometry_submit(shader, shader_permutation_index, lightmap, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffers, centroid, plane, offset, render_lighting, geometry_flags);
}

void rasterizer_environment_transparent_geometry_end(void)
{
	_rasterizer_environment_transparent_geometry_end();
}

void rasterizer_environment_fog_begin(void)
{
	_rasterizer_environment_fog_begin();
}

void rasterizer_environment_fog_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_fog_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_fog_end(void)
{
	_rasterizer_environment_fog_end();
}

void rasterizer_environment_fog_screen_wind_get_vector(short window_index, real scale, real_vector3d *result)
{
	_rasterizer_environment_fog_screen_wind_get_vector(window_index, scale, result);
}

void rasterizer_environment_fog_screen_begin(short window_index)
{
	_rasterizer_environment_fog_screen_begin(window_index);
}

void rasterizer_environment_fog_screen_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer)
{
	_rasterizer_environment_fog_screen_draw(shader, shader_permutation_index, dynamic_triangle_buffer_index, first_triangle_index, triangle_count, vertex_buffer);
}

void rasterizer_environment_fog_screen_end(void)
{
	_rasterizer_environment_fog_screen_end();
}

void rasterizer_hud_begin(void)
{
	_rasterizer_hud_begin();
}

void rasterizer_hud_end(void)
{
	_rasterizer_hud_end();
}

void rasterizer_dynamic_unlit_geometry_draw(struct shader const *shader, struct bitmap_data const *primary_map, struct render_animation const *animation, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags)
{
	_rasterizer_dynamic_unlit_geometry_draw(shader, primary_map, animation, dynamic_triangle_buffer_index, dynamic_vertex_buffer_index, triangle_count, centroid, geometry_flags);
}

void rasterizer_dynamic_lit_geometry_draw(struct shader const *shader, struct bitmap_data const *primary_map, struct render_animation const *animation, struct render_lighting const *lighting, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags)
{
	_rasterizer_dynamic_lit_geometry_draw(shader, primary_map, animation, lighting, dynamic_triangle_buffer_index, dynamic_vertex_buffer_index, triangle_count, centroid, geometry_flags);
}

void rasterizer_dynamic_screen_geometry_draw(struct rasterizer_dynamic_screen_geometry_parameters const *parameters, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count)
{
	_rasterizer_dynamic_screen_geometry_draw(parameters, dynamic_triangle_buffer_index, dynamic_vertex_buffer_index, triangle_count);
}

void rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(struct rasterizer_dynamic_screen_geometry_parameters *base, struct rasterizer_dynamic_screen_geometry_parameters const *multitexture_parameters)
{
	_rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(base, multitexture_parameters);
}

void rasterizer_psuedo_dynamic_screen_quad_draw(struct rasterizer_dynamic_screen_geometry_parameters *parameters, struct dynamic_screen_vertex *vertices)
{
	_rasterizer_psuedo_dynamic_screen_quad_draw(parameters, vertices);
}

void rasterizer_widget_submit(long object_index, long widget_index, real_point3d const *centroid, void (*render_proc)(long, long))
{
	_rasterizer_widget_submit(object_index, widget_index, centroid, render_proc);
}

void rasterizer_widget_begin(short type, word flags)
{
	_rasterizer_widget_begin(type, flags);
}

boolean rasterizer_widget_set_texture(short stage_index, long bitmap_group_index, short sequence_index)
{
	return _rasterizer_widget_set_texture(stage_index, bitmap_group_index, sequence_index);
}

void rasterizer_widget_set_tint_factor(real tint_factor)
{
	_rasterizer_widget_set_tint_factor(tint_factor);
}

void rasterizer_widget_set_zbuffer_enable(boolean zbuffer_enable)
{
	_rasterizer_widget_set_zbuffer_enable(zbuffer_enable);
}

void rasterizer_widget_draw_sprite2d(real_point2d const *point, real radius, real_vector2d const *scale, real_vector2d const *texture_size, real rotation, pixel32 color)
{
	_rasterizer_widget_draw_sprite2d(point, radius, scale, texture_size, rotation, color);
}

void rasterizer_widget_draw_sprite3d(real_point3d const *point, real radius, real_vector2d const *scale, real rotation, pixel32 color)
{
	_rasterizer_widget_draw_sprite3d(point, radius, scale, rotation, color);
}

void rasterizer_widget_end(void)
{
	_rasterizer_widget_end();
}

long rasterizer_widget_submit_occlusion_test(real_point3d const *point, real radius, long index)
{
	return _rasterizer_widget_submit_occlusion_test(point, radius, index);
}

long rasterizer_widget_get_occlusion_test_result(long index)
{
	return _rasterizer_widget_get_occlusion_test_result(index);
}

void rasterizer_hud_motion_sensor_blip_begin(void)
{
	_rasterizer_hud_motion_sensor_blip_begin();
}

void rasterizer_hud_motion_sensor_blip_draw(real_point2d const *blip_position, real fade, real radius, real_rgb_color const *blip_color, boolean custom)
{
	_rasterizer_hud_motion_sensor_blip_draw(blip_position, fade, radius, blip_color, custom);
}

void rasterizer_hud_motion_sensor_blip_end(real_point2d const *center_point, real theta)
{
	_rasterizer_hud_motion_sensor_blip_end(center_point, theta);
}

void rasterizer_debug_immediate_point(real_point3d const *point, real size, real_rgb_color const *color)
{
	real_point3d p0;
	real_point3d p1;

	size *= 0.5f;

	set_real_point3d(&p0, point->x - size, point->y, point->z);
	set_real_point3d(&p1, point->x + size, point->y, point->z);
	_rasterizer_debug_immediate_line(&p0, &p1, color, color);

	set_real_point3d(&p0, point->x, point->y - size, point->z);
	set_real_point3d(&p1, point->x, point->y + size, point->z);
	_rasterizer_debug_immediate_line(&p0, &p1, color, color);

	set_real_point3d(&p0, point->x, point->y, point->z - size);
	set_real_point3d(&p1, point->x, point->y, point->z + size);
	_rasterizer_debug_immediate_line(&p0, &p1, color, color);
}

void rasterizer_debug_immediate_vector(real_point3d const *point, real_vector3d const *vector, real scale, real_rgb_color const *color)
{
	real_point3d end;

	point_from_line3d(point, vector, scale, &end);
	_rasterizer_debug_immediate_line(point, &end, color, color);
}

void rasterizer_models_begin(boolean first_person)
{
#ifdef DEBUG
	if (!first_person)
	{
		struct collision_result collision;
		real_vector3d vector;

		collision_log_begin_user(THIS_FILE, 740, _collision_user_debugging);

		scale_vector3d(&global_window_parameters.camera.forward, 10000.0f, &vector);
		if (collision_test_vector(0xfff80, &global_window_parameters.camera.position, &vector, render.local_player_index, &collision))
		{
			debug_model_object_index = collision.object_index;
		}

		collision_log_end_user(THIS_FILE, 756);
	}
	else
	{
		debug_model_object_index = NONE;
	}
#endif

	_rasterizer_models_begin(first_person);
}

void rasterizer_debug_model_vertices(long object_index, struct render_skinning const *skinning, struct model_geometry_part const *part)
{
#ifdef DEBUG
	struct debug_model_vertex vertices[MAXIMUM_DEBUG_MODEL_VERTICES];
	long vertex_count;
	long nearest_index;
	real nearest_distance;
	short strip_index;
	long index;

	match_assert(THIS_FILE, 830, part);

	if (rasterizer_debug_options.debug_model_vertices_enabled && object_index == debug_model_object_index)
	{
		vertex_count = 0;
		nearest_index = NONE;

		match_assert(THIS_FILE, 857, part->triangle_buffer.type==_triangle_buffer_type_precompiled_strip);

		for (strip_index = 0; strip_index < part->triangle_buffer.count + 2; strip_index++)
		{
			word vertex_index = ((word const *)part->triangles.address)[strip_index];
			struct model_vertex_compressed const *vertex = &((struct model_vertex_compressed const *)part->compressed_vertices.address)[vertex_index];
			short node_index0 = (char)vertex->nodes[0] / 3;
			real node_weight0 = vertex->weights[0] * (1.0f / SHORT_MAX);
			short node_index1 = (char)vertex->nodes[1] / 3;
			real node_weight1 = 1.0f - node_weight0;
			real_point3d point0;
			real_vector3d normal0;
			real_point3d point1;
			real_vector3d normal1;
			real_vector3d compressed_normal;
			real_point3d point;
			real_vector3d normal;

			set_real_point3d(&point0, 0.0f, 0.0f, 0.0f);
			set_real_vector3d(&normal0, 0.0f, 0.0f, 0.0f);
			set_real_point3d(&point1, 0.0f, 0.0f, 0.0f);
			set_real_vector3d(&normal1, 0.0f, 0.0f, 0.0f);
			compressed_normal = uncompress_int32_to_real_vector3d(vertex->normal);

			match_assert(THIS_FILE, 878, node_index0<skinning->node_matrix_count);
			match_assert(THIS_FILE, 879, node_index1<skinning->node_matrix_count);
			match_assert(THIS_FILE, 880, node_weight0>=0.0f && node_weight0<=1.0f);

			if (node_index0 >= 0)
			{
				matrix4x3_transform_point(&skinning->node_matrices[node_index0], &vertex->position, &point0);
				matrix4x3_transform_vector(&skinning->node_matrices[node_index0], &compressed_normal, &normal0);
			}
			if (node_index1 >= 0)
			{
				matrix4x3_transform_point(&skinning->node_matrices[node_index1], &vertex->position, &point1);
				matrix4x3_transform_vector(&skinning->node_matrices[node_index1], &compressed_normal, &normal1);
			}

			point.x = point0.x * node_weight0 + point1.x * node_weight1;
			point.y = point0.y * node_weight0 + point1.y * node_weight1;
			point.z = point0.z * node_weight0 + point1.z * node_weight1;
			normal.i = normal0.i * node_weight0 + normal1.i * node_weight1;
			normal.j = normal0.j * node_weight0 + normal1.j * node_weight1;
			normal.k = normal0.k * node_weight0 + normal1.k * node_weight1;
			normalize3d(&normal);

			for (index = 0; index < vertex_count; index++)
			{
				struct debug_model_vertex *debug_vertex = &vertices[index];

				if (point.x == debug_vertex->position.x && point.y == debug_vertex->position.y && point.z == debug_vertex->position.z)
				{
					short i;

					if (debug_vertex->strip_index_count < MAXIMUM_DEBUG_MODEL_VERTEX_INDICES)
					{
						for (i = 0; i < debug_vertex->strip_index_count; i++)
						{
							if (debug_vertex->strip_indices[i] == strip_index)
							{
								break;
							}
						}
						if (i == debug_vertex->strip_index_count)
						{
							debug_vertex->strip_indices[debug_vertex->strip_index_count++] = strip_index;
						}
					}
					if (debug_vertex->vertex_index_count < MAXIMUM_DEBUG_MODEL_VERTEX_INDICES)
					{
						for (i = 0; i < debug_vertex->vertex_index_count; i++)
						{
							if (debug_vertex->vertex_indices[i] == vertex_index)
							{
								break;
							}
						}
						if (i == debug_vertex->vertex_index_count)
						{
							debug_vertex->vertex_indices[debug_vertex->vertex_index_count++] = vertex_index;
						}
					}
					break;
				}
			}

			if (index == vertex_count && vertex_count < MAXIMUM_DEBUG_MODEL_VERTICES)
			{
				struct debug_model_vertex *debug_vertex = &vertices[vertex_count];
				real_vector3d direction;
				real distance;

				debug_vertex->position = point;
				vector_from_points3d(&global_window_parameters.camera.position, &point, &direction);
				debug_vertex->strip_indices[0] = strip_index;
				debug_vertex->vertex_indices[0] = vertex_index;
				debug_vertex->strip_index_count = 1;
				debug_vertex->vertex_index_count = 1;
				normalize3d(&direction);
				distance = dot_product3d(&global_window_parameters.camera.forward, &direction);
				if (dot_product3d(&direction, &normal) < 0.0f && (nearest_distance < distance || nearest_distance == -1.0f))
				{
					nearest_index = index;
					nearest_distance = distance;
				}
				vertex_count++;
			}
		}

		for (index = 0; index < vertex_count; index++)
		{
			struct debug_model_vertex *debug_vertex = &vertices[index];

			if (index == nearest_index)
			{
				short i;

				csstrcpy(temporary, "I=");
				for (i = 0; i < debug_vertex->strip_index_count; i++)
				{
					char string[256];

					sprintf(string, "%d%c", debug_vertex->strip_indices[i], i == debug_vertex->strip_index_count - 1 ? ' ' : ',');
					csstrcat(temporary, string);
				}
				csstrcat(temporary, "\nV=");
				for (i = 0; i < debug_vertex->vertex_index_count; i++)
				{
					char string[256];

					sprintf(string, "%d%c", debug_vertex->vertex_indices[i], i == debug_vertex->vertex_index_count - 1 ? ' ' : ',');
					csstrcat(temporary, string);
				}
				render_debug_point(FALSE, &debug_vertex->position, 0.03125f, global_real_argb_red);
				render_debug_string_at_point(FALSE, &debug_vertex->position, temporary, global_real_argb_yellow);
			}
			else
			{
				render_debug_point(FALSE, &debug_vertex->position, 0.03125f, global_real_argb_white);
			}
		}
	}
#endif
}
