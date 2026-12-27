#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\materials.cpp"

/* ---------- prototypes */

s_global_material_definition *global_get_material_internal(s_game_globals const *game_globals, c_global_material_type type);

/* ---------- globals */

c_global_material_type const k_global_material_type_invalid(c_global_material_type::_base_type_invalid);
c_global_material_type const k_global_material_type_default(c_global_material_type::_base_type_default);

/* ---------- public code */

c_global_material_type::c_global_material_type(string_id global_material_name)
{
	s_game_globals const *game_globals = scenario_get_game_globals();

	m_index = resolve_material_name(game_globals, global_material_name);
}

c_global_material_type::c_global_material_type(s_game_globals const *game_globals, string_id global_material_name)
{
	m_index = resolve_material_name(game_globals, global_material_name);
}

short c_global_material_type::resolve_material_name(s_game_globals const *game_globals, string_id global_material_name)
{
	match_assert(THIS_FILE, 71, game_globals != NULL);

	short material_index = NONE;

#if defined(DEBUG) && defined(TAG_BUILD)
	long scenario_type = global_scenario_type_try_and_get();

	if (scenario_type == _scenario_type_main_menu)
	{
		material_index = k_global_material_type_default.m_index;
	}
	else
#endif
	for (long global_material_index = 0; global_material_index < game_globals->materials.count; global_material_index++)
	{
		s_global_material_definition const *material = TAG_BLOCK_GET_ELEMENT(&game_globals->materials, global_material_index, s_global_material_definition const);

		if (global_material_name == material->material_name)
		{
			material_index = (short)global_material_index;
			break;
		}
	}

	return material_index;
}

c_global_material_type global_material_name_resolve(string_id name)
{
	return c_global_material_type(scenario_get_game_globals(), name);
}

s_global_material_definition *global_name_get_material(string_id name)
{
	c_global_material_type type = global_material_name_resolve(name);
	s_global_material_definition *result = global_get_material(type);

	return result;
}

s_global_material_definition *global_get_material_internal(s_game_globals const *game_globals, c_global_material_type type)
{
	return type.get_material(game_globals);
}

s_global_material_definition *global_get_material(c_global_material_type type)
{
	return type.get_material(scenario_get_game_globals());
}
