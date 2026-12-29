#ifndef __RANDOM_MATH_H__
#define __RANDOM_MATH_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

void random_math_initialize(void);
void random_math_dispose(void);
void lock_global_random_seed(void);
void unlock_global_random_seed(void);
unsigned long *get_global_random_seed_address(void);
unsigned long *get_global_local_random_seed_address(void);
void random_seed_debug_log(boolean enable);
long get_number_suitable_for_initializing_random_seed(void);

real real_seed_random(unsigned long *seed);
real real_seed_random_range(unsigned long *seed, real lower_bound, real upper_bound);
unsigned short seed_random(unsigned long *seed);
short seed_random_range(unsigned long *seed, short lower_bound, short upper_bound);
real_vector3d *seed_random_direction3d(unsigned long *seed, real_vector3d *direction);
void seed_random_orientation(unsigned long *seed, real_vector3d *forward, real_vector3d *up);
real_vector3d *seed_random_vector_in_cone3d(unsigned long *seed, real_vector3d const *axis, real inner_cone_angle, real outer_cone_angle, real_vector3d *result);

/* ---------- inline code */

__inline void set_random_seed(unsigned long seed)
{
	*get_global_random_seed_address() = seed;
}

__inline unsigned long get_random_seed(void)
{
	return *get_global_random_seed_address();
}

__inline unsigned short random(void)
{
	return seed_random(get_global_random_seed_address());
}

__inline boolean random_boolean(void)
{
	return seed_random(get_global_random_seed_address()) > 0x8000;
}

__inline short random_range(short lower_bound, short upper_bound)
{
	return seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);
}

__inline real real_random(void)
{
	return real_seed_random(get_global_random_seed_address());
}

__inline real real_random_range(real lower_bound, real upper_bound)
{
	return real_seed_random_range(get_global_random_seed_address(), lower_bound, upper_bound);
}

__inline real_vector3d *random_direction3d(real_vector3d *direction)
{
	return seed_random_direction3d(get_global_random_seed_address(), direction);
}

__inline void random_orientation(real_vector3d *forward, real_vector3d *up)
{
	seed_random_orientation(get_global_random_seed_address(), forward, up);
}

__inline real_vector3d *random_vector_in_cone3d(real_vector3d const *axis, real inner_cone_angle, real outer_cone_angle, real_vector3d *result)
{
	return seed_random_vector_in_cone3d(get_global_random_seed_address(), axis, inner_cone_angle, outer_cone_angle, result);
}

__inline unsigned short local_random(void)
{
	return seed_random(get_global_local_random_seed_address());
}

__inline boolean local_random_boolean(void)
{
	return seed_random(get_global_local_random_seed_address()) > 0x8000;
}

__inline short local_random_range(short lower_bound, short upper_bound)
{
	return seed_random_range(get_global_local_random_seed_address(), lower_bound, upper_bound);
}

__inline real real_local_random(void)
{
	return real_seed_random(get_global_local_random_seed_address());
}

__inline real real_local_random_range(real lower_bound, real upper_bound)
{
	return real_seed_random_range(get_global_local_random_seed_address(), lower_bound, upper_bound);
}

__inline real_vector3d *local_random_direction3d(real_vector3d *direction)
{
	return seed_random_direction3d(get_global_local_random_seed_address(), direction);
}

__inline real_vector3d *local_random_vector_in_cone3d(real_vector3d const *axis, real inner_cone_angle, real outer_cone_angle, real_vector3d *result)
{
	return seed_random_vector_in_cone3d(get_global_local_random_seed_address(), axis, inner_cone_angle, outer_cone_angle, result);
}

#endif
