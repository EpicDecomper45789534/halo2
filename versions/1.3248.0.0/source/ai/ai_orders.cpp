#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_orders.h"
#include "ai/ai_script.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cseries/cseries_errors.h"
#include "game/game_save.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_orders.cpp"

enum
{
	k_maximum_triggers = 256
};

enum
{
	_condition_inverted_bit = 0
};

enum
{
	_condition_a_or_greater_alive = 0,
	_condition_a_or_fewer_alive,
	_condition_x_or_greater_strength,
	_condition_x_or_less_strength,
	_condition_if_enemy_sighted,
	_condition_after_a_ticks,
	_condition_alerted_by_squad,
	_condition_script_ref_true,
	_condition_script_ref_false,
	_condition_trigger_volume_any_true,
	_condition_trigger_volume_all_true,
	_condition_combat_status_a_or_more,
	_condition_combat_status_a_or_less,
	_condition_arrived,
	_condition_in_vehicles,
	_condition_sighted_player,
	_condition_a_or_greater_fighting,
	_condition_a_or_fewer_fighting,
	_condition_player_nearby,
	_condition_player_not_shooting,
	_condition_game_safe_to_save,
	k_condition_type_count
};

/* ---------- types */

struct order_completion_condition_definition
{
	short rule_type;
	short squad_index;
	short squad_group_index;
	short a;
	real x;
	short trigger_volume_index;
	byte pad0e[0x2];
	char exit_condition_script[32];
	short exit_condition_script_index;
	dword flags;
};

#ifdef TAG_BUILD
struct orders_area_reference_definition_v1
{
	long flags;
	short zone_index;
	short area_index;
};

struct area_reference_definition
{
	short area_index;
	word pad;
	long deprecated;
	byte pad08[0x2C];
};

struct order_completion_definition
{
	short combination_rule;
	short next_order_index;
	byte pad04[0x30];
	tag_block conditions;                         /* order_completion_condition_definition */
};

struct orders_definition_v1
{
	char name[32];
	short style;
	dword flags;
	short force_combat_status;
	byte pad2a[0xA];
	char script_name[32];
	short enter_script_index;
	short follow_squad_index;
	real follow_radius;
	tag_block old_area_set;                       /* area_reference_definition */
	tag_block area_set;                           /* orders_area_reference_definition */
	byte pad74[0x24];
	tag_block completions;                        /* order_completion_definition */
	byte pada4[0x30];
	tag_block order_endings;                      /* order_ending_definition */
};

struct orders_definition_v2
{
	char name[32];
	short style;
	dword flags;
	short force_combat_status;
	byte pad2a[0xA];
	char script_name[32];
	short enter_script_index;
	short follow_squad_index;
	real follow_radius;
	tag_block area_set;                           /* orders_area_reference_definition */
	tag_block special_movement;                   /* special_movement_definition */
	byte pad74[0xC];
	tag_block order_endings;                      /* order_ending_definition */
};
#endif

/* ---------- prototypes */

bool orders_complete(order_ending_definition *ending, long squad_index, long squad_group_index);
bool squad_condition_satisfied(order_completion_condition_definition *condition, long squad_index, bool *error_occurred);
bool group_condition_satisfied(order_completion_condition_definition *condition, long squad_group_index, bool *error_occurred);
bool players_in_trigger_volume(short trigger_volume_index, bool all);
#ifndef TAG_BUILD
static void verify_script_index(short index, char const *name);
#endif
bool ai_verify_order(long order_index, bool report_errors);
bool ai_verify_trigger(long trigger_index, bool report_errors);

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern tag_block_definition style_palette_block;
extern tag_block_definition scenario_trigger_volume_block;
extern tag_block_definition squad_groups_block;
extern tag_block_definition squads_block;
extern tag_block_definition areas_block;
extern tag_block_definition zone_block;
extern tag_block_definition special_movement_block;
extern tag_block_definition order_completion_block;
extern tag_block_definition order_ending_block;

static char *format_order_completion_condition(long tag_index, tag_block *block, long element_index, char *string, long size);
static tag_block *custom_area_block_search(long tag_index, tag_field const *field, void const *block_index_reference, void const *parent_element);
static bool custom_area_block_matches(tag_field const *field, tag_block_definition const *block_definition);
static char *format_area_reference(long tag_index, tag_block *block, long element_index, char *string, long size);
static bool translate_area_reference_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_orders_v1_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool translate_orders_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

#endif

#ifdef TAG_BUILD

bool trigger_verify_script_references(trigger_definition *trigger, bool suppress_errors)
{
	bool valid = true;

	for (long i = 0; i < trigger->conditions.count; i++)
	{
		order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(&trigger->conditions, i, order_completion_condition_definition);

		if (condition->rule_type == _condition_script_ref_true || condition->rule_type == _condition_script_ref_false)
		{
			condition->exit_condition_script_index = hs_find_script_by_name(condition->exit_condition_script);
			if (condition->exit_condition_script_index == NONE && !suppress_errors)
			{
				error(_error_category_design, _error_silent, "AI ERROR: Condition script '%s' not found for trigger %s", condition->exit_condition_script, trigger->name);
				valid = false;
			}
		}
	}

	return valid;
}

#else

static void verify_script_index(short index, char const *name)
{
	match_vassert(
		THIS_FILE,
		709,
		index == NONE || index == hs_find_script_by_name(name),
		csnzprintf(temporary, sizeof(temporary), "script '%s'(%d) doesn't match actual script index '%d'", name, index, hs_find_script_by_name(name)));
}

bool trigger_verify_script_references(trigger_definition *trigger, bool suppress_errors)
{
	bool valid = true;

	for (long i = 0; i < trigger->conditions.count; i++)
	{
		order_completion_condition_definition *condition = TAG_BLOCK_GET_ELEMENT(&trigger->conditions, i, order_completion_condition_definition);

		if (condition->rule_type == _condition_script_ref_true || condition->rule_type == _condition_script_ref_false)
		{
			verify_script_index(condition->exit_condition_script_index, condition->exit_condition_script);
		}
	}

	return valid;
}

#endif
