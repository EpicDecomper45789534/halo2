#ifndef __FIRST_PERSON_CAMERA_H__
#define __FIRST_PERSON_CAMERA_H__

/* ---------- headers */

#include "math/real_math_types.h"

/* ---------- forward declarations */

struct camera_control;
struct observer_command;

/* ---------- types */

struct first_person_camera
{
	real last_field_of_view;
};

/* ---------- prototypes */

void first_person_camera_new(struct first_person_camera *camera);
void first_person_camera_deterministic(long unit_index, real_point3d *position, real_vector3d *forward);
void first_person_camera_fake(long unit_index, struct observer_command *result);
void first_person_camera_update(void *camera_data, struct camera_control const *controls, struct observer_command *result);

#endif
