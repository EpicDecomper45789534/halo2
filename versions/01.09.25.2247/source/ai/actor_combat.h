#ifndef __ACTOR_COMBAT_H__
#define __ACTOR_COMBAT_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_actor_fire_target_none = 0,
	_actor_fire_target_prop,
	_actor_fire_target_manual_point
};

enum
{
	_actor_fire_state_none = 0,
	_actor_fire_state_holding,
	_actor_fire_state_bursting,
	_actor_fire_state_pausing,
	_actor_fire_state_wild
};

enum
{
	_firing_decision_disabled = 0,
	_firing_decision_animation_busy,
	_firing_decision_wrong_target,
	_firing_decision_no_target,
	_firing_decision_outside_active_region,
	_firing_decision_not_visible,
	_firing_decision_outside_range,
	_firing_decision_blocked,
	_firing_decision_first_burst_align,
	_firing_decision_first_burst_delay,
	_firing_decision_burst_pause_align,
	_firing_decision_burst_pause,
	_firing_decision_firing_wildly,
	_firing_decision_bursting,
	_firing_decision_in_midair,
	_firing_decision_must_crouch,
	_firing_decision_must_stand,
	_firing_decision_must_stop,
	_firing_decision_underwater,
	_firing_decision_minimum_range
};

enum
{
	_actor_special_fire_mode_none = 0,
	_actor_special_fire_mode_overcharge,
	_actor_special_fire_mode_secondary
};

enum
{
	_actor_special_fire_situation_none = 0,
	_actor_special_fire_situation_enemy_visible,
	_actor_special_fire_situation_enemy_out_of_sight,
	_actor_special_fire_situation_strafing
};

/* ---------- types */

struct actor_combat_orders
{
	boolean shoot_at_target;
	boolean bombard_target;
	boolean abort_burst;
	boolean override_firing_restrictions;
	real override_burst_duration;
	boolean throw_grenade;
	boolean use_manual_target_point;
	real_point3d target_point;
};

/* ---------- forward declarations */


struct actor_variant_definition;
struct weapon_definition;

/* ---------- prototypes */

void actor_combat_fire_wildly(long actor_index, long fire_ticks);
void actor_combat_disable_bursts(long actor_index, long disable_timer);
boolean actor_firing_blindly(long actor_index);
boolean actor_combat_currently_firing_burst(long actor_index);
struct weapon_definition *actor_get_weapon_definition(long actor_index);
struct actor_variant_definition *actor_combat_get_firing_variant_definition(long param0);
boolean actor_combat_find_grenade_target(long actor_index, real_point3d *grenade_target, long *grenade_target_prop_index, long *grenade_ignore_object_index);
boolean actor_combat_check_collateral_damage(long actor_index, real enemy_radius, real collateral_damage_radius, real_point3d const *target_point, short *enemy_count_reference);
boolean actor_combat_plan_grenade_trajectory(long actor_index, short trajectory_type, real_point3d const *grenade_target, long grenade_target_prop_index, long grenade_ignore_object_index);
long actor_aim_projectile(long actor_index, real_point3d const *origin, real_vector3d *vector, real *error_reference);
long actor_aim_grenade(long actor_index, real_point3d const *origin, real_vector3d *initial_velocity);
void actor_combat_update(long actor_index);

#endif // __ACTOR_COMBAT_H__
