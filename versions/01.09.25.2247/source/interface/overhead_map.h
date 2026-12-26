#ifndef __OVERHEAD_MAP_H__
#define __OVERHEAD_MAP_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "math/real_math_types.h"

/* ---------- prototypes */

void overhead_map_initialize(void);
void overhead_map_initialize_for_new_map(void);
void overhead_map_dispose_from_old_map(void);
void overhead_map_post_rasterize(long unused0, long unused1, real_point2d const *point, long unused3);

#endif
