#include "mcc/vista.h"

/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "ai/ai_dialogue.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "cseries/sort.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/materials.h"
#include "game/multiplayer_definitions.h"
#include "interface/interface.h"
#include "main/level_definitions.h"
#include "physics/physics_constants.h"
#include "rasterizer/rasterizer_vertex_shader_definitions.h"
#include "architect/h2alang/h2alang.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_globals.cpp"

enum
{
	_material_type_dirt = 0,
	_material_type_sand,
	_material_type_stone,
	_material_type_snow,
	_material_type_wood,
	_material_type_metal_hollow,
	_material_type_metal_thin,
	_material_type_metal_thick,
	_material_type_rubber,
	_material_type_glass,
	_material_type_force_field,
	_material_type_grunt,
	_material_type_hunter_armor,
	_material_type_hunter_skin,
	_material_type_elite,
	_material_type_jackal,
	_material_type_jackal_energy_shield,
	_material_type_engineer_skin,
	_material_type_engineer_force_field,
	_material_type_flood_combat_form,
	_material_type_flood_carrier_form,
	_material_type_cyborg_armor,
	_material_type_cyborg_energy_shield,
	_material_type_human_armor,
	_material_type_human_skin,
	_material_type_sentinel,
	_material_type_monitor,
	_material_type_plastic,
	_material_type_water,
	_material_type_leaves,
	_material_type_elite_energy_shield,
	_material_type_ice,
	_material_type_hunter_shield,
	NUMBER_OF_MATERIAL_TYPES
};

#ifdef TAG_BUILD

enum
{
	GAME_GLOBALS_VERSION = 3,
	NUMBER_OF_RASTERIZER_DATA_FLAGS = 1,
	k_global_vertex_shader_count = 24,
	k_game_globals_maximum_multiplayer_colors = 32
};

enum
{
	_global_sound_enter_water = 0,
	_global_sound_leave_water,
	NUMBER_OF_GLOBAL_SOUNDS
};

#define DEFAULT_GRAVITY 3.2086613f

#define DEFAULT_MINIMUM_ACTION_HOLD_TIME 0.2333f

#define DEFAULT_SOUND_CLASSES_NAME "@default_sound_classes@"

#endif // TAG_BUILD

/* ---------- types */

struct s_game_globals_difficulty_information
{
	real game_difficulty_values[NUMBER_OF_GAME_DIFFICULTY_VALUES][k_campaign_difficulty_levels_count];
	dword unused[21];
};

#ifdef TAG_BUILD

struct s_game_globals_tag_reference
{
	tag_reference reference;
};

struct s_vertex_shader_reference
{
	tag_reference vertex_shader;
};

struct s_game_globals_multiplayer_ui
{
	tag_reference random_player_names;
	tag_block obsolete_profile_colors;            /* real_rgb_color */
	tag_block team_colors;                        /* real_rgb_color */
	tag_reference team_names;
};

struct s_game_globals_multiplayer_information
{
	tag_reference flag;
	tag_reference player_unit;
	tag_block vehicles;                           /* s_game_globals_tag_reference */
	tag_reference hill_shader;
	tag_reference flag_shader;
	tag_reference ball;
	tag_block sounds;                             /* s_game_globals_tag_reference */
	tag_reference in_game_text;
	long unused1[10];
	tag_block general_events;
	tag_block slayer_events;
	tag_block ctf_events;
	tag_block oddball_events;
	tag_block unused2;
	tag_block king_events;
};

#endif // TAG_BUILD

/* ---------- prototypes */

#ifdef TAG_BUILD
c_global_material_type global_material_name_resolve_internal(s_game_globals const *game_globals, string_id name);
bool sound_classes_tag_fixup(long sound_classes_index);

wchar_t *format_player_representation(long tag_index, tag_block *block, long block_index, wchar_t *string, long string_size);
static void recursive_material_inherit(s_game_globals *game_globals, c_global_material_type parent_type, short depth);
#endif // TAG_BUILD
real game_difficulty_get_value_by_difficulty(short value_type, short difficulty);

/* ---------- globals */

short const global_difficulty_friend_settings[NUMBER_OF_GAME_DIFFICULTY_VALUES] =
{
	_game_difficulty_friend_damage_scale,
	_game_difficulty_friend_vitality_scale,
	_game_difficulty_friend_shield_scale,
	_game_difficulty_friend_recharge_scale,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE,
	NONE
};

char const *global_material_type_strings[NUMBER_OF_MATERIAL_TYPES] =
{
	"dirt",
	"sand",
	"stone",
	"snow",
	"wood",
	"metal (hollow)",
	"metal (thin)",
	"metal (thick)",
	"rubber",
	"glass",
	"force field",
	"grunt",
	"hunter armor",
	"hunter skin",
	"elite",
	"jackal",
	"jackal energy shield",
	"engineer skin",
	"engineer force field",
	"flood combat form",
	"flood carrier form",
	"cyborg armor",
	"cyborg energy shield",
	"human armor",
	"human skin",
	"sentinel",
	"monitor",
	"plastic",
	"water",
	"leaves",
	"elite energy shield",
	"ice",
	"hunter shield"
};

#ifdef TAG_BUILD

enum_definition global_material_type_enum =
{
	NUMBEROF(global_material_type_strings),
	global_material_type_strings
};

extern bool g_cache_file_build_in_progress;

extern enum_definition global_grenade_type_enum;

extern tag_block_definition g_null_block;
extern tag_block_definition game_engine_general_event_block;
extern tag_block_definition game_engine_slayer_event_block;
extern tag_block_definition game_engine_ctf_event_block;
extern tag_block_definition game_engine_oddball_event_block;
extern tag_block_definition game_engine_king_event_block;
extern tag_block_definition materials_block;
extern tag_block_definition runtime_levels_definition_block;
extern tag_block_definition sound_globals_block;
extern tag_block_definition ui_levels_definition_block;

extern tag_reference_definition global_bitmap_reference;
extern tag_reference_definition global_bitmap_reference_optional;
extern tag_reference_definition global_camera_track_reference;
extern tag_reference_definition global_color_table_reference;
extern tag_reference_definition global_damage_reference;
extern tag_reference_definition global_effect_reference;
extern tag_reference_definition global_equipment_reference;
extern tag_reference_definition global_hud_globals_reference;
extern tag_reference_definition global_hud_number_reference;
extern tag_reference_definition item_reference;
extern tag_reference_definition global_lighting_variables_reference;
extern tag_reference_definition global_multilingual_unicode_string_list_reference;
extern tag_reference_definition any_tag_reference;
extern tag_reference_definition global_projectile_reference;
extern tag_reference_definition global_shader_reference;
extern tag_reference_definition global_sound_reference;
extern tag_reference_definition global_user_interface_globals_reference;

/* what the editor offers for the name of a new material; its type is not known */
class c_material_string_editor;
extern c_material_string_editor g_material_string_editor;

char const *global_player_character_type_names[k_player_character_type_count] =
{
	"masterchief",
	"dervish",
	"chief multiplayer",
	"elite multiplayer"
};

char const *global_vertex_shader_names[k_global_vertex_shader_count] =
{
	"bloom",
	"convolution",
	"debug",
	"decal",
	"effect",
	"effect_billboarded",
	"effect_parallel",
	"effect_parallel_pushed",
	"effect_perpendicular",
	"filter_copy",
	"lens_flare",
	"lens_flare_horrible_legacy",
	"screen",
	"screen_old",
	"screen2_old",
	"stencil_debug_view",
	"screen_xform_4",
	"stencil_shadow_cap_proj",
	"stencil_shadow_stitch_no_proj",
	"stencil_shadow_stitch_proj",
	"screen_hud",
	"weather plate",
	"weather particle",
	"decal_hardcoded"
};

char const *global_sound_names[NUMBER_OF_GLOBAL_SOUNDS] =
{
	"enter water",
	"leave water"
};

#endif // TAG_BUILD

real game_difficulty_get_value(short value_type)
{
	return game_difficulty_get_value_by_difficulty(value_type, game_difficulty_level_get());
}

e_language get_map_language(void)
{
	e_language language = _language_english;
	struct scenario *scenario = global_scenario_try_and_get();

	if (scenario)
	{
		s_game_globals *globals = scenario_get_game_globals();

		if (globals->language >= 0 && globals->language < k_language_count)
		{
			language = globals->language;
		}
	}

	return language;
}
