#ifndef __MULTIPLAYER_SCENARIO_DESCRIPTION_H__
#define __MULTIPLAYER_SCENARIO_DESCRIPTION_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MULTIPLAYER_SCENARIO_DESCRIPTION_TAG 'mply'

enum
{
	MAXIMUM_NUMBER_OF_MULTIPLAYER_SCENARIOS = 32
};

/* ---------- types */

struct multiplayer_scenario_description_item
{
	struct tag_reference descriptive_bitmap;
	struct tag_reference displayed_map_name;
	char scenario_tag_directory_path[32];
	long unused[1];
};

struct multiplayer_scenario_description
{
	struct tag_block multiplayer_scenarios;             /* multiplayer_scenario_description_item */
};

/* ---------- prototypes */

struct multiplayer_scenario_description_item *multiplayer_scenario_description_get_list(word *count);
boolean map_name_from_multiplayer_scenario_description_item(struct multiplayer_scenario_description_item *item, char *buffer, long buffer_size);

#endif
