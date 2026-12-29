#ifndef __WIND_DEFINITIONS_H__
#define __WIND_DEFINITIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- constants */

#define WIND_DEFINITION_TAG 'wind'

/* ---------- types */

struct wind_definition
{
	real velocity_lower_bound;
	real velocity_upper_bound;
	real_euler_angles2d variation_area;
	real local_variation_weight;
	real local_variation_rate;
	real damping;
	byte unused[36];
};

#endif
