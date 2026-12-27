#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/materials.h"
#include "main/console.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\material_effects.cpp"

enum e_material_effect_search
{
	_material_effect_search_sounds = 0,
	_material_effect_search_effects,
	k_number_of_material_effect_search_types
};

enum
{
	_material_effects_component_base = 0,
	_material_effects_component_sweetener,
	_material_effects_component_secondary,
	k_material_effects_component_count
};

/* ---------- globals */

bool debug_material_effects = false;
bool debug_material_default_effects = false;

/* ---------- public code */

real material_effect_max_distance(long material_effects_definition_index, e_effect_type effect_type)
{
	real max_distance = 10.0f;

	switch (effect_type)
	{
	case _material_effect_biped_walk:
	case _material_effect_biped_run:
	case _material_effect_biped_sliding:
	case _material_effect_biped_shuffle:
	case _material_effect_biped_jump:
	case _material_effect_biped_jump_land:
	case _material_effect_biped_sprint:
	case _material_effect_biped_bodyfall:
	case _material_effect_biped_unused_1:
	case _material_effect_biped_unused_2:
		max_distance = 10.0f;
		break;
	case _material_effect_collision_small:
		max_distance = 10.0f;
		break;
	case _material_effect_collision_medium:
		max_distance = 20.0f;
		break;
	case _material_effect_collision_large:
		max_distance = 40.0f;
		break;
	case _material_effect_grinding:
	case _material_effect_rolling:
		max_distance = 15.0f;
		break;
	case _material_effect_impact:
		max_distance = 50.0f;
		break;
	case _material_effect_fizzle:
	case _material_effect_overpenetrate:
	case _material_effect_attach:
	case _material_effect_bounce:
	case _material_effect_ricochet:
		max_distance = 20.0f;
		break;
	}

	return max_distance;
}

bool material_effect_visible(real_point3d const *point, long material_effects_definition_index, e_effect_type effect_type)
{
	real max_distance = material_effect_max_distance(material_effects_definition_index, effect_type);
	bool should_create_effects = active_user_close_to_point_not_deterministic(point, max_distance, _dont_adjust_for_fov_scale);

	return should_create_effects;
}
