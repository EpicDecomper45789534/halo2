#ifndef __SCENARIO_H__
#define __SCENARIO_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define SCENARIO_DEFINITION_TAG 0x73636e72 /* 'scnr' */

/* scenario.type */
enum
{
	_scenario_type_solo = 0,
	_scenario_type_multiplayer,
	_scenario_type_main_menu,
	NUMBER_OF_SCENARIO_TYPES
};

enum
{
	MAXIMUM_TRIGGER_VOLUMES_PER_SCENARIO = 256
};

/* scenario_trigger_volume.type */
enum
{
	_trigger_volume_type_world_aligned_bounding_box = 0,
	_trigger_volume_type_bounding_box,
	NUMBER_OF_TRIGGER_VOLUME_TYPES
};

enum
{
	MAXIMUM_STARTING_WEAPONS = 2,
	MAXIMUM_NETGAME_EQUIPMENT_GAME_TYPES = 4,
	MAXIMUM_STARTING_EQUIPMENT_GAME_TYPES = 4,
	MAXIMUM_STARTING_EQUIPMENT_ITEM_COLLECTIONS = 6
};

/* ---------- forward declarations */

struct bsp3d;
struct collision_bsp;
struct game_globals;
struct material_definition;
struct render_fog;
struct sky;
struct sound_environment;
struct structure_bsp;

/* ---------- types */

struct location
{
	long leaf_index;
	short cluster_index;
	word bonus;
};

/* The comments name the type of the elements of a block, or the group of a reference. */
struct scenario
{
	struct tag_reference ugly_structure_bsp;
	struct tag_reference unloved_globals;
	struct tag_reference bad_sky;
	struct tag_block sky_references;                     /* tag_reference 'sky ' */
	short type;
	word flags;
	struct tag_block scenario_references;
	real local_north;
	unsigned long header_unused[5];
	long reference_unused[34];
	struct tag_block predicted_ui_resources;
	struct tag_block functions;
	struct tag_data editor_scenario_data;
	struct tag_block comments;
	long user_edit_unused[56];
	struct tag_block object_names;                       /* scenario_object_name */
	struct tag_block scenery;
	struct tag_block scenery_palette;
	struct tag_block bipeds;
	struct tag_block biped_palette;
	struct tag_block vehicles;
	struct tag_block vehicle_palette;
	struct tag_block equipment;
	struct tag_block equipment_palette;
	struct tag_block weapons;
	struct tag_block weapon_palette;
	struct tag_block device_groups;                      /* scenario_device_group */
	struct tag_block machines;
	struct tag_block machine_palette;
	struct tag_block controls;
	struct tag_block control_palette;
	struct tag_block light_fixtures;
	struct tag_block light_fixtures_palette;
	struct tag_block sound_scenery;
	struct tag_block sound_scenery_palette;
	struct tag_block unused_blocks[7];
	struct tag_block starting_profiles;                  /* scenario_starting_profile */
	struct tag_block players;                            /* scenario_player */
	struct tag_block trigger_volumes;                    /* scenario_trigger_volume */
	struct tag_block recorded_animations;
	struct tag_block netgame_flags;                      /* scenario_netgame_flag */
	struct tag_block netgame_equipment;                  /* scenario_netgame_equipment */
	struct tag_block scenario_starting_equipment;        /* scenario_starting_equipment */
	struct tag_block bsp_switch_trigger_volumes;         /* scenario_bsp_switch_trigger_volume */
	struct tag_block decals;
	struct tag_block decal_palette;
	struct tag_block detail_object_collection_palette;
	long render_unused[21];
	struct tag_block ai_actor_palette;
	struct tag_block ai_encounters;
	struct tag_block ai_command_lists;
	struct tag_block ai_animation_references;
	struct tag_block ai_script_references;
	struct tag_block ai_recording_references;
	struct tag_block ai_conversations;
	struct tag_data hs_syntax_data;
	struct tag_data hs_string_constants;
	struct tag_block hs_scripts;                         /* hs_script */
	struct tag_block hs_globals;                         /* hs_global_internal */
	struct tag_block hs_references;                      /* hs_tag_reference */
	struct tag_block hs_source_files;                    /* hs_source_file */
	long scripting_unused[6];
	struct tag_block cutscene_flags;                     /* scenario_cutscene_flag */
	struct tag_block cutscene_camera_points;             /* scenario_cutscene_camera_point */
	struct tag_block cutscene_chapter_titles;            /* scenario_cutscene_title */
	long rapidly_dwindling_unused_space[27];
	struct tag_reference custom_object_names;
	struct tag_reference ingame_help_text;
	struct tag_reference hud_messages;
	struct tag_block structure_bsp_references;           /* scenario_structure_bsp_reference */
};

struct scenario_structure_bsp_reference
{
	long offset;
	long size;
	void *address;
	unsigned long unused[1];
	struct tag_reference structure_bsp;
};

struct scenario_object_name
{
	char name[32];
	short runtime_object_type;
	short runtime_scenario_datum_index;
};

struct scenario_device_group
{
	char name[32];
	real initial_value;
	unsigned long flags;
	unsigned long unused[3];
};

struct scenario_player
{
	real_point3d position;
	real facing;
	short team_index;
	short bsp_index;
	short game_type[4];
	long unused[6];
};

struct scenario_netgame_flag
{
	real_point3d position;
	real facing;
	short type;
	short team_index;
	long unused[32];
};

struct scenario_netgame_equipment
{
	unsigned long flags;
	short game_type[MAXIMUM_NETGAME_EQUIPMENT_GAME_TYPES];
	short team_index;
	short spawn_time;
	long run_time_spawned_item_index;
	long unused1[11];
	real_point3d position;
	real facing;
	struct tag_reference item_collection;
	long unused2[12];
};

struct scenario_starting_equipment
{
	unsigned long flags;
	short game_type[MAXIMUM_STARTING_EQUIPMENT_GAME_TYPES];
	long unused1[12];
	struct tag_reference item_collection[MAXIMUM_STARTING_EQUIPMENT_ITEM_COLLECTIONS];
	long unused2[12];
};

struct starting_weapon_info
{
	struct tag_reference weapon;
	short rounds_loaded;
	short rounds_total;
};

struct scenario_starting_profile
{
	char name[32];
	real starting_health;
	real starting_shield;
	struct starting_weapon_info starting_weapons[MAXIMUM_STARTING_WEAPONS];
	byte starting_grenade_counts[4];
	long unused[5];
};

struct scenario_trigger_volume
{
	short type;
	word pad;
	char name[32];
	union
	{
		struct
		{
			long unused[3];
			real_vector3d forward;
			real_vector3d up;
			real_point3d position;
			real_vector3d extents;
		} bounding_box;
		struct
		{
			long unused[9];
			real_rectangle3d rectangle;
		} world_aligned_bounding_box;
	};
};

struct scenario_bsp_switch_trigger_volume
{
	short trigger_volume_index;
	short source_bsp_index;
	short destination_bsp_index;
	short safe_flag_index;
};

struct scenario_cutscene_flag
{
	unsigned long flags;
	char name[32];
	real_point3d position;
	real_euler_angles2d facing;
	long unused[9];
};

struct scenario_cutscene_camera_point
{
	unsigned long flags;
	char name[32];
	long pad;
	real_point3d position;
	real_euler_angles3d orientation;
	real field_of_view;
	long unused[9];
};

struct scenario_cutscene_title
{
	long flags;
	char name[32];
	long pad0;
	rectangle2d bounds;
	short text_index;
	short style;
	short justification;
	short pad1;
	unsigned long text_flags;
	pixel32 foreground_color;
	pixel32 shadow_color;
	real fade_in_time;
	real up_time;
	real fade_out_time;
	long unused[4];
};

/* ---------- prototypes */

void scenario_initialize(void);
void scenario_initialize_for_new_map(void);
void scenario_dispose_from_old_map(void);
void scenario_frame_update(real dt);
boolean scenario_load(char const *name);
void scenario_unload(void);
long global_structure_bsp_tag_index_get(void);
void scenario_location_from_point(struct location *location, real_point3d const *point);
void scenario_location_from_line(struct location *location, struct location const *start_location, real_point3d const *start_point, real_point3d const *end_point);
void scenario_location_award_bonus(struct location *location);
struct material_definition *default_material_definition_get(void);
struct material_definition *scenario_material_definition_get(short material_type);
boolean scenario_location_deafening(struct location const *location);
real scenario_fog_at_point(struct location const *viewer_location, real_point3d const *viewer_point, real_point3d const *point);
boolean scenario_ensure_point_within_world(real_point3d *point);
long scenario_leaf_index_from_point(real_point3d const *point);
long scenario_get_sky_definition_index(short sky_index);
struct sky *scenario_get_sky(short sky_index);
void scenario_get_atmospheric_fog(short local_player_index, short sky_index, real_point3d *camera_point, struct render_fog *render_fog);
boolean scenario_test_pvs(short cluster_index0, short cluster_index1);
boolean scenario_test_pas(short cluster_index0, short cluster_index1);
boolean scenario_location_potentially_visible_local(struct location const *location);
boolean scenario_location_potentially_visible(struct location const *location);
short scenario_object_name_index_from_string(struct scenario *scenario, char const *name);
short scenario_get_fog_region_index(struct location const *location, real_point3d const *position);
long scenario_fog_region_get_fog_index(short fog_region_index);
boolean scenario_location_underwater(struct location const *location, real_point3d const *position, short *optional_weather_palette_index);
real scenario_location_water_depth(struct location const *location, real_point3d const *position);
boolean scenario_switch_structure_bsp(short structure_bsp_index);
void scenario_reload_structure_bsp_if_necessary(void);
short scenario_get_structure_reference_index_from_tag_index(struct scenario *scenario, long structure_bsp_index);
boolean scenario_trigger_volume_test_point(short trigger_volume_index, real_point3d const *position);
boolean scenario_trigger_volume_test_object(short trigger_volume_index, long object_index);
void scenario_get_sound_environment(long *background_sound_index, struct sound_environment const **sound_environment, boolean *crossed_water_boundary);
short global_structure_bsp_index_get(void);

#ifdef DEBUG
struct scenario *global_scenario_get(void);
struct scenario *global_scenario_try_and_get(void);
struct structure_bsp *global_structure_bsp_get(void);
struct collision_bsp *global_collision_bsp_get(void);
struct bsp3d *global_bsp3d_get(void);
struct game_globals *scenario_get_game_globals(void);
#else
#define global_scenario_get() (global_scenario)
#define global_scenario_try_and_get() (global_scenario)
#define global_structure_bsp_get() (global_structure_bsp)
#define global_collision_bsp_get() (global_collision_bsp)
#define global_bsp3d_get() (global_bsp3d)
#define scenario_get_game_globals() (global_game_globals)
#endif

/* ---------- globals */

extern long global_scenario_index;
extern struct scenario *global_scenario;
extern struct game_globals *global_game_globals;
extern short global_structure_bsp_index;
extern struct structure_bsp *global_structure_bsp;
extern struct collision_bsp *global_collision_bsp;
extern struct bsp3d *global_bsp3d;

#endif
