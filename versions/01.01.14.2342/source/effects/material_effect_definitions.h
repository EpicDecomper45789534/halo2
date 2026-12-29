#ifndef __MATERIAL_EFFECT_DEFINITIONS_H__
#define __MATERIAL_EFFECT_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define MATERIAL_EFFECTS_DEFINITION_TAG 'foot'

/* ---------- types */

struct material_effects_definition
{
	struct tag_block effects;
	long unused[32];
};

struct material_effect
{
	struct tag_block materials;
	long unused[4];
};

struct material_effect_material
{
	struct tag_reference effect;
	struct tag_reference sound;
	long unused[4];
};

#endif
