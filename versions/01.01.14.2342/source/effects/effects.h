#ifndef __EFFECTS_H__
#define __EFFECTS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct effect_vector_field;

/* ---------- types */

struct effect_vector_field
{
	void *identifier;
	void (*translational)(real_vector3d *, real_point3d const *, void *);
	void (*angular)(real_vector3d *, real_point3d const *, void *);
};

struct effects_information
{
	short effect_count;
	short location_count;
	short active_effect_count;
};

/* ---------- prototypes */

long effect_new_from_object(long definition_index, long owner_object_index, long object_index, short force_local_player_index, real scale_a, real scale_b, real_rgb_color const *color, struct effect_vector_field const *impulse_field);

long effect_new_looping(long definition_index, long object_index, short primary_scale_function_index, short secondary_scale_function_index, short change_color_index);
void effect_delete(long effect_index);
void effect_stop(long effect_index, boolean and_delete);
void effects_reconnect_to_structure_bsp(void);
void effects_disconnect_from_structure_bsp(void);
long effect_new_unattached_from_markers(long definition_index, long owner_object_index, real_vector3d const *translational_velocity, short marker_count, char const **marker_names, real_point3d const *marker_points, real_vector3d const *marker_forwards, real scale_a, real scale_b, real_rgb_color const *color, struct effect_vector_field const *impulse_field, boolean unknown_parameter);
long effect_new_attached_from_markers(long definition_index, long owner_object_index, long object_index, short node_index, short marker_count, char const **marker_names, real_point3d const *marker_points, real_vector3d const *marker_forwards, real scale_a, real scale_b, real_rgb_color const *color, struct effect_vector_field const *impulse_field);
void effects_information_get(struct effects_information *information);
void effects_initialize(void);
void effects_dispose(void);
void effects_initialize_for_new_map(void);
void effects_dispose_from_old_map(void);
void effects_update(real dt);
boolean dangerous_effects_near_player(void);
void effects_start_on_first_person_weapon(short local_player_index, long weapon_index);
void effects_stop_on_first_person_weapon(short local_player_index);

#endif
