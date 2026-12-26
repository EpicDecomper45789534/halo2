#ifndef __MATERIAL_EFFECTS_H__
#define __MATERIAL_EFFECTS_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct location;

/* ---------- prototypes */

boolean material_effect_visible(real_point3d const *origin);
void material_effect_new(long effects_definition_index, short effect_index, short material_index, real_point3d const *origin, real_vector3d const *normal, struct location const *location, real scale);
void material_effect_new_from_point(long effects_definition_index, short effect_index, real_point3d const *origin, real scale);

#endif
