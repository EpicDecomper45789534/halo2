#ifndef __STRUCTURE_RENDER_H__
#define __STRUCTURE_RENDER_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct rasterizer_light_submit_parameters;

/* ---------- prototypes */

void structure_render_set_fog_offset(real_vector3d const *offset);
void structure_render_preprocess(void);
void structure_render_lightmaps(void);
void structure_render_diffuse_texture(void);
void structure_render_specular_lightmaps(void);
void structure_render_reflection_lightmap_masks(void);
void structure_render_reflection_mirrors(void);
void structure_render_reflections(void);
void structure_render_transparent_geometry(void);
void structure_render_fog(void);
void structure_render_fog_screen(void);
void structure_render_specular_light(struct rasterizer_light_submit_parameters const *light, real_point3d const *center, real radius, short cluster_count, short *cluster_indices);
void structure_render_diffuse_light(struct rasterizer_light_submit_parameters const *light, real_point3d const *center, real radius, short cluster_count, short *cluster_indices);
void structure_render_shadow(real_point3d const *center, real radius, real_rectangle3d const *bounds, short plane_count, real_plane3d const *planes);

#endif
