#ifndef __ACTOR_STIMULUS_H__
#define __ACTOR_STIMULUS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

void actor_stimulus_clear(long actor_index);
void actor_stimulus_surprise(long actor_index, short surprise_level, long prop_index, real_vector3d const *surprise_vector);
void actor_stimulus_suspicion(long actor_index, short suspicion_combat_status, long suspicion_timer);
void actor_stimulus_prop_sighted(long actor_index, long prop_index, boolean new_enemy);
void actor_stimulus_enter_combat_found_body(long actor_index, long prop_index);
void actor_stimulus_enter_combat_perceived_enemy(long actor_index, long prop_index);
void actor_stimulus_enter_combat_friend_in_combat(long actor_index, long prop_index);
void actor_stimulus_bumped(long actor_index, long prop_index);
void actor_stimulus_environmental_noise(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_heard_shooting(long actor_index, long prop_index);
void actor_stimulus_was_surprised(long actor_index);
void actor_stimulus_maneuvering(long actor_index, boolean advancing, boolean flee);
void actor_stimulus_vehicle_eviction(long actor_index);
void actor_stimulus_abandon_stationary_facing(long actor_index);
void actor_stimulus_prop_acknowledged(long actor_index, long prop_index, boolean reappearance, boolean expected);
void actor_stimulus_damage(long actor_index, long prop_index, real damage, real_vector3d const *damage_vector);
void actor_stimulus_weapon_impact(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_weapon_detonation(long actor_index, long object_index, real_point3d const *position, short count);
void actor_stimulus_prop_just_killed(long actor_index, long prop_index);
void actor_stimulus_prop_fleeing(long actor_index, long prop_index);
void actor_stimulus_noticed_danger_zone(long actor_index, short danger_type, short danger_hostility, long danger_object_index, real_point3d const *position);

#endif // __ACTOR_STIMULUS_H__
