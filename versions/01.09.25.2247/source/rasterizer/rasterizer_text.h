#ifndef __RASTERIZER_TEXT_H__
#define __RASTERIZER_TEXT_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_dynamic_screen_geometry.h"

/* ---------- prototypes */

boolean rasterizer_text_cache_initialize(void);
void rasterizer_text_set_shadow_color(unsigned long color);
void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, char const *string);
void rasterizer_draw_unicode_string(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, unsigned short const *string);
void rasterizer_text_cache_flush(void);
void rasterizer_text_cache_dispose(void);

void rasterizer_text_begin(struct rasterizer_dynamic_screen_geometry_parameters const *parameters);
void rasterizer_text_draw_character(struct dynamic_screen_vertex *vertices);
void rasterizer_text_end(void);

#endif
