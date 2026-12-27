#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math.h"
#include "physics/character_physics_definitions.h"
#include "tag_files/tag_groups.h"
#include "havok_tag_shapes.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\character_physics_definitions.cpp"

/* ---------- macros */

#define character_physics_definition_get_pill(character_physics_definition, pills_block_index) \
	TAG_BLOCK_GET_ELEMENT(&(character_physics_definition)->pills, pills_block_index, s_physics_model_pill)

/* ---------- public code */

hkShape const *character_physics_definition_get_shape(s_character_physics_definition const *character_physics_definition, s_character_physics_definition::e_shape_type type)
{
	hkShape const *shape = NULL;

	if (character_physics_definition->pills.count != 0)
	{
		shape = reinterpret_cast<hkShape const *>(&character_physics_definition_get_pill(character_physics_definition, type)->pill_shape);
	}
	else
	{
		shape = reinterpret_cast<hkShape const *>(&TAG_BLOCK_GET_ELEMENT(&character_physics_definition->spheres, type, s_physics_model_sphere)->transform_shape);
	}

	return shape;
}
