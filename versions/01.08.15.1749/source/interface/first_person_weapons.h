#ifndef __FIRST_PERSON_WEAPONS_H__
#define __FIRST_PERSON_WEAPONS_H__

/* ---------- headers */

#include "math/real_math_types.h"
#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

/* message_type of first_person_weapon_message_from_unit */
enum
{
	_first_person_weapon_message_primary_fire = 0,
	_first_person_weapon_message_secondary_fire,
	_first_person_weapon_message_primary_misfire,
	_first_person_weapon_message_secondary_misfire,
	_first_person_weapon_message_melee,
	_first_person_weapon_message_light_on,
	_first_person_weapon_message_light_off,
	_first_person_weapon_message_shotgun_enter_reload,
	_first_person_weapon_message_shotgun_exit_reload,
	_first_person_weapon_message_reload_while_empty,
	_first_person_weapon_message_reload_while_full,
	_first_person_weapon_message_put_away,
	_first_person_weapon_message_ready,
	_first_person_weapon_message_drop,
	_first_person_weapon_message_charged,
	_first_person_weapon_message_overheating,
	_first_person_weapon_message_overheating_super_recoil,
	_first_person_weapon_message_throw_grenade,
	NUMBER_OF_FIRST_PERSON_WEAPON_MESSAGES
};

/* ---------- prototypes */

void first_person_weapon_render_update(void);
void first_person_weapons_initialize(void);
void first_person_weapons_initialize_for_new_map(void);
void first_person_weapons_dispose_from_old_map(void);
void first_person_weapons_dispose(void);
void first_person_weapons_update(void);
real_matrix4x3 *first_person_weapon_get_node_matrix(short local_player_index, short node_index);
struct object_marker;

long first_person_weapon_get_local_index(long weapon_index);
void first_person_weapon_center_flashlight(long unit_index, real_point3d *position, real_vector3d *forward, real_vector3d *up);
boolean first_person_weapon_adjust_light(long weapon_index, char const *marker_name, real_point3d *position, real_vector3d *forward, real_vector3d *up);
real_matrix4x3 *first_person_weapon_get_node_matrix(short local_player_index, short node_index);
short first_person_weapon_get_marker_by_name_render(long weapon_index, char const *name, struct object_marker *markers, short maximum_marker_count);
void first_person_weapon_message_from_unit(long unit_index, short message_type);
void first_person_weapon_message_from_weapon(long weapon_index, short message_type);
void first_person_weapon_draw(void);
short first_person_weapon_get_marker_by_name(long weapon_index, char const *name, struct object_marker *markers, short maximum_marker_count);

#endif
