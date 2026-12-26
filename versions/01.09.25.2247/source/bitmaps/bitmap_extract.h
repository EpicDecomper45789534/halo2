#ifndef __BITMAP_EXTRACT_H__
#define __BITMAP_EXTRACT_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct bitmap_data;
struct bitmap_group;

struct bitmap_data *extract_build_debug_plate(struct bitmap_data const *bitmap, boolean alpha_to_rgb, boolean include_mipmaps, boolean border);
boolean bitmaps_extract(struct bitmap_group *group, char const *debug_plate_name);
boolean bitmaps_extract_from_plate(struct bitmap_data const *plate, struct bitmap_group *group, char const *debug_plate_name);

#endif
