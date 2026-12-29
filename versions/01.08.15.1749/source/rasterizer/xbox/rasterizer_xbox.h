#ifndef __RASTERIZER_XBOX_H__
#define __RASTERIZER_XBOX_H__

/* ---------- headers */

#include "rasterizer/rasterizer.h"

/* ---------- constants */

#define _color_channel (D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE)
#define _alpha_channel D3DCOLORWRITEENABLE_ALPHA
#define _all_channels D3DCOLORWRITEENABLE_ALL

/* ---------- prototypes */

boolean _rasterizer_initialize(void);
void _rasterizer_reset_state(void);
void _rasterizer_frame_begin(struct rasterizer_frame_begin_parameters const *parameters);
void _rasterizer_windows_begin(void);
void _rasterizer_window_begin(struct rasterizer_window_begin_parameters const *parameters);
void _rasterizer_window_get_fog(struct render_fog *fog);
void _rasterizer_window_set_fog(struct render_fog const *fog);
void _rasterizer_window_end(void);
void _rasterizer_windows_end(void);
void _rasterizer_frame_end(struct bitmap_data *screenshot_bitmap);
void _rasterizer_dispose(void);
void _rasterizer_set_vblank_callback(void (__cdecl *callback)(void const *));
void _rasterizer_profile_enable(boolean enable);
long _rasterizer_dynamic_triangles_new(long count);
struct rasterizer_triangle *_rasterizer_dynamic_triangles_lock(long dynamic_triangle_buffer_index);
void _rasterizer_dynamic_triangles_unlock(long dynamic_triangle_buffer_index);
void _rasterizer_dynamic_triangles_delete(long dynamic_triangle_buffer_index);
long _rasterizer_dynamic_vertices_new(short type, long count);
short _rasterizer_dynamic_vertices_get_type(long dynamic_vertex_buffer_index);
void *_rasterizer_dynamic_vertices_lock(long dynamic_vertex_buffer_index);
void _rasterizer_dynamic_vertices_unlock(long dynamic_vertex_buffer_index);
void _rasterizer_dynamic_vertices_delete(long dynamic_vertex_buffer_index);
void _rasterizer_debug_immediate_begin(void);
void _rasterizer_debug_immediate_line(real_point3d const *p0, real_point3d const *p1, real_rgb_color const *color0, real_rgb_color const *color1);
void _rasterizer_debug_immediate_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_rgb_color const *color0, real_rgb_color const *color1, real_rgb_color const *color2);
void _rasterizer_debug_immediate_end(void);
void _rasterizer_debug_immediate_begin_screenspace(void);
void _rasterizer_debug_immediate_line_screenspace(point2d const *p0, point2d const *p1, real_rgb_color const *color0, real_rgb_color const *color1);
void _rasterizer_debug_immediate_linestrip_screenspace(point2d const *points, short point_count, real_rgb_color const *color);
void _rasterizer_debug_immediate_end_screenspace(void);
void _rasterizer_decals_initialize(void);
void _rasterizer_decals_update_function_pointers(void);
void _rasterizer_decals_initialize_for_new_map(void);
void _rasterizer_decals_dispose_from_old_map(void);
void _rasterizer_decals_flush(void);
void _rasterizer_decals_dispose(void);
long _rasterizer_decal_vertices_new(long cache_size);
void *_rasterizer_decal_vertices_lock(long cache_index, long cache_size);
void _rasterizer_decal_vertices_unlock(void);
void _rasterizer_decal_vertices_delete(long cache_index);
void _rasterizer_decals_begin(short layer);
void _rasterizer_decals_draw(short cluster_index);
void _rasterizer_decals_end(void);
void _rasterizer_detail_objects_begin(void);
void _rasterizer_detail_objects_rebuild_vertices(struct detail_object_view_data const *detail_object_view_data);
void _rasterizer_detail_objects_draw(struct detail_object_view_data const *detail_object_view_data);
void _rasterizer_detail_objects_end(void);
void _rasterizer_screen_effect(struct rasterizer_screen_effect_parameters const *parameters);
void _rasterizer_screen_flash(void);
void _rasterizer_models_begin(boolean first_person);
boolean _rasterizer_model_begin(struct rasterizer_model_begin_parameters const *parameters, boolean first_person);
void _rasterizer_model_draw(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer, long dynamic_triangle_buffer_index, long triangle_count, struct vertex_buffer const *vertex_buffer, long dynamic_vertex_buffer_index);
struct transparent_geometry_group *_rasterizer_model_transparent_geometry_submit(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer, long dynamic_triangle_buffer_index, long triangle_count, struct vertex_buffer const *vertex_buffer, long dynamic_vertex_buffer_index, real_point3d const *centroid);
void _rasterizer_model_end(void);
void _rasterizer_models_end(void);
void _rasterizer_environment_lightmaps_begin(void);
void _rasterizer_environment_lightmap_begin(struct bitmap_data const *lightmap);
void _rasterizer_environment_lightmap_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffers);
void _rasterizer_environment_lightmap_end(void);
void _rasterizer_environment_lightmaps_end(void);
void _rasterizer_environment_diffuse_lights_begin(void);
void _rasterizer_environment_diffuse_light_begin(long light_index);
void _rasterizer_environment_diffuse_light_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_diffuse_light_end(void);
void _rasterizer_environment_diffuse_lights_end(void);
void _rasterizer_environment_shadows_begin(void);
boolean _rasterizer_environment_shadow_begin(long object_index, real_matrix4x3 const *shadow_matrix, real_rgb_color const *shadow_color, real object_bounding_radius, real *shadow_volume_bounding_radius);
void _rasterizer_environment_shadow_model_begin(struct rasterizer_model_begin_parameters const *parameters);
void _rasterizer_environment_shadow_model_draw(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_shadow_model_end(void);
void _rasterizer_environment_shadow_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_shadow_end(void);
void _rasterizer_environment_shadows_end(void);
void _rasterizer_environment_diffuse_textures_begin(void);
void _rasterizer_environment_diffuse_texture_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_diffuse_textures_end(void);
void _rasterizer_environment_specular_lights_begin(void);
void _rasterizer_environment_specular_light_begin(long light_index);
void _rasterizer_environment_specular_light_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_specular_light_end(void);
void _rasterizer_environment_specular_lights_end(void);
void _rasterizer_environment_specular_lightmaps_begin(void);
void _rasterizer_environment_specular_lightmap_begin(struct bitmap_data const *lightmap);
void _rasterizer_environment_specular_lightmap_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_specular_lightmap_end(void);
void _rasterizer_environment_specular_lightmaps_end(void);
void _rasterizer_environment_reflection_lightmap_masks_begin(void);
void _rasterizer_environment_reflection_lightmap_mask_begin(struct bitmap_data const *lightmap);
void _rasterizer_environment_reflection_lightmap_mask_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_reflection_lightmap_mask_end(void);
void _rasterizer_environment_reflection_lightmap_masks_end(void);
void _rasterizer_environment_reflection_mirrors_begin(void);
void _rasterizer_environment_reflection_mirror_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_reflection_mirrors_end(void);
void _rasterizer_environment_reflections_begin(void);
void _rasterizer_environment_reflection_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_reflections_end(void);
void _rasterizer_environment_transparent_geometry_begin(void);
void _rasterizer_environment_transparent_geometry_submit(struct shader const *shader, short shader_permutation_index, struct bitmap_data const *lightmap, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffers, real_point3d const *centroid, real_plane3d const *plane, real_vector3d const *offset, struct render_lighting const *render_lighting, unsigned long geometry_flags);
void _rasterizer_environment_transparent_geometry_end(void);
void _rasterizer_environment_fog_begin(void);
void _rasterizer_environment_fog_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_fog_end(void);
void _rasterizer_environment_fog_screen_wind_get_vector(short window_index, real scale, real_vector3d *result);
void _rasterizer_environment_fog_screen_begin(short window_index);
void _rasterizer_environment_fog_screen_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void _rasterizer_environment_fog_screen_end(void);
void _rasterizer_hud_begin(void);
void _rasterizer_hud_end(void);
void _rasterizer_dynamic_unlit_geometry_draw(struct shader const *shader, struct bitmap_data const *primary_map, struct render_animation const *animation, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags);
void _rasterizer_dynamic_lit_geometry_draw(struct shader const *shader, struct bitmap_data const *primary_map, struct render_animation const *animation, struct render_lighting const *lighting, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags);
void _rasterizer_dynamic_screen_geometry_draw(struct rasterizer_dynamic_screen_geometry_parameters const *parameters, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count);
void _rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(struct rasterizer_dynamic_screen_geometry_parameters *base, struct rasterizer_dynamic_screen_geometry_parameters const *multitexture_parameters);
void _rasterizer_widget_submit(long object_index, long widget_index, real_point3d const *centroid, void (*render_proc)(long, long));
void _rasterizer_widget_begin(short type, word flags);
boolean _rasterizer_widget_set_texture(short stage_index, long bitmap_group_index, short sequence_index);
void _rasterizer_widget_set_tint_factor(real tint_factor);
void _rasterizer_widget_set_zbuffer_enable(boolean zbuffer_enable);
void _rasterizer_widget_draw_sprite2d(real_point2d const *point, real radius, real_vector2d const *scale, real_vector2d const *texture_size, real rotation, pixel32 color);
void _rasterizer_widget_draw_sprite3d(real_point3d const *point, real radius, real_vector2d const *scale, real rotation, pixel32 color);
void _rasterizer_widget_end(void);
long _rasterizer_widget_submit_occlusion_test(real_point3d const *point, real radius, long index);
long _rasterizer_widget_get_occlusion_test_result(long index);
void _rasterizer_hud_motion_sensor_blip_begin(void);
void _rasterizer_hud_motion_sensor_blip_draw(real_point2d const *blip_position, real fade, real radius, real_rgb_color const *blip_color, boolean custom);
void _rasterizer_hud_motion_sensor_blip_end(real_point2d const *center_point, real theta);
void _rasterizer_psuedo_dynamic_screen_quad_draw(struct rasterizer_dynamic_screen_geometry_parameters *parameters, struct dynamic_screen_vertex *vertices);

#endif
