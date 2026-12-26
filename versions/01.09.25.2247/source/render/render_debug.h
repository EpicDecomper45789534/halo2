#ifndef __RENDER_DEBUG_H__
#define __RENDER_DEBUG_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

void render_debug_string(boolean unknown, char const *string);
void render_debug_line(boolean use_zbuffer, real_point3d const *p0, real_point3d const *p1, real_argb_color const *color);
void render_debug_matrix(boolean use_zbuffer, real_matrix4x3 const *matrix, real scale);
void render_debug(void);
void render_debug_triangle(boolean use_zbuffer, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color);
void render_debug_line_offset(boolean use_zbuffer, real_point3d const *p0, real_point3d const *p1, real_argb_color const *color, real offset);
void render_debug_tick(boolean use_zbuffer, real_point3d const *point, real_vector3d const *normal, real size, real_argb_color const *color);
void render_debug_point(boolean use_zbuffer, real_point3d const *point, real size, real_argb_color const *color);
void render_debug_vector(boolean use_zbuffer, real_point3d const *point, real_vector3d const *vector, real scale, real_argb_color const *color);
void render_debug_vectors(boolean use_zbuffer, real_point3d const *point, real_vector3d const *forward, real_vector3d const *up, real scale);
void render_debug_pill(boolean use_zbuffer, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color);
void render_debug_sphere(boolean use_zbuffer, real_point3d const *center, real radius, real_argb_color const *color);
void render_debug_circle(boolean use_zbuffer, real_plane3d const *plane, short projection, boolean sign, real_point2d const *center, real radius, real_argb_color const *color, real offset);
void render_debug_cylinder(boolean use_zbuffer, real_point3d const *base, real_vector3d const *height, real width, real_argb_color const *color);
void render_debug_polygon(real_point3d const *positions, short count, real_argb_color const *color);
void render_debug_polygon_edges(real_point3d const *positions, short count, real_argb_color const *color);
#ifdef DEBUG
void render_debug_string_at_point(boolean unknown, real_point3d const *point, char const *string, real_argb_color const *color);
#endif
void render_debug_quadrilateral(boolean use_zbuffer, real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_point3d const *p3, real_argb_color const *color);
void render_debug_box(boolean use_zbuffer, real_rectangle3d const *bounds, real_argb_color const *color);
void render_debug_box_outline(boolean use_zbuffer, real_rectangle3d const *bounds, real_argb_color const *color);
void render_debug_box2d_outline(boolean use_zbuffer, real_rectangle2d const *bounds, real_argb_color const *color);
void render_debug_point2d(boolean use_zbuffer, real_plane3d const *plane, short projection, boolean sign, real_point2d const *point, real size, real_argb_color const *color, real offset);
void render_debug_line2d(boolean use_zbuffer, real_plane3d const *plane, short projection, boolean sign, real_point2d const *p0, real_point2d const *p1, real_argb_color const *color, real offset);
void render_debug_vector2d(boolean use_zbuffer, real_plane3d const *plane, short projection, boolean sign, real_point2d const *point, real_vector2d const *vector, real scale, real_argb_color const *color, real offset);
void render_debug_quaternion(boolean use_zbuffer, real_point3d const *point, real_quaternion const *quaternion, real scale);

/* ---------- macros */

#ifndef DEBUG
#define render_debug_string(unknown, string) ((void)0)
#define render_debug_string_at_point(unknown, point, string, color) ((void)0)
#define render_debug_sphere(use_zbuffer, center, radius, color) ((void)0)
#define render_debug_polygon(positions, count, color) ((void)0)
#define render_debug_polygon_edges(positions, count, color) ((void)0)
#define render_debug_line(use_zbuffer, p0, p1, color) ((void)0)
#define render_debug_point(use_zbuffer, point, size, color) ((void)0)
#define render_debug_box_outline(use_zbuffer, bounds, color) ((void)0)
#define render_debug_triangle(use_zbuffer, p0, p1, p2, color) ((void)0)
#endif

#endif
