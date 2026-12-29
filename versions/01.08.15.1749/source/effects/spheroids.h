#ifndef __SPHEROIDS_H__
#define __SPHEROIDS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- types */

struct spheroid_new_data
{
	long definition_index;
	real_point3d position;
	real_vector3d velocity;
};

/* ---------- prototypes */

void spheroids_initialize(void);
void spheroids_dispose(void);
void spheroids_initialize_for_new_map(void);
void spheroids_dispose_from_old_map(void);
long spheroid_new(struct spheroid_new_data *data);
void spheroid_delete(long spheroid_index);
void render_spheroids(void);
void *new_spheroid_geosphere(void);
void delete_spheroid_geosphere(void);

#endif
