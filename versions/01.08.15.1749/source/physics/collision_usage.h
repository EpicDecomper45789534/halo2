#ifndef __COLLISION_USAGE_H__
#define __COLLISION_USAGE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_collision_function_vector_structure = 0,
	_collision_function_vector_objects,
	_collision_function_features_in_sphere,
	_collision_function_model_vector,
	_collision_function_bsp_vector,
	_collision_function_bsp_sphere,
	NUMBER_OF_COLLISION_FUNCTION_TYPES
};

enum
{
	_collision_user_unknown = 0,
	_collision_user_ai_look,
	_collision_user_ai_lineofsight,
	_collision_user_ai_comms,
	_collision_user_aim_assist,
	_collision_user_bipeds,
	_collision_user_decals,
	_collision_user_area_damage,
	_collision_user_items,
	_collision_user_observer,
	_collision_user_point_physics,
	_collision_user_projectiles,
	_collision_user_structure_lighting,
	_collision_user_sounds,
	_collision_user_vehicles,
	NUMBER_OF_COLLISION_USER_TYPES
};

/* ---------- prototypes */

void collision_log_initialize(void);
void collision_log_reset(void);
void collision_log_render(void);
void collision_log_usage(short collision_user, short collision_function);

/* ---------- globals */

extern boolean collision_log_usage_enable;
extern boolean collision_log_detailed_usage_enable;
extern short global_current_collision_user;

#endif
