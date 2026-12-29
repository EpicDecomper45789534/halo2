#ifndef __ENCOUNTERS_H__
#define __ENCOUNTERS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "memory/data.h"

/* ---------- constants */

#define ENCOUNTERS_H "c:\\halo\\source\\ai\\encounters.h"

enum
{
	MAXIMUM_SQUADS_PER_MAP = 1024,
	MAXIMUM_PLATOONS_PER_MAP = 256,
	MAXIMUM_SQUADS_PER_ENCOUNTER = 64,
	MAXIMUM_PLATOONS_PER_ENCOUNTER = 32,
	MAXIMUM_ACTIVATION_LINK_INDICES_PER_ENCOUNTER = 3,
	NUMBER_OF_ACTOR_INDICES_PER_EXAMINED_PURSUIT_POSITION = 6,
	NUMBER_OF_POST_COMBAT_BEHAVIOR_TYPES = 4
};

/* ---------- types */

struct pursuit_location
{
	short type;
	short firing_position_index;
	short cluster_index;
	long surface_index;
	real_point3d position;
};

struct encounter_datum
{
	short identifier;
	short team_index;
	short squad_base;
	short squad_count;
	short platoon_base;
	short platoon_count;
	boolean force_active;
	boolean active;
	short remain_active_timer;
	long last_active_time;
	long first_actor_index;
	short original_count;
	short prebattle_living_count;
	short unique_leader_count;
	boolean is_prevehicle_encounter;
	short link_encounter_count;
	short link_encounter_indices[3];
	boolean status_dirty;
	short current_count;
	short current_swarm_count;
	short current_in_combat_count;
	short current_fighting_count;
	real current_strength_fraction;
	long first_pursuit_index;
	boolean respawn_enabled;
	short respawn_delay_ticks;
	boolean blind;
	boolean deaf;
	boolean stand_down;
	boolean enemy_target;
	boolean enemy_alive;
	boolean enemy_visible;
	boolean enemy_traitor;
	boolean post_combat;
	boolean post_combat_delay;
	short post_combat_delay_timer;
	short enemies_defeated;
	long enemy_visible_timer;
	long enemy_alive_timer;
	long corpse_ignore_time;
	long last_grenade_throw_time;
	boolean playfighting;
	short follow_target_type;
	union
	{
		long follow_target_unit_index;
		long follow_target_ai_index;
	};
	real follow_target_distance;
};

struct squad_datum
{
	dword required_locations[1];
	dword unused_locations[1];
	real major_upgrade_error;
	short respawn_actors_left;
	short respawn_delay_ticks;
	boolean automatic_migration_target;
	boolean delay_timer_started;
	short delay_timer;
	boolean disable_dormant;
	short original_count;
	short current_count;
	short current_swarm_count;
	real current_strength_fraction;
};

struct platoon_datum
{
	boolean defending;
	boolean maneuvering;
	boolean maneuver_disable;
	short original_count;
	short current_count;
	short current_swarm_count;
	real current_strength_fraction;
};

struct pursuit_datum
{
	short identifier;
	short firing_position_index;
	long last_examined_time;
	short actor_count;
	short next_actor_index_index;
	long actor_indices[6];
	long next_pursuit_index;
};

struct encounter_iterator
{
	struct data_iterator encounter_iterator;
	long index;
	boolean active_only;
};

struct encounter_actor_iterator
{
	long encounter_index;
	long index;
	long next_index;
};

/* ---------- forward declarations */


struct actor_datum;
struct actor_iterator;

/* ---------- prototypes */

void encounters_initialize(void);
void encounters_dispose(void);
void encounters_dispose_from_old_map(void);
void encounter_iterator_new(struct encounter_iterator *iterator, boolean active_only);
struct encounter_datum *encounter_iterator_next(struct encounter_iterator *iterator);
struct actor_datum *encounter_actor_iterator_prev(struct encounter_actor_iterator *iterator);
void encounterless_activate(long actor_index);
#ifdef DEBUG
void encounter_verify_firing_position_owner_actor_indices(long encounter_index);
#else
__inline void encounter_verify_firing_position_owner_actor_indices(long encounter_index) {}
#endif
void encounter_force_deactivate(long encounter_index);
long encounter_get_by_name(char const *name);
void encounter_compute_activation_cluster_bit_vector(long update_actor_dormancy, boolean active_area, long param2, dword const *param3, dword *param4);
void encounter_detach_actor(long died, boolean param1);
void encounter_attach_unit(long param0, long param1);
void encounterless_attach_actor(long param0);
void encounterless_detach_actor(long param0);
void encounter_actor_iterator_new(struct encounter_actor_iterator *param0, long param1);
void actor_iterator_new(struct actor_iterator *iterator, boolean active_only);
struct actor_datum *actor_iterator_next(struct actor_iterator *iterator);
void encounter_modify_pursuit_desires(long squad_index, short pursue_tenacious, boolean *group_pursuit_restriction, short *group_pursuit_controller, boolean *desired_target_search, short *param5, short *param6, short *param7);
void encounter_determine_pursuit_availability(long actor_index, long group_pursuit_restriction, short total_alerted, boolean is_pursuit_controller, boolean *allow_indefinite_target_uncover, boolean *allow_target_search, boolean *allow_pursuit, boolean *allow_pursuit_search, boolean *controlling_group_pursuit, boolean *controlled_by_group_pursuit, boolean *wait_after_pursuit, boolean *param11);
boolean encounter_link_activation(long param0, short param1);
void encounter_stand_down(long param0);
void encounter_squad_timer_expire(long param0, short param1);
void encounters_initialize_for_new_map(void);
void encounters_unit_died(long param0);
void encounter_build_firing_position_owner_actor_indices(long param0, long *param1);
boolean encounter_mark_examined_pursuit_position(long encounter_index, long param1, short param2, long param3);
boolean encounter_pursuit_position_already_examined(long encounter_index, long actor_count_reference, short last_examined_time_reference, long param3, short *param4, long *param5);
short encounter_get_actor_starting_location(long encounter_index, long squad_index, boolean spawn);
boolean encounter_spawn_actor(long param0, short param1);
void encounter_attach_actor(long actor_index, long encounter_index, short has_previous_team, boolean param3);
void encounter_update_status(long encounter_index);
void encounters_update_dirty_status(void);
struct actor_datum *encounter_actor_iterator_next(struct encounter_actor_iterator *iterator);
void encounter_force_activate(long encounter_index);
void encounter_set_respawn(long encounter_index, boolean respawn);
void encounter_set_blind(long encounter_index, boolean blind);
void encounter_set_deaf(long encounter_index, boolean deaf);
void encounter_create(long encounter_index, short desired_platoon_index, short desired_squad_index);
void encounters_create_for_new_map(void);
void encounters_update(void);

/* ---------- macros */

#define encounter_get(index) (DATUM_GET(encounter_data, index, struct encounter_datum))
#define pursuit_get(index) (DATUM_GET(pursuit_data, index, struct pursuit_datum))

/* ---------- globals */

extern struct data_array *encounter_data;
extern struct data_array *pursuit_data;
extern struct squad_datum *squad_array;
extern struct platoon_datum *platoon_array;

/* ---------- public code */

__inline struct squad_datum *encounter_get_squad(
	struct encounter_datum *encounter,
	short squad_index)
{
	short squad_absolute_index;

	match_assert(ENCOUNTERS_H, 220, squad_index>=0 && squad_index<MAXIMUM_SQUADS_PER_ENCOUNTER && squad_index<encounter->squad_count);
	squad_absolute_index = encounter->squad_base + squad_index;
	match_assert(ENCOUNTERS_H, 223, squad_absolute_index>=0 && squad_absolute_index<MAXIMUM_SQUADS_PER_MAP);
	return &squad_array[squad_absolute_index];
}

__inline struct platoon_datum *encounter_get_platoon(
	struct encounter_datum *encounter,
	short platoon_index)
{
	short platoon_absolute_index;

	match_assert(ENCOUNTERS_H, 234, platoon_index>=0 && platoon_index<MAXIMUM_PLATOONS_PER_ENCOUNTER && platoon_index<encounter->platoon_count);
	platoon_absolute_index = encounter->platoon_base + platoon_index;
	match_assert(ENCOUNTERS_H, 237, platoon_absolute_index>=0 && platoon_absolute_index<MAXIMUM_PLATOONS_PER_MAP);
	return &platoon_array[platoon_absolute_index];
}

#endif // __ENCOUNTERS_H__
