#ifndef __RASTERIZER_XBOX_TRANSPARENT_GEOMETRY_H__
#define __RASTERIZER_XBOX_TRANSPARENT_GEOMETRY_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct transparent_geometry_group;

boolean rasterizer_transparent_geometry_initialize_aux_buffer(void);
void rasterizer_transparent_geometry_dispose_aux_buffer(void);
void rasterizer_transparent_geometry_groups_begin(void);
void rasterizer_transparent_geometry_groups_end(void);
void rasterizer_transparent_geometry_group_draw(struct transparent_geometry_group const *group, boolean unknown);
void rasterizer_transparent_geometry_group_draw__internal(struct transparent_geometry_group const *group, boolean unknown);

#endif
