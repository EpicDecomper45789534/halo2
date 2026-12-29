/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h>
#include <string.h>
#include "scenario/multiplayer_scenario_description.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\scenario\\multiplayer_scenario_description.c"

/* ---------- public code */

struct multiplayer_scenario_description_item *multiplayer_scenario_description_get_list(
	word *count)
{
	struct multiplayer_scenario_description_item *result;
	long scenario_list_index;

	match_assert(THIS_FILE, 60, count);
	scenario_list_index = tag_loaded(MULTIPLAYER_SCENARIO_DESCRIPTION_TAG, "ui\\multiplayer_scenarios");

	if (scenario_list_index != NONE)
	{
		struct multiplayer_scenario_description *scenario_list = tag_get(MULTIPLAYER_SCENARIO_DESCRIPTION_TAG, scenario_list_index);

		match_assert(THIS_FILE, 66, scenario_list);
		result = scenario_list->multiplayer_scenarios.address;
		*count = (word)scenario_list->multiplayer_scenarios.count;
	}
	else
	{
		result = NULL;
		*count = 0;
	}

	return result;
}

boolean map_name_from_multiplayer_scenario_description_item(
	struct multiplayer_scenario_description_item *item,
	char *buffer,
	long buffer_size)
{
	long i;

	match_assert(THIS_FILE, 88, item);
	buffer[0] = '\0';

	for (i = csstrlen(item->scenario_tag_directory_path); i >= 0; i--)
	{
		if (item->scenario_tag_directory_path[i] == '\\')
		{
			_snprintf(buffer, buffer_size, "%s\\%s", item->scenario_tag_directory_path, &item->scenario_tag_directory_path[i + 1]);
			break;
		}
	}

	return TRUE;
}
