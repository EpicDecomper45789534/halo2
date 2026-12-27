#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/squads.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_scenario_definitions.cpp"

enum
{
	MAXIMUM_DIALOGUE_VARIANTS_PER_CONVERSATION_PARTICIPANT = 6
};

enum
{
	_zone_manual_structure_bsp_index_bit = 0
};

/* ---------- public code */

short ai_scenario_find_cluster_index(structure_bsp *structure_bsp, real_point3d const *position)
{
	short cluster_index = NONE;
	real_point3d adjusted_position;

	point_from_line3d(position, global_up3d, 0.1f, &adjusted_position);
	long leaf_index = bsp3d_test_point(
		(bsp3d const *)TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 647, structure_bsp)->collision_bsp, 0, collision_bsp),
		0,
		&adjusted_position);
	if (leaf_index != NONE)
	{
		cluster_index = (TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 651, structure_bsp)->leaves, leaf_index, structure_leaf const))->cluster_index;
	}

	return cluster_index;
}
