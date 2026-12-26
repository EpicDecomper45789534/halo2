#ifndef __ITEM_DEFINITIONS_H__
#define __ITEM_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define ITEM_DEFINITION_TAG 'item'

/* _item_definition.flags */
enum
{
	_item_always_maintains_z_up_bit = 0,
	_item_destroyed_by_explosions_bit,
	_item_antigravity_bit,
	NUMBER_OF_ITEM_DEFINITION_FLAGS
};

/* ---------- types */

struct _item_definition
{
	unsigned long flags;
	short hud_message_index;
	short inventory_sort_order;
	real scale;
	short hud_message_value_scale;
	word pad;
	long unused1[4];
	short function_modes[4];
	long unused2[41];
	struct tag_reference material_effects;
	struct tag_reference collision_sound;
	long unused3[30];
	real detonation_delay_timer_lower_bound;
	real detonation_delay_timer_upper_bound;
	struct tag_reference detonating_effect;
	struct tag_reference detonation_effect;
};

struct item_definition
{
	struct _object_definition object;
	struct _item_definition item;
};

/* ---------- macros */

#define item_definition_get(index) ((struct item_definition *)tag_get(ITEM_DEFINITION_TAG, index))

struct item_permutation_definition
{
	long unused1[8];
	real weight;
	struct tag_reference item;
	long unused2[8];
};

struct item_collection_definition
{
	struct tag_block permutations;                       /* item_permutation_definition */
	short spawn_time;
	short pad;
	long unused[19];
};

#define item_collection_definition_get(index) ((struct item_collection_definition *)tag_get('itmc', index))

#endif
