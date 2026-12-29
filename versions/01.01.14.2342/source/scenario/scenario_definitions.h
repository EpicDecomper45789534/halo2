#ifndef __SCENARIO_DEFINITIONS_H__
#define __SCENARIO_DEFINITIONS_H__

/* ---------- headers */

#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

enum
{
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16,
	MAXIMUM_CUTSCENE_FLAGS_PER_SCENARIO = 512,
	MAXIMUM_CUTSCENE_CAMERA_POINTS_PER_SCENARIO = 512,
	MAXIMUM_CUTSCENE_TITLES_PER_SCENARIO = 64
};

/* ---------- types */

struct scenario_sky_reference
{
	struct tag_reference sky;
};

#endif
