#ifndef __STRUCTURE_VISIBILITY_H__
#define __STRUCTURE_VISIBILITY_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"
#include "render/render_cameras.h"

/* ---------- prototypes */

void structure_visibility_compute(void);
void structure_visibility_find_camera(struct render_camera const *camera);
boolean structure_visibility_find_mirror(struct render_camera const *camera, struct render_frustum const *frustum, struct render_mirror *mirror);

short structure_visibility_build_surfaces(long *surface_indices, short maximum_surface_count, real_point3d const *center, real radius, real_rectangle3d const *bounds, short plane_count, real_plane3d const *planes, short cluster_count, short *cluster_indices);

void debug_pvs(boolean enable);
short structure_visibility_find_objects(long *object_indices, short maximum_object_count, long (*get_first_object)(long *iterator, short cluster_index), long (*get_next_object)(long *iterator), void (*get_bounding_sphere)(long object_index, real_point3d *center, real *radius), boolean (*object_unmarked)(long object_index), void (*object_mark)(long object_index));

#endif
