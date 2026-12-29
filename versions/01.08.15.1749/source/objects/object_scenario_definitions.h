#ifndef __OBJECT_SCENARIO_DEFINITIONS_H__
#define __OBJECT_SCENARIO_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

/* scenario_object_datum.placement_flags */
enum
{
	_scenario_object_placement_not_automatic_bit = 0
};

/* ---------- types */

struct scenario_object_palette_entry
{
	struct tag_reference reference;
	unsigned long unused[8];
};

struct scenario_object_datum
{
	short palette_entry_index;
	short name_index;
	word placement_flags;
	short variant_number;
	real_point3d position;
	real_euler_angles3d rotation;
	word on_bsp_flags;
	word misc_flags;
	unsigned long unused;
};

struct scenario_object_permutation
{
	unsigned long change_colors[4];
	byte region_permutations[8];
	unsigned long unused2[2];
};

#endif
