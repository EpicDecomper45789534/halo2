#ifndef __AI_H__
#define __AI_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "ai/encounters.h"

/* ---------- constants */

enum
{
	_ai_line_of_sight_clear = 0,
	_ai_line_of_sight_occluded
};

enum
{
	_ai_sound_volume_silent = 0,
	_ai_sound_volume_medium,
	_ai_sound_volume_loud,
	_ai_sound_volume_shout,
	_ai_sound_volume_quiet,
	NUMBER_OF_AI_SOUND_VOLUMES
};

enum
{
	_ai_unit_effect_vocalization = 2,
	NUMBER_OF_AI_UNIT_EFFECTS = 4
};

/* ai_handle_spatial_effect */
enum
{
	_ai_spatial_effect_weapon_impact = 1,
	_ai_spatial_effect_weapon_detonation,
	NUMBER_OF_AI_SPATIAL_EFFECTS
};

/* ---------- types */

struct recent_conversation
{
	short definition_index;
	boolean unable_to_begin;
	boolean finished_successfully;
	long finish_time;
	dword unused[2];
};

struct ai_spatial_effect
{
	short type;
	short count;
	real_point3d position;
	long last_tick;
};

struct ai_vehicle_enterable
{
	long vehicle_index;
	real radius;
	short team_bitmask;
	short actor_type_bitmask;
	short ai_indices_count;
	long ai_indices[6];
};

struct ai_globals
{
	boolean ai_active;
	boolean ai_initialized_for_map;
	boolean ai_has_control_data;
	boolean time_given_this_frame;
	short last_highest_service_timer;
	short current_highest_service_timer;
	long first_encounterless_actor_index;
	real major_upgrade_error;
	boolean dialogue_triggers_enabled;
	long last_chatter_time[2];
	long last_talk_time[2];
	long last_shout_time[2];
	short recent_conversation_count;
	short recent_conversation_next_index;
	struct recent_conversation recent_conversations[16];
	short spatial_effects_first_index;
	short spatial_effects_last_index;
	struct ai_spatial_effect spatial_effects[32];
	boolean grenades_enabled;
	short enterable_vehicle_count;
	struct ai_vehicle_enterable enterable_vehicles[32];
	short mounted_weapon_unit_count;
	long mounted_weapon_unit_indices[8];
};

struct ai_index_actor_iterator
{
	long encounter_index;
	long squad_index;
	long platoon_index;
	struct encounter_actor_iterator iterator;
};

struct ai_index_squad_iterator
{
	long encounter_index;
	long required_platoon_index;
	long squad_index;
	long next_squad_index;
	long last_squad_index;
};

struct ai_index_platoon_iterator
{
	long encounter_index;
	long platoon_index;
	long last_platoon_index;
};

/* ---------- forward declarations */


struct damage_data;

/* ---------- prototypes */

void ai_initialize(void);
void ai_dispose(void);
void ai_dispose_from_old_map(void);
void ai_place(void);
void ai_globals_dialogue_triggers_enabled(boolean enable);
void ai_globals_grenades_enabled(boolean enable);
void ai_get_major_upgrade_chance(short upgrade_type, boolean *force_major, boolean *is_random, real *random_chance);
boolean ai_adjust_damage(long owner_actor_index, struct damage_data *damage_data, real *damage);
void ai_erase(long encounter_index, long platoon_index, long squad_index, boolean delete_immediately);
boolean ai_release_inactive_swarms(char *result_description, boolean *more_to_release);
void ai_find_inactive_encounters(void *working_memory, word working_memory_size);
boolean ai_release_inactive_encounters(char *result_description, boolean *more_to_release, void *working_memory, word working_memory_size);
boolean ai_try_vehicle_eviction(long actor_index, long requesting_unit_index, boolean actually_evict);
long ai_get_responsible_unit(long object_index, boolean responsible_for_weapon_fire);
void ai_handle_death(long unit_index, long owner_object_index, short damage_category);
boolean ai_handle_killing_spree(long unit_index, short killing_spree_count);
void ai_handle_allegiance_status_changed(short team1_index, short team2_index, boolean broken, boolean permanently_broken);
void ai_handle_allegiance_broken_notification(short team1_index, short team2_index, boolean broken);
void ai_update_team_status(void);
void ai_handle_bump(long biped_index, long object_index, real_vector3d const *old_velocity);
void ai_handle_damage(long unit_index, long shooter_object_index, short damage_category, real fraction, real_vector3d *damage_velocity, boolean delayed);
void ai_create_mounted_weapons_for_unit(long unit_index);
void ai_handle_deleted_object(long deleted_object_index);
void ai_handle_unit_effect(long owner_unit_index, short effect_type, short volume);
void ai_handle_enter_vehicle(long unit_index, long vehicle_index);
void ai_handle_exit_vehicle(long unit_index, long vehicle_index);
void ai_disconnect_from_structure_bsp(void);
void ai_reconnect_to_structure_bsp(void);
long ai_get_race_from_team_index(short team_index);
void ai_initialize_for_new_map(void);
void ai_update(void);
boolean ai_consider_major_upgrade(long squad_index, short upgrade_chance, real squad_offset);
boolean ai_test_line_of_fire(long actor_index, long ignore_unit_index, real_point3d const *origin, real_vector3d const *vector, long *prop_index_reference);
short ai_test_line_of_sight(real_point3d const *p0, short p0_cluster_index, real_point3d const *p1, short p1_cluster_index, short mode, boolean test_line_of_fire, long ignore_object_index, boolean ignore_vehicles);
boolean ai_test_ballistic_line_of_fire(long actor_index, real_point3d const *origin, real arc_time, real_vector3d const *arc_initial_velocity, real arc_acceleration, long ignore_object_index, boolean ignore_vehicles);
boolean ai_enemies_can_see_player(void);
boolean ai_enemies_attacking_player(void);
void ai_handle_editing(long encounter_index);
void ai_handle_spatial_effect(long object_index, real_point3d const *position, short effect_type, short volume, short count);

/* ---------- globals */

extern struct ai_globals *ai_globals;

#endif // __AI_H__
