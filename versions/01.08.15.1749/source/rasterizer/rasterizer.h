#ifndef __RASTERIZER_H__
#define __RASTERIZER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"
#include "rasterizer/rasterizer_cinematics.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"
#include "rasterizer/rasterizer_geometry.h"
#include "render/render.h"
#include "render/render_screen_flash.h"

/* ---------- forward declarations */

struct bitmap_data;
struct detail_object_view_data;
struct shader;
struct transparent_geometry_group;
struct render_sort_filth;
struct rasterizer_model_begin_parameters;
struct rasterizer_light_submit_parameters;
struct model_geometry_part;

/* ---------- types */

struct vertex_buffer
{
	short type;
	word pad;
	long count;
	long offset;
	void *base_address;
	void *hardware_format;
};

struct triangle_buffer
{
	short type;
	word pad;
	long count;
	void *base_address;
	void *hardware_format;
};

struct rasterizer_triangle
{
	word vertex_indices[3];
};

/* transparent_geometry_group.geometry_flags */
enum
{
	_rasterizer_geometry_no_queue_bit = 1,
	_rasterizer_geometry_viewspace_bit = 5,
	_rasterizer_geometry_first_person_bit = 7
};

enum
{
	_render_model_effect_type_active_camouflage = 1
};

struct render_animation
{
	real_rgb_color const *colors;
	real const *values;
};

struct render_skinning
{
	real_matrix4x3 *node_matrices;
	short node_matrix_count;
};

struct render_model_effect
{
	short type;
	real intensity;
	real parameter;
	long source_object_index;
	real_point3d source_object_centroid;
	struct shader *modifier_shader;
	struct render_animation modifier_animation;
};

struct render_sort_filth
{
	short *prev_group_presorted_index;
	short *next_group_presorted_index;
	short group_presorted_index;
	short next_filthy_part_index;
	short part_index;
};

struct rasterizer_model_begin_parameters
{
	unsigned long geometry_flags;
	unsigned long unique_id;
	struct render_skinning skinning;
	struct render_lighting lighting;
	struct render_animation animation;
	struct render_model_effect effect;
	real_point3d centroid;
	real radius;
	real_vector2d base_map_scale;
};

struct render_screen_effect
{
	short type;
	real intensity;
};

struct rasterizer_meter_parameters
{
	pixel32 gradient_min_color;
	pixel32 gradient_max_color;
	pixel32 background_color;
	pixel32 flash_color;
	boolean flash_color_is_negative;
	boolean tint_mode_2;
	pixel32 tint_color;
	real gradient;
};

struct rasterizer_frame_begin_parameters
{
	real game_time_sec;
	real dt;
};

enum
{
	_rasterizer_target_render_primary = 0,
	_rasterizer_target_render_secondary,
	_rasterizer_target_shadow_primary,
	_rasterizer_target_shadow_secondary,
	_rasterizer_target_sun_glow_primary,
	_rasterizer_target_sun_glow_secondary,
	_rasterizer_target_water,
	_rasterizer_target_render_primary_z,
	NUMBER_OF_RASTERIZER_TARGETS
};

struct rasterizer_window_begin_parameters
{
	short rasterizer_target;
	short window_index;
	boolean has_mirror;
	boolean suppress_clear;
	struct render_camera camera;
	struct render_frustum frustum;
	struct render_fog fog;
	struct render_screen_flash screen_flash;
	struct render_screen_effect screen_effect;
};

struct rasterizer_global_defaults
{
	real z_near;
	real z_far;
	real z_near_first_person;
	real z_far_first_person;
};

struct rasterizer_globals
{
	boolean active;
	short current_lock_operation;
	rectangle2d screen_bounds;
	rectangle2d frame_bounds;
	byte unknown_14[0x4];
	__int64 unknown_18;
	unsigned long last_flip_count;
	byte unknown_24[0x4];
	volatile __int64 frame_index;
	volatile __int64 flip_index;
	short pushbuffer_size;
	short pushbuffer_kickoff_size;
	boolean use_floating_point_zbuffer;
	boolean use_rasterizer_frame_rate_throttle;
	boolean use_rasterizer_frame_rate_stabilization;
	short refresh_rate;
	real z_near;
	real z_far;
	real z_near_first_person;
	real z_far_first_person;
	void *default_2d_hardware_format;
	void *default_3d_hardware_format;
	void *default_cm_hardware_format;
	short lightmap_mode;
	short maximum_nodes_per_model;
	byte unknown_64[4];
};

struct rasterizer_debug_options
{
	boolean fps_accumulation;
	short statistics_mode;
	short drawing_mode;
	boolean wireframe_enabled;
	boolean debug_model_vertices_enabled;
	short debug_model_lod;
	boolean debug_transparent_geometry_enabled;
	boolean debug_meter_shader_enabled;
	boolean draw_models;
	boolean draw_model_transparent_geometry;
	boolean draw_first_person_weapon_first;
	boolean stencil_mask_enabled;
	boolean draw_sky;
	boolean draw_environment;
	boolean draw_environment_lightmaps;
	boolean draw_environment_shadows;
	boolean draw_environment_diffuse_lights;
	boolean draw_environment_textures;
	boolean draw_environment_decals;
	boolean draw_environment_specular_lights;
	boolean draw_environment_specular_lightmaps;
	boolean draw_environment_reflection_lightmap_masks;
	boolean draw_environment_reflection_mirrors;
	boolean draw_environment_reflections;
	boolean draw_environment_transparent_geometry;
	boolean draw_environment_fog;
	boolean draw_environment_fog_screen;
	boolean draw_water;
	boolean draw_lens_flares;
	boolean draw_dynamic_unlit_geometry;
	boolean draw_dynamic_lit_geometry;
	boolean draw_dynamic_screen_geometry;
	boolean draw_hud_motion_sensor;
	boolean draw_detail_objects;
	boolean draw_debug_geometry;
	boolean debug_geometry_multipass;
	boolean fog_atmospheric_enabled;
	boolean fog_planar_enabled;
	boolean bump_mapping_enabled;
	real lightmap_ambient;
	short lightmap_mode;
	short pad3;
	boolean lightmap_incident_radiosity_enabled;
	boolean lightmap_filtering_enabled;
	real model_lighting_ambient;
	boolean environment_alpha_testing_enabled;
	boolean environment_specular_mask_enabled;
	boolean shadow_convolution_enabled;
	boolean shadow_debug_enabled;
	boolean water_mipmapping_enabled;
	boolean active_camouflage_enabled;
	boolean active_camouflage_multipass_enabled;
	boolean plasma_energy_enabled;
	boolean lens_flare_occlusion_enabled;
	boolean lens_flare_occlusion_debug;
	boolean lens_flare_sun_glow_enabled;
	boolean screen_flash_enabled;
	boolean screen_effects_enabled;
	boolean DXTC_noise_enabled;
	boolean soft_filter_enabled;
	boolean secondary_render_target_debug_enabled;
	boolean profile_log_enabled;
	real detail_object_screen_facing_offset_multiplier;
	long zbias;
	real zoffset;
	boolean force_all_player_views_to_default_player;
	boolean safe_frame_bounds_adjust_enabled;
	short freeze_flying_camera;
	boolean zsprite_enabled;
	boolean filthy_decal_fog_hack_enabled;
	boolean smart_states_enabled;
	boolean splitscreen_VB_optimization_enabled;
	boolean profile_print_locks;
	real profile_objectlock_time;
	real pad3_scale;
	real f[6];
	boolean unknown_88;
	boolean transparent_pixel_counter_enabled;
};

/* ---------- prototypes */

boolean rasterizer_initialize(void);
void rasterizer_reset_state(void);
void rasterizer_frame_begin(struct rasterizer_frame_begin_parameters const *parameters);
void rasterizer_windows_begin(void);
void rasterizer_window_begin(struct rasterizer_window_begin_parameters const *parameters);
void rasterizer_window_get_fog(struct render_fog *fog);
void rasterizer_window_set_fog(struct render_fog const *fog);
void rasterizer_window_end(void);
void rasterizer_windows_end(void);
void rasterizer_frame_end(void);
void rasterizer_present(struct bitmap_data *screenshot_bitmap, long unknown);
void rasterizer_dispose(void);
void rasterizer_set_vblank_callback(void (__cdecl *callback)(void const *));
void rasterizer_profile_enable(boolean enable);

long rasterizer_dynamic_triangles_new(long count);
struct rasterizer_triangle *rasterizer_dynamic_triangles_lock(long dynamic_triangle_buffer_index);
void rasterizer_dynamic_triangles_unlock(long dynamic_triangle_buffer_index);
void rasterizer_dynamic_triangles_delete(long dynamic_triangle_buffer_index);
long rasterizer_dynamic_vertices_new(short type, long count);
short rasterizer_dynamic_vertices_get_type(long dynamic_vertex_buffer_index);
void *rasterizer_dynamic_vertices_lock(long dynamic_vertex_buffer_index);
void rasterizer_dynamic_vertices_unlock(long dynamic_vertex_buffer_index);
void rasterizer_dynamic_vertices_delete(long dynamic_vertex_buffer_index);

void rasterizer_debug_immediate_begin(void);
void rasterizer_debug_immediate_point(real_point3d const *point, real size, real_rgb_color const *color);
void rasterizer_debug_immediate_vector(real_point3d const *point, real_vector3d const *vector, real scale, real_rgb_color const *color);
void rasterizer_debug_immediate_line(real_point3d const *p0, real_point3d const *p1, real_rgb_color const *color0, real_rgb_color const *color1);
void rasterizer_debug_immediate_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_rgb_color const *color0, real_rgb_color const *color1, real_rgb_color const *color2);
void rasterizer_debug_immediate_end(void);
void rasterizer_debug_immediate_begin_screenspace(void);
void rasterizer_debug_immediate_line_screenspace(point2d const *p0, point2d const *p1, real_rgb_color const *color0, real_rgb_color const *color1);
void rasterizer_debug_immediate_linestrip_screenspace(point2d const *points, short point_count, real_rgb_color const *color);
void rasterizer_debug_immediate_end_screenspace(void);

boolean rasterizer_detail_objects_initialize(void);
void rasterizer_detail_objects_dispose(void);
boolean rasterizer_environment_fog_screen_initialize(void);
void rasterizer_environment_fog_screen_window_begin(void);
void rasterizer_environment_fog_screen_window_end(void);
void rasterizer_environment_fog_screen_dispose(void);

void rasterizer_decals_initialize(void);
void rasterizer_decals_update_function_pointers(void);
void rasterizer_decals_initialize_for_new_map(void);
void rasterizer_decals_dispose_from_old_map(void);
void rasterizer_decals_flush(void);
void rasterizer_decal_vertices_begin_update(void);
void rasterizer_decal_vertices_end_update(void);
void rasterizer_decals_dispose(void);
long rasterizer_decal_vertices_new(long cache_size);
void *rasterizer_decal_vertices_lock(long cache_index, long cache_size);
void rasterizer_decal_vertices_unlock(void);
void rasterizer_decal_vertices_delete(long cache_index);
void rasterizer_decals_begin(long layer);
void rasterizer_decals_draw(short cluster_index);
void rasterizer_decals_end(void);
void rasterizer_detail_objects_begin(void);
void rasterizer_detail_objects_rebuild_vertices(struct detail_object_view_data const *detail_object_view_data);
void rasterizer_detail_objects_draw(struct detail_object_view_data const *detail_object_view_data);
void rasterizer_detail_objects_end(void);
void rasterizer_screen_effect(struct rasterizer_screen_effect_parameters const *parameters);
void rasterizer_screen_flash(void);

void rasterizer_models_begin(boolean first_person);
boolean rasterizer_model_begin(struct rasterizer_model_begin_parameters const *parameters, boolean first_person);
void rasterizer_model_draw(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer,
	long dynamic_triangle_buffer_index, long triangle_count, struct vertex_buffer const *vertex_buffer, long dynamic_vertex_buffer_index);
struct transparent_geometry_group *rasterizer_model_transparent_geometry_submit(struct shader const *shader, short shader_permutation_index,
	struct triangle_buffer const *triangle_buffer, long dynamic_triangle_buffer_index, long triangle_count,
	struct vertex_buffer const *vertex_buffer, long dynamic_vertex_buffer_index, real_point3d const *centroid, struct render_sort_filth *sort_filth);
void rasterizer_model_end(void);
void rasterizer_models_end(void);
void rasterizer_debug_model_vertices(long object_index, struct render_skinning const *skinning, struct model_geometry_part const *part);

void rasterizer_environment_lightmaps_begin(void);
void rasterizer_environment_lightmap_begin(struct bitmap_data const *lightmap);
void rasterizer_environment_lightmap_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffers);
void rasterizer_environment_lightmap_end(void);
void rasterizer_environment_lightmaps_end(void);
void rasterizer_environment_diffuse_lights_begin(void);
void rasterizer_environment_diffuse_light_begin(long light_index);
void rasterizer_environment_diffuse_light_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_diffuse_light_end(void);
void rasterizer_environment_diffuse_lights_end(void);
void rasterizer_environment_shadows_begin(void);
boolean rasterizer_environment_shadow_begin(long object_index, real_matrix4x3 const *shadow_matrix, real_rgb_color const *shadow_color, real object_bounding_radius, real *shadow_volume_bounding_radius);
void rasterizer_environment_shadow_model_begin(struct rasterizer_model_begin_parameters const *parameters);
void rasterizer_environment_shadow_model_draw(struct shader const *shader, short shader_permutation_index, struct triangle_buffer const *triangle_buffer, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_shadow_model_end(void);
void rasterizer_environment_shadow_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_shadow_end(void);
void rasterizer_environment_shadows_end(void);
void rasterizer_environment_diffuse_textures_begin(void);
void rasterizer_environment_diffuse_texture_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_diffuse_textures_end(void);
void rasterizer_environment_specular_lights_begin(void);
void rasterizer_environment_specular_light_begin(long light_index);
void rasterizer_environment_specular_light_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_specular_light_end(void);
void rasterizer_environment_specular_lights_end(void);
void rasterizer_environment_specular_lightmaps_begin(void);
void rasterizer_environment_specular_lightmap_begin(struct bitmap_data const *lightmap);
void rasterizer_environment_specular_lightmap_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_specular_lightmap_end(void);
void rasterizer_environment_specular_lightmaps_end(void);
void rasterizer_environment_reflection_lightmap_masks_begin(void);
void rasterizer_environment_reflection_lightmap_mask_begin(struct bitmap_data const *lightmap);
void rasterizer_environment_reflection_lightmap_mask_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_reflection_lightmap_mask_end(void);
void rasterizer_environment_reflection_lightmap_masks_end(void);
void rasterizer_environment_reflection_mirrors_begin(void);
void rasterizer_environment_reflection_mirror_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_reflection_mirrors_end(void);
void rasterizer_environment_reflections_begin(void);
void rasterizer_environment_reflection_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_reflections_end(void);
void rasterizer_environment_transparent_geometry_begin(void);
void rasterizer_environment_transparent_geometry_submit(struct shader const *shader, short shader_permutation_index, struct bitmap_data const *lightmap,
	long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffers,
	real_point3d const *centroid, real_plane3d const *plane, real_vector3d const *offset, struct render_lighting const *render_lighting, unsigned long geometry_flags);
void rasterizer_environment_transparent_geometry_end(void);
void rasterizer_environment_fog_begin(void);
void rasterizer_environment_fog_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_fog_end(void);
void rasterizer_environment_fog_screen_wind_get_vector(short window_index, real scale, real_vector3d *result);
void rasterizer_environment_fog_screen_begin(short window_index);
void rasterizer_environment_fog_screen_draw(struct shader const *shader, short shader_permutation_index, long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_environment_fog_screen_end(void);

void rasterizer_hud_begin(void);
void rasterizer_hud_end(void);
void rasterizer_dynamic_unlit_geometry_draw(struct shader const *shader, struct bitmap_data const *primary_map, struct render_animation const *animation,
	long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count, real_point3d const *centroid, unsigned long geometry_flags);
void rasterizer_dynamic_lit_geometry_draw(struct shader const *shader, struct bitmap_data const *primary_map, struct render_animation const *animation,
	struct render_lighting const *lighting, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count,
	real_point3d const *centroid, unsigned long geometry_flags);
void rasterizer_dynamic_screen_geometry_draw(struct rasterizer_dynamic_screen_geometry_parameters const *parameters, long dynamic_triangle_buffer_index, long dynamic_vertex_buffer_index, long triangle_count);
void rasterizer_dynamic_screen_geometry_add_multitexture_params_to_base(struct rasterizer_dynamic_screen_geometry_parameters *base, struct rasterizer_dynamic_screen_geometry_parameters const *multitexture_parameters);

void rasterizer_widget_submit(long object_index, long widget_index, real_point3d const *centroid, void (*render_proc)(long, long));
void rasterizer_widget_begin(short type, word flags);
boolean rasterizer_widget_set_texture(short stage_index, long bitmap_group_index, short sequence_index);
void rasterizer_widget_set_tint_factor(real tint_factor);
void rasterizer_widget_set_zbuffer_enable(boolean zbuffer_enable);
void rasterizer_widget_draw_sprite2d(real_point2d const *point, real radius, real_vector2d const *scale, real_vector2d const *texture_size, real rotation, pixel32 color);
void rasterizer_widget_draw_sprite3d(real_point3d const *point, real radius, real_vector2d const *scale, real rotation, pixel32 color);
void rasterizer_widget_end(void);
long rasterizer_widget_submit_occlusion_test(real_point3d const *point, real radius, long index);
long rasterizer_widget_get_occlusion_test_result(long index);
void rasterizer_hud_motion_sensor_blip_begin(void);
void rasterizer_hud_motion_sensor_blip_draw(real_point2d const *blip_position, real fade, real radius, real_rgb_color const *blip_color, boolean custom);
void rasterizer_hud_motion_sensor_blip_end(real_point2d const *center_point, real theta);

/* ---------- globals */

extern struct rasterizer_global_defaults const rasterizer_global_defaults;
extern struct rasterizer_globals rasterizer_globals;
extern struct rasterizer_debug_options rasterizer_debug_options;
extern struct rasterizer_window_begin_parameters global_window_parameters;
extern struct rasterizer_frame_begin_parameters global_frame_parameters;
extern struct game_globals_rasterizer_data *global_rasterizer_data;
extern real_argb_color *global_rasterizer_model_ambient_reflection_tint;
void rasterizer_lens_flares_submit_occlusion_tests(void);
void rasterizer_lens_flares_draw(void);
void rasterizer_transparent_geometry_draw(boolean unknown);
void rasterizer_transparent_geometry_stop(void);
void rasterizer_debug_draw(void);

void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color);

void rasterizer_debug_line_shaded(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1);

boolean rasterizer_vertex_buffer_new(struct vertex_buffer *vertex_buffer, short type, long count, void const *vertices, long buffer_size);
void rasterizer_vertex_buffer_delete(struct vertex_buffer *vertex_buffer);
boolean rasterizer_triangle_buffer_new(struct triangle_buffer *triangle_buffer, short type, long count, void const *triangles);
void rasterizer_triangle_buffer_delete(struct triangle_buffer *triangle_buffer);

#endif
