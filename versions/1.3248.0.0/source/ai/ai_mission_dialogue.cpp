#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_mission_dialogue.h"
#include "ai/ai_orders.h"
#include "ai/ai_script.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_globals.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_mission_dialogue.cpp"

enum
{
	k_max_variants_per_line = 10,
	k_max_lines_per_scenario = 500,
	k_max_roles_per_scene = 10,
	k_max_scenes_per_scenario = 100
};

enum
{
	k_maximum_ai_scenes = 128,
	k_maximum_role_sets = 12,
	k_maximum_scene_roles = 10,
	k_maximum_string_id_length = 128
};

enum
{
	_ai_scene_flag_can_play_multiple_times_bit = 0
};

enum
{
	_ai_scene_trigger_flag_not_bit = 0
};

enum
{
	_ai_scene_role_group1 = 0,
	_ai_scene_role_group2,
	_ai_scene_role_group3,
	k_ai_scene_role_group_count
};

/* ---------- types */

struct ai_scene_trigger_reference
{
	unsigned long flags;
	short trigger_index;
};

struct ai_scene_trigger
{
	short combination_rule;
	tag_block triggers;
};

struct ai_scene_role_variant
{
	string_id variant_designation;
};

struct role_set
{
	long actor_indices[k_maximum_scene_roles];
	real weights[k_maximum_scene_roles];
	string_id variant_names[k_maximum_scene_roles];
	short model_variant_indices[k_maximum_scene_roles];
};

/* ---------- globals */

unsigned long *g_scenes_played;

/* ---------- public code */

void mission_dialogue_initialize(void)
{
	g_scenes_played = (unsigned long *)game_state_malloc(
		"scenes played",
		NULL,
		BIT_VECTOR_SIZE_IN_LONGS(k_maximum_ai_scenes) * sizeof(unsigned long));
}
