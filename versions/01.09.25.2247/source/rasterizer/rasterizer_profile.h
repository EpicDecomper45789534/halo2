#ifndef __RASTERIZER_PROFILE_H__
#define __RASTERIZER_PROFILE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "rasterizer/rasterizer.h"

/* ---------- inlines */

static __inline void rasterizer_profile_lock_begin(short lock)
{
	rasterizer_globals.current_lock_operation = lock;
}

static __inline void rasterizer_profile_lock_end(void)
{
	rasterizer_globals.current_lock_operation = 0;
}

#endif
