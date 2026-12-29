#ifndef __RASTERIZER_PROFILE_H__
#define __RASTERIZER_PROFILE_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- globals */

extern short global_rasterizer_lock;

/* ---------- inlines */

static __inline void rasterizer_profile_lock_begin(short lock)
{
	global_rasterizer_lock = lock;
}

static __inline void rasterizer_profile_lock_end(void)
{
	global_rasterizer_lock = 0;
}

#endif
