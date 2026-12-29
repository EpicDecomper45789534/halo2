#ifndef __RASTERIZER_XBOX_BITMAPS_H__
#define __RASTERIZER_XBOX_BITMAPS_H__

/* ---------- prototypes */

struct bitmap_data;

boolean rasterizer_bitmap_new(struct bitmap_data *bitmap);
void rasterizer_bitmap_changed(struct bitmap_data *bitmap);
void rasterizer_bitmap_delete(struct bitmap_data *bitmap);
long rasterizer_xbox_bitmap_get_pixel_data_size(struct bitmap_data const *bitmap);
short rasterizer_xbox_bitmap_get_max_mipmap_count(struct bitmap_data const *bitmap);
void *rasterizer_get_bitmap_default_hardware_format(struct bitmap_data *bitmap);

#endif
