#ifndef __RASTERIZER_XBOX_WATER_H__
#define __RASTERIZER_XBOX_WATER_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct transparent_geometry_group;

void rasterizer_water_set_visibility_for_frame(boolean visible);
void rasterizer_water_set_visibility_for_window(boolean visible);
boolean rasterizer_water_get_visibility_for_window(void);
void rasterizer_water_draw(struct transparent_geometry_group const *group);

#endif
