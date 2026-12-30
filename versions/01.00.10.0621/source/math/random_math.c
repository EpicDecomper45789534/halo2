/*
RANDOM_MATH.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "game/game_engine.h"
#include "math/geometry.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\math\\random_math.c"
#else
#define THIS_FILE "math\\random_math.c"
#endif

#define RANDOM_A 1664525
#define RANDOM_C 1013904223

/* ---------- macros */

#define advance_random_seed(seed) (*(seed) = RANDOM_A * *(seed) + RANDOM_C)

/* ---------- prototypes */

static real_vector3d *direction3d_from_table(real_vector3d *direction, short index);

/* ---------- globals */

static struct
{
	real_vector3d *random_direction_table;
	short random_direction_table_size;
	long global_random_seed_lock_count;
	unsigned long global_random_seed;
	unsigned long global_local_random_seed;
} random_math_globals;

/* ---------- public code */

void lock_global_random_seed(void)
{
	random_math_globals.global_random_seed_lock_count++;
}

void unlock_global_random_seed(void)
{
	match_vassert(THIS_FILE, 41, random_math_globals.global_random_seed_lock_count > 0, "unmatched call to unlock_random_seed() somewhere");
	random_math_globals.global_random_seed_lock_count--;
}

unsigned long *get_global_random_seed_address(void)
{
	match_vassert(THIS_FILE, 56, !(game_engine_running() && random_math_globals.global_random_seed_lock_count),
		"you should not be using global random(); use local random() instead");

	return &random_math_globals.global_random_seed;
}

unsigned long get_random_seed(void)
{
	unsigned long seed = random_math_globals.global_random_seed;

	return seed;
}

unsigned long *get_global_local_random_seed_address(void)
{
	return &random_math_globals.global_local_random_seed;
}

void random_seed_debug_log(boolean enable)
{
}

long get_number_suitable_for_initializing_random_seed(void)
{
	long initial_seed_value = system_seconds() ^ system_milliseconds() ^ rand();

	return initial_seed_value;
}

void random_math_initialize(void)
{
	geosphere *random_direction_geosphere;
	short index;

	*get_global_local_random_seed_address() = get_number_suitable_for_initializing_random_seed();

	random_direction_geosphere = geosphere_new(16);
	match_assert(THIS_FILE, 174, random_direction_geosphere);

	random_math_globals.random_direction_table = (real_vector3d *)match_malloc(THIS_FILE, 176, random_direction_geosphere->vertex_count * sizeof(real_vector3d));
	random_math_globals.random_direction_table_size = random_direction_geosphere->vertex_count;

	for (index = 0; index < random_direction_geosphere->vertex_count; index++)
	{
		real_vector3d *direction = &random_math_globals.random_direction_table[index];

		*direction = *(real_vector3d *)&random_direction_geosphere->vertices[index];
	}

	geosphere_dispose(random_direction_geosphere);
}

void random_math_dispose(void)
{
	match_free(THIS_FILE, 200, random_math_globals.random_direction_table);
}

real real_seed_random(unsigned long *seed)
{
	return (real)(advance_random_seed(seed) >> 16) * (1.0f / UNSIGNED_SHORT_MAX);
}

real real_seed_random_range(unsigned long *seed, real lower_bound, real upper_bound)
{
	return (upper_bound - lower_bound) * ((real)(advance_random_seed(seed) >> 16) * (1.0f / UNSIGNED_SHORT_MAX)) + lower_bound;
}

unsigned short seed_random(unsigned long *seed)
{
	return (unsigned short)(advance_random_seed(seed) >> 16);
}

short seed_random_range(unsigned long *seed, short lower_bound, short upper_bound)
{
	return lower_bound + (((upper_bound - lower_bound) * (advance_random_seed(seed) >> 16)) >> 16);
}

static real_vector3d *direction3d_from_table(real_vector3d *direction, short index)
{
	real_vector3d *source = &random_math_globals.random_direction_table[index];

	match_assert(THIS_FILE, 250, random_math_globals.random_direction_table);
	match_assert(THIS_FILE, 251, index>=0 && index<random_math_globals.random_direction_table_size);

	*direction = *source;

	return direction;
}

real_vector3d *seed_random_direction3d(unsigned long *seed, real_vector3d *direction)
{
	return direction3d_from_table(direction, seed_random_range(seed, 0, random_math_globals.random_direction_table_size));
}

void seed_random_orientation(unsigned long *seed, real_vector3d *forward, real_vector3d *up)
{
	real yaw = real_seed_random(seed) * (2.0f * _pi);
	real pitch = real_seed_random(seed) * _pi - 0.5f * _pi;
	real roll = real_seed_random(seed) * (2.0f * _pi);
	real cosine_yaw = cosine(yaw);
	real sine_yaw = sine(yaw);
	real cosine_pitch = cosine(pitch);
	real sine_pitch = sine(pitch);

	forward->i = cosine_pitch * cosine_yaw;
	forward->j = cosine_pitch * sine_yaw;
	forward->k = sine_pitch;
	up->i = -sine_pitch * cosine_yaw;
	up->j = -sine_pitch * sine_yaw;
	up->k = cosine_pitch;
	yaw_vectors(up, forward, sine(roll), cosine(roll));
}

real_vector3d *seed_random_vector_in_cone3d(unsigned long *seed, real_vector3d const *axis, real inner_cone_angle, real outer_cone_angle, real_vector3d *result)
{
	real_vector3d random_vector;
	real_vector3d random_axis;

	*result = *axis;
	seed_random_direction3d(seed, &random_vector);
	cross_product3d(axis, &random_vector, &random_axis);
	if (normalize3d(&random_axis) > 0.0f)
	{
		real error_angle = real_seed_random_range(seed, inner_cone_angle, outer_cone_angle);

		rotate_vector_about_axis(result, &random_axis, sine(error_angle), cosine(error_angle));
	}

	return result;
}
