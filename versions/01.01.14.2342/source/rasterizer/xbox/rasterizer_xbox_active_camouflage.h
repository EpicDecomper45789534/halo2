#ifndef __RASTERIZER_XBOX_ACTIVE_CAMOUFLAGE_H__
#define __RASTERIZER_XBOX_ACTIVE_CAMOUFLAGE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct transparent_geometry_group;

void rasterizer_active_camouflage_set_visibility(boolean visibility);
void rasterizer_active_camouflage_cache_primary_render_target(void);
void rasterizer_active_camouflage_draw(struct transparent_geometry_group const *group);

#endif
