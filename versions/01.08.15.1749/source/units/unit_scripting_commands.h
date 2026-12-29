#ifndef __UNIT_SCRIPTING_COMMANDS_H__
#define __UNIT_SCRIPTING_COMMANDS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

void unit_scripting_set_maximum_vitality(long unit_index, real body_vitality, real shield_vitality);
void units_scripting_set_maximum_vitality(long object_list_index, real body_vitality, real shield_vitality);
void unit_scripting_set_current_vitality(long unit_index, real body_vitality, real shield_vitality);
void units_scripting_set_current_vitality(long object_list_index, real body_vitality, real shield_vitality);
real unit_scripting_get_health(long unit_index);
real unit_scripting_get_shield(long unit_index);
short unit_scripting_get_grenade_count(long unit_index);
void unit_scripting_impervious(long object_list_index, boolean impervious);
boolean unit_scripting_start_user_animation_list(long object_list_index, long animation_graph_index, char const *animation_name, boolean interpolate);
boolean unit_scripting_has_weapon(long unit_index, long weapon_definition_index);
boolean unit_scripting_has_weapon_readied(long unit_index, long weapon_definition_index);

#endif // __UNIT_SCRIPTING_COMMANDS_H__
