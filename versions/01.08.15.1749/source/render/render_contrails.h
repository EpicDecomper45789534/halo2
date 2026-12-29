#ifndef __RENDER_CONTRAILS_H__
#define __RENDER_CONTRAILS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct contrail_definition;

/* ---------- prototypes */

real contrail_fade(struct contrail_definition *definition, short fade_mode, real_point3d const *world_point, real_vector3d const *world_normal);
void render_contrails_ground_mapped(void);
void render_contrails_media_mapped(void);
void render_contrails_normal(void);

#endif
