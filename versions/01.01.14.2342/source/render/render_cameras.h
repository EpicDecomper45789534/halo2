#ifndef __RENDER_CAMERAS_H__
#define __RENDER_CAMERAS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"

/* ---------- types */

struct render_camera
{
	real_point3d position;
	real_vector3d forward;
	real_vector3d up;
	boolean mirrored;
	real vertical_field_of_view;
	rectangle2d viewport_bounds;
	rectangle2d window_bounds;
	real z_near;
	real z_far;
	real_plane3d mirror_plane;
};

struct render_frustum
{
	real_rectangle2d frustum_bounds;
	real_matrix4x3 world_to_view;
	real_matrix4x3 view_to_world;
	real_plane3d world_planes[6];
	real z_near;
	real z_far;
	real_point3d world_vertices[5];
	real_point3d world_midpoint;
	real_rectangle3d world_bounds;
	boolean projection_valid;
	real projection_matrix[4][4];
	real_vector2d projection_world_to_screen;
};

struct render_mirror
{
	real_plane3d plane;
	real index_of_refraction;
	real depth;
	short cluster_index;
	short leaf_index;
};

/* ---------- prototypes */

void render_camera_new(struct render_camera *camera);
real render_frustum_sphere_diameter_in_pixels(struct render_frustum const *frustum, real_point3d const *point, real radius);
void render_camera_screen_to_view(struct render_camera const *camera, struct render_frustum const *frustum, real_point2d const *screen_point, real_vector3d *view_vector);
void render_camera_screen_to_world(struct render_camera const *camera, struct render_frustum const *frustum, real_point2d const *screen_point, real_point3d *world_point, real_vector3d *world_vector);
real render_camera_get_adjusted_field_of_view_tangent(real field_of_view);
boolean render_camera_triangle_frontfacing(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_point3d const *camera_point);
boolean render_frustum_triangle_visible(struct render_frustum const *frustum, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2);
boolean render_camera_world_to_screen(struct render_camera const *camera, struct render_frustum const *frustum, real_point3d const *world_point, real_point2d *screen_point);
void render_camera_mirror(struct render_camera const *camera, struct render_mirror const *mirror, struct render_camera *result);
void render_camera_hack_frustum_z(struct render_frustum *frustum, real z_near, real z_far);
void render_camera_build_frustum_bounds(struct render_camera const *camera, real_rectangle2d *frustum_bounds);
boolean render_camera_build_clipped_frustum_bounds(struct render_camera const *camera, real_rectangle2d const *clip, real_rectangle2d *frustum_bounds);
void render_camera_build_frustum(struct render_camera const *camera, real_rectangle2d const *frustum_bounds, struct render_frustum *frustum, boolean projection);
short render_frustum_build_point_flags(struct render_frustum const *frustum, real_point3d const *point);
short render_frustum_cube_visible(struct render_frustum const *frustum, real_rectangle3d const *bounds, boolean use_frustum_vertices);
short render_frustum_sphere_visible(struct render_frustum const *frustum, real_point3d const *center, real radius);
real render_frustum_cube_view_fraction(struct render_frustum const *frustum, real_rectangle3d const *bounds);
void render_frustum_get_projection_bounds(struct render_frustum const *frustum, real_rectangle2d *bounds);
boolean render_camera_view_to_screen(struct render_camera const *camera, struct render_frustum const *frustum, real_point3d const *view_point, real_point2d *screen_point);
void render_camera_debug_frustum(struct render_camera const *camera, struct render_frustum const *frustum);

/* ---------- globals */

extern boolean debug_no_frustum_clip;
extern boolean render_camera_debug_this_fucking_frustum;

#endif
