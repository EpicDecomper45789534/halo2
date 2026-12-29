/*
RENDER.C
*/

/* ---------- headers */

#include "bink/bink_playback.h"
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "effects/particle_systems.h"
#include "effects/player_effects.h"
#include "effects/weather_particle_systems.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "interface/first_person_weapons.h"
#include "interface/interface.h"
#include "interface/progress_bar.h"
#include "interface/ui_widget.h"
#include "main/main.h"
#include "math/real_math.h"
#include "objects/object_lights.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "render/render_contrails.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_particles.h"
#include "render/render_sky.h"
#include "render/render_sprite.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_render.h"
#include "structures/structure_visibility.h"
#include "structures/structures.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\render\\render.c"

enum
{
	_nonplayer_type_fullscreen_overlays = 0,
	_nonplayer_type_game_engine
};

#define RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH 640
#define RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT 480

/* ---------- macros */

#ifdef DEBUG
#define memcmp csmemcmp
#else
#define profile_render_window_start(player_window) ((void)0)
#define profile_render_window_end() ((void)0)
#define render_debug() ((void)0)
#endif

/* ---------- prototypes */

static void render_nonplayer_frame(struct render_window const *window, long type);
static void render_window(short local_player_index, struct render_camera const *render_camera,
	struct render_frustum const *render_frustum, struct render_camera const *rasterizer_camera,
	struct render_frustum const *rasterizer_frustum, short rasterizer_target, boolean has_mirror);
static void render_player_frame(struct render_window *window, point2d const *screenshot_combined_index);

/* ---------- globals */

boolean render_contrails_enabled = TRUE;
boolean render_particles_enabled = TRUE;
boolean render_particle_systems_enabled = TRUE;
boolean render_weather_particle_systems_enabled = TRUE;

struct render_globals render;

/* ---------- public code */

void render_effects(
	boolean enable)
{
	render_contrails_enabled =
		render_particles_enabled =
		render_particle_systems_enabled =
		render_weather_particle_systems_enabled = enable;

	return;
}

void render_initialize(
	void)
{
	render_objects_initialize();

	return;
}

void render_initialize_for_new_map(
	void)
{
	render_objects_initialize_for_new_map();

	return;
}

void render_dispose_from_old_map(
	void)
{
	render_objects_dispose_from_old_map();

	return;
}

void render_dispose(
	void)
{
	render_objects_dispose();

	return;
}

static void render_nonplayer_frame(
	struct render_window const *window,
	long type)
{
	struct rasterizer_window_begin_parameters parameters;

	profile_render_window_start(FALSE);
	csmemset(&parameters, 0, sizeof(parameters));
	render.camera = window->render_camera;
	render_camera_build_frustum(&render.camera, NULL, &render.frustum, TRUE);
	parameters.camera = window->rasterizer_camera;
	render_camera_build_frustum(&parameters.camera, NULL, &parameters.frustum, TRUE);
	parameters.rasterizer_target = _rasterizer_target_render_primary;
	parameters.suppress_clear = type==_nonplayer_type_fullscreen_overlays;
	parameters.window_index = NONE;
	rasterizer_window_begin(&parameters);

	switch (type)
	{
	case _nonplayer_type_fullscreen_overlays:
		interface_draw_fullscreen_overlays();
		rasterizer_debug_draw();
		break;
	case _nonplayer_type_game_engine:
		game_engine_nonplayer_post_rasterize();
		break;
	default:
		match_unreachable(THIS_FILE, 262);
	}

	rasterizer_window_end();
	profile_render_window_end();

	return;
}

void render_frame_pregame(
	struct render_window const *window,
	struct bitmap_data *screenshot_bitmap)
{
	struct rasterizer_frame_begin_parameters frame_parameters;
	struct rasterizer_window_begin_parameters parameters;

	render.frame_index++;
	rasterizer_frame_begin(&frame_parameters);
	rasterizer_windows_begin();
	profile_render_window_start(FALSE);
	csmemset(&parameters, 0, sizeof(parameters));
	render.camera = window->render_camera;
	render_camera_build_frustum(&render.camera, NULL, &render.frustum, TRUE);
	parameters.camera = window->rasterizer_camera;
	render_camera_build_frustum(&parameters.camera, NULL, &parameters.frustum, TRUE);
	parameters.rasterizer_target = _rasterizer_target_render_primary;
	rasterizer_window_begin(&parameters);
	render_ui_widgets(0, &window->rasterizer_camera.viewport_bounds);
	bink_playback_render();
	{
		real progress;

		if (game_map_loading_in_progress(&progress))
		{
			progress_bar_display(progress);
		}
	}
	rasterizer_window_end();
	profile_render_window_end();
	rasterizer_windows_end();
	rasterizer_frame_end();

	return;
}

void render_frame_present(
	long unknown,
	struct bitmap_data *screenshot_bitmap)
{
	rasterizer_present(screenshot_bitmap, unknown);

	return;
}

boolean render_location_visible(
	struct location const *location)
{
	match_assert(THIS_FILE, 518, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(render.visible_cluster_flags, location->cluster_index);
}

struct rendered_cluster *rendered_cluster_get(
	short rendered_cluster_index)
{
	match_assert(THIS_FILE, 526, rendered_cluster_index>=0 && rendered_cluster_index<render.rendered_cluster_count);

	return &render.rendered_clusters[rendered_cluster_index];
}

/* ---------- private code */

static void render_window(
	short local_player_index,
	struct render_camera const *render_camera,
	struct render_frustum const *render_frustum,
	struct render_camera const *rasterizer_camera,
	struct render_frustum const *rasterizer_frustum,
	short rasterizer_target,
	boolean has_mirror)
{
	struct rasterizer_window_begin_parameters parameters;
	short rendered_cluster_index;

	profile_render_window_start(TRUE);
	render.scene_index++;
	csmemset(&parameters, 0, sizeof(parameters));
	render.local_player_index = local_player_index;
	render.camera = *render_camera;
	render.frustum = *render_frustum;
	parameters.camera = *rasterizer_camera;
	parameters.frustum = *rasterizer_frustum;
	parameters.rasterizer_target = rasterizer_target;
	parameters.has_mirror = has_mirror;
	parameters.window_index = render.window_index;
	parameters.fog = render.fog;

	structure_visibility_compute();
	player_effect_get_screen_flash(local_player_index, &parameters.screen_flash);
	rasterizer_window_begin(&parameters);

	if (!bink_playback_in_progress())
	{
		build_sprite_prepare_for_window();
		render_sky();
		first_person_weapon_render_update();
		lights_preprocess_scene();
		render_objects();
		structure_render_preprocess();
		structure_render_lightmaps();
		rasterizer_lens_flares_submit_occlusion_tests();
		render_object_shadows();
		lights_render_diffuse();
		rasterizer_decals_begin(2);
		for (rendered_cluster_index = 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
		{
			rasterizer_decals_draw(rendered_cluster_get(rendered_cluster_index)->cluster_index);
		}
		rasterizer_decals_end();
		rasterizer_decals_begin(3);
		for (rendered_cluster_index = 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
		{
			rasterizer_decals_draw(rendered_cluster_get(rendered_cluster_index)->cluster_index);
		}
		rasterizer_decals_end();
		structure_render_diffuse_texture();
		rasterizer_decals_begin(0);
		for (rendered_cluster_index = 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
		{
			rasterizer_decals_draw(rendered_cluster_get(rendered_cluster_index)->cluster_index);
		}
		rasterizer_decals_end();
		rasterizer_decals_begin(1);
		for (rendered_cluster_index = 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
		{
			rasterizer_decals_draw(rendered_cluster_get(rendered_cluster_index)->cluster_index);
		}
		rasterizer_decals_end();
		lights_render_specular();
		structure_render_specular_lightmaps();
		structure_render_reflection_lightmap_masks();
		structure_render_reflection_mirrors();
		structure_render_reflections();
		structure_render_transparent_geometry();
		structure_render_fog();
		game_engine_post_rasterize_objects();
		weather_particle_systems_render();
		render_particles();
		particle_systems_render();
		render_contrails_normal();
		rasterizer_transparent_geometry_draw(TRUE);
		rasterizer_decals_begin(4);
		for (rendered_cluster_index = 0; rendered_cluster_index<render.rendered_cluster_count; rendered_cluster_index++)
		{
			rasterizer_decals_draw(rendered_cluster_get(rendered_cluster_index)->cluster_index);
		}
		rasterizer_decals_end();
		structure_render_detail_objects();
		rasterizer_transparent_geometry_draw(FALSE);
		rasterizer_transparent_geometry_stop();
		structure_render_fog_screen();
		rasterizer_lens_flares_draw();
		interface_draw_screen();
		rasterizer_screen_flash();
		render_ui_widgets(local_player_index, &rasterizer_camera->viewport_bounds);
	}

	bink_playback_render();
	render_camera_debug_frustum(&render.camera, &render.frustum);
	render_debug();
	editor_render();
	rasterizer_debug_draw();
	rasterizer_window_end();
	profile_render_window_end();

	return;
}

static void render_player_frame(
	struct render_window *window,
	point2d const *screenshot_combined_index)
{
	boolean has_mirror = FALSE;
	real_rectangle2d frustum_bounds;
	real_rectangle2d adjusted_frustum_bounds;
	struct render_mirror mirror;
	struct render_frustum render_frustum;
	struct render_frustum rasterizer_frustum;

	structure_visibility_find_camera(&window->render_camera);
	render.fog.runtime_flags = 0;
	scenario_get_atmospheric_fog(window->local_player_index, render.visible_sky_index, &window->render_camera.position, &render.fog);
	structure_get_planar_fog((short)render.cluster_index, &render.fog);

	if (render.fog.atmospheric_maximum_distance!=0.0f && render.visible_sky_index==NONE &&
		render.fog.planar_maximum_distance>render.fog.atmospheric_maximum_distance)
	{
		render.fog.planar_maximum_distance = render.fog.atmospheric_maximum_distance;
	}
	if (render.fog.atmospheric_maximum_density==1.0f && render.fog.atmospheric_maximum_distance!=0.0f)
	{
		window->render_camera.z_far = MIN(window->render_camera.z_far, render.fog.atmospheric_maximum_distance);
	}
	if (render.fog.planar_mode==2 && render.fog.planar_maximum_distance!=0.0f)
	{
		window->render_camera.z_far = MIN(window->render_camera.z_far, render.fog.planar_maximum_distance);
	}
	if (window->render_camera.z_far<=window->render_camera.z_near)
	{
		static boolean warned = FALSE;

		if (!warned)
		{
			error(2, "### ERROR something is wrong with the fog in the sky tag or the fog tag");
			warned = TRUE;
		}
		window->render_camera.z_far = window->render_camera.z_near+0.01f;
	}

	match_assert(THIS_FILE, 167, !memcmp(&window->render_camera.viewport_bounds, &window->rasterizer_camera.viewport_bounds, sizeof(rectangle2d)));
	match_assert(THIS_FILE, 168, !memcmp(&window->render_camera.window_bounds, &window->rasterizer_camera.window_bounds, sizeof(rectangle2d)));

	render_camera_build_frustum_bounds(&window->render_camera, &frustum_bounds);
	if (screenshot_combined_index)
	{
		long count = global_screenshot_count*global_screenshot_size;

		if (count>0)
		{
			real x_size = (frustum_bounds.x1-frustum_bounds.x0)/count;
			real y_size = (frustum_bounds.y1-frustum_bounds.y0)/count;

			adjusted_frustum_bounds.x0 = screenshot_combined_index->x*x_size+frustum_bounds.x0;
			adjusted_frustum_bounds.y0 = (count-screenshot_combined_index->y-1)*y_size+frustum_bounds.y0;
			adjusted_frustum_bounds.x1 = adjusted_frustum_bounds.x0+x_size;
			adjusted_frustum_bounds.y1 = adjusted_frustum_bounds.y0+y_size;
			frustum_bounds = adjusted_frustum_bounds;
		}
	}

	render_camera_build_frustum(&window->render_camera, &frustum_bounds, &render_frustum, TRUE);
	render_camera_build_frustum(&window->rasterizer_camera, &frustum_bounds, &rasterizer_frustum, TRUE);

	if (main_get_window_count()==1)
	{
		if (structure_visibility_find_mirror(&window->render_camera, &render_frustum, &mirror))
		{
			struct render_camera mirror_camera;
			struct render_frustum mirror_frustum;
			short original_cluster_index = (short)render.cluster_index;

			match_assert(THIS_FILE, 203, window->render_camera.viewport_bounds.x0==0);
			match_assert(THIS_FILE, 204, window->render_camera.viewport_bounds.y0==0);
			match_assert(THIS_FILE, 205, window->render_camera.viewport_bounds.x1==RASTERIZER_TARGET_RENDER_PRIMARY_WIDTH);
			match_assert(THIS_FILE, 206, window->render_camera.viewport_bounds.y1==RASTERIZER_TARGET_RENDER_PRIMARY_HEIGHT);

			render_camera_mirror(&window->render_camera, &mirror, &mirror_camera);
			render_camera_build_frustum(&mirror_camera, &frustum_bounds, &mirror_frustum, TRUE);
			rasterizer_profile_enable(FALSE);
			render.cluster_index = mirror.cluster_index;
			render_window(NONE, &mirror_camera, &mirror_frustum, &mirror_camera, &mirror_frustum, _rasterizer_target_render_secondary, FALSE);
			render.cluster_index = original_cluster_index;
			rasterizer_profile_enable(TRUE);
			has_mirror = TRUE;
		}
	}

	render_window(window->local_player_index, &window->render_camera, &render_frustum,
		&window->rasterizer_camera, &rasterizer_frustum, _rasterizer_target_render_primary, has_mirror);

	return;
}

/* ---------- public code */

void render_frame(
	struct render_window const *windows,
	short window_count,
	point2d const *screenshot_page_index,
	point2d const *screenshot_index,
	struct bitmap_data *screenshot_bitmap,
	real time_delta_since_tick_sec)
{
	struct rasterizer_frame_begin_parameters parameters;
	short window_index;

	render.frame_index++;
	render.time_delta_since_tick_sec = time_delta_since_tick_sec;
	csmemset(&parameters, 0, sizeof(parameters));
	parameters.game_time_sec = game_time_get()*SECONDS_PER_TICK;
	rasterizer_frame_begin(&parameters);
	rasterizer_windows_begin();

	for (window_index = 0; window_index<window_count; window_index++)
	{
		struct render_window *window = (struct render_window *)&windows[window_index];

		render.window_index = window_index;
		if (window->console_window)
		{
			render_nonplayer_frame(window, _nonplayer_type_fullscreen_overlays);
		}
		else if (window->local_player_index!=NONE)
		{
			point2d screenshot_combined_index;

			if (screenshot_index && screenshot_page_index)
			{
				screenshot_combined_index.x = screenshot_page_index->x*global_screenshot_size+screenshot_index->x;
				screenshot_combined_index.y = screenshot_page_index->y*global_screenshot_size+screenshot_index->y;
			}
			render_player_frame(window, screenshot_index ? &screenshot_combined_index : NULL);
		}
		else
		{
			render_nonplayer_frame(window, _nonplayer_type_game_engine);
		}
	}

	progress_bar_eachframe();
	rasterizer_windows_end();
	rasterizer_frame_end();

	return;
}
