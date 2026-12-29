#ifndef __CAMERA_SCRIPTING_H__
#define __CAMERA_SCRIPTING_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- prototypes */

void scripted_camera_enable(boolean enabled);
void scripted_camera_set_animation(long animation_graph_index, char const *name);
void scripted_camera_set_first_person(long object_index);
void scripted_camera_set_dead(long object_index);
long scripted_camera_object_is_first_person_camera(long object_index);
void scripted_camera_set(short camera_point_index, short ticks, long object_index);
void scripted_camera_set_absolute(short camera_point_index, short ticks);
void scripted_camera_set_camera_point_relative(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view, short ticks, long object_index);
void scripted_camera_set_camera_point_absolute(real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real field_of_view, short ticks);
short scripted_camera_next_camera_point(void);
long scripted_camera_object_relative_to(void);
short scripted_camera_time(void);
void scripted_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);

#endif
