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

/* ---------- prototypes */

bool players_in_trigger_volume(short trigger_volume_index, bool all);
void verify_script_index(short index, char const *name);

/* ---------- globals */

c_static_flags<k_maximum_triggers> *g_trigger_activations;

/* ---------- code */

void orders_initialize(void)
{
	g_trigger_activations = (c_static_flags<k_maximum_triggers> *)game_state_malloc("orders activations", NULL, sizeof(c_static_flags<k_maximum_triggers>));
}

short order_dialogue_type_convert(short type)
{
	short result = NONE;

	if (type == 0)
	{
		result = NONE;
	}
	else
	{
		result = type + _dialogue_new_order_advance - 1;
	}

	return result;
}

bool players_in_trigger_volume(short trigger_volume_index, bool all)
{
	c_data_iterator<player_datum> player_iterator;
	bool result = false;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		bool inside = scenario_trigger_volume_test_object(trigger_volume_index, player->unit_index);

		if (all)
		{
			/* an original bug: result starts as false, so with all set this is never true */
			result &= inside;
		}
		else if (inside)
		{
			result = inside;
			break;
		}
	}

	return result;
}

bool orders_verify_script_references(orders_definition *orders, bool suppress_errors)
{
	bool valid = true;

	verify_script_index(orders->enter_script_index, orders->script_name);

	return valid;
}

void verify_script_index(short index, char const *name)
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
