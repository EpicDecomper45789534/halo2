#ifndef __ACTOR_PERCEPTION_H__
#define __ACTOR_PERCEPTION_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct prop_datum;

/* ---------- constants */

enum
{
	_actor_perception_none = 0,
	_actor_perception_partial,
	_actor_perception_full
};

enum
{
	_prop_lighting_bright = 2
};

enum
{
	MAXIMUM_OPTIONAL_PROPS = 128
};

/* ---------- types */

struct actor_optional_prop
{
	long unit_index;
	long prop_index;
	real distance_squared;
};

struct actor_prop_environment
{
	short existing_count;
	short optional_count;
	struct actor_optional_prop optional_props[MAXIMUM_OPTIONAL_PROPS];
};

struct actor_unopposable_enemy
{
	short unopposable_type;
	long prop_index;
	long unit_index;
	struct prop_datum *prop;
	short friends_retreating;
	real closest_retreating_friend_dist_sq;
	long closest_retreating_friend_actor_index;
};
struct actor_position_data;
struct location;

/* ---------- prototypes */

void actor_perception_acknowledge(long actor_index, long prop_index, boolean orphan, boolean expected);
short actor_get_perception_knowledge(long actor_index, long prop_index);
void actor_get_vision_distances(long actor_index, real maximum_vision_distance, real perception_factor, real horizontal_angle, real *full_distance_reference, real *partial_distance_reference);
void actor_perception_find_prop_pathfinding_location(long actor_index, long prop_index);
long actor_perception_find_killer_prop_index(long actor_index, long killed_prop_index, boolean skip_friendlies);
long actor_perception_find_recent_damaging_prop_index(long actor_index, boolean skip_friendlies);
void actor_perception_forget_recent_damage(long actor_index);
void actor_perception_retreat_successful(long actor_index);
boolean actor_compute_prop_unopposable(long actor_index, long pref_index);
real actor_compute_prop_target_weight(long actor_index, long pref_index);
void actor_situation_update_target_status(long actor_index);
void actor_situation_combat_status_update(long actor_index);
void actor_situation_update(long actor_index);
boolean actor_situation_try_new_target(long actor_index, long new_pref_index);
boolean actor_perception_friend_prop_is_attacking(long actor_index, long friend_prop_index, real_vector3d *attack_vector);
short actor_perception_aiming_vector_test_blockage(real_point3d const *source_position, real_vector3d const *source_vector, real_point3d const *friend_position, real_vector3d *friend_direction_to_aiming_vector);
boolean actor_emotion_flee_with_friends(long actor_index, real *flee_chance);
void actor_berserk(long actor_index, boolean berserk);
short actor_visibility_at_point(long actor_index, struct actor_position_data *sense_position, real_point3d const *position, char lighting, short line_of_sight, boolean use_frustum, boolean store_debugging_information, short combat_knowledge_type);
short actor_audibility_at_point(long actor_index, struct actor_position_data *sense_position, real_point3d const *position, struct location const *location, short sound_volume, real perception_factor, short line_of_sight);
void actor_perception_find_sense_position(long param0, real_point3d const *param1, long param2, struct actor_position_data *param3);
void prop_position_refresh(long actor_index, long prop_index, struct actor_position_data *sense_position, boolean forced_position_update, boolean full_status_update);
boolean actor_expected_acknowledgement(long actor_index, long pref_index);
void actor_perception_unreachable(long actor_index, long pref_index, boolean unreachable);
void actor_perception_tried_to_uncover(long actor_index, long pref_index);
void actor_perception_tried_to_search(long actor_index, long pref_index);
void actor_perception_abandoned_search(long actor_index, long pref_index);
void actor_emotion_update(long actor_index);
boolean actor_perception_become_acknowledged(long actor_index, long expected_reference, boolean *param2);
void prop_status_refresh(long actor_index, long prop_index, struct actor_position_data *sense_position);
boolean actor_perception_create_orphan_from_friend(long actor_index, long unit_index, long friend_actor_index, long friend_prop_index);
void actor_perception_update(long actor_index);
boolean actor_perception_desire_prop(long actor_index, short state, long unit_index, long prop_actor_index, boolean in_use, boolean player, boolean enemy, boolean dead, short dead_ticks, real suicide_radius, real distance_squared, short required_ticks, boolean *tracked_reference);

#endif // __ACTOR_PERCEPTION_H__
