#ifndef __RENDER_H__
#define __RENDER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"
#include "render/render_cameras.h"

/* ---------- types */

struct render_distant_light
{
	real_rgb_color color;
	real_vector3d direction;
};

struct render_lighting
{
	real_rgb_color ambient_color;
	short distant_light_count;
	word pad;
	struct render_distant_light distant_lights[2];
	short point_light_count;
	word pad1;
	long point_light_indices[2];
	real_argb_color reflection_tint_color;
	real_vector3d shadow_vector;
	real_rgb_color shadow_color;
};

struct bitmap_data;
struct fog_screen;
struct location;

struct render_fog
{
	word fog_definition_flags;
	word runtime_flags;
	real_rgb_color atmospheric_color;
	real atmospheric_maximum_density;
	real atmospheric_minimum_distance;
	real atmospheric_maximum_distance;
	short planar_mode;
	real_plane3d plane;
	real_rgb_color planar_color;
	real planar_maximum_density;
	real planar_maximum_distance;
	real planar_maximum_depth;
	struct fog_screen const *screen;
	real screen_external_intensity;
};

struct render_window
{
	short local_player_index;
	boolean console_window;
	struct render_camera render_camera;
	struct render_camera rasterizer_camera;
};

/* The state of the window being rendered. */
struct rendered_cluster
{
	short cluster_index;
	word pad;
	real_rectangle2d bounds;
	struct render_frustum frustum;
};

enum
{
	MAXIMUM_RENDERED_CLUSTERS = 128,
	MAXIMUM_RENDERED_ENVIRONMENT_SURFACES = 16384
};

struct render_globals
{
	long frame_index;
	long scene_index;
	short local_player_index;
	short window_index;
	real time_delta_since_tick_sec;
	struct render_camera camera;
	struct render_frustum frustum;
	struct render_fog fog;
	long leaf_index;
	long cluster_index;
	boolean under_water;
	boolean visible_sky_model;
	short visible_sky_index;
	unsigned long visible_cluster_flags[16];
	struct rendered_cluster rendered_clusters[MAXIMUM_RENDERED_CLUSTERS];
	short rendered_cluster_count;
	unsigned long environment_surface_flags[131072];
	short environment_surface_count;
	long environment_surface_indices[MAXIMUM_RENDERED_ENVIRONMENT_SURFACES];
};

/* ---------- globals */

extern struct render_globals render;
void render_effects(boolean enable);
void render_initialize(void);
void render_initialize_for_new_map(void);
void render_dispose_from_old_map(void);
void render_dispose(void);
void render_frame_pregame(struct render_window const *window, struct bitmap_data *screenshot_bitmap);
void render_frame_present(long unknown, struct bitmap_data *screenshot_bitmap);
boolean render_location_visible(struct location const *location);
struct rendered_cluster *rendered_cluster_get(short rendered_cluster_index);
void render_frame(struct render_window const *windows, short window_count, point2d const *screenshot_page_index, point2d const *screenshot_index, struct bitmap_data *screenshot_bitmap, real time_delta_since_tick_sec);
extern boolean render_contrails_enabled;
extern boolean render_particles_enabled;
extern boolean render_particle_systems_enabled;
extern boolean render_weather_particle_systems_enabled;
struct render_lighting *object_get_cached_render_lighting(long object_index, real level_of_detail_pixels);

#endif
