#ifndef __WIND_H__
#define __WIND_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

enum
{
	_scenario_current_simple_bit = 0,
	_scenario_current_damped_bit,
	_scenario_current_force_water_bit,
	_scenario_current_force_no_water_bit
};

/* ---------- prototypes */

struct location;

void wind_initialize_for_new_map(void);
void wind_dispose_from_old_map(void);
void wind_update(void);
void scenario_get_wind(struct location const *location, real_point3d const *position, real_vector3d *wind_vector, unsigned long flags);
void scenario_get_water_current(struct location const *location, real_point3d const *position, real_vector3d *wind_vector, unsigned long flags);
boolean scenario_get_current(struct location const *location, real_point3d const *position, real_vector3d *wind_vector, unsigned long flags);
void scenario_get_current_from_weather_palette(real_point3d const *position, real_vector3d *current_vector, unsigned long flags, short weather_palette_index);

/* ---------- globals */

extern long global_environment_index;

#endif
