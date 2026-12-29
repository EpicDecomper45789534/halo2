#ifndef __WEATHER_PARTICLE_SYSTEMS_H__
#define __WEATHER_PARTICLE_SYSTEMS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void weather_particle_systems_render(void);
void weather_particle_systems_initialize(void);
void weather_particle_systems_dispose(void);
void weather_particle_systems_initialize_for_new_map(void);
void weather_particle_systems_dispose_from_old_map(void);

#endif
