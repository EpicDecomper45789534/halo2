#ifndef __STRUCTURE_LENS_FLARES_H__
#define __STRUCTURE_LENS_FLARES_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct structure_bsp;

/* ---------- prototypes */

long cluster_index_from_point(struct structure_bsp const *structure_bsp, real_point3d const *point);
boolean build_structure_lens_flares(struct structure_bsp *structure_bsp);
void structure_lens_flares_place(void);

#endif
