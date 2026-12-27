#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "camera/director.h"
#include "camera/observer.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/character_physics_mode_ground.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok_component.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "units/unit_definitions.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"

#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\aim_assist.cpp"

enum
{
	k_maximum_target_count = 64
};

/* aim_assist_parameters.flags */
enum e_aim_assist_parameters_flags
{
	_aim_assist_parameters_unused_bit = 0,
	_aim_assist_parameters_clamp_magnetism_to_max_bit,
	_aim_assist_parameters_move_towards_target_bit,
	_aim_assist_parameters_human_tracking_bit,
	_aim_assist_parameters_plasma_tracking_bit,
	_aim_assist_parameters_prefers_human_tracking_bit,
	k_number_of_aim_assist_parameters_flags
};

/* s_aim_assist_target.lock_on_flags */
enum
{
	_target_lock_on_human_bit = 0,
	_target_lock_on_plasma_bit
};

/* ---------- types */

struct s_aim_assist_target
{
	long object_index;
	long model_target_index;
	real_point3d position;
	real radius;
	real_vector3d cone_axis;
	real cone_angle;
	bool friendly_target;
	real_vector3d vector;
	real_vector3d direction;
	real distance;
	real angle;
	real primary_autoaim_level;
	real secondary_autoaim_level;
	real magnetism_level;
	unsigned long lock_on_flags;
	real lock_on_distance;
};

/* ---------- prototypes */

bool aim_assist_evaluate_target(aim_assist_parameters const *parameters, real relevance_scale, s_aim_assist_target *target);
int __cdecl compare_targets(void const *vt0, void const *vt1);

/* ---------- globals */

static real const k_maximum_untargeted_aim_assist_distance = 128.0f;
static aim_assist_parameters const *qsort_aim_assist_parameters;

/* ---------- inline code */

inline real compute_attenuation(real value, real maximum)
{
	real minimum = 0.5f * maximum;

	if (value >= maximum)
	{
		return 0.0f;
	}

	if (value <= minimum)
	{
		return 1.0f;
	}

	return (maximum - value) / (maximum - minimum);
}

inline real compute_composite_attenuation(real angle, real maximum_angle, real distance, real maximum_distance)
{
	return compute_attenuation(angle, maximum_angle) * compute_attenuation(distance, maximum_distance);
}

/* ---------- code */

void aim_assist_targeting_clear(s_aim_assist_targeting_result *targeting)
{
	match_assert(THIS_FILE, 155, targeting);

	targeting->primary_autoaim_level = 0.0f;
	targeting->secondary_autoaim_level = 0.0f;
	targeting->object_index = NONE;
	targeting->model_target_index = NONE;
	targeting->target_player_index = NONE;
	targeting->flags = 0;
}

bool aim_assist_targeting_valid(s_aim_assist_targeting_result const *targeting)
{
	bool valid = true;

	valid = valid && targeting->primary_autoaim_level >= 0.0f && targeting->primary_autoaim_level <= 1.0f;
	valid = valid && targeting->secondary_autoaim_level >= 0.0f && targeting->secondary_autoaim_level <= 1.0f;

	if (targeting->primary_autoaim_level == 0.0f && targeting->secondary_autoaim_level == 0.0f && !TEST_BIT(targeting->flags, _aim_assist_targeting_result_cached_bit))
	{
	}
	else
	{
		valid = valid && targeting->object_index != NONE;
	}

	return valid;
}

bool aim_assist_evaluate_target(aim_assist_parameters const *parameters, real relevance_scale, s_aim_assist_target *target)
{
	bool valid_target = true;

	if (valid_target && target->cone_angle > 0.0f)
	{
		real_vector3d vector_from_target;

		negate_vector3d(&target->direction, &vector_from_target);
		match_assert_valid_real_normal3d(THIS_FILE, 1185, &target->cone_axis);

		real dot = dot_product3d(&vector_from_target, &target->cone_axis);
		real angle_with_axis = arccosine(PIN(dot, -1.0f, 1.0f));

		valid_target = valid_target && angle_with_axis <= target->cone_angle;
	}

	if (valid_target && relevance_scale == 0.0f)
	{
		valid_target = false;
	}

	if (valid_target)
	{
		if (TEST_BIT(parameters->flags, _aim_assist_parameters_human_tracking_bit))
		{
			if (TEST_BIT(target->lock_on_flags, _target_lock_on_human_bit))
			{
				real distance = target->lock_on_distance == 0.0f ? parameters->lock_on_distance : target->lock_on_distance;

				if (distance < target->distance)
				{
					valid_target = false;
				}
			}
			else
			{
				valid_target = false;
			}
		}

		if (TEST_BIT(target->lock_on_flags, _target_lock_on_plasma_bit))
		{
			real distance = target->lock_on_distance == 0.0f ? parameters->lock_on_distance : target->lock_on_distance;

			if (distance < target->distance)
			{
				SET_BIT(target->lock_on_flags, _target_lock_on_plasma_bit, false);
			}
		}
	}

	if (valid_target)
	{
		if (!target->friendly_target)
		{
			target->primary_autoaim_level = compute_composite_attenuation(target->angle, parameters->autoaim_angle, target->distance, parameters->autoaim_distance);
			target->secondary_autoaim_level = compute_composite_attenuation(target->angle, parameters->secondary_autoaim_angle, target->distance, parameters->secondary_autoaim_distance);
			target->magnetism_level = compute_composite_attenuation(target->angle, parameters->magnetism_angle, target->distance, parameters->magnetism_distance) * relevance_scale;

			if (target->primary_autoaim_level == 0.0f && target->secondary_autoaim_level == 0.0f && target->magnetism_level == 0.0f)
			{
				valid_target = false;
			}
		}
		else
		{
			real autoaim_level = compute_composite_attenuation(target->angle, parameters->autoaim_angle, target->distance, parameters->autoaim_distance);

			target->primary_autoaim_level = 0.0f;
			target->secondary_autoaim_level = 0.0f;
			target->magnetism_level = 0.0f;

			if (autoaim_level < 1.0f)
			{
				valid_target = false;
			}
		}
	}

	return valid_target;
}

int __cdecl compare_targets(void const *vt0, void const *vt1)
{
	s_aim_assist_target const *target0 = (s_aim_assist_target const *)vt0;
	s_aim_assist_target const *target1 = (s_aim_assist_target const *)vt1;
	real target0_primary_autoaim_level = target0->primary_autoaim_level;
	real target1_primary_autoaim_level = target1->primary_autoaim_level;

	if (qsort_aim_assist_parameters != NULL)
	{
		if (TEST_BIT(qsort_aim_assist_parameters->flags, _aim_assist_parameters_prefers_human_tracking_bit))
		{
			if (!TEST_BIT(target0->lock_on_flags, _target_lock_on_human_bit))
			{
				target0_primary_autoaim_level -= 0.5f;
			}

			if (!TEST_BIT(target1->lock_on_flags, _target_lock_on_human_bit))
			{
				target1_primary_autoaim_level -= 0.5f;
			}
		}

		if (TEST_BIT(qsort_aim_assist_parameters->flags, _aim_assist_parameters_plasma_tracking_bit))
		{
			if (!TEST_BIT(target0->lock_on_flags, _target_lock_on_plasma_bit))
			{
				target0_primary_autoaim_level -= 0.5f;
			}

			if (!TEST_BIT(target1->lock_on_flags, _target_lock_on_plasma_bit))
			{
				target1_primary_autoaim_level -= 0.5f;
			}
		}
	}

	if (target0_primary_autoaim_level > target1_primary_autoaim_level)
	{
		return -1;
	}

	if (target0_primary_autoaim_level < target1_primary_autoaim_level)
	{
		return 1;
	}

	if (target0->secondary_autoaim_level > target1->secondary_autoaim_level)
	{
		return -1;
	}

	if (target0->secondary_autoaim_level < target1->secondary_autoaim_level)
	{
		return 1;
	}

	if (target0->magnetism_level > target1->magnetism_level)
	{
		return -1;
	}

	if (target0->magnetism_level < target1->magnetism_level)
	{
		return 1;
	}

	if (target0->distance < target1->distance)
	{
		return -1;
	}

	if (target0->distance > target1->distance)
	{
		return 1;
	}

	if (target0->angle < target1->angle)
	{
		return -1;
	}

	if (target0->angle > target1->angle)
	{
		return 1;
	}

	if (!target0->friendly_target && target1->friendly_target)
	{
		return -1;
	}

	if (target0->friendly_target && !target1->friendly_target)
	{
		return 1;
	}

	return DATUM_INDEX_TO_ABSOLUTE_INDEX(target0->object_index) - DATUM_INDEX_TO_ABSOLUTE_INDEX(target1->object_index);
}
