#ifndef __PATH_OBSTACLES_H__
#define __PATH_OBSTACLES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/path.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

void obstacles_new(struct obstacles *obstacles);
boolean obstacles_add_disc(struct obstacles *obstacles, long object_index, short flags, real_point3d const *center, real radius);
void obstacles_get_discs_in_sphere(struct obstacles *obstacles, real_point3d const *center, real radius, real_vector3d const *movement_direction, long ignore_source_object_index, long ignore_target_object_index);
short obstacles_test_circle(struct obstacles const *obstacles, short ignore_disc_index, real_point2d const *center, real radius);
boolean obstacles_test_pill(struct obstacles const *obstacles, short ignore_disc_index, real_point2d const *point, real_vector2d const *direction, real radius, real distance, boolean ignore_optional, struct obstacles_test_pill_result *result);
void obstacles_disc_tangents(struct obstacles const *obstacles, short disc_index, real_point2d const *point, real radius, real_vector2d *right_direction, real_vector2d *left_direction, real *tangent_distance);
void obstacles_disc_neighborhood(struct obstacles const *obstacles, real radius, short seed_disc_index, unsigned long *disc_flags);
void obstacles_recompute(struct obstacles *obstacles, real radius);
void render_debug_obstacles(struct obstacles const *obstacles, real radius);

#endif
