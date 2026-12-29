#ifndef __RASTERIZER_XBOX_DRAW_PRIMITIVES_H__
#define __RASTERIZER_XBOX_DRAW_PRIMITIVES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer.h"

/* ---------- prototypes */

boolean rasterizer_dynamic_geometry_initialize(void);
void rasterizer_dynamic_geometry_dispose(void);
void rasterizer_dynamic_geometry_begin(void);
void rasterizer_dynamic_geometry_end(void);
void rasterizer_draw_dynamic_triangles_static_vertices(long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);
void rasterizer_draw_dynamic_vertices(long first_vertex_index, long primitive_count, long dynamic_vertex_buffer_index, short vertices_per_primitive);
void rasterizer_draw_dynamic_triangles_dynamic_vertices(long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, long dynamic_vertex_buffer_index);
void rasterizer_draw_dynamic_triangles_static_vertices2(long dynamic_triangle_buffer_index, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer, struct vertex_buffer const *lightmap_vertex_buffer);
void rasterizer_draw_static_triangles_dynamic_vertices(struct triangle_buffer const *triangle_buffer, long first_triangle_index, long triangle_count, long dynamic_vertex_buffer_index);
void rasterizer_draw_static_triangles_static_vertices(struct triangle_buffer const *triangle_buffer, long first_triangle_index, long triangle_count, struct vertex_buffer const *vertex_buffer);

#endif
