/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include <string.h>
#include "bink/bink_playback.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "game/game_globals.h"
#include "game/players.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_usage.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/fog_definitions.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "scenario/wind.h"
#include "sound/sound_definitions.h"
#include "sound/sound_environment_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\scenario\\scenario.c"

enum
{
	NUMBER_OF_USERS = 4,
	MAXIMUM_ENSURE_POINT_RETRIES = 150,
	NUMBER_OF_RECONNECT_PROCS = 13,
	NUMBER_OF_DISCONNECT_PROCS = 10
};

#define SKY_DEFINITION_TAG 'sky '
#define STRUCTURE_BSP_DEFINITION_TAG 'sbsp'
#define GAME_GLOBALS_DEFINITION_TAG 'matg'

/* ---------- macros */

#define sky_definition_get(index) ((struct sky *)tag_get(SKY_DEFINITION_TAG, index))
#define fog_definition_get(index) ((struct fog_definition *)tag_get(FOG_DEFINITION_TAG, index))
#define sound_environment_get(index) ((index) == NONE ? &default_sound_environment : (struct sound_environment const *)tag_get(SOUND_ENVIRONMENT_DEFINITION_TAG, index))

/* ---------- types */

struct scenario_fog_interpolator
{
	boolean valid;
	real_point3d point;
	real atmospheric_fog_z_near;
	real atmospheric_fog_z_far;
	real atmospheric_fog_maximum_density;
	real_rgb_color atmospheric_fog_color;
	real screen_external_intensity;
};

struct scenario_global_data
{
	short structure_bsp_index;
	struct scenario_fog_interpolator local_players[NUMBER_OF_USERS];
	boolean sound_environment_underwater;
	struct sound_environment sound_environment_interpolator;
};

/* ---------- prototypes */

void objects_reconnect_to_structure_bsp(void);
void lights_reconnect_to_structure_bsp(void);
void ai_reconnect_to_structure_bsp(void);
void effects_reconnect_to_structure_bsp(void);
void particles_reconnect_to_structure_bsp(void);
void particle_systems_reconnect_to_structure_bsp(void);
void contrails_reconnect_to_structure_bsp(void);
void decals_reconnect_to_structure_bsp(void);
void structure_decals_reconnect_to_structure_bsp(void);
void observer_reconnect_to_structure_bsp(void);
void players_reconnect_to_structure_bsp(void);
void sound_reconnect_to_structure_bsp(void);
void object_types_reconnect_to_structure_bsp(void);
void object_types_disconnect_from_structure_bsp(void);
void objects_disconnect_from_structure_bsp(void);
void lights_disconnect_from_structure_bsp(void);
void ai_disconnect_from_structure_bsp(void);
void effects_disconnect_from_structure_bsp(void);
void particles_disconnect_from_structure_bsp(void);
void particle_systems_disconnect_from_structure_bsp(void);
void contrails_disconnect_from_structure_bsp(void);
void structure_decals_disconnect_from_structure_bsp(void);
void decals_disconnect_from_structure_bsp(void);

static void interpolate_real_rgb_color(real_rgb_color *current, real_rgb_color const *desired, real maximum_speed);

/* ---------- globals */

static void (*reconnect_to_structure_bsp_procs[NUMBER_OF_RECONNECT_PROCS])(void) =
{
	objects_reconnect_to_structure_bsp,
	lights_reconnect_to_structure_bsp,
	ai_reconnect_to_structure_bsp,
	effects_reconnect_to_structure_bsp,
	particles_reconnect_to_structure_bsp,
	particle_systems_reconnect_to_structure_bsp,
	contrails_reconnect_to_structure_bsp,
	decals_reconnect_to_structure_bsp,
	structure_decals_reconnect_to_structure_bsp,
	observer_reconnect_to_structure_bsp,
	players_reconnect_to_structure_bsp,
	sound_reconnect_to_structure_bsp,
	object_types_reconnect_to_structure_bsp
};

static void (*disconnect_from_structure_bsp_procs[NUMBER_OF_DISCONNECT_PROCS])(void) =
{
	object_types_disconnect_from_structure_bsp,
	objects_disconnect_from_structure_bsp,
	lights_disconnect_from_structure_bsp,
	ai_disconnect_from_structure_bsp,
	effects_disconnect_from_structure_bsp,
	particles_disconnect_from_structure_bsp,
	particle_systems_disconnect_from_structure_bsp,
	contrails_disconnect_from_structure_bsp,
	structure_decals_disconnect_from_structure_bsp,
	decals_disconnect_from_structure_bsp
};

long global_scenario_index = NONE;
short global_structure_bsp_index = NONE;

struct scenario *global_scenario;
struct structure_bsp *global_structure_bsp;
struct collision_bsp *global_collision_bsp;
struct bsp3d *global_bsp3d;
struct game_globals *global_game_globals;
struct scenario_global_data *scenario_globals;
boolean debug_sound_environment;

/* ---------- private code */

static void scenario_call_disconnect_from_structure_bsp_procs(
	void)
{
	short i;

	for (i = 0; i < NUMBER_OF_DISCONNECT_PROCS; i++)
	{
		disconnect_from_structure_bsp_procs[i]();
	}

	return;
}

static void scenario_call_reconnect_to_structure_bsp_procs(
	void)
{
	short i;

	for (i = 0; i < NUMBER_OF_RECONNECT_PROCS; i++)
	{
		reconnect_to_structure_bsp_procs[i]();
	}

	return;
}

/* ---------- public code */

void scenario_initialize(
	void)
{
	scenario_globals = game_state_malloc("scenario globals", NULL, sizeof(struct scenario_global_data));

	return;
}

void scenario_initialize_for_new_map(
	void)
{
	wind_initialize_for_new_map();
	csmemset(scenario_globals->local_players, 0, sizeof(scenario_globals->local_players));
	scenario_globals->sound_environment_interpolator = default_sound_environment;
	scenario_globals->sound_environment_underwater = FALSE;

	return;
}

void scenario_dispose_from_old_map(
	void)
{
	wind_dispose_from_old_map();

	return;
}

void scenario_frame_update(
	real dt)
{
	wind_update();

	return;
}

void scenario_unload(
	void)
{
	match_assert(THIS_FILE, 157, !bink_playback_active());

	scenario_tags_unload();
	global_scenario_index = NONE;
	global_structure_bsp_index = NONE;
	scenario_globals->structure_bsp_index = NONE;
	global_scenario = NULL;
	global_structure_bsp = NULL;
	global_collision_bsp = NULL;
	global_bsp3d = NULL;
	global_game_globals = NULL;

	return;
}

#ifdef DEBUG

struct scenario *global_scenario_get(
	void)
{
	match_assert(THIS_FILE, 176, global_scenario);

	return global_scenario;
}

struct scenario *global_scenario_try_and_get(
	void)
{
	return global_scenario;
}

struct structure_bsp *global_structure_bsp_get(
	void)
{
	match_assert(THIS_FILE, 190, global_structure_bsp);

	return global_structure_bsp;
}

struct collision_bsp *global_collision_bsp_get(
	void)
{
	match_assert(THIS_FILE, 198, global_collision_bsp);

	return global_collision_bsp;
}

struct bsp3d *global_bsp3d_get(
	void)
{
	match_assert(THIS_FILE, 206, global_bsp3d);

	return global_bsp3d;
}

struct game_globals *scenario_get_game_globals(
	void)
{
	match_assert(THIS_FILE, 214, global_game_globals);

	return global_game_globals;
}

#endif

long global_structure_bsp_tag_index_get(
	void)
{
	return TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, global_structure_bsp_index, struct scenario_structure_bsp_reference)->structure_bsp.index;
}

void scenario_location_award_bonus(
	struct location *location)
{
	location->bonus = (word)NONE;

	return;
}

struct material_definition *default_material_definition_get(
	void)
{
	static struct material_definition default_material_definition;
	static boolean initialized;

	if (!initialized)
	{
		default_material_definition.melee_hit_sound.index = NONE;
		initialized = TRUE;
	}

	return &default_material_definition;
}

struct material_definition *scenario_material_definition_get(
	short material_type)
{
	struct material_definition *definition;
	struct game_globals *game_globals = scenario_get_game_globals();

	match_assert(THIS_FILE, 265, material_type==NONE || (material_type>=0 && material_type<NUMBER_OF_MATERIAL_TYPES));

	if (material_type >= 0 && material_type < game_globals->materials.count)
	{
		definition = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, material_type, struct material_definition);
	}
	else
	{
		definition = default_material_definition_get();
	}

	return definition;
}

boolean scenario_location_deafening(
	struct location const *location)
{
	struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->clusters, location->cluster_index, struct structure_cluster);
	boolean deafening = FALSE;

	if (cluster->background_sound_palette_index != NONE &&
		cluster->background_sound_palette_index < global_structure_bsp_get()->background_sound_palette.count)
	{
		struct structure_background_sound_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->background_sound_palette, cluster->background_sound_palette_index, struct structure_background_sound_palette_entry);

		if (entry->background_sound.index != NONE)
		{
			struct looping_sound_definition *looping_sound = tag_get(LOOPING_SOUND_DEFINITION_TAG, entry->background_sound.index);

			deafening = TEST_FLAG(looping_sound->flags, 0);
		}
	}

	return deafening;
}

real scenario_fog_at_point(
	struct location const *viewer_location,
	real_point3d const *viewer_point,
	real_point3d const *point)
{
	return 0.0f;
}

boolean scenario_illumination_at_point(
	real_point3d const *point,
	real_vector3d *surface_normal,
	real_vector3d *radiosity_vector,
	real_rgb_color *radiosity_color,
	real_rgb_color *diffuse_color)
{
	if (surface_normal)
	{
		*surface_normal = *global_up3d;
	}

	if (radiosity_vector)
	{
		*radiosity_vector = *global_left3d;
	}

	if (radiosity_color)
	{
		*radiosity_color = *global_real_rgb_white;
	}

	if (diffuse_color)
	{
		*diffuse_color = *global_real_rgb_white;
	}

	return TRUE;
}

long scenario_leaf_index_from_point(
	real_point3d const *point)
{
	return bsp3d_test_point(global_bsp3d_get(), 0, point);
}

long scenario_get_sky_definition_index(
	short sky_index)
{
	struct scenario *scenario = global_scenario_get();
	long sky_definition_index = NONE;

	if (sky_index >= 0 && sky_index < scenario->sky_references.count)
	{
		sky_definition_index = TAG_BLOCK_GET_ELEMENT(&scenario->sky_references, sky_index, struct tag_reference)->index;
	}

	return sky_definition_index;
}

struct sky *scenario_get_sky(
	short sky_index)
{
	long sky_definition_index = scenario_get_sky_definition_index(sky_index);
	struct sky *definition = NULL;

	if (sky_definition_index != NONE)
	{
		definition = sky_definition_get(sky_definition_index);
	}

	return definition;
}

boolean scenario_test_pvs(
	short cluster_index0,
	short cluster_index1)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long const *pvs = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index0);

	match_assert(THIS_FILE, 431, cluster_index1>=0 && cluster_index1<structure_bsp->clusters.count);

	return BIT_VECTOR_TEST_FLAG(pvs, cluster_index1) != 0;
}

boolean scenario_test_pas(
	short cluster_index0,
	short cluster_index1)
{
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	unsigned long const *pvs0 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index0);
	unsigned long const *pvs1 = structure_bsp_get_cluster_pvs(structure_bsp, cluster_index1);

	return bit_vector_and((word)structure_bsp->clusters.count, pvs0, pvs1, NULL);
}

boolean scenario_location_potentially_visible_local(
	struct location const *location)
{
	match_assert(THIS_FILE, 450, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(players_get_combined_pvs_local(), location->cluster_index) != 0;
}

boolean scenario_location_potentially_visible(
	struct location const *location)
{
	match_assert(THIS_FILE, 458, location->cluster_index>=0 && location->cluster_index<global_structure_bsp_get()->clusters.count);

	return BIT_VECTOR_TEST_FLAG(players_get_combined_pvs(), location->cluster_index) != 0;
}

short scenario_object_name_index_from_string(
	struct scenario *scenario,
	char const *name)
{
	short object_name_index;

	for (object_name_index = 0; object_name_index < scenario->object_names.count; object_name_index++)
	{
		struct scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, object_name_index, struct scenario_object_name);

		if (!csstrcmp(object_name->name, name))
		{
			return object_name_index;
		}
	}

	return NONE;
}

long scenario_fog_region_get_fog_index(
	short fog_region_index)
{
	long fog_index = NONE;
	struct structure_bsp *structure_bsp = global_structure_bsp_get();

	if (fog_region_index != NONE)
	{
		struct structure_fog_region *fog_region = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_regions, fog_region_index, struct structure_fog_region);

		if (fog_region->fog_palette_index != NONE)
		{
			struct structure_fog_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_palette, fog_region->fog_palette_index, struct structure_fog_palette_entry);

			if (entry->fog.index != NONE)
			{
				return entry->fog.index;
			}
		}
	}

	return fog_index;
}

boolean scenario_switch_structure_bsp(
	short structure_bsp_index)
{
	boolean success = FALSE;

	if (structure_bsp_index != global_structure_bsp_index &&
		structure_bsp_index >= 0 && structure_bsp_index < global_scenario->structure_bsp_references.count)
	{
		struct scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, structure_bsp_index, struct scenario_structure_bsp_reference);
		boolean disconnected = FALSE;

		match_assert(THIS_FILE, 658, global_scenario);

		main_stop_time();
#ifdef DEBUG
		collision_log_enable(FALSE);
#endif

		if (global_structure_bsp_index != NONE)
		{
			scenario_call_disconnect_from_structure_bsp_procs();
			disconnected = TRUE;
			scenario_structure_bsp_unload(TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, global_structure_bsp_index, struct scenario_structure_bsp_reference));
			scenario_globals->structure_bsp_index = NONE;
			global_structure_bsp_index = NONE;
		}

		if (scenario_structure_bsp_load(reference))
		{
			global_structure_bsp = tag_get(STRUCTURE_BSP_DEFINITION_TAG, reference->structure_bsp.index);
			global_collision_bsp = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->collision_bsp, 0, struct collision_bsp);
			global_bsp3d = &TAG_BLOCK_GET_ELEMENT(&global_structure_bsp->collision_bsp, 0, struct collision_bsp)->bsp3d;
			scenario_globals->structure_bsp_index = structure_bsp_index;
			global_structure_bsp_index = structure_bsp_index;

			if (disconnected)
			{
				scenario_call_reconnect_to_structure_bsp_procs();
			}

			success = TRUE;
		}
		else
		{
			error(_error_immediate, "failed to load structure bsp '%s'", reference->structure_bsp.name);
		}

#ifdef DEBUG
		collision_log_enable(TRUE);
#endif
		main_start_time();
	}

	return success;
}

void scenario_reload_structure_bsp_if_necessary(
	void)
{
	if (scenario_globals->structure_bsp_index != global_structure_bsp_index)
	{
		scenario_structure_bsp_unload(TAG_BLOCK_GET_ELEMENT(&global_scenario->structure_bsp_references, global_structure_bsp_index, struct scenario_structure_bsp_reference));
		global_structure_bsp_index = NONE;
		scenario_switch_structure_bsp(scenario_globals->structure_bsp_index);
	}

	return;
}

short scenario_get_structure_reference_index_from_tag_index(
	struct scenario *scenario,
	long structure_bsp_index)
{
	char const *structure_bsp_name = tag_get_name(structure_bsp_index);
	short reference_index = NONE;
	short i;

	for (i = 0; i < scenario->structure_bsp_references.count; i++)
	{
		struct scenario_structure_bsp_reference *reference = TAG_BLOCK_GET_ELEMENT(&scenario->structure_bsp_references, i, struct scenario_structure_bsp_reference);

		if (!csstrcmp(structure_bsp_name, reference->structure_bsp.name))
		{
			reference_index = i;
			break;
		}
	}

	return reference_index;
}

boolean scenario_trigger_volume_test_point(
	short trigger_volume_index,
	real_point3d const *position)
{
	struct scenario_trigger_volume *volume = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->trigger_volumes, trigger_volume_index, struct scenario_trigger_volume);

	switch (volume->type)
	{
	case _trigger_volume_type_world_aligned_bounding_box:
		return position->x > volume->world_aligned_bounding_box.rectangle.x0 &&
			position->y > volume->world_aligned_bounding_box.rectangle.y0 &&
			position->z > volume->world_aligned_bounding_box.rectangle.z0 &&
			position->x < volume->world_aligned_bounding_box.rectangle.x1 &&
			position->y < volume->world_aligned_bounding_box.rectangle.y1 &&
			position->z < volume->world_aligned_bounding_box.rectangle.z1;
	case _trigger_volume_type_bounding_box:
	{
		real_matrix4x3 matrix;
		real_point3d transformed_point;

		matrix4x3_from_point_and_vectors(&matrix, &volume->bounding_box.position, &volume->bounding_box.forward, &volume->bounding_box.up);
		matrix4x3_inverse_transform_point(&matrix, position, &transformed_point);

		return transformed_point.x > 0.0f &&
			transformed_point.y > 0.0f &&
			transformed_point.z > 0.0f &&
			transformed_point.x < volume->bounding_box.extents.i &&
			transformed_point.y < volume->bounding_box.extents.j &&
			transformed_point.z < volume->bounding_box.extents.k;
	}
	default:
		match_halt(THIS_FILE, 776);
	}

	return FALSE;
}

boolean scenario_trigger_volume_test_object(
	short trigger_volume_index,
	long object_index)
{
	boolean object_in_volume = FALSE;

	if (object_index != NONE)
	{
		object_in_volume = scenario_trigger_volume_test_point(trigger_volume_index, &object_get(object_index)->object.bounding_sphere_center);
	}

	return object_in_volume;
}

void scenario_debug_to_file(
	FILE *file)
{
	if (global_scenario_index != NONE)
	{
		struct data_iterator iterator;
		struct player_datum *player;

		fprintf(file, "\"%s\" bsp \"%s\" (#%d)\n",
			tag_get_name(global_scenario_index),
			tag_get_name(TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, global_structure_bsp_index, struct scenario_structure_bsp_reference)->structure_bsp.index),
			global_structure_bsp_index);

		data_iterator_new(&iterator, player_data);

		while ((player = data_iterator_next(&iterator)) != NULL)
		{
			fprintf(file, "player 0x%08x", iterator.index);

			if (player->unit_index != NONE)
			{
				struct unit_datum *unit = unit_get(player->unit_index);

				fprintf(file, " at (%.2f,%.2f,%.2f) (leaf#%d,cluster#%d)\n",
					unit->object.bounding_sphere_center.x,
					unit->object.bounding_sphere_center.y,
					unit->object.bounding_sphere_center.z,
					unit->object.location.leaf_index,
					unit->object.location.cluster_index);
			}
			else
			{
				fprintf(file, " dead\n");
			}
		}
	}
	else
	{
		fprintf(file, "<no scenario loaded>\n");
	}

	return;
}

short global_structure_bsp_index_get(
	void)
{
	return global_structure_bsp_index;
}

boolean scenario_load(
	char const *name)
{
#ifdef DEBUG
	static struct memory_status status = { 0xffffffff, 0 };
#endif
	boolean success = FALSE;

#ifdef DEBUG
	check_memory_status(&status, "scenario_load");

#endif
	global_scenario_index = scenario_tags_load(name);

	if (global_scenario_index != NONE)
	{
		global_scenario = tag_get(SCENARIO_DEFINITION_TAG, global_scenario_index);

		if (global_scenario->structure_bsp_references.count > 0)
		{
			global_game_globals = tag_get(GAME_GLOBALS_DEFINITION_TAG, tag_loaded(GAME_GLOBALS_DEFINITION_TAG, "globals\\globals"));

			if (scenario_switch_structure_bsp(0))
			{
				success = TRUE;
			}
		}
		else
		{
			error(_error_delayed, "scenario doesn't have a structure bsp");
		}
	}
	else
	{
		char *string = "";
		char *newline;

		error(_error_delayed, "need to get the following tags:");

		while (string)
		{
			newline = strchr(string, '\n');

			if (newline)
			{
				*newline = '\0';
			}

			error(_error_delayed, "%s", string);

			if (newline)
			{
				string = newline + 1;
				*newline = '\n';
			}
			else
			{
				string = NULL;
			}
		}
	}

	return success;
}

void scenario_location_from_point(
	struct location *location,
	real_point3d const *point)
{
	location->leaf_index = scenario_leaf_index_from_point(point);
	location->cluster_index = location->leaf_index == NONE
		? NONE
		: TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->leaves, location->leaf_index & LONG_MAX, struct structure_leaf)->cluster_index;

	return;
}

void scenario_location_from_line(
	struct location *location,
	struct location const *start_location,
	real_point3d const *start_point,
	real_point3d const *end_point)
{
	scenario_location_from_point(location, end_point);

	return;
}

boolean scenario_ensure_point_within_world(
	real_point3d *point)
{
	short retries = 0;

	while (scenario_leaf_index_from_point(point) == NONE && retries++ < MAXIMUM_ENSURE_POINT_RETRIES)
	{
		point->z += 0.05f;
	}

	return retries == 0;
}

short scenario_get_fog_region_index(
	struct location const *location,
	real_point3d const *position)
{
	short fog_region_index = NONE;

	if (location->cluster_index != NONE)
	{
		struct structure_bsp *structure_bsp = global_structure_bsp_get();
		struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, location->cluster_index, struct structure_cluster);

		if (cluster->fog_designator != NONE)
		{
			if (cluster->fog_designator & 0x8000)
			{
				struct structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_planes, cluster->fog_designator & 0x7fff, struct structure_fog_plane);
				long fog_index = scenario_fog_region_get_fog_index(fog_plane->region_index);
				real water_plane_distance = 0.0f;

				if (fog_index != NONE)
				{
					struct fog_definition *fog = fog_definition_get(fog_index);

					if (TEST_FLAG(fog->flags, 0))
					{
						water_plane_distance = fog->distance_to_water_plane;
					}
				}

				if (!position || plane3d_distance_to_point(&fog_plane->plane, position) + water_plane_distance < 0.0f)
				{
					fog_region_index = fog_plane->region_index;
				}
			}
			else
			{
				fog_region_index = cluster->fog_designator & 0x7fff;
			}
		}
	}

	return fog_region_index;
}

boolean scenario_location_underwater(
	struct location const *location,
	real_point3d const *position,
	short *optional_weather_palette_index)
{
	boolean underwater = FALSE;
	struct structure_bsp *structure_bsp = global_structure_bsp_get();
	short fog_region_index = scenario_get_fog_region_index(location, position);
	short weather_palette_index = NONE;

	match_assert(THIS_FILE, 563, location);
	match_assert(THIS_FILE, 564, position);

	if (fog_region_index != NONE)
	{
		struct structure_fog_region *fog_region = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_regions, fog_region_index, struct structure_fog_region);
		long fog_index = scenario_fog_region_get_fog_index(fog_region_index);

		if (fog_index != NONE)
		{
			underwater = TEST_FLAG(fog_definition_get(fog_index)->flags, 0);
		}

		weather_palette_index = fog_region->weather_palette_index;
	}

	if (weather_palette_index == NONE && location->cluster_index != NONE)
	{
		weather_palette_index = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, location->cluster_index, struct structure_cluster)->weather_palette_index;
	}

	if (optional_weather_palette_index)
	{
		*optional_weather_palette_index = weather_palette_index;
	}

	return underwater;
}

real scenario_location_water_depth(
	struct location const *location,
	real_point3d const *position)
{
	real depth = -REAL_MAX;

	if (location->cluster_index != NONE)
	{
		struct structure_bsp *structure_bsp = global_structure_bsp_get();
		struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, location->cluster_index, struct structure_cluster);

		if (cluster->fog_designator != NONE)
		{
			short fog_region_index;
			real_plane3d *plane;
			long fog_index;

			if (cluster->fog_designator & 0x8000)
			{
				struct structure_fog_plane *fog_plane = TAG_BLOCK_GET_ELEMENT(&structure_bsp->fog_planes, cluster->fog_designator & 0x7fff, struct structure_fog_plane);

				fog_region_index = fog_plane->region_index;
				plane = &fog_plane->plane;
			}
			else
			{
				fog_region_index = cluster->fog_designator & 0x7fff;
				plane = NULL;
			}

			fog_index = scenario_fog_region_get_fog_index(fog_region_index);

			if (fog_index != NONE)
			{
				struct fog_definition *fog = fog_definition_get(fog_index);

				if (TEST_FLAG(fog->flags, 0))
				{
					if (plane)
					{
						depth = -(plane3d_distance_to_point(plane, position) + fog->distance_to_water_plane);
					}
					else
					{
						depth = REAL_MAX;
					}
				}
			}
		}
	}

	return depth;
}

void scenario_get_sound_environment(
	long *background_sound_index,
	struct sound_environment const **sound_environment,
	boolean *crossed_water_boundary)
{
	long best_sound_environment_index = NONE;
	long best_background_sound_index = NONE;
	short best_priority = SHORT_MIN;
	boolean underwater = FALSE;
	struct sound_environment const *best_sound_environment;
	struct sound_environment *interpolator;
	short user_index;

	for (user_index = 0; user_index < NUMBER_OF_USERS; user_index++)
	{
		if (local_player_get_player_index(user_index) != NONE)
		{
			struct observer_result const *camera = observer_get_camera(user_index);

			if (camera->location.cluster_index != NONE)
			{
				struct structure_bsp *structure_bsp = global_structure_bsp_get();
				struct structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, camera->location.cluster_index, struct structure_cluster);
				long fog_index = scenario_fog_region_get_fog_index(scenario_get_fog_region_index(&camera->location, &camera->position));

				if (fog_index != NONE)
				{
					struct fog_definition *definition = fog_definition_get(fog_index);
					long sound_environment_index = definition->sound_environment.index;

					if (sound_environment_index != NONE &&
						sound_environment_get(sound_environment_index)->priority > best_priority)
					{
						best_priority = sound_environment_get(sound_environment_index)->priority;
						best_sound_environment_index = sound_environment_index;
						best_background_sound_index = definition->background_sound.index;
						underwater = TEST_FLAG(fog_definition_get(fog_index)->flags, 0);
					}
				}

				if (cluster->sound_environment_palette_index != NONE)
				{
					struct structure_sound_environment_palette_entry *entry = TAG_BLOCK_GET_ELEMENT(&structure_bsp->sound_environment_palette, cluster->sound_environment_palette_index, struct structure_sound_environment_palette_entry);
					long sound_environment_index = entry->sound_environment.index;

					if (sound_environment_index != NONE &&
						sound_environment_get(sound_environment_index)->priority > best_priority)
					{
						best_sound_environment_index = sound_environment_index;
						best_priority = sound_environment_get(sound_environment_index)->priority;
						underwater = FALSE;

						if (cluster->background_sound_palette_index != NONE &&
							cluster->background_sound_palette_index < structure_bsp->background_sound_palette.count)
						{
							best_background_sound_index = TAG_BLOCK_GET_ELEMENT(&structure_bsp->background_sound_palette, cluster->background_sound_palette_index, struct structure_background_sound_palette_entry)->background_sound.index;
						}
						else
						{
							best_background_sound_index = NONE;
						}
					}
				}
			}
		}
	}

#ifdef DEBUG
	if (debug_sound_environment)
	{
		sprintf(temporary, "|n|n|n|n%s", best_sound_environment_index == NONE ? "no sound environment" : tag_get_name(best_sound_environment_index));
		render_debug_string(FALSE, temporary);
	}
#endif

	best_sound_environment = sound_environment_get(best_sound_environment_index);
	interpolator = &scenario_globals->sound_environment_interpolator;

	if (underwater != scenario_globals->sound_environment_underwater)
	{
		*interpolator = *best_sound_environment;
		scenario_globals->sound_environment_underwater = underwater;
		*crossed_water_boundary = TRUE;
	}
	else
	{
		interpolate_scalar(&interpolator->room_intensity, best_sound_environment->room_intensity, 0.03f);
		interpolate_scalar(&interpolator->room_intensity_hf, best_sound_environment->room_intensity_hf, 0.03f);
		interpolate_scalar(&interpolator->room_rolloff_factor, best_sound_environment->room_rolloff_factor, 0.3f);
		interpolate_scalar(&interpolator->decay_time, best_sound_environment->decay_time, 0.1f);
		interpolate_scalar(&interpolator->decay_hf_ratio, best_sound_environment->decay_hf_ratio, 0.03f);
		interpolate_scalar(&interpolator->reflections_intensity, best_sound_environment->reflections_intensity, 0.03f);
		interpolate_scalar(&interpolator->reflections_delay, best_sound_environment->reflections_delay, 0.09f);
		interpolate_scalar(&interpolator->reverb_intensity, best_sound_environment->reverb_intensity, 0.03f);
		interpolate_scalar(&interpolator->reverb_delay, best_sound_environment->reverb_delay, 0.003f);
		interpolate_scalar(&interpolator->diffusion, best_sound_environment->diffusion, 0.03f);
		interpolate_scalar(&interpolator->density, best_sound_environment->density, 0.03f);
		interpolate_scalar(&interpolator->hf_reference, best_sound_environment->hf_reference, 600.0f);
		*crossed_water_boundary = FALSE;
	}

	*background_sound_index = best_background_sound_index;
	*sound_environment = interpolator;

	return;
}

static void interpolate_real_rgb_color(
	real_rgb_color *current,
	real_rgb_color const *desired,
	real maximum_speed)
{
	interpolate_scalar(&current->red, desired->red, maximum_speed);
	interpolate_scalar(&current->green, desired->green, maximum_speed);
	interpolate_scalar(&current->blue, desired->blue, maximum_speed);

	return;
}

void scenario_get_atmospheric_fog(
	short local_player_index,
	short sky_index,
	real_point3d *camera_point,
	struct render_fog *render_fog)
{
	struct scenario *scenario = global_scenario_get();
	struct scenario_fog_interpolator fake_interpolator;
	struct sky *sky = sky_index == NONE ? scenario_get_sky(0) : scenario_get_sky(sky_index);
	struct scenario_fog_interpolator *interpolator = local_player_index != NONE ? &scenario_globals->local_players[local_player_index] : &fake_interpolator;

	if (sky)
	{
		struct sky_atmospheric_fog *fog = sky_index == NONE ? &sky->indoor_fog : &sky->outdoor_fog;
		real screen_external_intensity = sky_index == NONE && scenario_get_sky(0)->indoor_fog_plane.index != NONE ? 1.0f : 0.0f;
		real distance = distance3d(&interpolator->point, camera_point);

		if (local_player_index != NONE &&
			distance < 15.0f &&
			interpolator->valid &&
			fog->opaque_distance != 0.0f &&
			interpolator->atmospheric_fog_z_far != 0.0f)
		{
			interpolate_scalar(&interpolator->atmospheric_fog_z_near, fog->start_distance, distance);
			interpolate_scalar(&interpolator->atmospheric_fog_z_far, fog->opaque_distance, distance);
			interpolate_scalar(&interpolator->atmospheric_fog_maximum_density, fog->maximum_density, 0.05f * distance);
			interpolate_real_rgb_color(&interpolator->atmospheric_fog_color, &fog->color, 0.05f * distance);
			interpolate_scalar(&interpolator->screen_external_intensity, screen_external_intensity, 0.05f * distance);
		}
		else
		{
			interpolator->atmospheric_fog_z_near = fog->start_distance;
			interpolator->atmospheric_fog_z_far = fog->opaque_distance;
			interpolator->atmospheric_fog_maximum_density = fog->maximum_density;
			interpolator->atmospheric_fog_color = fog->color;
			interpolator->screen_external_intensity = screen_external_intensity;
			interpolator->valid = TRUE;
		}

		interpolator->point = *camera_point;
	}

	render_fog->atmospheric_color = interpolator->atmospheric_fog_color;
	render_fog->atmospheric_maximum_density = interpolator->atmospheric_fog_maximum_density;
	render_fog->atmospheric_minimum_distance = interpolator->atmospheric_fog_z_near;
	render_fog->atmospheric_maximum_distance = interpolator->atmospheric_fog_z_far != 0.0f ? MAX(interpolator->atmospheric_fog_z_far, interpolator->atmospheric_fog_z_near + 0.0001f) : 0.0f;
	render_fog->screen_external_intensity = PIN(interpolator->screen_external_intensity, 0.0f, 1.0f);

	return;
}
