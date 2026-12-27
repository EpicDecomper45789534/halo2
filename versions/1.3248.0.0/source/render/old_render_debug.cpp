#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_debug.h"
#include "ai/ai_profile.h"
#include "ai/path_obstacle_avoidance.h"
#include "architect/architect_directories.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmap_palettes.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/sound_cache.h"
#include "cache/texture_cache.h"
#include "camera/observer.h"
#include "cutscene/recorded_animations.h"
#include "data_mining/data_mining.h"
#include "editor/editor_flags.h"
#include "editor/editor_render_stubs.h"
#include "effects/decals.h"
#include "game/game.h"
#include "game/players.h"
#include "hs/hs_runtime.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "main/console.h"
#include "main/main_render.h"
#include "math/color_math.h"
#include "memory/static_arrays.h"
#include "networking/online/voice_xbox.h"
#include "objects/damage.h"
#include "objects/object_lights.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_debug.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "scenario/scenario.h"
#include "simulation/simulation.h"
#include "sound/sound_manager.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_detail_objects.h"
#include "structures/structures.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "text/draw_string.h"
#include "units/bipeds.h"
#include "units/vehicles.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_collection_collection.h"

#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\old_render_debug.cpp"

static real const k_radians_to_degrees = 57.29578f;

#define DEBUG_CAMERA_GROUND_DISTANCE 1000.0f
#define DEBUG_DECAL_SPHERE_RADIUS 0.1f
#define DEBUG_VECTOR_PALETTE_POINT_RADIUS 0.05f

#define DECAL_YAW_SCALE ((2.0f * _pi) / (2 * CHAR_MAX))
#define DECAL_PITCH_SCALE (_pi / (2 * CHAR_MAX))

/* ---------- prototypes */

void render_debug_camera(void);
void render_debug_structure_decals(void);

/* ---------- globals */

bool debug_structure_automatic = true;
bool debug_instanced_geometry_collision_geometry = true;
long debug_leaf0_index = NONE;
long debug_leaf1_index = NONE;
long debug_leaf_connection_index = NONE;
long debug_cluster_index = NONE;

bool debug_vector_palette = false;
bool debug_permanent_decals = false;
bool debug_input = false;
bool debug_bsp = false;
bool debug_structure_surface_references = false;
bool debug_instanced_geometry_vertex_counts = false;
bool debug_instanced_geometry_names = false;
bool debug_instanced_geometry_bounding_spheres = false;
bool debug_instanced_geometry = false;
bool debug_structure = false;
bool debug_player = false;
bool debug_tangent_space = false;
bool debug_camera = false;

/* ---------- code */

void render_debug_camera(void)
{
	if (debug_render_freeze)
	{
		c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
		s_visibility_region const *camera_region = camera_collection->get_region();
		visibility_volume const *volume = &camera_region->projections[0].volume;

		render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_bottom_left], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_bottom_right], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_top_right], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_top_left], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_top_left], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_bottom_left], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_top_right], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
		render_debug_line(true, &volume->world_vertices[_pyramid_bottom_right], &volume->world_vertices[_pyramid_tip], global_real_argb_yellow);
	}

	if (debug_camera || debug_tangent_space)
	{
		collision_result collision;
		real_vector3d collision_vector;
		location camera_location;
		char textstring[2048];

		scenario_location_from_point(&camera_location, &render.camera.position);
		csnzprintf(textstring, sizeof(textstring), "point(%01.2f,%01.2f,%01.2f) leaf(#%d [%d]) cluster(#%d [%d])",
			render.camera.position.x, render.camera.position.y, render.camera.position.z,
			camera_location.leaf_index, render.leaf_index,
			camera_location.cluster_index, render.camera_cluster_index);

		scale_vector3d(global_down3d, DEBUG_CAMERA_GROUND_DISTANCE, &collision_vector);

		if (collision_test_vector(
			FLAG(_collision_test_structure_bit) | FLAG(_collision_test_instanced_geometry_bit) | FLAG(_collision_test_front_facing_surfaces_bit),
			&render.camera.position, &collision_vector, NONE, NONE, &collision))
		{
			csnzappendf(textstring, sizeof(textstring),
				"\rground_point(%01.2f,%01.2f,%01.2f) facing(%01.2f, %01.2f) surface(#%d)\rheight(%01.2f)",
				collision.point.x, collision.point.y, collision.point.z,
				arctangent(render.camera.forward.j, render.camera.forward.i) * k_radians_to_degrees,
				arcsine(render.camera.forward.k) * k_radians_to_degrees,
				collision.surface_index,
				render.camera.position.z - collision.point.z);
		}

		if (render.player_window_index == 0)
		{
			status_strings("debug camera", textstring);
		}
		else
		{
			render_debug_string(textstring);
		}
	}
}

void render_debug_structure_decals(void)
{
	if (debug_permanent_decals)
	{
		structure_bsp *structure = global_structure_bsp_get();
		long structure_decal_index;

		for (structure_decal_index = 0; structure_decal_index < structure->runtime_decals.count; structure_decal_index++)
		{
			collision_result collision;
			structure_runtime_decal const *decal = structure_bsp_get_runtime_decal(structure, structure_decal_index);
			long decal_definition_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 679, global_scenario_get())->decal_palette, decal->palette_index, scenario_decal_palette_entry)->reference.index;
			long cluster_index = scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(&decal->position));
			structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 616, structure)->clusters, cluster_index, structure_cluster);
			real_vector3d direction;

			{
				real_euler_angles2d angles;

				angles.yaw = decal->yaw * DECAL_YAW_SCALE;
				angles.pitch = decal->pitch * DECAL_PITCH_SCALE;
				vector3d_from_euler_angles2d(&direction, &angles);
			}

			if (collision_test_vector(_collision_test_environment_flags, &decal->position, &direction, NONE, NONE, &collision))
			{
				if (cluster->first_runtime_decal_index != NONE && structure_decal_index - cluster->first_runtime_decal_index < cluster->runtime_decal_count)
				{
					render_debug_sphere(true, &collision.point, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_yellow);
				}
				else
				{
					render_debug_sphere(true, &collision.point, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_orange);
				}
			}
			else
			{
				render_debug_sphere(true, &decal->position, DEBUG_DECAL_SPHERE_RADIUS, global_real_argb_red);
			}

			render_debug_string_at_point(&decal->position, tag_name_strip_path(tag_get_name(decal_definition_index)), global_real_argb_green);
		}
	}
}
