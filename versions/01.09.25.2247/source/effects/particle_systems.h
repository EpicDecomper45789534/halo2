#ifndef __PARTICLE_SYSTEMS_H__
#define __PARTICLE_SYSTEMS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

long particle_system_new_attached(long definition_index, long object_index, short attachment_index);
void particle_system_orphan(long particle_system_index);
long particle_system_new_unattached(long definition_index, real_point3d const *position, real_vector3d const *velocity, real_argb_color const *color, real scale);
void particle_systems_render(void);
void particle_systems_initialize(void);
void particle_systems_dispose(void);
void particle_systems_initialize_for_new_map(void);
void particle_systems_dispose_from_old_map(void);
void particle_systems_update(real dt);

#endif
