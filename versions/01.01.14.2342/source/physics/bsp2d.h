#ifndef __BSP2D_H__
#define __BSP2D_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/real_math_types.h"

/* ---------- forward declarations */

struct bsp2d;

/* ---------- prototypes */

long bsp2d_test_point(struct bsp2d const *bsp, real_point2d const *point, long child_index);

#endif
