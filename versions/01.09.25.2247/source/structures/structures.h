#ifndef __STRUCTURES_H__
#define __STRUCTURES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct render_fog;
struct structure_bsp;

/* ---------- prototypes */

void structures_initialize(void);
void structures_initialize_for_new_map(void);
void structures_dispose_from_old_map(void);
void structures_dispose(void);
boolean sphere_intersects_cluster_portal(struct structure_bsp *structure, short portal_index, real_point3d const *point, real radius);
short structure_clusters_in_sphere(short cluster_index, real_point3d const *position, real radius, short maximum_count, short *intersected_indices);
short structure_clusters_in_cone(short position_cluster_index, real_point3d const *position, real_vector3d const *direction, real distance, real sine, real cosine, short maximum_cluster_count, short *cluster_indices);
void structure_cluster_marker_begin(void);
boolean structure_cluster_unmarked(short cluster_index);
boolean structure_cluster_mark(short cluster_index);
void structure_cluster_marker_end(void);
boolean structure_render_surface_from_point_and_leaf(real_point3d const *point, long leaf_index, long plane_index, short *lightmap_index, short *material_index, long *surface_index, real *s, real *t);
boolean structure_test_vector(real_point3d const *point, real_vector3d const *vector, real_point3d *collision_point, short *lightmap_index, short *material_index, long *surface_index, real *s, real *t);
void render_debug_fog_planes(void);
long structure_get_planar_fog_definition_index(struct structure_bsp const *structure, short cluster_index, boolean get_fog_from_sky);
void structure_get_planar_fog(short cluster_index, struct render_fog *fog);

#endif
