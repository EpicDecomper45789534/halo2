#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/event_handling.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/contrails.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "game/players.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "physics/breakable_surfaces.h"
#include "physics/collision_usage.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/physics_constants.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_projectiles.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\items\\projectiles.cpp"

static real const k_bounce_surface_k_threshold = 0.3f;

#define GUIDED_PROJECTILE_RANGE_INNER_DISTANCE 2.0f
#define GUIDED_PROJECTILE_RANGE_OUTER_DISTANCE 10.0f
#define GUIDED_PROJECTILE_RANGE_INNER_RADIUS 0.0f
#define GUIDED_PROJECTILE_RANGE_OUTER_RADIUS 0.8f
#define GUIDED_PROJECTILE_WANDER_PERIOD 3.0f

#define MAXIMUM_PROJECTILE_LEADING_TIME 2.0f
#define MAXIMUM_PROJECTILE_LEADING_DISTANCE 2.0f
#define MAXIMUM_ROBOTRON_STEERING_RADIUS 2.0f

enum
{
	MAXIMUM_PROJECTILE_COLLISIONS_PER_UPDATE = 10
};

/* ---------- prototypes */

void projectile_get_effects(real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index);

/* ---------- globals */

static profile_section projectile_action_update = { "projectile_action_update", NONE, true };
static profile_section projectile_update_c = { "projectile_update_c", NONE, true };
static profile_section projectile_update_bf = { "projectile_update_bf", NONE, true };
static profile_section projectile_update_be = { "projectile_update_be", NONE, true };
static profile_section projectile_update_bd = { "projectile_update_bd", NONE, true };
static profile_section projectile_update_bc = { "projectile_update_bc", NONE, true };
static profile_section projectile_update_bb = { "projectile_update_bb", NONE, true };
static profile_section projectile_update_ba = { "projectile_update_ba", NONE, true };
static profile_section projectile_inner_update = { "projectile_inner_update", NONE, true };
static profile_section projectile_update_b = { "projectile_update_b", NONE, true };
static profile_section projectile_update_a = { "projectile_update_a", NONE, true };
static profile_section projectile_update_section = { "projectile_update", NONE, true };

static profile_section projectile_collision_f_section = { "projectile_collision_f", NONE, true };
static profile_section projectile_collision_timer_effect_section = { "projectile_collision_effect", NONE, true };
static profile_section projectile_collision_effect_section = { "projectile_collision_effect", NONE, true };
static profile_section projectile_collision_e_section = { "projectile_collision_e", NONE, true };
static profile_section projectile_collision_d_section = { "projectile_collision_d", NONE, true };
static profile_section projectile_collision_c_section = { "projectile_collision_c", NONE, true };
static profile_section projectile_collision_b_section = { "projectile_collision_b", NONE, true };
static profile_section projectile_collision_a_section = { "projectile_collision_a", NONE, true };
static profile_section projectile_collision_section = { "projectile_collision", NONE, true };

/* ---------- code */

void projectiles_delete_all(void)
{
	if (!game_is_predicted())
	{
		c_object_iterator<projectile_datum> iterator;

		iterator.begin(_object_mask_projectile, 0);
		while (iterator.next())
		{
			object_delete(iterator.get_index());
		}
	}
}

bool projectile_targeting_data_valid(s_projectile_targeting_data const *targeting_data)
{
	return targeting_data->object_index != NONE && object_try_and_get_and_verify_type(targeting_data->object_index, _object_mask_all) != NULL;
}

bool dangerous_projectiles_near_player(long *dangerous_object_index)
{
	c_object_iterator<projectile_datum> iterator;

	iterator.begin(_object_mask_projectile, 0);
	while (iterator.next())
	{
		*dangerous_object_index = iterator.get_index();
		return true;
	}

	return false;
}

void projectile_material_detonation_effect(long projectile_definition_index, real_point3d const *projectile_origin, real_vector3d const *projectile_forward, s_damage_owner const *damage_owner, c_global_material_type hit_global_material, real_vector3d const *hit_normal)
{
	projectile_definition *projectile_definition = projectile_definition_get(projectile_definition_index);
	long effects[3];
	long sounds[3];
	location computed_location;

	scenario_location_from_point(&computed_location, projectile_origin);
	projectile_get_effects(
		projectile_origin,
		projectile_definition,
		_material_effect_impact,
		hit_global_material,
		&effects[0],
		&effects[1],
		&effects[2],
		&sounds[0],
		&sounds[1],
		&sounds[2]);

	for (long effect_index_index = 0; effect_index_index < NUMBEROF(effects); effect_index_index++)
	{
		long effect_index = effects[effect_index_index];

		if (effect_index != NONE)
		{
			s_effect_vector effect_vectors[6];

			match_assert(THIS_FILE, 2841, projectile_origin);
			match_assert(THIS_FILE, 2842, projectile_forward);
			match_assert(THIS_FILE, 2843, hit_normal);

			build_common_effect_vectors(projectile_origin, projectile_forward, hit_normal, effect_vectors);
			effect_new_unattached_from_markers_lite(effect_index, damage_owner, NUMBEROF(effect_vectors), effect_vectors, _effect_deterministic);
		}
	}

	for (long sound_index_index = 0; sound_index_index < NUMBEROF(sounds); sound_index_index++)
	{
		long sound_index = sounds[sound_index_index];

		if (sound_index != NONE)
		{
			s_sound_location sound_location;

			sound_location.position = *projectile_origin;
			sound_location.quantized_forward = game_sound_quantize_normal3d(projectile_forward);
			sound_location.translational_velocity = *global_zero_vector3d;
			sound_location.game_location = computed_location;
			unattached_impulse_sound_new(sound_index, &sound_location, 1.0f);
		}
	}
}

void projectile_get_effects(real_point3d const *origin, projectile_definition *projectile_definition, e_effect_type effect_type, c_global_material_type material_type, long *base_effect_index, long *sweetener_effect_index, long *secondary_effect_index, long *base_sound_index, long *sweetener_sound_index, long *secondary_sound_index)
{
	match_assert(THIS_FILE, 3202, projectile_definition);

	long material_effects_index = projectile_definition->object.material_effects.index;

	if (material_effects_index != NONE)
	{
		material_effect_find_effects(
			false,
			origin,
			material_effects_index,
			k_global_material_type_invalid,
			material_type,
			effect_type,
			_small_sweetener,
			base_sound_index,
			base_effect_index,
			sweetener_sound_index,
			sweetener_effect_index,
			secondary_sound_index,
			secondary_effect_index);
	}
	else
	{
		if (base_effect_index)
		{
			*base_effect_index = NONE;
		}
		if (sweetener_effect_index)
		{
			*sweetener_effect_index = NONE;
		}
		if (secondary_effect_index)
		{
			*secondary_effect_index = NONE;
		}
		if (base_sound_index)
		{
			*base_sound_index = NONE;
		}
		if (sweetener_sound_index)
		{
			*sweetener_sound_index = NONE;
		}
		if (secondary_sound_index)
		{
			*secondary_sound_index = NONE;
		}
	}
}
