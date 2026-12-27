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
