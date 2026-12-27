#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/allocation.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game_time.h"
#include "game/players.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"

// impacts.h needs only the constraint reference from the physics model.
#define __PHYSICS_MODEL_DEFINITIONS_H__
struct s_physics_model_constraint_reference
{
	short constraint_type;
	short constraint_type_index;
};

#include "physics/impacts.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\impacts.cpp"

static real const g_minimum_time_between_collision_effects = 0.2f;

/* ---------- macros */

#define impact_array_get(impact_array_index) (DATUM_GET(g_impact_array_data, impact_array_index, s_impact_array_datum))

/* ---------- types */

class c_havok_component;

struct s_impact_array_datum
{
	short identifier;
	short impact_indexes_count;
	long impact_indexes[k_maximum_impacts_per_havok_component];
};

struct s_impact_globls
{
	long highest_score_index;
	long sorted_indexes[c_impact::k_maximum_impact_count];
	c_data_iterator<c_havok_component> havok_component_iterator;
};

/* ---------- globals */

extern s_data_array *g_havok_component_data;
s_impact_globls g_impact_globals;
s_data_array *g_impact_array_data;
s_data_array *g_impact_data;

/* ---------- code */

void impacts_initialize_global_allocations()
{
	match_assert(THIS_FILE, 109, g_impact_data==NULL);
	match_assert(THIS_FILE, 110, g_impact_array_data==NULL);

	g_impact_data = data_new("impacts", c_impact::k_maximum_impact_count, sizeof(c_impact), 0, THIS_FILE, 112, g_normal_allocation);
	g_impact_array_data = data_new("impact arrarys", c_impact::k_maximum_impact_count, sizeof(s_impact_array_datum), 0, THIS_FILE, 113, g_normal_allocation);

	match_assert(THIS_FILE, 115, g_impact_data!=NULL);
	match_assert(THIS_FILE, 116, g_impact_array_data!=NULL);
}

void impacts_dispose_global_allocations()
{
	match_assert(THIS_FILE, 124, g_impact_data!=NULL);
	match_assert(THIS_FILE, 125, g_impact_array_data!=NULL);

	data_dispose(g_impact_data, THIS_FILE, 127);
	data_dispose(g_impact_array_data, THIS_FILE, 128);

	g_impact_data = NULL;
	g_impact_array_data = NULL;
}

void impacts_initialize_for_new_map()
{
	data_make_valid(g_impact_data);
	data_make_valid(g_impact_array_data);

	g_impact_globals.highest_score_index = NONE;
}

void impacts_initialize_for_new_structure_bsp()
{
	g_impact_globals.havok_component_iterator.begin(g_havok_component_data);
}

void impacts_flush()
{
	match_assert(THIS_FILE, 182, g_impact_data);
	match_assert(THIS_FILE, 183, g_impact_array_data);

	data_delete_all(g_impact_data);
	data_delete_all(g_impact_array_data);

	match_assert(THIS_FILE, 188, g_impact_data->actual_count==0);
	match_assert(THIS_FILE, 189, g_impact_array_data->actual_count==0);
}

void impact_array_add_impact(long impact_array_index, long impact_datum_index)
{
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	match_assert(THIS_FILE, 350, _tmpl_IN_RANGE<int>(impact_array->impact_indexes_count, 0, static_cast<long>(NUMBEROF(impact_array->impact_indexes)-1)));

	impact_array->impact_indexes[impact_array->impact_indexes_count++] = impact_datum_index;
}

void impact_array_remove_impact(long impact_array_index, long impact_datum_index)
{
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	bool found = false;

	match_assert(THIS_FILE, 365, _tmpl_IN_RANGE<int>(impact_array->impact_indexes_count, 1, static_cast<long>(NUMBEROF(impact_array->impact_indexes))));

	for (long imapct_datum_array_index = 0; imapct_datum_array_index < impact_array->impact_indexes_count; imapct_datum_array_index++)
	{
		if (impact_array->impact_indexes[imapct_datum_array_index] == impact_datum_index)
		{
			impact_array->impact_indexes[imapct_datum_array_index] = impact_array->impact_indexes[impact_array->impact_indexes_count - 1];
			impact_array->impact_indexes_count--;
			found = true;
			break;
		}
	}

	match_assert(THIS_FILE, 379, found);
}

long impact_array_new()
{
	match_assert(THIS_FILE, 387, g_impact_array_data!=NULL);

	long impact_array_index = datum_new(g_impact_array_data);
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	impact_array->impact_indexes_count = 0;

	return impact_array_index;
}

void impact_array_delete(long impact_array_index)
{
	match_assert(THIS_FILE, 401, impact_array_get(impact_array_index)->impact_indexes_count==0);

	datum_delete(g_impact_array_data, impact_array_index);
}

long impact_array_impact_count(long impact_array_index)
{
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	return impact_array->impact_indexes_count;
}

long impact_array_impact_get(long impact_array_index, long impact_array_impact_index)
{
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	match_assert(THIS_FILE, 422, _tmpl_IN_RANGE<long>(impact_array_impact_index, 0, static_cast<long>(NUMBEROF(impact_array->impact_indexes))-1));

	return impact_array->impact_indexes[impact_array_impact_index];
}

bool c_impact::included_in_impact_material(long havok_component_index, c_global_material_type global_material_type_a1, c_global_material_type global_material_type_a2, c_global_material_type global_material_type_b1, c_global_material_type global_material_type_b2)
{
	bool included = (global_material_type_a1 == global_material_type_b1 && global_material_type_a2 == global_material_type_b2) ||
		(global_material_type_a2 == global_material_type_b1 && global_material_type_a1 == global_material_type_b2);
	return included;
}

bool c_impact::included_in_impact_type(long havok_component_index_a1, long havok_component_index_a2, long havok_component_index_b1, long havok_component_index_b2, c_global_material_type global_material_type_a1, c_global_material_type global_material_type_a2, c_global_material_type global_material_type_b1, c_global_material_type global_material_type_b2, long vehicle_friction_point_index_a, long vehicle_friction_point_index_b, bool vehicle_friction_point_sound_only_a, bool vehicle_friction_point_sound_only_b, long constraint_type_index_a, long constraint_type_index_b)
{
	bool const included = (vehicle_friction_point_sound_only_a &&
			vehicle_friction_point_sound_only_b &&
			included_in_impact_material(havok_component_index_a1, global_material_type_a1, global_material_type_a2, global_material_type_b1, global_material_type_b2)) ||
		(!vehicle_friction_point_sound_only_a &&
			!vehicle_friction_point_sound_only_b &&
			((havok_component_index_a1 == havok_component_index_b1 && havok_component_index_a2 == havok_component_index_b2) ||
				(havok_component_index_a1 == havok_component_index_b2 && havok_component_index_a2 == havok_component_index_b1)) &&
			included_in_impact_material(havok_component_index_a1, global_material_type_a1, global_material_type_a2, global_material_type_b1, global_material_type_b2) &&
			constraint_type_index_a == constraint_type_index_b &&
			vehicle_friction_point_index_a == vehicle_friction_point_index_b);
	return included;
}

c_global_material_type c_impact::get_global_material_index_a() const
{
	return m_global_material_index_a;
}

c_global_material_type c_impact::get_global_material_index_b() const
{
	return m_global_material_index_b;
}

void c_impact::queue_collision(real scale)
{
	if (!m_queued_collision || scale > m_queued_collision_scale)
	{
		real const k_overscale_required_for_replacement = 1.3f;

		if (m_last_collision_effect_game_time == NONE ||
			game_time_get() - m_last_collision_effect_game_time > game_seconds_to_ticks_round(g_minimum_time_between_collision_effects) ||
			scale > m_last_collision_effect_scale * k_overscale_required_for_replacement)
		{
			m_queued_collision = true;
			m_queued_collision_scale = scale;
		}
	}
}

void c_impact::halt_managed_effects(bool halt_visual_effects, bool halt_sound_effects)
{
	if (halt_sound_effects)
	{
		if (m_looping_sound_index_a != NONE)
		{
			impact_looping_sound_stop(m_looping_sound_index_a);
			m_looping_sound_index_a = NONE;
		}

		if (m_looping_sound_index_b != NONE)
		{
			impact_looping_sound_stop(m_looping_sound_index_b);
			m_looping_sound_index_b = NONE;
		}
	}

	if (halt_visual_effects)
	{
		if (m_effect_index_a != NONE)
		{
			effect_stop(m_effect_index_a, true);
			m_effect_index_a = NONE;
		}

		if (m_effect_index_b != NONE)
		{
			effect_stop(m_effect_index_b, true);
			m_effect_index_b = NONE;
		}
	}
}

bool c_impact::is_managing_effect() const
{
	return m_looping_sound_index_a != NONE || m_looping_sound_index_b != NONE || m_effect_index_a != NONE || m_effect_index_b != NONE;
}

bool c_impact::recently_played_impulse_effect() const
{
	return m_last_collision_effect_game_time != NONE && game_time_get() - m_last_collision_effect_game_time <= game_seconds_to_ticks_round(g_minimum_time_between_collision_effects);
}
