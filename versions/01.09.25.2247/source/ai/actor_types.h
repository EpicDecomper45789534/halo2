#ifndef __ACTOR_TYPES_H__
#define __ACTOR_TYPES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_actor_type_elite = 0,
	_actor_type_jackal,
	_actor_type_grunt,
	_actor_type_hunter,
	_actor_type_engineer,
	_actor_type_assassin,
	_actor_type_player,
	_actor_type_marine,
	_actor_type_crew,
	_actor_type_combat_form,
	_actor_type_infection_form,
	_actor_type_carrier_form,
	_actor_type_monitor,
	_actor_type_sentinel,
	_actor_type_none,
	_actor_type_mounted_weapon,
	NUMBER_OF_ACTOR_TYPES
};

enum
{
	NUMBER_OF_ACTOR_PURSUIT_SETTINGS = 3
};

enum
{
	_race_player_bit = 0,
	_race_human_bit,
	_race_covenant_bit
};

enum
{
	_race_player = FLAG(_race_player_bit),
	_race_human = FLAG(_race_human_bit),
	_race_covenant = FLAG(_race_covenant_bit)
};

/* ---------- types */

struct actor_type_definition
{
	char const *name;
	short race;
	short when_to_search_at_target;
	short when_to_pursue;
	short when_to_search_pursuit;
	boolean pursuit_controller;
	boolean swarm;
	void (*initialize)(long);
	void (*decide_action)(long);
	void (*swarm_control)(long);
	void (*swarm_aim_jump)(long, long, real, real_vector3d *);
};

/* ---------- prototypes */

void actor_types_initialize(void);
char const *actor_type_get_name(short actor_type);
short actor_type_get_race(short actor_type);
short actor_type_get_when_to_search_at_target(short actor_type);
short actor_type_get_when_to_pursue(short actor_type);
short actor_type_get_when_to_search_pursuit(short actor_type);
boolean actor_type_get_pursuit_controller(short actor_type);
boolean actor_type_get_swarm(short actor_type);
void actor_type_initialize(long actor_index);
void actor_type_decide_action(long actor_index);
void actor_type_swarm_control(long actor_index);
void actor_type_swarm_aim_jump(long actor_index, long unit_index, real jump_magnitude, real_vector3d *jump_velocity);

/* ---------- globals */

extern char const *global_actor_type_names[NUMBER_OF_ACTOR_TYPES];

#endif // __ACTOR_TYPES_H__
