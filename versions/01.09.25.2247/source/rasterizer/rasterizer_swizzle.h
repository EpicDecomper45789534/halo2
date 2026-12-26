#ifndef __RASTERIZER_SWIZZLE_H__
#define __RASTERIZER_SWIZZLE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct bitmap_data;

void bitmap_swizzle_vector2d(short dim_x, short dim_y, short x, short y, long *const result);
void bitmap_swizzle_vector3d(short dim_x, short dim_y, short dim_z, short x, short y, short z, long *const result);
void rasterizer_xbox_bitmap_swizzle2d_byte(void *dst, void const *src, short width, short height);
void rasterizer_xbox_bitmap_swizzle2d_word(void *dst, void const *src, short width, short height);
void rasterizer_xbox_bitmap_swizzle2d_long(void *dst, void const *src, short width, short height);
void rasterizer_xbox_bitmap_swizzle3d_byte(void *dst, void const *src, short width, short height, short depth);
void rasterizer_xbox_bitmap_swizzle3d_word(void *dst, void const *src, short width, short height, short depth);
void rasterizer_xbox_bitmap_swizzle3d_long(void *dst, void const *src, short width, short height, short depth);
void rasterizer_xbox_bitmap_swizzle(struct bitmap_data *bitmap);
short rasterizer_xbox_bitmap_get_max_mipmap_count(struct bitmap_data const *bitmap);
long rasterizer_xbox_bitmap_get_pixel_data_size(struct bitmap_data const *bitmap);
boolean rasterizer_xbox_bitmap_rebuild_hardware_format(struct bitmap_data *bitmap);

#endif
