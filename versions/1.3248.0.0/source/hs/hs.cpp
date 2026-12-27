#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

#include <stddef.h>
#include <stdio.h>
#include <ctype.h>
#include <string.h>
#include "ai/actor_types.h"
#include "ai/ai.h"
#include "ai/ai_orders.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/behavior.h"
#include "ai/cl_engine.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "cseries/progress.h"
#include "cseries/sort.h"
#include "cutscene/recorded_animation_definitions.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "hs/hs.h"
#include "hs/hs_compile.h"
#include "hs/hs_function.h"
#include "hs/hs_globals_external.h"
#include "hs/hs_runtime.h"
#include "hs/hs_scenario_definitions.h"
#include "hs/object_lists.h"
#include "interface/hud.h"
#include "interface/hud_definitions.h"
#include "interface/hud_messaging_definitions.h"
#include "interface/interface.h"
#include "main/console.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "tag_files/tag_group_tags.h"
#include "models/model_definitions.h"
#include "networking/network_event.h"
#include "objects/object_types.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/string_ids.h"

#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\hs\\hs.cpp"

void hs_tokens_enumerate_add_string(char const *string);
void hs_enumerate_from_string_list(char const **strings, short start_index, short count);

/* ---------- code */

void hs_dispose_from_old_map(void)
{
	hs_node_gc();

	if (!TEST_BIT(g_hs_syntax_data->flags, _data_array_disconnected_bit))
	{
		data_disconnect(g_hs_syntax_data);
	}

	hs_runtime_dispose_from_old_map();
	object_lists_dispose_from_old_map();
}

real hs_ticks_to_seconds(long hs_ticks)
{
	return (real)hs_ticks / 30.0f;
}

void hs_node_gc(void);

#ifdef DEBUG
hs_function_definition const *hs_function_get(short function_index)
{
	match_assert(THIS_FILE, 690, function_index>=0 && function_index<hs_function_table_count);

	return hs_function_table[function_index];
}
#endif

short hs_find_function_by_name(char const *name, short num_arguments)
{
	for (long function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		hs_function_definition const *function_definition = hs_function_table[function_index];

		if (!csstricmp(function_definition->name, name) &&
			(TEST_BIT(function_definition->flags, _hs_function_flag_internal) || num_arguments == NONE || hs_function_table[function_index]->formal_parameter_count == num_arguments))
		{
			return (short)function_index;
		}
	}

	return NONE;
}

void hs_enumerate_special_form_names(void)
{
	hs_tokens_enumerate_add_string("script");
	hs_tokens_enumerate_add_string("global");
}

void hs_enumerate_script_type_names(void)
{
	hs_enumerate_from_string_list(hs_script_type_names, 0, NUMBER_OF_HS_SCRIPT_TYPES);
}

void hs_enumerate_type_names(void)
{
	hs_enumerate_from_string_list(hs_type_names, FIRST_HS_TYPE, NUMBER_OF_HS_NODE_TYPES);
}

void hs_enumerate_function_names(void)
{
	for (long function_index = 0; function_index < hs_function_table_count; function_index++)
	{
		hs_tokens_enumerate_add_string(hs_function_get(function_index)->name);
	}
}

static short enumeration_count;
static short enumeration_maximum_count;
static char const **enumeration_results;
static char const *enumeration_substring;
static bool recompile;
bool hs_scenario_postprocess(bool hack);
short hs_find_script_by_name(char const *name);
void hs_enumerate_block_data(tag_block *block, short element_offset, long size);

void hs_initialize_for_new_map(void)
{
	scenario *scenario = global_scenario_index != NONE ? global_scenario_get() : NULL;

	match_assert(THIS_FILE, 538, TEST_BIT(g_hs_syntax_data->flags, _data_array_disconnected_bit));

	if (scenario)
	{
		hs_scenario_postprocess(false);
	}

	object_lists_initialize_for_new_map();
	hs_runtime_initialize_for_new_map();
}

void hs_recompile(void)
{
	recompile = true;
}

short hs_find_script_by_name(char const *name)
{
	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		short script_index;

		for (script_index = 0; script_index < scenario->hs_scripts.count; script_index++)
		{
			hs_script *script = TAG_BLOCK_GET_ELEMENT(&scenario->hs_scripts, script_index, hs_script);

			if (!csstricmp(name, script->name))
			{
				return script_index;
			}
		}
	}

	return NONE;
}

hs_global_external *hs_global_external_get(short global_index)
{
	match_assert(THIS_FILE, 744, global_index>=0 && global_index<k_hs_external_global_count);

	return hs_external_globals[global_index];
}

short hs_global_get_type(short designator)
{
	if (designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		return match_assert_return(THIS_FILE, 755, HS_GLOBAL_EXTERNAL_GET(HS_GLOBAL_INDEX(designator)))->type;
	}
	else
	{
		return match_assert_return(THIS_FILE, 759, HS_GLOBAL_INTERNAL_GET(HS_GLOBAL_INDEX(designator)))->type;
	}
}

char const *hs_global_get_name(short designator)
{
	if (designator & FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT))
	{
		return match_assert_return(THIS_FILE, 769, HS_GLOBAL_EXTERNAL_GET(HS_GLOBAL_INDEX(designator)))->name;
	}
	else
	{
		return match_assert_return(THIS_FILE, 773, HS_GLOBAL_INTERNAL_GET(HS_GLOBAL_INDEX(designator)))->name;
	}
}

short hs_find_global_by_name(char const *name)
{
	short global_index;

	for (global_index = 0; global_index < k_hs_external_global_count; global_index++)
	{
		if (!csstricmp(name, match_assert_return(THIS_FILE, 784, HS_GLOBAL_EXTERNAL_GET(global_index))->name))
		{
			return HS_GLOBAL_INDEX(global_index) | FLAG(HS_GLOBAL_DESIGNATOR_EXTERNAL_BIT);
		}
	}

	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();

		for (global_index = 0; global_index < scenario->hs_globals.count; global_index++)
		{
			if (!csstricmp(name, match_assert_return(THIS_FILE, 793, HS_GLOBAL_INTERNAL_GET(global_index))->name))
			{
				return HS_GLOBAL_INDEX(global_index);
			}
		}
	}

	return NONE;
}

void hs_tokens_enumerate_add_string(char const *string)
{
	match_assert(THIS_FILE, 848, enumeration_results);

	if (enumeration_count < enumeration_maximum_count && !csstrnicmp(string, enumeration_substring, strlen(enumeration_substring)))
	{
		enumeration_results[enumeration_count++] = string;
	}
}

void hs_enumerate_from_string_list(char const **strings, short start_index, short count)
{
	for (short index = start_index; index < count; index++)
	{
		hs_tokens_enumerate_add_string(strings[index]);
	}
}

void hs_enumerate_ai_names(void)
{
#ifndef TAG_BUILD
	if (global_scenario_index != NONE)
	{
		scenario *scenario = global_scenario_get();

		for (long squad_index = 0; squad_index < scenario->ai_squads.count; squad_index++)
		{
			hs_tokens_enumerate_add_string(TAG_BLOCK_GET_ELEMENT(&scenario->ai_squads, squad_index, squad_definition)->name);
		}

		for (long squad_group_index = 0; squad_group_index < scenario->ai_squad_groups.count; squad_group_index++)
		{
			hs_tokens_enumerate_add_string(TAG_BLOCK_GET_ELEMENT(&scenario->ai_squad_groups, squad_group_index, squad_group_definition)->name);
		}

		for (long zone_index = 0; zone_index < scenario->ai_zones.count; zone_index++)
		{
			hs_tokens_enumerate_add_string(TAG_BLOCK_GET_ELEMENT(&scenario->ai_zones, zone_index, zone_definition)->name);
		}

		for (long order_index = 0; order_index < scenario->ai_orders.count; order_index++)
		{
			hs_tokens_enumerate_add_string(TAG_BLOCK_GET_ELEMENT(&scenario->ai_orders, order_index, orders_definition)->name);
		}

		if (scenario->cs_script_data.count > 0)
		{
			cs_script_data *sdata = cs_scenario_get_script_data(scenario);

			for (long cs_index = 0; cs_index < sdata->point_sets.count; cs_index++)
			{
				hs_tokens_enumerate_add_string(cs_get_point_set(cs_index)->name);
			}
		}
	}
#endif
}

void hs_enumerate_navpoints(void)
{
#ifndef TAG_BUILD
	if (global_scenario_index != NONE && interface_get_tag_index(_interface_hud_globals) != NONE)
	{
		hud_globals_definition *hud_globals = (hud_globals_definition *)tag_get(HUD_GLOBALS_DEFINITION_TAG, interface_get_tag_index(_interface_hud_globals));

		match_assert(THIS_FILE, 1144, hud_globals);

		hs_enumerate_block_data(&hud_globals->waypoint.arrows, offsetof(hud_waypoint_arrow, name), sizeof(hud_waypoint_arrow));
	}
#endif
}

bool hs_evaluate_by_name(char const *script_name, bool interactive)
{
	bool success;
	short script_index = hs_find_script_by_name(script_name);

	if (script_index != NONE)
	{
		hs_script *script = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->hs_scripts, script_index, hs_script);

		hs_runtime_evaluate(script->root_expression_index, interactive);
		success = true;
	}
	else
	{
		success = false;
	}

	return success;
}
