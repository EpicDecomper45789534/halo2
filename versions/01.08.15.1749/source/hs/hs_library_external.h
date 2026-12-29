#ifndef __HS_LIBRARY_EXTERNAL_H__
#define __HS_LIBRARY_EXTERNAL_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

boolean hs_not(boolean);
void hs_print(char const *);
long hs_players(void);
void hs_teleport_players_not_in_trigger_volume(short, short);
boolean hs_trigger_volume_test_objects_any(short, long);
boolean hs_trigger_volume_test_objects_all(short, long);
void hs_object_teleport(long, short);
void hs_object_set_facing(long, short);
void hs_object_set_shield(long, real);
void hs_object_set_permutation(long, char const *, char const *);
void hs_object_create(short);
void hs_object_destroy(long);
void hs_object_create_anew(short);
void hs_object_create_containing(char const *);
void hs_object_create_anew_containing(char const *);
void hs_object_destroy_containing(char const *);
void hs_object_destroy_all(void);
long hs_object_list_get_element(long, short);
void hs_effect_new(long, short);
void hs_effect_new_from_object_marker(long, long, char const *);
void hs_damage_new(long, short);
void hs_damage_object(long, long);
boolean hs_objects_can_see_object(long, long, real);
boolean hs_objects_can_see_flag(long, short, real);
void hs_objects_delete_by_definition(long);
void hs_sound_set_gain(char const *, real);
real hs_sound_get_gain(char const *);
void hs_objects_predict(long);
boolean hs_trigger_volume_test_objects(short trigger_volume_index, long object_list_index, boolean and);
boolean hs_unit_can_see_object(long unit_index, long object_index, real degrees);
boolean hs_unit_can_see_flag(long unit_index, short flag_index, real degrees);
void hs_object_destroy_by_name(short object_name_index);

#endif
