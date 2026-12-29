/*
WEAPONS.C
*/

/* ---------- headers */

#include <limits.h>
#include "cseries/cseries.h"
#include "ai/actor_combat.h"
#include "ai/ai.h"
#include "cseries/profile.h"
#include "effects/effect_definitions.h"
#include "effects/effects.h"
#include "game/aim_assist.h"
#include "game/cheats.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "interface/first_person_weapons.h"
#include "items/equipment.h"
#include "items/items.h"
#include "items/projectile_definitions.h"
#include "items/projectiles.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"
#include "units/unit_definitions.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\items\\weapons.c"
#define SECONDS_PER_TICK (1.0f / TICKS_PER_SECOND)

enum
{
	MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON = MAXIMUM_TRIGGERS_PER_WEAPON
};

enum
{
	_weapon_trigger_primary = 0,
	_weapon_trigger_secondary
};

enum
{
	_weapon_magazine_primary = 0,
	_weapon_magazine_secondary
};

enum
{
	_trigger_idle = 0,
	_trigger_overloading,
	_trigger_charging,
	_trigger_charged,
	_trigger_recovering,
	_trigger_tracking,
	_trigger_spewing,
	_trigger_locked,
	_trigger_uninitialized,
	NUMBER_OF_TRIGGER_STATES
};

enum
{
	_magazine_idle = 0,
	_magazine_reloading,
	_magazine_unchambered,
	_magazine_chambering
};

enum
{
	_weapon_state_idle = 0,
	_weapon_state_primary_recoil,
	_weapon_state_secondary_recoil,
	_weapon_state_primary_chamber,
	_weapon_state_secondary_chamber,
	_weapon_state_primary_reload,
	_weapon_state_secondary_reload,
	_weapon_state_primary_charged,
	_weapon_state_secondary_charged,
	_weapon_state_ready,
	_weapon_state_put_away
};

/* animations of a weapon's own graph */
enum
{
	_weapon_animation_idle = 0,
	_weapon_animation_ready,
	_weapon_animation_put_away,
	_weapon_animation_reload_1,
	_weapon_animation_reload_2,
	_weapon_animation_chamber_1,
	_weapon_animation_chamber_2,
	_weapon_animation_charged_1,
	_weapon_animation_charged_2,
	_weapon_animation_fire_1,
	_weapon_animation_fire_2
};

enum
{
	_weapon_animation_time_length = 0,
	_weapon_animation_time_key_frame
};

enum
{
	_first_person_animation_reload_empty = 7,
	_first_person_animation_ready = 10,
	_first_person_animation_enter = 23,
	_first_person_animation_exit_empty,
	_first_person_animation_exit_full
};

enum
{
	_shotgun_reload_type_first_round = 0,
	_shotgun_reload_type_last_round,
	_shotgun_reload_type_first_and_last_round
};

/* _weapon_datum.flags */
enum
{
	_weapon_overheated_bit = 0,
	_weapon_overheated_exit_bit,
	_weapon_overheat_recoil_bit,
	_weapon_reload_requested_bit
};

/* _weapon_datum.control_flags */
enum
{
	_weapon_control_integrated_light_bit = 0,
	_weapon_control_primary_trigger_bit,
	_weapon_control_secondary_trigger_bit,
	_weapon_control_reload_bit,
	_weapon_control_user_busy_bit,
	_weapon_control_user_switching_weapons_bit,
	_weapon_control_zoomed_bit
};

/* weapon_trigger.flags */
enum
{
	_weapon_trigger_released_since_last_shot_bit = 0,
	_weapon_trigger_was_down_bit,
	_weapon_trigger_toggled_bit,
	_weapon_trigger_useless_bit,
	_weapon_trigger_blurred_bit,
	_weapon_trigger_fired_before_charging_bit
};

/* _weapon_definition.flags */
enum
{
	_weapon_must_be_readied_bit = 3,
	_weapon_prevents_grenade_throwing_bit = 6,
	_weapon_prevents_melee_attack_bit = 9,
	_weapon_detonates_when_dropped_bit = 10,
	_weapon_cannot_fire_at_maximum_age_bit = 11,
	_weapon_secondary_trigger_overrides_grenades_bit = 12
};

/* weapon_trigger_definition.flags */
enum
{
	_weapon_trigger_tracks_projectile_bit = 0,
	_weapon_trigger_random_firing_effects_bit,
	_weapon_trigger_can_fire_with_partial_ammunition_bit,
	_weapon_trigger_latched_bit,
	_weapon_trigger_toggles_bit,
	_weapon_trigger_uses_weapon_origin_bit,
	_weapon_trigger_sticks_when_dropped_bit,
	_weapon_trigger_ejection_port_during_chamber_animation_bit,
	_weapon_trigger_discharging_spews_bit,
	_weapon_trigger_use_error_when_unzoomed_bit = 10,
	_weapon_trigger_projectiles_cannot_be_aimed_bit,
	_weapon_trigger_projectiles_have_identical_error_bit
};

/* weapon_magazine_definition.flags */
enum
{
	_weapon_magazine_wastes_rounds_when_reloaded_bit = 0,
	_weapon_magazine_must_be_chambered_every_shot_bit
};

/* scenario_weapon_datum.flags */
enum
{
	_weapon_created_at_rest_bit = 0,
	_weapon_obsolete_bit,
	_weapon_does_accelerate_bit
};

enum
{
	_weapon_secondary_trigger_normal = 0,
	_weapon_secondary_trigger_slaved_to_primary,
	_weapon_secondary_trigger_inhibits_primary,
	_weapon_secondary_trigger_loads_alternate_ammunition,
	_weapon_secondary_trigger_loads_multiple_primary_ammunition
};

enum
{
	_weapon_type_shotgun = 1,
	_weapon_type_needler,
	_weapon_type_plasma_pistol
};

enum
{
	_weapon_movement_penalty_when_zoomed = 1,
	_weapon_movement_penalty_when_zoomed_or_reloading
};

enum
{
	_weapon_function_none = 0,
	_weapon_function_heat,
	_weapon_function_primary_ammunition,
	_weapon_function_secondary_ammunition,
	_weapon_function_primary_rate_of_fire,
	_weapon_function_secondary_rate_of_fire,
	_weapon_function_ready,
	_weapon_function_primary_ejection_port,
	_weapon_function_secondary_ejection_port,
	_weapon_function_overheated,
	_weapon_function_primary_charged,
	_weapon_function_secondary_charged,
	_weapon_function_illumination,
	_weapon_function_age,
	_weapon_function_integrated_light,
	_weapon_function_primary_firing,
	_weapon_function_secondary_firing
};

enum
{
	_trigger_overcharged_none = 0,
	_trigger_overcharged_explodes,
	_trigger_overcharged_fire
};

enum
{
	_trigger_firing_effect = 0,
	_trigger_misfire_effect,
	_trigger_empty_effect
};

enum
{
	_trigger_distribution_point = 0,
	_trigger_distribution_horizontal_fan
};

/* ---------- prototypes */

static struct weapon_trigger *weapon_trigger_get(struct weapon_datum *weapon, short trigger_index);
static struct weapon_magazine *weapon_magazine_get(struct weapon_datum *weapon, short magazine_index);
static boolean weapon_busy(long weapon_index);
static boolean weapon_magazine_state_change_ok(long weapon_index);
static long weapon_get_effect_object_index(long weapon_index);
static long weapon_get_owner_object_index(long weapon_index);
static long weapon_get_projectile_owner_object_index(long weapon_index);
static real weapon_trigger_get_charged_fraction(long weapon_index, short trigger_index);
static boolean weapon_trigger_can_fire_again(long weapon_index, short trigger_index);
static void weapon_magazine_idle(long weapon_index, short magazine_index);
static long weapon_effect_new(long weapon_index, long effect_index, real effect_scale, real effect_error);
static long weapon_effect_looping_new(long weapon_index, long effect_index);
static void weapon_detonate(long weapon_index);
static __forceinline void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer);
static void weapon_trigger_start_ejection_port(long weapon_index, short trigger_index, boolean chamber);
static void weapon_state_key_frame(long weapon_index);
static boolean weapon_magazine_state_interruptable(short old_state, short new_state);
static boolean weapon_state_interruptable(short old_state, short new_state);
static boolean weapon_set_state(long weapon_index, short new_state, boolean immediate);
static void weapon_magazine_start_reload(long weapon_index, short magazine_index, boolean first_round);
static void weapon_magazine_finish_reload(long weapon_index, short magazine_index);
static void weapon_magazine_start_chamber(long weapon_index, short magazine_index);
static void weapon_magazine_finish_chamber(long weapon_index, short magazine_index);
static void weapon_trigger_fully_charged(long weapon_index, short trigger_index);
static void weapon_trigger_idle(long weapon_index, short trigger_index);
static void weapon_trigger_locked(long weapon_index, short trigger_index);
static void weapon_trigger_recover(long weapon_index, short trigger_index);
static void weapon_reset(long weapon_index);
static void projectile_distribute(real_vector3d *forward, real_vector3d *up, short distribution_function, real distribution_angle, short index, short count);
static void weapon_state_next(long weapon_index);
static void weapon_trigger_finish_tracking(long weapon_index, short trigger_index);
static void trigger_create_projectiles(long weapon_index, short trigger_index);
static void weapon_trigger_fire(long weapon_index, short trigger_index);
static void weapon_trigger_begin_firing(long weapon_index, short trigger_index, boolean force_firing);
static void weapon_trigger_overload(long weapon_index, long trigger_index);
static void weapon_trigger_release_charge(long weapon_index, short trigger_index);
static void weapon_trigger_overcharged(long weapon_index, short trigger_index);

/* ---------- code */

__inline short animation_update(long animation_graph_index, struct animation_state *state, long *triggered_sound_index)
{
	return animation_update_internal(animation_update_kind_affects_game_state, animation_graph_index, state, triggered_sound_index);
}

static __forceinline struct animation_graph_weapon_animations *weapon_animations_get(struct animation_graph *animation_graph)
{
	return animation_graph->weapon_animations.count == 0 ? NULL :
		TAG_BLOCK_GET_ELEMENT(&animation_graph->weapon_animations, 0, struct animation_graph_weapon_animations);
}

static __forceinline struct animation_graph_first_person_weapon_animations *first_person_animations_get(struct animation_graph *animation_graph)
{
	return animation_graph->first_person_weapon_animations.count == 0 ? NULL :
		TAG_BLOCK_GET_ELEMENT(&animation_graph->first_person_weapon_animations, 0, struct animation_graph_first_person_weapon_animations);
}

static __forceinline short animation_get_index(struct tag_block const *animations, short animation_type)
{
	return animation_type >= 0 && animation_type < animations->count ?
		((short *)animations->address)[animation_type] : NONE;
}

void weapons_initialize(void)
{
}

void weapons_initialize_for_new_map(void)
{
}

void weapons_dispose_from_old_map(void)
{
}

void weapons_dispose(void)
{
}

long weapon_place(long weapon_index, struct scenario_weapon_datum *scenario_weapon)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	if (definition->weapon.magazines.count > 0)
	{
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, 0, struct weapon_magazine_definition);

		weapon->weapon.magazines[_weapon_magazine_primary].rounds_total = MIN(scenario_weapon->rounds_total, magazine_definition->rounds_total_maximum);
		weapon->weapon.magazines[_weapon_magazine_primary].rounds_loaded = MIN(scenario_weapon->rounds_loaded, magazine_definition->rounds_loaded_maximum);
	}

	SET_FLAG(weapon->object.flags, _object_at_rest_bit, TEST_FLAG(scenario_weapon->flags, _weapon_created_at_rest_bit));
	SET_FLAG(weapon->object.flags, _object_cannot_be_garbage_bit, TRUE);
	SET_FLAG(weapon->item.flags, _item_does_not_accelerate_bit, !TEST_FLAG(scenario_weapon->flags, _weapon_does_accelerate_bit));

	if (!TEST_FLAG(scenario_weapon->flags, _weapon_created_at_rest_bit))
	{
		weapon->object.position.z += 0.05f;
	}

	return weapon_index;
}

void weapon_preprocess_node_orientations(long weapon_index, real_orientation *node_orientations)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->object.animation_graph.index);
	struct animation_graph_weapon_animations *animations = weapon_animations_get(animation_graph);
}

char const *weapon_get_label(long weapon_index)
{
	char const *label = "";

	if (weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(weapon_index);
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

		label = definition->weapon.label;
	}

	return label;
}

void weapon_set_integrated_light_power(long weapon_index, real light_power)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);

	weapon->weapon.integrated_light_power = light_power;
}

real weapon_estimate_time_to_target(long weapon_index, short trigger_index, real target_distance)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	real time = 0.0f;

	if (trigger_index >= 0 && trigger_index < definition->weapon.triggers.count)
	{
		struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

		time = projectile_estimate_time_to_target(projectile_definition_get(trigger_definition->projectile.index), target_distance);
	}

	return time;
}

boolean weapon_can_be_fired(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	if (weapon->weapon.age >= 1.0f)
	{
		return FALSE;
	}
	else if (game_engine_running() &&
		definition->weapon.magazines.count > 0 &&
		TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, 0, struct weapon_magazine_definition)->rounds_loaded_maximum > 0 &&
		!weapon->weapon.magazines[_weapon_magazine_primary].rounds_loaded &&
		!weapon->weapon.magazines[_weapon_magazine_primary].rounds_total)
	{
		return FALSE;
	}
	else
	{
		return TRUE;
	}
}

boolean weapon_useful(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);

	if (weapon->weapon.age >= 1.0f)
	{
		return FALSE;
	}
	else
	{
		return TRUE;
	}
}

real weapon_compute_movement_penalty(long weapon_index, boolean forward, boolean zoomed)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	real penalty = forward ? definition->weapon.forward_movement_penalty : definition->weapon.sideways_movement_penalty;

	switch (definition->weapon.movement_penalty_mode)
	{
	case _weapon_movement_penalty_when_zoomed_or_reloading:
		if ((weapon->weapon.magazines[_weapon_magazine_primary].state == _magazine_reloading || weapon->weapon.magazines[_weapon_magazine_secondary].state == _magazine_reloading) && !zoomed)
		{
			penalty = 0.0f;
		}

		break;

	case _weapon_movement_penalty_when_zoomed:
		if (!zoomed)
		{
			penalty = 0.0f;
		}

		break;
	}

	return penalty;
}

void weapon_melee_attack(long weapon_index)
{
}

boolean weapon_must_be_readied(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	return TEST_FLAG(definition->weapon.flags, _weapon_must_be_readied_bit);
}

boolean weapon_is_flag(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	return TEST_FLAG(definition->weapon.flags, _weapon_must_be_readied_bit);
}

boolean weapon_prevents_grenade_throwing(long weapon_index)
{
	boolean prevents_grenade_throwing = TRUE;

	if (weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(weapon_index);
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

		prevents_grenade_throwing = TEST_FLAG(definition->weapon.flags, _weapon_prevents_grenade_throwing_bit);

		switch (weapon->weapon.state)
		{
		case _weapon_state_primary_reload:
		case _weapon_state_secondary_reload:
		case _weapon_state_primary_charged:
		case _weapon_state_secondary_charged:
		case _weapon_state_ready:
		case _weapon_state_put_away:
			prevents_grenade_throwing = TRUE;
			break;
		}
	}

	return prevents_grenade_throwing;
}

short weapon_get_first_person_animation_time(long weapon_index, short type, short animation, short shotgun_reload_type)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	short time = 0;

	if (definition->weapon.interface_definition.first_person_animations.index != NONE)
	{
		struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->weapon.interface_definition.first_person_animations.index);
		struct animation_graph_first_person_weapon_animations *animations = first_person_animations_get(animation_graph);

		if (animations)
		{
			short animation_index = animation_get_index(&animations->animations, animation);

			if (animation_index != NONE)
			{
				struct animation *first_person_animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, animation_index, struct animation);

				switch (type)
				{
				case _weapon_animation_time_length:
					time = first_person_animation->frame_count;
					break;

				case _weapon_animation_time_key_frame:
					time = first_person_animation->private_key_frame_index;
					break;

				default:
					match_halt(THIS_FILE, 1588);
					break;
				}

				if (type == _weapon_animation_time_length && definition->weapon.weapon_type == _weapon_type_shotgun)
				{
					struct animation *enter_animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, _first_person_animation_enter < animations->animations.count ? ((short *)animations->animations.address)[_first_person_animation_enter] : NONE, struct animation);
					struct animation *exit_empty_animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, _first_person_animation_exit_empty < animations->animations.count ? ((short *)animations->animations.address)[_first_person_animation_exit_empty] : NONE, struct animation);
					struct animation *exit_full_animation = TAG_BLOCK_GET_ELEMENT(&animation_graph->animations, _first_person_animation_exit_full < animations->animations.count ? ((short *)animations->animations.address)[_first_person_animation_exit_full] : NONE, struct animation);

					switch (shotgun_reload_type)
					{
					case _shotgun_reload_type_first_round:
						time = enter_animation->frame_count;
						break;

					case _shotgun_reload_type_first_and_last_round:
						time = enter_animation->frame_count;
						break;
					}
				}
			}
		}
	}

	return time;
}

boolean weapon_overcharged(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_charging || weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_charged;
}

static struct weapon_trigger *weapon_trigger_get(struct weapon_datum *weapon, short trigger_index)
{
	struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_assert(THIS_FILE, 1639, trigger_index>=0 && trigger_index<weapon_definition->weapon.triggers.count);

	return &weapon->weapon.triggers[trigger_index];
}

static struct weapon_magazine *weapon_magazine_get(struct weapon_datum *weapon, short magazine_index)
{
	struct weapon_definition *weapon_definition = weapon_definition_get(weapon->definition_index);

	match_assert(THIS_FILE, 1650, magazine_index>=0 && magazine_index<weapon_definition->weapon.magazines.count);

	return &weapon->weapon.magazines[magazine_index];
}

static boolean weapon_busy(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.triggers[_weapon_trigger_primary].state != _trigger_idle ||
		weapon->weapon.triggers[_weapon_trigger_secondary].state != _trigger_idle ||
		weapon->weapon.magazines[_weapon_magazine_primary].state != _magazine_idle ||
		weapon->weapon.magazines[_weapon_magazine_secondary].state != _magazine_idle ||
		weapon->weapon.state != _weapon_state_idle;
}

static boolean weapon_magazine_state_change_ok(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);

	return weapon->weapon.triggers[_weapon_trigger_primary].state == _trigger_idle &&
		weapon->weapon.triggers[_weapon_trigger_secondary].state == _trigger_idle &&
		weapon->weapon.state == _weapon_state_idle;
}

static long weapon_get_effect_object_index(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	long effect_object_index = weapon_index;

	if (TEST_FLAG(weapon->object.flags, _object_hidden_bit) && weapon->object.parent_object_index != NONE)
	{
		effect_object_index = weapon->object.parent_object_index;
	}

	return effect_object_index;
}

static long weapon_get_owner_object_index(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	long owner_object_index = NONE;

	if (weapon->object.parent_object_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(weapon->object.parent_object_index);

		if (unit)
		{
			owner_object_index = weapon->object.parent_object_index;
		}
	}

	return owner_object_index;
}

static long weapon_get_projectile_owner_object_index(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	long owner_object_index = NONE;

	if (weapon->object.parent_object_index != NONE)
	{
		struct unit_datum *unit = unit_try_and_get(weapon->object.parent_object_index);

		if (unit)
		{
			owner_object_index = weapon->object.parent_object_index;

			if (unit->unit.gunner_object_index != NONE)
			{
				owner_object_index = unit->unit.gunner_object_index;
			}
		}
	}

	return owner_object_index;
}

static real weapon_trigger_get_charged_fraction(long weapon_index, short trigger_index)
{
	real charged_fraction;
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	switch (trigger->state)
	{
	case _trigger_charged:
		charged_fraction = 1.0f;
		break;

	case _trigger_charging:
		charged_fraction = 1.0f - (trigger->state_timer * SECONDS_PER_TICK) / trigger_definition->charging_time;
		break;

	default:
		charged_fraction = 0.0f;
		break;
	}

	return charged_fraction;
}

static boolean weapon_trigger_can_fire_again(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);
	real ticks_per_round = 0.0f;
	boolean can_fire = FALSE;

	{
		real rate_of_fire_fraction = TEST_FLAG(trigger_definition->flags, _weapon_trigger_analog_rate_of_fire_bit) ? weapon->weapon.primary_trigger : trigger->rate_of_fire;
		real rate_of_fire = (trigger_definition->final_rate_of_fire - trigger_definition->initial_rate_of_fire) * rate_of_fire_fraction + trigger_definition->initial_rate_of_fire;

		ticks_per_round = rate_of_fire > _real_epsilon ? TICKS_PER_SECOND / rate_of_fire : 0.0f;
	}

	if (definition->weapon.age_rate_of_fire_penalty > 0.0f)
	{
		ticks_per_round *= weapon->weapon.age * definition->weapon.age_rate_of_fire_penalty + 1.0f;
	}

	if (trigger->idle_ticks + 1.0f >= ticks_per_round)
	{
		can_fire = TRUE;
	}

	if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_latched_bit) &&
		TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) &&
		!TEST_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit))
	{
		can_fire = FALSE;
	}

	return can_fire;
}

static void weapon_magazine_idle(long weapon_index, short magazine_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

	magazine->state = _magazine_idle;
	magazine->state_timer = 0;
}

static long weapon_effect_new(long weapon_index, long effect_index, real effect_scale, real effect_error)
{
	long new_effect_index = NONE;

	if (effect_index != NONE)
	{
		long effect_object_index = weapon_get_effect_object_index(weapon_index);
		long owner_object_index = weapon_get_owner_object_index(weapon_index);

		switch (tag_get_group_tag(effect_index))
		{
		case EFFECT_DEFINITION_TAG:
			new_effect_index = effect_new_from_object(effect_index, owner_object_index, effect_object_index, NONE, effect_scale, effect_error, NULL, NULL);
			break;

		case SOUND_DEFINITION_TAG:
			object_impulse_sound_new(owner_object_index, effect_index, NONE, global_origin3d, global_forward3d, effect_scale);
			break;

		default:
			match_halt(THIS_FILE, 2514);
			break;
		}
	}

	return new_effect_index;
}

static long weapon_effect_looping_new(long weapon_index, long effect_index)
{
	long new_effect_index = NONE;

	if (effect_index != NONE)
	{
		long effect_object_index = weapon_get_effect_object_index(weapon_index);
		long owner_object_index = weapon_get_owner_object_index(weapon_index);

		if (effect_object_index != NONE)
		{
			new_effect_index = effect_new_looping(effect_index, effect_object_index, NONE, NONE, NONE);
		}
	}

	return new_effect_index;
}

static void weapon_detonate(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	weapon_effect_new(weapon_index, definition->weapon.detonation_effect.index, 0.0f, 0.0f);
	object_delete(weapon_index);
}

static __forceinline void weapon_trigger_change_state(long weapon_index, short trigger_index, short new_state, short new_state_timer)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 2577, trigger_index>=0 && trigger_index<MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON);
	match_assert(THIS_FILE, 2578, new_state>=0 && new_state<NUMBER_OF_TRIGGER_STATES);

	weapon->weapon.triggers[trigger_index].state = (char)new_state;
	weapon->weapon.triggers[trigger_index].state_timer = new_state_timer;
}

static void weapon_trigger_start_ejection_port(long weapon_index, short trigger_index, boolean chamber)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	if (trigger_definition->ejection_port_recovery_time > 0.0f &&
		(TEST_FLAG(trigger_definition->flags, _weapon_trigger_ejection_port_during_chamber_animation_bit) && chamber ||
		!TEST_FLAG(trigger_definition->flags, _weapon_trigger_ejection_port_during_chamber_animation_bit) && !chamber))
	{
		trigger->ejection_port_position = 1.0f;
	}
}

static void weapon_state_key_frame(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	switch (weapon->weapon.state)
	{
	case _weapon_state_primary_chamber:
		weapon_trigger_start_ejection_port(weapon_index, _weapon_trigger_primary, TRUE);
		break;

	case _weapon_state_secondary_chamber:
		weapon_trigger_start_ejection_port(weapon_index, _weapon_trigger_secondary, TRUE);
		break;
	}
}

static boolean weapon_magazine_state_interruptable(short old_state, short new_state)
{
	boolean interruptable = FALSE;

	switch (old_state)
	{
	case _magazine_idle:
	case _magazine_unchambered:
		interruptable = TRUE;
		break;
	}

	return interruptable;
}

static boolean weapon_state_interruptable(short old_state, short new_state)
{
	boolean interruptable = FALSE;

	switch (old_state)
	{
	case _weapon_state_idle:
		interruptable = TRUE;
		break;

	case _weapon_state_primary_recoil:
	case _weapon_state_secondary_recoil:
		interruptable = new_state >= old_state;
		break;
	}

	return interruptable;
}

static boolean weapon_set_state(long weapon_index, short new_state, boolean immediate)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	boolean state_set = FALSE;

	if (immediate || weapon_state_interruptable(weapon->weapon.state, new_state))
	{
		if (definition->object.animation_graph.index != NONE)
		{
			struct animation_graph *animation_graph = (struct animation_graph *)tag_get(ANIMATION_GRAPH_DEFINITION_TAG, definition->object.animation_graph.index);
			struct animation_graph_weapon_animations *animations = weapon_animations_get(animation_graph);

			if (animations)
			{
				short animation_type = NONE;

				switch (new_state)
				{
				case _weapon_state_idle:
					animation_type = _weapon_animation_idle;
					break;

				case _weapon_state_primary_recoil:
					animation_type = _weapon_animation_fire_1;
					break;

				case _weapon_state_secondary_recoil:
					animation_type = _weapon_animation_fire_2;
					break;

				case _weapon_state_primary_chamber:
					animation_type = _weapon_animation_chamber_1;
					break;

				case _weapon_state_secondary_chamber:
					animation_type = _weapon_animation_chamber_2;
					break;

				case _weapon_state_primary_reload:
				case _weapon_state_secondary_reload:
					animation_type = _weapon_animation_reload_1;
					break;

				case _weapon_state_primary_charged:
				case _weapon_state_secondary_charged:
					animation_type = _weapon_animation_charged_2;
					break;

				case _weapon_state_ready:
					animation_type = _weapon_animation_ready;
					break;

				case _weapon_state_put_away:
					animation_type = _weapon_animation_put_away;
					break;
				}

				if (animation_type != NONE)
				{
					short animation_index = animation_type < animations->animations.count ? ((short *)animations->animations.address)[animation_type] : NONE;

					if (animation_index != NONE || new_state == _weapon_state_idle)
					{
						weapon->object.animation.animation_index = animation_choose_random_permutation(definition->object.animation_graph.index, animation_index);
						weapon->object.animation.frame_index = 0;
						weapon->weapon.state = (char)new_state;
					}
				}
			}
		}

		{
			long owner_object_index = weapon_get_owner_object_index(weapon_index);

			if (unit_try_and_get(owner_object_index))
			{
				unit_handle_weapon_state_change(owner_object_index, new_state);
			}
		}

		state_set = TRUE;
	}

	return state_set;
}

void weapon_set_total_rounds(long weapon_index, short *rounds_array)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	short magazine_index;

	match_assert(THIS_FILE, 3082, rounds_array);

	for (magazine_index = 0; magazine_index < definition->weapon.magazines.count; magazine_index++)
	{
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

		magazine->rounds_total = MIN(magazine_definition->rounds_total_maximum, rounds_array[magazine_index]);
		magazine->rounds_loaded = MIN(magazine->rounds_loaded, magazine->rounds_total);
	}
}

boolean weapon_new(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	short magazine_index;
	short trigger_index;

	weapon->weapon.state = _weapon_state_idle;
	weapon->weapon.overheated_effect_index = NONE;

	for (magazine_index = 0; magazine_index < definition->weapon.magazines.count; magazine_index++)
	{
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

		magazine->rounds_loaded = MIN(magazine_definition->rounds_total_initial, magazine_definition->rounds_loaded_maximum);
		magazine->rounds_total = magazine_definition->rounds_total_initial - magazine->rounds_loaded;
	}

	for (trigger_index = 0; trigger_index < definition->weapon.triggers.count; trigger_index++)
	{
		struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
		struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

		trigger->charging_effect_index = NONE;
		trigger->idle_ticks = CHAR_MAX;
	}

	return TRUE;
}

void weapon_delete(long weapon_index)
{
#ifdef DEBUG
	if (game_engine_running())
	{
		match_assert(THIS_FILE, 234, !weapon_is_flag(weapon_index));
	}
#endif
}

void weapon_export_function_values(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct object_datum *export_object = (struct object_datum *)weapon;
	short function_index;

	while (TEST_FLAG(export_object->object.flags, _object_hidden_bit) && export_object->object.parent_object_index != NONE)
	{
		export_object = (struct object_datum *)object_get_and_verify_type(export_object->object.parent_object_index, NONE);
	}

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		short function_mode = definition->weapon.function_modes[function_index];

		if (function_mode != _weapon_function_none)
		{
			real magnitude = 0.0f;

			switch (function_mode)
			{
			case _weapon_function_ready:
				magnitude = 1.0f;
				break;

			case _weapon_function_heat:
				magnitude = weapon->weapon.heat;
				break;

			case _weapon_function_overheated:
				if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit) && definition->weapon.heat_recovery_threshold != 1.0f)
				{
					magnitude = (weapon->weapon.heat - definition->weapon.heat_recovery_threshold) / (1.0f - definition->weapon.heat_recovery_threshold);
				}

				break;

			case _weapon_function_illumination:
			{
				short trigger_index;

				for (trigger_index = 0; trigger_index < definition->weapon.triggers.count; trigger_index++)
				{
					struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);
					struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

					if (trigger_definition->charging_time > 0.0f)
					{
						real charging_illumination = weapon_trigger_get_charged_fraction(weapon_index, trigger_index) * trigger_definition->charged_illumination;

						magnitude = MAX(magnitude, charging_illumination);
					}

					if (trigger->state == _trigger_charged)
					{
						real charged_illumination = (1.0f - trigger_definition->charged_illumination) * weapon->weapon.overcharged + trigger_definition->charged_illumination;

						magnitude = MAX(magnitude, charged_illumination);
					}

					magnitude = MAX(magnitude, trigger->illumination);
					trigger->illumination = magnitude;
				}

				{
					real heat_illumination = definition->weapon.heat_illumination * weapon->weapon.heat;

					magnitude = MAX(magnitude, heat_illumination);
				}
				break;
			}

			case _weapon_function_primary_ammunition:
			case _weapon_function_secondary_ammunition:
			{
				short magazine_index = function_mode - _weapon_function_primary_ammunition;

				if (magazine_index < definition->weapon.magazines.count)
				{
					struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

					if (magazine_definition->rounds_loaded_maximum)
					{
						magnitude = (real)weapon->weapon.magazines[magazine_index].rounds_loaded / magazine_definition->rounds_loaded_maximum;
					}
				}

				break;
			}

			case _weapon_function_primary_ejection_port:
			case _weapon_function_secondary_ejection_port:
			{
				short trigger_index = function_mode - _weapon_function_primary_ejection_port;

				if (trigger_index < definition->weapon.triggers.count)
				{
					magnitude = weapon->weapon.triggers[trigger_index].ejection_port_position;
				}

				break;
			}

			case _weapon_function_primary_rate_of_fire:
			case _weapon_function_secondary_rate_of_fire:
			{
				short trigger_index = function_mode - _weapon_function_primary_rate_of_fire;

				if (trigger_index < definition->weapon.triggers.count)
				{
					magnitude = weapon->weapon.triggers[trigger_index].rate_of_fire;
				}

				break;
			}

			case _weapon_function_primary_firing:
			case _weapon_function_secondary_firing:
			{
				short trigger_index = function_mode - _weapon_function_primary_firing;

				if (trigger_index < definition->weapon.triggers.count)
				{
					magnitude = weapon->weapon.triggers[trigger_index].rate_of_fire;

					if (game_time_get() - weapon->weapon.game_time_last_fired > 1)
					{
						magnitude = 0.0f;
					}
				}

				break;
			}

			case _weapon_function_primary_charged:
			case _weapon_function_secondary_charged:
			{
				short trigger_index = function_mode - _weapon_function_primary_charged;

				if (trigger_index < definition->weapon.triggers.count)
				{
					struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);
					struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);

					magnitude = weapon_trigger_get_charged_fraction(weapon_index, trigger_index);
				}

				break;
			}

			case _weapon_function_integrated_light:
				magnitude = weapon->weapon.integrated_light_power;
				break;

			case _weapon_function_age:
				magnitude = weapon->weapon.age;
				break;
			}

			export_object->object.incoming_function_values[function_index] = magnitude;
		}
	}
}

boolean weapon_handle_potential_inventory_item(long weapon_index, long item_index, short local_player_index, short *rounds_picked_up)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	long item_definition_index = ((struct item_datum *)object_get_and_verify_type(item_index, _object_mask_weapon | _object_mask_equipment | _object_mask_garbage))->definition_index;
	boolean handled = FALSE;
	short magazine_index;

	for (magazine_index = 0; magazine_index < definition->weapon.magazines.count; magazine_index++)
	{
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

		if (magazine->rounds_total < magazine_definition->rounds_total_maximum)
		{
			short rounds_needed = magazine_definition->rounds_total_maximum - magazine->rounds_total;
			short rounds = 0;

			if (weapon->definition_index == item_definition_index)
			{
				struct weapon_datum *item_weapon = weapon_get(item_index);
				struct weapon_magazine *item_magazine = weapon_magazine_get(item_weapon, magazine_index);

				rounds = MIN(item_magazine->rounds_total, rounds_needed);

				if (rounds > 0)
				{
					item_magazine->rounds_total -= rounds;

					if (definition->weapon.pickup_sound.index != NONE && local_player_index != NONE)
					{
						unspatialized_impulse_sound_new(definition->weapon.pickup_sound.index, 1.0f);
					}

					if (!item_magazine->rounds_total)
					{
						object_delete(item_index);
					}
				}

				handled = TRUE;
			}
			else
			{
				short ammunition_index;

				for (ammunition_index = 0; ammunition_index < magazine_definition->ammunition_objects.count; ammunition_index++)
				{
					struct weapon_ammunition_object *ammunition_object = TAG_BLOCK_GET_ELEMENT(&magazine_definition->ammunition_objects, ammunition_index, struct weapon_ammunition_object);

					if (ammunition_object->object.index == item_definition_index)
					{
						rounds = MIN(ammunition_object->rounds, rounds_needed);

						if (rounds > 0)
						{
							if (local_player_index != NONE)
							{
								equipment_definition_handle_pickup(ammunition_object->object.index);
							}

							object_delete(item_index);
							handled = TRUE;
							break;
						}
					}
				}
			}

			magazine->rounds_total += rounds;
			*rounds_picked_up = rounds;
		}
	}

	return handled;
}

void weapon_owner_update(long weapon_index, unsigned long control_flags, real primary_trigger)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	weapon->weapon.control_flags = (word)control_flags;
	weapon->weapon.primary_trigger = transition_function_evaluate(_transition_function_very_late, primary_trigger);
	match_assert_valid_real(THIS_FILE, 1199, weapon->weapon.primary_trigger);
}

void weapon_build_weapon_interface_state(long weapon_index, struct weapon_interface_state *state)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	short magazine_index;

	state->heat = weapon->weapon.heat;
	state->age = weapon->weapon.age;
	state->overheated = TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit);
	state->magazine_count = (short)definition->weapon.magazines.count;

	for (magazine_index = 0; magazine_index < definition->weapon.magazines.count; magazine_index++)
	{
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

		state->magazines[magazine_index].reloading = magazine->state == _magazine_reloading || magazine->state == _magazine_chambering;
		state->magazines[magazine_index].can_fire = magazine->state == _magazine_idle;
		state->magazines[magazine_index].rounds_loaded = magazine->rounds_loaded;
		state->magazines[magazine_index].rounds_loaded_maximum = magazine_definition->rounds_loaded_maximum;
		state->magazines[magazine_index].rounds_remaining = magazine->rounds_total;
		state->magazines[magazine_index].rounds_remaining_maximum = magazine_definition->rounds_total_maximum;
	}
}

boolean weapon_reloading(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	boolean reloading = FALSE;

	if (definition->weapon.magazines.count > 0)
	{
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, _weapon_magazine_primary);

		if (magazine->state == _magazine_reloading)
		{
			reloading = TRUE;
		}
	}

	return reloading;
}

short weapon_rotate_zoom_level(long weapon_index, short zoom_level)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	if (!weapon_reloading(weapon_index))
	{
		if (zoom_level >= 0 && zoom_level < definition->weapon.zoom_level_count - 1)
		{
			zoom_level += 1;
		}
		else if (zoom_level == definition->weapon.zoom_level_count - 1)
		{
			zoom_level = NONE;
		}
		else
		{
			zoom_level = 0;
		}
	}

	return zoom_level;
}

real weapon_get_zoom_magnification(long weapon_index, short zoom_level)
{
	real magnification = 1.0f;
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	if (zoom_level >= 0 && zoom_level < definition->weapon.zoom_level_count)
	{
		real exponent = definition->weapon.zoom_level_count > 1 ? (real)zoom_level / (definition->weapon.zoom_level_count - 1) : 0.0f;
		real minimum = definition->weapon.zoom_magnification_minimum > 0.0f ? definition->weapon.zoom_magnification_minimum : 1.0f;
		real maximum = definition->weapon.zoom_magnification_maximum > 0.0f ? definition->weapon.zoom_magnification_maximum : 1.0f;

		magnification = power(maximum / minimum, exponent) * minimum;
		match_assert_valid_real(THIS_FILE, 1442, magnification);
		match_assert(THIS_FILE, 1443, magnification>0.0f);
	}

	return magnification;
}

real weapon_get_field_of_view(long weapon_index, real default_field_of_view, short zoom_level)
{
	real field_of_view = default_field_of_view;
	real magnification = weapon_get_zoom_magnification(weapon_index, zoom_level);

	if (magnification != 1.0f)
	{
		real zoomed_field_of_view = default_field_of_view / magnification;

		if (zoomed_field_of_view > _pi / 100.0f && zoomed_field_of_view < _pi - _pi / 100.0f)
		{
			field_of_view = zoomed_field_of_view;
		}
	}

	return field_of_view;
}

boolean weapon_prevents_melee_attack(long weapon_index)
{
	boolean prevents_melee_attack = TRUE;

	if (weapon_index != NONE)
	{
		struct weapon_datum *weapon = weapon_get(weapon_index);
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

		prevents_melee_attack = TEST_FLAG(definition->weapon.flags, _weapon_prevents_melee_attack_bit);

		if (weapon_overcharged(weapon_index))
		{
			prevents_melee_attack = TRUE;
		}
	}

	return prevents_melee_attack;
}

static void weapon_magazine_start_reload(long weapon_index, short magazine_index, boolean first_round)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

	if (weapon_magazine_state_interruptable(magazine->state, _magazine_reloading) && weapon_magazine_state_change_ok(weapon_index))
	{
		if (magazine->rounds_total > 0 && magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum)
		{
			short shotgun_reload_type = NONE;

			weapon_set_state(weapon_index, _weapon_state_primary_reload + magazine_index, FALSE);
			weapon_effect_new(weapon_index, magazine_definition->reloading_effect.index, 0.0f, 0.0f);
			first_person_weapon_message_from_weapon(weapon_index,
				magazine->rounds_loaded ? _first_person_weapon_message_reload_while_full : _first_person_weapon_message_reload_while_empty);

			if (definition->weapon.weapon_type == _weapon_type_shotgun)
			{
				if (first_round)
				{
					shotgun_reload_type = magazine_definition->rounds_loaded_maximum - magazine->rounds_loaded == 1 ? _shotgun_reload_type_first_and_last_round : _shotgun_reload_type_first_round;
				}
				else
				{
					shotgun_reload_type = magazine_definition->rounds_loaded_maximum - magazine->rounds_loaded == 1 ? _shotgun_reload_type_last_round : NONE;
				}
			}

			magazine->state = _magazine_reloading;
			magazine->state_timer = weapon_get_first_person_animation_time(weapon_index, _weapon_animation_time_length, _first_person_animation_reload_empty, shotgun_reload_type);
			magazine->original_time = magazine->state_timer;
		}

		SET_FLAG(weapon->weapon.flags, _weapon_reload_requested_bit, FALSE);
	}
}

static void weapon_magazine_finish_reload(long weapon_index, short magazine_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);
	short new_rounds_loaded;

	if (TEST_FLAG(magazine_definition->flags, _weapon_magazine_wastes_rounds_when_reloaded_bit))
	{
		magazine->rounds_loaded = 0;
	}

	new_rounds_loaded = magazine->rounds_loaded + MIN(magazine_definition->rounds_reloaded, magazine->rounds_total);

	if (new_rounds_loaded > magazine_definition->rounds_loaded_maximum)
	{
		new_rounds_loaded = magazine_definition->rounds_loaded_maximum;
	}

	if (!cheat.infinite_ammo && TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit))
	{
		magazine->rounds_total -= new_rounds_loaded - magazine->rounds_loaded;
	}

	magazine->rounds_loaded = new_rounds_loaded;
	magazine->state = _magazine_unchambered;
	magazine->state_timer = 0;

	if (magazine->rounds_total > 0 &&
		magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum &&
		!TEST_FLAG(magazine_definition->flags, _weapon_magazine_wastes_rounds_when_reloaded_bit) &&
		!(weapon->weapon.control_flags & (FLAG(_weapon_control_primary_trigger_bit) | FLAG(_weapon_control_secondary_trigger_bit) | FLAG(_weapon_control_user_switching_weapons_bit))))
	{
		weapon_magazine_start_reload(weapon_index, magazine_index, FALSE);
	}
}

static void weapon_magazine_start_chamber(long weapon_index, short magazine_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);

	if (weapon_magazine_state_interruptable(magazine->state, _magazine_chambering) && weapon_magazine_state_change_ok(weapon_index))
	{
		struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

		weapon_set_state(weapon_index, _weapon_state_primary_chamber + magazine_index, FALSE);
		weapon_effect_new(weapon_index, magazine_definition->chambering_effect.index, 0.0f, 0.0f);
		magazine->state = _magazine_chambering;
		magazine->state_timer = (short)(magazine_definition->chamber_time * TICKS_PER_SECOND);
	}
}

static void weapon_magazine_finish_chamber(long weapon_index, short magazine_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

	weapon_magazine_idle(weapon_index, magazine_index);
}

static void weapon_trigger_fully_charged(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_charged, (short)(trigger_definition->charged_time * TICKS_PER_SECOND));
	weapon_set_state(weapon_index, _weapon_state_primary_charged + trigger_index, TRUE);
	first_person_weapon_message_from_weapon(weapon_index, _first_person_weapon_message_charged);
}

static void weapon_trigger_idle(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_idle, 0);
}

static void weapon_trigger_locked(long weapon_index, short trigger_index)
{
	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_locked, NONE);
}

static void weapon_trigger_recover(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	trigger->idle_ticks = 0;
	weapon_trigger_idle(weapon_index, trigger_index);
}

static void weapon_reset(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	short trigger_index;
	short magazine_index;

	for (trigger_index = 0; trigger_index < definition->weapon.triggers.count; trigger_index++)
	{
		struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
		struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

		trigger->state = _trigger_uninitialized;
		trigger->state_timer = 0;
	}

	for (magazine_index = 0; magazine_index < definition->weapon.magazines.count; magazine_index++)
	{
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

		if (magazine->state == _magazine_reloading &&
			2 * magazine->state_timer < weapon_get_first_person_animation_time(weapon_index, _weapon_animation_time_length, _first_person_animation_reload_empty, NONE))
		{
			weapon_magazine_finish_reload(weapon_index, magazine_index);
		}

		magazine->state = _magazine_idle;
		magazine->state_timer = 0;
	}
}

static void projectile_distribute(real_vector3d *forward, real_vector3d *up, short distribution_function, real distribution_angle, short index, short count)
{
	real phase;
	real sine_phase;
	real cosine_phase;

	if (count & 1)
	{
		if (index == 0)
		{
			phase = 0.0f;
		}
		else
		{
			short integer_phase = index - 1;

			integer_phase = integer_phase & 1 ? integer_phase >> 1 : -(integer_phase >> 1);
			phase = integer_phase;
		}
	}
	else
	{
		phase = (index >> 1) - 0.5f;

		if (index & 1)
		{
			phase = -phase;
		}
	}

	phase *= distribution_angle;
	cosine_phase = cosine(phase);
	sine_phase = sine(phase);

	switch (distribution_function)
	{
	case _trigger_distribution_horizontal_fan:
		rotate_vector_about_axis(forward, up, sine_phase, cosine_phase);
		break;
	}
}

static void weapon_state_next(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);

	switch (weapon->weapon.state)
	{
	case _weapon_state_primary_charged:
	case _weapon_state_secondary_charged:
	case _weapon_state_put_away:
		break;

	default:
		weapon_set_state(weapon_index, _weapon_state_idle, TRUE);
		break;
	}
}

void weapon_set_current_amount(long weapon_index, real current_amount)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	boolean age_based_weapon = FALSE;

	if (definition->weapon.magazines.count == 0)
	{
		age_based_weapon = TRUE;
	}
	else
	{
		short trigger_index;

		for (trigger_index = 0; trigger_index < definition->weapon.triggers.count; trigger_index++)
		{
			struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

			if (trigger_definition->age_generated_per_round > 0.0f)
			{
				age_based_weapon = TRUE;
				break;
			}
		}
	}

	current_amount = PIN(current_amount, 0.0f, 1.0f);

	if (age_based_weapon)
	{
		weapon->weapon.age = 1.0f - current_amount;
	}
	else if (definition->weapon.magazines.count > 0)
	{
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, 0, struct weapon_magazine_definition);
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, _weapon_magazine_primary);
		short rounds_loaded = (short)fast_ftol(magazine_definition->rounds_loaded_maximum * current_amount);

		magazine->rounds_total += rounds_loaded - magazine->rounds_loaded;
		magazine->rounds_loaded = rounds_loaded;
	}
}

void weapon_ready(long weapon_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);

	weapon_reset(weapon_index);
	weapon_set_state(weapon_index, _weapon_state_ready, TRUE);
	first_person_weapon_message_from_weapon(weapon_index, _first_person_weapon_message_ready);
	weapon_effect_new(weapon_index, definition->weapon.ready_effect.index, 0.0f, 0.0f);
	weapon->weapon.state_timer = weapon_get_first_person_animation_time(weapon_index, _weapon_animation_time_length, _first_person_animation_ready, NONE);
}

boolean weapon_put_away(long weapon_index, boolean immediately)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	boolean put_away = FALSE;

	if ((immediately || !weapon_busy(weapon_index)) && weapon_set_state(weapon_index, _weapon_state_put_away, immediately))
	{
		weapon->weapon.control_flags = 0;
		weapon_reset(weapon_index);

		if (weapon->weapon.overheated_effect_index != NONE)
		{
			effect_delete(weapon->weapon.overheated_effect_index);
			weapon->weapon.overheated_effect_index = NONE;
		}

		first_person_weapon_message_from_weapon(weapon_index, _first_person_weapon_message_put_away);
		put_away = TRUE;
	}

	return put_away;
}

boolean weapon_aim(long weapon_index, short trigger_index, real_point3d const *origin, real_point3d const *target_point, boolean lob, real_vector3d *result_aim_vector, real *result_ticks, real *result_distance, boolean *result_linear)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	boolean success = FALSE;

	if (trigger_index >= 0 && trigger_index < definition->weapon.triggers.count)
	{
		struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
		struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

		projectile_aim(projectile_definition_get(trigger_definition->projectile.index), origin, target_point,
			NULL, NULL, NULL, NULL, lob, result_aim_vector, NULL, result_ticks, result_distance, result_linear);
		match_assert_valid_real_normal3d(THIS_FILE, 1301, result_aim_vector);
		success = TRUE;
	}

	return success;
}

void weapon_stop_reload(long weapon_index)
{
	weapon_reset(weapon_index);
}

static void weapon_trigger_finish_tracking(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	weapon->weapon.tracked_object_index = NONE;
	weapon_trigger_recover(weapon_index, trigger_index);
}

static void trigger_create_projectiles(long weapon_index, short trigger_index)
{
	char const *trigger_marker_name[MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON];
	struct object_marker markers[MAXIMUM_MARKERS_PER_OBJECT];
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);
	long owner_object_index = weapon_get_owner_object_index(weapon_index);
	short marker_count;
	short marker_index;

	trigger_marker_name[_weapon_trigger_primary] = "primary trigger";
	trigger_marker_name[_weapon_trigger_secondary] = "secondary trigger";
	marker_count = object_get_marker_by_name(weapon_get_effect_object_index(weapon_index), trigger_marker_name[trigger_index], markers, MAXIMUM_MARKERS_PER_OBJECT);

	if (!marker_count)
	{
		marker_count = 1;
	}

	if (!TEST_FLAG(trigger_definition->flags, _weapon_trigger_uses_weapon_origin_bit))
	{
		marker_count = 1;
	}

	for (marker_index = 0; marker_index < marker_count; marker_index++)
	{
		long projectile_definition_index;
		short projectile_count;
		real_point3d origin = markers[marker_index].matrix.position;
		real_vector3d forward = markers[marker_index].matrix.forward;
		real inherited_velocity_magnitude = 0.0f;
		real desired_error_angle = 0.0f;
		struct unit_datum *owner_unit = unit_try_and_get(owner_object_index);
		long target_object_index = NONE;

		if (!TEST_FLAG(trigger_definition->flags, _weapon_trigger_projectiles_cannot_be_aimed_bit) &&
			owner_unit &&
			!TEST_FLAG(owner_unit->object.damage_flags, _object_dead_bit))
		{
			struct unit_definition *unit_definition = unit_definition_get(owner_unit->definition_index);
			long player_index = owner_unit->unit.player_index;
			long owner_actor_index = owner_unit->unit.actor_index;

			if (owner_unit->unit.gunner_object_index != NONE)
			{
				struct unit_datum *gunner = unit_get(owner_unit->unit.gunner_object_index);

				player_index = gunner->unit.player_index;
				owner_actor_index = gunner->unit.actor_index;
			}

			{
				boolean offset_origin = TEST_FLAG(unit_definition->unit.flags, _unit_fires_from_camera_bit);
				boolean offset_aim = TRUE;

				if (owner_actor_index != NONE && actor_firing_blindly(owner_actor_index))
				{
					offset_aim = FALSE;
				}

				if (owner_unit->unit.gunner_object_index != NONE)
				{
					offset_aim = FALSE;
				}

				unit_adjust_projectile_ray(owner_object_index, &origin, &forward, &inherited_velocity_magnitude, offset_origin, offset_aim);
			}

			if (player_index != NONE)
			{
				real_vector3d left;
				real_vector3d up;

				cross_product3d(global_up3d, &forward, &left);

				if (normalize3d(&left) == 0.0f)
				{
					left = *global_left3d;
				}

				cross_product3d(&forward, &left, &up);
				normalize3d(&up);
				point_from_line3d(&origin, &forward, trigger_definition->first_person_weapon_offset.x, &origin);
				point_from_line3d(&origin, &left, trigger_definition->first_person_weapon_offset.y, &origin);
				point_from_line3d(&origin, &up, trigger_definition->first_person_weapon_offset.z, &origin);
				target_object_index = player_aim_projectile(player_index, &origin, &forward);
			}
			else if (owner_actor_index != NONE)
			{
				target_object_index = actor_aim_projectile(owner_actor_index, &origin, &forward, &desired_error_angle);
			}
		}

		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_uses_weapon_origin_bit))
		{
			origin = markers[marker_index].matrix.position;
		}

		if (trigger_index == _weapon_trigger_primary && weapon->weapon.alternate_shots_loaded > 0)
		{
			struct weapon_trigger_definition *secondary_trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, _weapon_trigger_secondary, struct weapon_trigger_definition);

			projectile_definition_index = secondary_trigger_definition->projectile.index;
			projectile_count = weapon->weapon.alternate_shots_loaded;

			if (definition->weapon.secondary_trigger_mode == _weapon_secondary_trigger_loads_multiple_primary_ammunition)
			{
				projectile_count += 1;
			}

			projectile_count *= trigger_definition->projectiles_per_shot;
			weapon->weapon.alternate_shots_loaded = 0;
		}
		else
		{
			projectile_definition_index = trigger_definition->projectile.index;
			projectile_count = trigger_definition->projectiles_per_shot;
		}

		if (projectile_definition_index != NONE)
		{
			real_vector3d first_forward;
			long projectile_owner_object_index = weapon_get_projectile_owner_object_index(weapon_index);
			short projectile_index;

			for (projectile_index = 0; projectile_index < projectile_count; projectile_index++)
			{
				struct object_placement_data data;
				long projectile_object_index;
				boolean tracer = FALSE;

				object_placement_data_new(&data, trigger_definition->projectile.index, projectile_owner_object_index);
				data.position = origin;
				data.forward = forward;

				if (trigger->rate_of_fire == 0.0f || trigger->sequential_non_tracer_rounds++ >= trigger_definition->rounds_between_tracers)
				{
					tracer = TRUE;
					trigger->sequential_non_tracer_rounds = 0;
				}

				if (desired_error_angle == 0.0f)
				{
					real error = TEST_FLAG(trigger_definition->flags, _weapon_trigger_analog_rate_of_fire_bit) ? weapon->weapon.primary_trigger : trigger->error;

					desired_error_angle = (1.0f - error) * trigger_definition->projectile_error_angle_lower_bound + error * trigger_definition->projectile_error_angle_upper_bound;
				}

				if (!TEST_FLAG(trigger_definition->flags, _weapon_trigger_use_error_when_unzoomed_bit) || !TEST_FLAG(weapon->weapon.control_flags, _weapon_control_zoomed_bit))
				{
					random_vector_in_cone3d(&data.forward, trigger_definition->projectile_error_inner_cone_angle, desired_error_angle, &data.forward);
				}

				if (!projectile_index)
				{
					first_forward = data.forward;
				}

				if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_projectiles_have_identical_error_bit))
				{
					data.forward = first_forward;
				}

				normalize3d(perpendicular3d(&data.forward, &data.up));
				projectile_distribute(&data.forward, &data.up,
					trigger_definition->projectile_distribution_function,
					trigger_definition->projectile_distribution_angle,
					projectile_index,
					projectile_count);
				scale_vector3d(&data.forward, inherited_velocity_magnitude, &data.translational_velocity);

				{
					boolean force_inside_bsp = owner_unit && owner_unit->unit.player_index != NONE;

					if (force_inside_bsp)
					{
						SET_FLAG(data.flags, _new_object_never_automatically_delete_bit, TRUE);
					}

					projectile_object_index = object_new(&data);

					if (projectile_object_index != NONE)
					{
						if (force_inside_bsp)
						{
							real_point3d camera_position;

							unit_get_camera_position(owner_object_index, &camera_position);
							object_force_inside_bsp(projectile_object_index, &camera_position);
						}

						if (target_object_index != NONE)
						{
							projectile_set_target_object_index(projectile_object_index, target_object_index);
						}

						if (!tracer)
						{
							projectile_kill_tracer(projectile_object_index);
						}
					}
				}
			}
		}
	}
}

static void weapon_trigger_fire(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);
	long owner_object_index = weapon_get_owner_object_index(weapon_index);
	long damage_effect_index = NONE;
	long effect_index = NONE;
	real effect_error = 0.0f;
	real effect_scale = 0.0f;
	boolean fired = FALSE;
	boolean misfire = FALSE;
	boolean loads_alternate_ammunition = FALSE;

	if (trigger_index == _weapon_trigger_secondary &&
		(definition->weapon.secondary_trigger_mode == _weapon_secondary_trigger_loads_alternate_ammunition ||
		definition->weapon.secondary_trigger_mode == _weapon_secondary_trigger_loads_multiple_primary_ammunition))
	{
		loads_alternate_ammunition = TRUE;
	}

	if (trigger_definition->magazine_index != NONE)
	{
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, trigger_definition->magazine_index, struct weapon_magazine_definition);
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

		if (loads_alternate_ammunition && weapon->weapon.alternate_shots_loaded >= definition->weapon.maximum_alternate_shots_loaded)
		{
		}
		else if (magazine->rounds_loaded < trigger_definition->rounds_per_shot && !TEST_FLAG(trigger_definition->flags, _weapon_trigger_can_fire_with_partial_ammunition_bit))
		{
		}
		else if (TEST_FLAG(definition->weapon.flags, _weapon_cannot_fire_at_maximum_age_bit) && weapon->weapon.age >= 1.0f)
		{
		}
		else if (magazine->rounds_loaded < trigger_definition->minimum_rounds_loaded_per_shot && TEST_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit))
		{
		}
		else
		{
			if (!cheat.bottomless_clip && (magazine->rounds_loaded -= trigger_definition->rounds_per_shot) <= 0)
			{
				magazine->rounds_loaded = 0;
			}
			else if (TEST_FLAG(magazine_definition->flags, _weapon_magazine_must_be_chambered_every_shot_bit))
			{
				magazine->state = _magazine_unchambered;
				magazine->state_timer = 0;
			}

			fired = TRUE;
		}
	}
	else
	{
		fired = TRUE;
	}

	if (cheat.bottomless_clip)
	{
		fired = TRUE;
	}

	if (trigger_definition->firing_effects.count > 0)
	{
		if (trigger->firing_effect_shots_remaining <= 0)
		{
			short starting_firing_effect_index = trigger->firing_effect_index;
			short firing_effect_index = TEST_FLAG(trigger_definition->flags, _weapon_trigger_random_firing_effects_bit) ?
				random() % trigger_definition->firing_effects.count :
				starting_firing_effect_index;

			do
			{
				if (trigger->firing_effects_used_flags == MASK(trigger_definition->firing_effects.count))
				{
					trigger->firing_effects_used_flags = 0;
				}

				do
				{
					firing_effect_index += 1;

					if (firing_effect_index >= trigger_definition->firing_effects.count)
					{
						firing_effect_index = 0;
					}
				}
				while (TEST_FLAG(trigger->firing_effects_used_flags, firing_effect_index));

				{
					struct trigger_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&trigger_definition->firing_effects, firing_effect_index, struct trigger_firing_effect);

					trigger->firing_effect_index = firing_effect_index;
					trigger->firing_effects_used_flags |= FLAG(firing_effect_index);
					trigger->firing_effect_shots_remaining = random_range(firing_effect->shots_lower_bound, firing_effect->shots_upper_bound);
				}
			}
			while (trigger->firing_effect_shots_remaining <= 0 && firing_effect_index != starting_firing_effect_index);
		}

		trigger->firing_effect_shots_remaining -= 1;

		{
			struct trigger_firing_effect *firing_effect = TAG_BLOCK_GET_ELEMENT(&trigger_definition->firing_effects, trigger->firing_effect_index, struct trigger_firing_effect);
			short index;

			if (definition->weapon.age_misfire_start > 0.0f &&
				definition->weapon.age_misfire_start < 1.0f &&
				weapon->weapon.age > definition->weapon.age_misfire_start)
			{
				real misfire_chance = (weapon->weapon.age - definition->weapon.age_misfire_start) * definition->weapon.age_misfire_chance / (1.0f - definition->weapon.age_misfire_start);

				if (trigger->state == _trigger_spewing)
				{
					misfire_chance *= 2.0f;
				}

				if (real_random() < misfire_chance)
				{
					misfire = TRUE;
				}
			}

			if (!fired)
			{
				index = _trigger_empty_effect;
				effect_scale = 1.0f;
				effect_error = 0.0f;
			}
			else if (misfire)
			{
				index = _trigger_misfire_effect;
				effect_scale = trigger->rate_of_fire;
				effect_error = 0.0f;
			}
			else
			{
				index = _trigger_firing_effect;
				effect_scale = trigger->rate_of_fire;
				effect_error = definition->weapon.heat_overheated_threshold == 0.0f ? 0.0f : weapon->weapon.heat / definition->weapon.heat_overheated_threshold;
			}

			effect_index = firing_effect->effects[index].index;
			damage_effect_index = firing_effect->damage_effects[index].index;
		}
	}

	if (fired)
	{
		if (TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) && game_engine_running())
		{
			long player_index = player_index_from_unit_index(owner_object_index);

			if (player_index != NONE)
			{
				game_engine_weapon_fired(player_index);
			}
		}

		weapon->weapon.game_time_last_fired = game_time_get();
		first_person_weapon_message_from_weapon(weapon_index,
			misfire ?
			(trigger_index ? _first_person_weapon_message_secondary_misfire : _first_person_weapon_message_primary_misfire) :
			(trigger_index ? _first_person_weapon_message_secondary_fire : _first_person_weapon_message_primary_fire));
		weapon_trigger_start_ejection_port(weapon_index, trigger_index, FALSE);

		if (trigger_definition->illumination_recovery_time > 0.0f)
		{
			trigger->illumination = 1.0f;
		}

		if (!cheat.bottomless_clip)
		{
			weapon->weapon.heat += trigger_definition->heat_generated_per_round;
		}

		if (!TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) && weapon->weapon.heat > definition->weapon.heat_overheated_threshold)
		{
			weapon->weapon.heat = definition->weapon.heat_overheated_threshold;
		}
		else if (weapon->weapon.heat > 1.0f)
		{
			weapon->weapon.heat = 1.0f;
		}

		if (TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) && !cheat.infinite_ammo)
		{
			weapon->weapon.age += trigger_definition->age_generated_per_round;

			if (weapon->weapon.age > 1.0f)
			{
				weapon->weapon.age = 1.0f;
			}
		}

		weapon_set_state(weapon_index, trigger_index ? _weapon_state_secondary_recoil : _weapon_state_primary_recoil, FALSE);

		if (!misfire)
		{
			if (loads_alternate_ammunition)
			{
				weapon->weapon.alternate_shots_loaded += 1;
			}
			else
			{
				trigger_create_projectiles(weapon_index, trigger_index);
				ai_handle_unit_effect(owner_object_index, 1, trigger_definition->firing_noise);
			}
		}

		if (owner_object_index != NONE && damage_effect_index != NONE)
		{
			struct unit_datum *unit = unit_get(owner_object_index);
			struct damage_data data;

			damage_data_new(&data, damage_effect_index);
			SET_FLAG(data.flags, _damage_from_weapon_bit, TRUE);
			negate_vector3d(&unit->unit.aiming_vector, &data.direction);
			data.origin = data.epicenter = unit->object.bounding_sphere_center;
			object_cause_damage(&data, owner_object_index, NONE, NONE, NONE, NULL);
		}

		if (definition->weapon.weapon_type == _weapon_type_plasma_pistol && trigger_index == _weapon_trigger_secondary)
		{
			SET_FLAG(weapon->weapon.flags, _weapon_overheat_recoil_bit, TRUE);
		}
	}

	if (weapon->weapon.heat > definition->weapon.heat_detonation_threshold && real_random() < definition->weapon.overheated_explosion_fraction)
	{
		weapon_detonate(weapon_index);
	}

	if (!fired)
	{
		weapon_trigger_change_state(weapon_index, trigger_index, _trigger_locked, NONE);
	}
	else if (trigger->state != _trigger_spewing || misfire)
	{
		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_tracks_projectile_bit))
		{
			weapon_trigger_change_state(weapon_index, trigger_index, _trigger_tracking, NONE);
		}
		else
		{
			weapon_trigger_recover(weapon_index, trigger_index);
		}
	}

	SET_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit, FALSE);
	weapon_effect_new(weapon_index, effect_index, effect_scale, effect_error);
}

static void weapon_trigger_begin_firing(long weapon_index, short trigger_index, boolean force_firing)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);
	boolean can_begin_firing = TRUE;

	if (trigger_definition->magazine_index != NONE)
	{
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, trigger_definition->magazine_index, struct weapon_magazine_definition);
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

		if (magazine->state != _magazine_idle)
		{
			can_begin_firing = FALSE;
		}
	}

	if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
	{
		can_begin_firing = FALSE;
	}

	if (!scenario_location_underwater(&weapon->object.location, &weapon->object.position, NULL) && can_begin_firing)
	{
		if (!force_firing && trigger_definition->charging_time > 0.0f)
		{
			if (TEST_FLAG(definition->weapon.flags, _weapon_cannot_fire_at_maximum_age_bit) && weapon->weapon.age >= 1.0f)
			{
				weapon_trigger_fire(weapon_index, trigger_index);
			}
			else
			{
				if (definition->weapon.triggers.count > 1)
				{
					trigger->charging_effect_index = weapon_effect_new(weapon_index, trigger_definition->charging_effect.index, 0.0f, 0.0f);
				}
				else if (trigger->rate_of_fire > 0.0f)
				{
					SET_FLAG(trigger->flags, _weapon_trigger_fired_before_charging_bit, TRUE);
					weapon_trigger_fire(weapon_index, trigger_index);
				}
				else
				{
					SET_FLAG(trigger->flags, _weapon_trigger_fired_before_charging_bit, FALSE);
				}

				weapon_trigger_change_state(weapon_index, trigger_index, _trigger_charging, (short)(trigger_definition->charging_time * TICKS_PER_SECOND));
			}
		}
		else if (!force_firing && trigger_definition->overloading_time > 0.0f)
		{
			weapon_trigger_change_state(weapon_index, trigger_index, _trigger_overloading, (short)(trigger_definition->overloading_time * TICKS_PER_SECOND));
		}
		else
		{
			weapon_trigger_fire(weapon_index, trigger_index);
		}
	}
}

static void weapon_trigger_overload(long weapon_index, long trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	if (trigger_index + 1 < definition->weapon.triggers.count)
	{
		weapon_trigger_fire(weapon_index, (short)(trigger_index + 1));
	}

	weapon_trigger_change_state(weapon_index, trigger_index, _trigger_overloading, (short)(trigger_definition->overloading_time * TICKS_PER_SECOND));
}

static void weapon_trigger_release_charge(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	if (trigger_definition->spew_time > 0.0f)
	{
		weapon_trigger_change_state(weapon_index, trigger_index, _trigger_spewing, (short)(trigger_definition->spew_time * TICKS_PER_SECOND));
	}
	else
	{
		if (definition->weapon.triggers.count > 1)
		{
			weapon_trigger_fire(weapon_index, _weapon_trigger_secondary);
		}

		weapon_trigger_recover(weapon_index, trigger_index);
	}

	trigger->rate_of_fire = 0.0f;
}

static void weapon_trigger_overcharged(long weapon_index, short trigger_index)
{
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

	switch (trigger_definition->overcharged_action)
	{
	case _trigger_overcharged_explodes:
		weapon_detonate(weapon_index);
		break;

	case _trigger_overcharged_fire:
		weapon_trigger_release_charge(weapon_index, trigger_index);
		break;
	}
}

boolean weapon_update(long weapon_index)
{
	static struct profile_section profile_section_weapon_update = { "weapon_update", NONE, TRUE };

	static char const *trigger_blur_permutation_names[MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON] =
	{
		"~primary-blur",
		"~secondary-blur"
	};
	boolean trigger_down[MAXIMUM_NUMBER_OF_TRIGGERS_PER_WEAPON];
	struct weapon_datum *weapon = weapon_get(weapon_index);
	struct weapon_definition *definition = weapon_definition_get(weapon->definition_index);
	short magazine_index;
	short trigger_index;

	profile_enter(profile_section_weapon_update);

	if (weapon->weapon.tracked_object_index != NONE && !object_try_and_get_and_verify_type(weapon->weapon.tracked_object_index, NONE))
	{
		weapon->weapon.tracked_object_index = NONE;
	}

	if (definition->object.animation_graph.index != NONE && weapon->object.animation.animation_index != NONE)
	{
		switch (animation_update(definition->object.animation_graph.index, (struct animation_state *)&weapon->object.animation.animation_index, NULL))
		{
		case _animation_will_restart_on_next_frame:
			weapon_state_next(weapon_index);
			break;

		case _animation_key_frame:
			weapon_state_key_frame(weapon_index);
			break;
		}
	}

	if (TEST_FLAG(definition->weapon.flags, _weapon_detonates_when_dropped_bit) && weapon->object.parent_object_index == NONE)
	{
		item_detonate(weapon_index);
	}

	if (weapon->weapon.integrated_light_power > 0.0f)
	{
		boolean light_decays = TRUE;

		if (weapon->object.parent_object_index != NONE)
		{
			struct unit_datum *unit = unit_try_and_get(weapon->object.parent_object_index);

			if (unit && unit->definition_index != NONE)
			{
				struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);

				if (TEST_FLAG(unit_definition->unit.flags, _unit_integrated_light_controls_weapon_directly_bit))
				{
					light_decays = FALSE;
				}
			}
		}

		if (light_decays)
		{
			weapon->weapon.integrated_light_power -= 1.0f / 24.0f;

			if (weapon->weapon.integrated_light_power < 0.0f)
			{
				weapon->weapon.integrated_light_power = 0.0f;
			}
		}
	}

	if (weapon->weapon.heat > 0.0f)
	{
		if (weapon->weapon.heat >= definition->weapon.heat_overheated_threshold && !TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit))
		{
			SET_FLAG(weapon->weapon.flags, _weapon_overheated_bit, TRUE);

			if (definition->weapon.weapon_type == _weapon_type_plasma_pistol && TEST_FLAG(weapon->weapon.flags, _weapon_overheat_recoil_bit))
			{
				SET_FLAG(weapon->weapon.flags, _weapon_overheat_recoil_bit, FALSE);
				first_person_weapon_message_from_weapon(weapon_index, _first_person_weapon_message_overheating_super_recoil);
			}
			else
			{
				first_person_weapon_message_from_weapon(weapon_index, _first_person_weapon_message_overheating);
			}

			weapon->weapon.overheated_effect_index = weapon_effect_looping_new(weapon_index, definition->weapon.overheated_effect.index);
		}

		if (weapon->weapon.overcharged == 0.0f)
		{
			real heat_loss = definition->weapon.heat_loss_per_second * SECONDS_PER_TICK;

			if (definition->weapon.age_heat_recovery_penalty > 0.0f)
			{
				heat_loss *= 1.0f - weapon->weapon.age * definition->weapon.age_heat_recovery_penalty;
			}

			weapon->weapon.heat -= heat_loss;

			if (weapon->weapon.heat < 0.0f)
			{
				weapon->weapon.heat = 0.0f;
			}

			if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit) && !TEST_FLAG(weapon->weapon.flags, _weapon_overheated_exit_bit))
			{
				if ((weapon->weapon.heat - definition->weapon.heat_recovery_threshold) / heat_loss <= 1.0f)
				{
					SET_FLAG(weapon->weapon.flags, _weapon_overheated_exit_bit, TRUE);
				}
			}
		}

		if (TEST_FLAG(weapon->weapon.flags, _weapon_overheated_bit) && weapon->weapon.heat < definition->weapon.heat_recovery_threshold)
		{
			SET_FLAG(weapon->weapon.flags, _weapon_overheated_bit, FALSE);
			SET_FLAG(weapon->weapon.flags, _weapon_overheated_exit_bit, FALSE);

			if (weapon->weapon.overheated_effect_index != NONE)
			{
				effect_stop(weapon->weapon.overheated_effect_index, TRUE);
			}
		}
	}

	weapon->weapon.overcharged = 0.0f;

	if (weapon->weapon.state_timer > 0)
	{
		weapon->weapon.state_timer -= 1;
	}

	if (TEST_FLAG(weapon->weapon.control_flags, _weapon_control_user_busy_bit) || weapon->weapon.state_timer > 0)
	{
		trigger_down[_weapon_trigger_primary] = FALSE;
		trigger_down[_weapon_trigger_secondary] = FALSE;
	}
	else
	{
		trigger_down[_weapon_trigger_primary] = TEST_FLAG(weapon->weapon.control_flags, _weapon_control_primary_trigger_bit);
		trigger_down[_weapon_trigger_secondary] = TEST_FLAG(definition->weapon.flags, _weapon_secondary_trigger_overrides_grenades_bit) && TEST_FLAG(weapon->weapon.control_flags, _weapon_control_secondary_trigger_bit);
	}

	switch (definition->weapon.secondary_trigger_mode)
	{
	case _weapon_secondary_trigger_inhibits_primary:
		if (trigger_down[_weapon_trigger_secondary])
		{
			trigger_down[_weapon_trigger_primary] = FALSE;
		}

		break;

	case _weapon_secondary_trigger_slaved_to_primary:
		if (trigger_down[_weapon_trigger_secondary] && definition->weapon.triggers.count > 0 && weapon->weapon.triggers[_weapon_trigger_primary].rate_of_fire != 1.0f)
		{
			trigger_down[_weapon_trigger_secondary] = FALSE;
		}

		break;
	}

	if (TEST_FLAG(weapon->weapon.control_flags, _weapon_control_reload_bit) && definition->weapon.magazines.count > 0)
	{
		SET_FLAG(weapon->weapon.flags, _weapon_reload_requested_bit, TRUE);
	}

	if (TEST_FLAG(weapon->weapon.flags, _weapon_reload_requested_bit))
	{
		weapon_magazine_start_reload(weapon_index, _weapon_magazine_primary, TRUE);
	}

	for (magazine_index = 0; magazine_index < definition->weapon.magazines.count; magazine_index++)
	{
		struct weapon_magazine *magazine = weapon_magazine_get(weapon, magazine_index);
		struct weapon_magazine_definition *magazine_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.magazines, magazine_index, struct weapon_magazine_definition);

		if (magazine_definition->rounds_recharged_per_second > 0 && magazine->rounds_loaded < magazine_definition->rounds_loaded_maximum)
		{
			short rounds = magazine_definition->rounds_recharged_per_second / TICKS_PER_SECOND;
			short fraction = magazine_definition->rounds_recharged_per_second % TICKS_PER_SECOND;

			magazine->rounds_loaded += rounds;
			magazine->rounds_fractional_recharged += fraction;

			if (magazine->rounds_fractional_recharged >= TICKS_PER_SECOND)
			{
				magazine->rounds_loaded += 1;
				magazine->rounds_fractional_recharged -= TICKS_PER_SECOND;
			}

			if (magazine->rounds_loaded > magazine_definition->rounds_loaded_maximum)
			{
				magazine->rounds_loaded = magazine_definition->rounds_loaded_maximum;
			}
		}

		if (magazine->state_timer)
		{
			magazine->state_timer -= 1;
		}

		switch (magazine->state)
		{
		case _magazine_reloading:
			if (magazine->state_timer - 1 > 0)
			{
			}
			else
			{
				weapon_magazine_finish_reload(weapon_index, magazine_index);
			}

			break;

		case _magazine_unchambered:
			weapon_magazine_start_chamber(weapon_index, magazine_index);
			break;

		case _magazine_chambering:
			if (!magazine->state_timer)
			{
				weapon_magazine_finish_chamber(weapon_index, magazine_index);
			}

			break;
		}
	}

	for (trigger_index = 0; trigger_index < definition->weapon.triggers.count; trigger_index++)
	{
		struct weapon_trigger *trigger = weapon_trigger_get(weapon, trigger_index);
		struct weapon_trigger_definition *trigger_definition = TAG_BLOCK_GET_ELEMENT(&definition->weapon.triggers, trigger_index, struct weapon_trigger_definition);

		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_analog_rate_of_fire_bit) && TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit))
		{
			trigger_down[trigger_index] = weapon->weapon.primary_trigger > 0.05f;
		}

		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_sticks_when_dropped_bit) && weapon->object.parent_object_index == NONE)
		{
			trigger_down[trigger_index] = TRUE;
		}

		if (trigger->state_timer)
		{
			trigger->state_timer -= 1;
		}

		if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_toggles_bit))
		{
			if (!TEST_FLAG(trigger->flags, _weapon_trigger_was_down_bit) && trigger_down[trigger_index])
			{
				trigger->flags ^= FLAG(_weapon_trigger_toggled_bit);
			}

			SET_FLAG(trigger->flags, _weapon_trigger_was_down_bit, trigger_down[trigger_index]);
			trigger_down[trigger_index] = TEST_FLAG(trigger->flags, _weapon_trigger_toggled_bit);
		}

		if (!trigger_down[trigger_index])
		{
			SET_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit, TRUE);
		}

		if (trigger->ejection_port_position > 0.0f)
		{
			trigger->ejection_port_position -= trigger_definition->runtime_ejection_port_recovery_time;

			if (trigger->ejection_port_position <= 0.0f)
			{
				trigger->ejection_port_position = 0.0f;
			}
		}

		if (trigger->illumination > 0.0f)
		{
			trigger->illumination -= trigger_definition->runtime_illumination_recovery_time;

			if (trigger->illumination <= 0.0f)
			{
				trigger->illumination = 0.0f;
			}
		}

		switch (trigger->state)
		{
		case _trigger_idle:
			if (!TEST_FLAG(weapon->weapon.control_flags, _weapon_control_user_busy_bit) &&
				weapon->object.parent_object_index != NONE &&
				trigger_definition->magazine_index != NONE)
			{
				struct weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

				if ((magazine->rounds_loaded < trigger_definition->rounds_per_shot && !TEST_FLAG(trigger_definition->flags, _weapon_trigger_can_fire_with_partial_ammunition_bit)) ||
					magazine->rounds_loaded < trigger_definition->minimum_rounds_loaded_per_shot ||
					magazine->rounds_loaded == 0)
				{
					weapon_magazine_start_reload(weapon_index, trigger_definition->magazine_index, TRUE);
				}
			}

			if (trigger_down[trigger_index] && weapon_trigger_can_fire_again(weapon_index, trigger_index))
			{
				weapon_trigger_begin_firing(weapon_index, trigger_index, FALSE);
			}
			else if (trigger->idle_ticks < CHAR_MAX)
			{
				trigger->idle_ticks += 1;
			}

			break;

		case _trigger_spewing:
			if (trigger->state_timer)
			{
				weapon_trigger_begin_firing(weapon_index, trigger_index, TRUE);
			}
			else
			{
				weapon_trigger_recover(weapon_index, trigger_index);
			}

			break;

		case _trigger_overloading:
			if (!trigger_down[trigger_index])
			{
				weapon_trigger_begin_firing(weapon_index, trigger_index, TRUE);
			}
			else if (!trigger->state_timer && weapon->weapon.alternate_shots_loaded < definition->weapon.maximum_alternate_shots_loaded)
			{
				weapon_trigger_overload(weapon_index, trigger_index);
			}

			break;

		case _trigger_charging:
			if (trigger->state_timer)
			{
				if (!trigger_down[trigger_index])
				{
					if (trigger_index == _weapon_trigger_primary &&
						definition->weapon.triggers.count > 1 &&
						!TEST_FLAG(trigger->flags, _weapon_trigger_fired_before_charging_bit))
					{
						weapon_trigger_begin_firing(weapon_index, trigger_index, TRUE);
					}
					else
					{
						weapon_trigger_idle(weapon_index, trigger_index);
					}

					if (trigger->charging_effect_index != NONE)
					{
						effect_stop(trigger->charging_effect_index, TRUE);
						trigger->charging_effect_index = NONE;
					}
				}
			}
			else
			{
				weapon_trigger_fully_charged(weapon_index, trigger_index);
			}

			break;

		case _trigger_charged:
			if (trigger_down[trigger_index])
			{
				weapon->weapon.overcharged = 1.0f - (trigger->state_timer * SECONDS_PER_TICK) / trigger_definition->charged_time;

				if (trigger->state_timer)
				{
					struct weapon_magazine *magazine = weapon_magazine_get(weapon, trigger_definition->magazine_index);

					if (magazine->rounds_loaded < trigger_definition->rounds_per_shot && !TEST_FLAG(trigger_definition->flags, _weapon_trigger_can_fire_with_partial_ammunition_bit))
					{
						weapon_trigger_release_charge(weapon_index, trigger_index);
					}
				}
				else
				{
					weapon_trigger_overcharged(weapon_index, trigger_index);
				}
			}
			else
			{
				weapon_trigger_release_charge(weapon_index, trigger_index);
			}

			break;

		case _trigger_recovering:
			if (!trigger->state_timer)
			{
				if (TEST_FLAG(trigger_definition->flags, _weapon_trigger_latched_bit) &&
					TEST_FLAG(weapon->item.flags, _item_belongs_to_player_bit) &&
					!TEST_FLAG(trigger->flags, _weapon_trigger_released_since_last_shot_bit))
				{
					weapon_trigger_locked(weapon_index, trigger_index);
				}
				else
				{
					weapon_trigger_idle(weapon_index, trigger_index);
				}
			}

			break;

		case _trigger_tracking:
			if (!trigger_down[trigger_index] || weapon->weapon.tracked_object_index == NONE)
			{
				weapon_trigger_finish_tracking(weapon_index, trigger_index);
			}

			break;

		case _trigger_locked:
			if (!trigger_down[trigger_index])
			{
				weapon_trigger_idle(weapon_index, trigger_index);
			}

			break;

		case _trigger_uninitialized:
			if (!trigger->state_timer)
			{
				weapon_trigger_idle(weapon_index, trigger_index);
			}

			break;

		default:
			match_halt(THIS_FILE, 778);
			break;
		}

		if (trigger_down[trigger_index])
		{
			trigger->rate_of_fire += trigger_definition->runtime_rate_of_fire_acceleration_time;

			if (trigger->rate_of_fire > 1.0f)
			{
				trigger->rate_of_fire = 1.0f;
			}

			if (trigger_definition->blurred_rate_of_fire != 0.0f &&
				!TEST_FLAG(trigger->flags, _weapon_trigger_blurred_bit) &&
				trigger->rate_of_fire > trigger_definition->blurred_rate_of_fire)
			{
				object_permute_region(weapon_get_effect_object_index(weapon_index), trigger_blur_permutation_names[trigger_index], NONE, TRUE);
				SET_FLAG(trigger->flags, _weapon_trigger_blurred_bit, TRUE);
			}
		}
		else
		{
			trigger->rate_of_fire -= trigger_definition->runtime_rate_of_fire_deceleration_time;

			if (trigger->rate_of_fire < 0.0f)
			{
				trigger->rate_of_fire = 0.0f;
			}

			if (TEST_FLAG(trigger->flags, _weapon_trigger_blurred_bit) && trigger->rate_of_fire < trigger_definition->blurred_rate_of_fire)
			{
				object_permute_region(weapon_get_effect_object_index(weapon_index), trigger_blur_permutation_names[trigger_index], NONE, FALSE);
				SET_FLAG(trigger->flags, _weapon_trigger_blurred_bit, FALSE);
			}
		}

		if (trigger->state == _trigger_spewing || trigger->state == _trigger_recovering || trigger_down[trigger_index])
		{
			trigger->error += trigger_definition->runtime_error_acceleration_time;

			if (trigger->error > 1.0f)
			{
				trigger->error = 1.0f;
			}
		}
		else
		{
			trigger->error -= trigger_definition->runtime_error_deceleration_time;

			if (trigger->error < 0.0f)
			{
				trigger->error = 0.0f;
			}
		}
	}

	profile_exit(profile_section_weapon_update);

	return TRUE;
}
