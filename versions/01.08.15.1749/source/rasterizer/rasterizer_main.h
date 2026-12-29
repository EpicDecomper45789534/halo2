#ifndef __RASTERIZER_MAIN_H__
#define __RASTERIZER_MAIN_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void rasterizer_initialize_for_new_map(void);
void rasterizer_dispose_from_old_map(void);
void rasterizer_frame_update(real dt);

#endif
