#ifndef __OBJECT_LIGHTS_H__
#define __OBJECT_LIGHTS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct location;
struct render_lighting;

/* ---------- prototypes */

void lights_initialize(void);
void lights_dispose(void);
void lights_initialize_for_new_map(void);
void lights_dispose_from_old_map(void);
long light_new(long definition_index, long object_index, short attachment_index, short primary_function_index, short color_function_index);
long light_new_unattached(long definition_index, long object_index, short node_index, real_point3d const *position, real_vector3d const *forward, real scale);
void light_delete(long light_index);
void light_disconnect_from_map(long light_index);
void light_reconnect_to_map(long light_index);
void lights_preprocess_scene(void);
void lights_render_diffuse(void);
void lights_illumination_at_point(real_point3d const *point, struct location const *location, real_rgb_color *illumination_color);
real object_get_self_illumination(long object_index);
void lights_render_specular(void);
void light_particle(real_point3d const *point, real_rgb_color *light_color, real_rgb_color *diffuse_color, boolean block);
void lights_queue_lens_flare(long definition_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real_rgb_color const *color, real scale);

#endif
