#ifndef __RASTERIZER_DEBUG_H__
#define __RASTERIZER_DEBUG_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

void rasterizer_debug_drawing_begin(boolean opaque, long unused);
void rasterizer_debug_drawing_end(void);
long rasterizer_debug_new_primitive(long *primitive_count);
boolean rasterizer_debug_initialize(void);
void rasterizer_debug_begin(void);
void rasterizer_debug_end(void);
void rasterizer_debug_dispose(void);
void rasterizer_debug_test(void);
void rasterizer_debug_draw(void);
void rasterizer_debug_line_shaded(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color0, real_argb_color const *color1);
void rasterizer_debug_triangle_shaded(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color0, real_argb_color const *color1, real_argb_color const *color2);
void rasterizer_debug_triangle(real_point3d const *p0, real_point3d const *p1, real_point3d const *p2, real_argb_color const *color);
void rasterizer_debug_line(real_point3d const *p0, real_point3d const *p1, real_argb_color const *color);

#endif
