#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "camera/observer.h"
#include "creatures/creature_definitions.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_options.h"
#include "game/materials.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "main/level_definitions.h"
#include "main/loading.h"
#include "main/main_time.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_model_definitions.h"
#include "physics/physics_model_definitions.h"
#include "rasterizer/rasterizer_main.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_load_parameters.h"
#ifdef TAG_BUILD
#include "scenario/scenario_resource_definitions.h"
#endif
#include "scenario/wind.h"
#include "sound/sound_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_access.h"
#include "tag_files/tag_group_dependencies.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <stdio.h>

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\scenario\\scenario.cpp"

enum
{
	k_maximum_ensure_point_retries = 150,

	k_map_id_beavercreek = 100,
	k_map_id_dune = 1200
};

/* ---------- prototypes */

static void scenario_invalidate_internal(void);
static void scenario_invalidate_structure_bsp_internal(void);
bool scenario_switch_structure_bsp_internal(short structure_bsp_index, bool unload_old_structure_bsp);
#ifdef TAG_BUILD
void scenario_tags_fixup(void);
bool scenario_structure_bsp_move_lightmap_geometry(long structure_bsp_index, long structure_lightmap_index);
void geometry_section_info_move(geometry_section_info *dest, geometry_section_info *src);
void geometry_block_info_move(geometry_block_info *dest, geometry_block_info *src);
#else
void scenario_tags_fixup(void);
void scenario_fixup_multiplayer_netpoints(void);
#endif

/* ---------- globals */

long global_scenario_index = NONE;
#ifdef DEBUG
e_scenario_type global_scenario_type = _scenario_type_invalid;
#endif
#ifdef TAG_BUILD
static long g_scenario_globals_index = NONE;
#endif
short global_structure_bsp_index = NONE;

scenario *global_scenario;
s_game_globals *global_game_globals;
structure_bsp *global_structure_bsp;
structure_lightmap *global_structure_lightmap;
collision_bsp *global_collision_bsp;
bsp3d *global_bsp3d;

#ifdef TAG_BUILD
/* which player characters the scenario needs */
bool global_scenario_load_masterchief;
bool global_scenario_load_dervish;
bool global_scenario_load_multiplayer_characters;

/* the scenario gets this name when it is loaded, if it is not empty */
static char scenario_new_name[TAG_FILE_NAME_LENGTH + 1];

static bool global_scenario_quick_load;
#endif

/* ---------- code */

void scenario_initialize(void);

void scenario_dispose(void);

void scenario_initialize_for_new_map(void);

void scenario_dispose_from_old_map(void);

void scenario_frame_update(real dt);

char const *scenario_get_name(void)
{
	return tag_name_strip_path(scenario_get_path());
}

char const *scenario_get_path(void)
{
	char const *result;

	if (global_scenario_index != NONE)
	{
		result = tag_get_name(global_scenario_index);
	}
	else
	{
		result = "";
	}

	return result;
}

char const *scenario_get_structure_bsp_name(short structure_bsp_index)
{
	return tag_name_strip_path(scenario_get_structure_bsp_path(structure_bsp_index));
}

char const *scenario_get_structure_bsp_path(short structure_bsp_index);

/* The tools load no custom map: their scenario_tags_load_custom always fails. The names of the two are ours. */
bool scenario_load_custom(wchar_t const *path, long attempt, bool *done);

bool scenario_load_attempt(char const *name, long attempt, bool *done)
{
	bool success = false;

	success = scenario_tags_load(name, attempt, done);

	if (*done)
	{
		if (success)
		{
			scenario_tags_fixup();
		}
		else
		{
#ifdef TAG_BUILD
			error(_error_log, c_string_resource(2691).c_str(), c_string_converter(name).get_wide());
#else
			error(_error_log, "failed to load scenario '%s'", name);
#endif
			tag_load_missing_tags_report();
		}
	}

	return success;
}

bool scenario_load(char const *name)
{
	bool done = false;
	bool success = false;

	for (long attempt = 0; !done; attempt++)
	{
		success = scenario_load_attempt(name, attempt, &done);
	}

	return success;
}

void scenario_unload(void)
{
	scenario_tags_unload();
	scenario_invalidate_internal();
}

static void scenario_invalidate_internal(void)
{
	global_scenario_index = NONE;
	global_scenario = NULL;
#ifdef TAG_BUILD
	g_scenario_globals_index = NONE;
#endif
	global_game_globals = NULL;
	scenario_invalidate_structure_bsp_internal();
}

static void scenario_invalidate_structure_bsp_internal(void)
{
	global_structure_bsp_index = NONE;
	global_structure_bsp = NULL;
	global_structure_lightmap = NULL;
	global_collision_bsp = NULL;
	global_bsp3d = NULL;
}

#ifdef TAG_BUILD
void scenario_set_name_on_reload(char const *name);

void scenario_unload_level_only(void);

bool global_scenario_quick_load_get(void);
#endif

#ifdef DEBUG
e_scenario_type global_scenario_type_get(void);

e_scenario_type global_scenario_type_try_and_get(void);

scenario *global_scenario_get(void);

scenario *global_scenario_try_and_get(void);

structure_bsp *global_structure_bsp_get(void);

structure_lightmap *global_structure_lightmap_get(void);

collision_bsp *global_collision_bsp_get(void);

bsp3d *global_bsp3d_get(void);

s_game_globals *scenario_get_game_globals(void)
{
	match_assert(THIS_FILE, 380, global_game_globals);
#ifdef TAG_BUILD
	match_assert(THIS_FILE, 383, g_scenario_globals_index!=NONE);

	tag_group_dependencies_register_tag_get(g_scenario_globals_index);
#endif

	return global_game_globals;
}

s_game_globals *scenario_try_and_get_game_globals(void)
{
	s_game_globals *game_globals = NULL;

	if (global_game_globals)
	{
		game_globals = scenario_get_game_globals();
	}

	return game_globals;
}
#endif

long global_structure_bsp_tag_index_get(void);

void scenario_location_clear(location *location)
{
	location->leaf_index = NONE;
	location->cluster_index = NONE;
	location->structure_bsp_index = global_structure_bsp_index;
}

bool scenario_location_valid(location *location);

void scenario_location_from_leaf(location *location, long leaf_index);

void scenario_location_from_cluster(location *location, long cluster_index);

void scenario_location_from_point(location *location, real_point3d const *point)
{
	if (global_structure_bsp_index == NONE)
	{
		location->leaf_index = NONE;
		location->cluster_index = NONE;
	}
	else
	{
		location->leaf_index = scenario_leaf_index_from_point(point);
		location->cluster_index = (short)scenario_cluster_index_from_leaf_index(location->leaf_index);
	}

	location->structure_bsp_index = global_structure_bsp_index;
}

void scenario_location_from_line(struct location *location, struct location const *start_location, real_point3d const *start_point, real_point3d const *end_point)
{
	scenario_location_from_point(location, end_point);
}

bool scenario_location_deafening(location const *location);

bool scenario_illumination_at_point(real_point3d const *point, real_vector3d *surface_normal, real_vector3d *radiosity_vector, real_rgb_color *radiosity_color, real_rgb_color *diffuse_color)
{
	bool success = false;

	if (true)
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

		success = true;
	}

	return success;
}

bool scenario_ensure_point_within_world(real_point3d *point);

long scenario_leaf_index_from_point(real_point3d const *point);

long scenario_cluster_index_from_leaf_index(long leaf_index);

long scenario_get_sky_definition_index(short sky_index)
{
	struct scenario const *scenario = global_scenario_get();
	long sky_definition_index = NONE;

	if (sky_index >= 0 && sky_index < scenario->sky_references.count)
	{
		tag_reference *reference = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 592, scenario)->sky_references, sky_index, tag_reference);

		sky_definition_index = reference->index;
	}

	return sky_definition_index;
}

s_sky_definition *scenario_get_sky_definition(short sky_index, long *out_sky_definition_index)
{
	long sky_definition_index = scenario_get_sky_definition_index(sky_index);
	s_sky_definition *definition = NULL;

	if (sky_definition_index != NONE)
	{
		definition = (s_sky_definition *)tag_get(SKY_DEFINITION_TAG, sky_definition_index);
	}

	if (out_sky_definition_index)
	{
		*out_sky_definition_index = sky_definition_index;
	}

	return definition;
}

bool scenario_test_pvs(short cluster_index0, short cluster_index1);

bool scenario_test_pas(short cluster_index0, short cluster_index1);

bool scenario_location_potentially_visible_local(location const *location);

bool scenario_location_potentially_visible(location const *location);

short scenario_object_name_index_from_string(scenario *scenario, char const *name);

bool scenario_location_underwater(location const *location, real_point3d const *position, c_global_material_type *optional_material_type);

real scenario_location_water_depth(location const *location, real_point3d const *position)
{
	real result = k_real_min;

	return result;
}

bool scenario_switch_initial_structure_bsp(short structure_bsp_index);

bool scenario_switch_structure_bsp_internal(short structure_bsp_index, bool unload_old_structure_bsp);

bool scenario_prepare_structure_bsp(short structure_bsp_index);

bool scenario_switch_structure_bsp(short structure_bsp_index);

short scenario_get_structure_bsp_reference_index_by_name(scenario const *scenario, char const *structure_bsp_name, bool strip_path);

bool scenario_trigger_volume_get_matrix(long trigger_volume_index, real_matrix4x3 *matrix);

bool scenario_trigger_volume_test_point(long trigger_volume_index, real_point3d const *position);

bool scenario_trigger_volume_test_object(long trigger_volume_index, long object_index);

long scenario_trigger_volume_return_objects(long trigger_volume_index)
{
	return scenario_trigger_volume_return_objects_by_type(trigger_volume_index, NONE);
}

long scenario_trigger_volume_return_objects_by_type(long trigger_volume_index, long type_mask);

void scenario_player_get_position_and_facing(scenario_player const *player, real_point3d *position, real *facing);

void scenario_netpoint_get_position_and_facing(long netpoint_index, real_point3d *position, real *facing);

void scenario_debug_to_file(FILE *file);

short global_structure_bsp_index_get(void);

#ifndef TAG_BUILD

void scenario_tags_fixup(void);

/* Moves the exits of two teleporters that stand in a wall. The names of the function and of its two maps' constants are ours. */
void scenario_fixup_multiplayer_netpoints(void);

#else

/* a tag is fixed up when its file is loaded */
void scenario_tags_fixup(void);

/* the tags come from their own files, not from a map */

bool scenario_tags_load_custom(wchar_t const *path, long attempt, bool *done);

bool scenario_tags_load(char const *name, long attempt, bool *done);

void scenario_tags_unload(void);

bool scenario_structure_bsp_load(short structure_bsp_index, scenario_structure_bsp_reference *reference, bool unused);

void scenario_structure_bsp_unload(short structure_bsp_index, scenario_structure_bsp_reference *reference);

/* ---------- private code */

/* the lightmap has the geometry of the clusters and instances with its texture coordinates: it takes the place of the one in the structure bsp */
bool scenario_structure_bsp_move_lightmap_geometry(long structure_bsp_index, long structure_lightmap_index);

void geometry_section_info_move(geometry_section_info *dest, geometry_section_info *src);

void geometry_block_info_move(geometry_block_info *dest, geometry_block_info *src);

#endif // TAG_BUILD

#ifndef TAG_BUILD
/* Nobody calls these in the game; the names are ours. */
long scenario_unused0(void);
#endif
