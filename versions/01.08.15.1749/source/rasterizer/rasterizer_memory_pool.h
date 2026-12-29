#ifndef __RASTERIZER_MEMORY_POOL_H__
#define __RASTERIZER_MEMORY_POOL_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

boolean rasterizer_memory_pool_initialize(void);
void rasterizer_memory_pool_begin(void);
void *rasterizer_memory_alloc(void const *src, unsigned long size);
void const *rasterizer_memory_alloc_const(void const *src, unsigned long size);
void rasterizer_memory_pool_end(void);
void rasterizer_memory_pool_dispose(void);

#endif
