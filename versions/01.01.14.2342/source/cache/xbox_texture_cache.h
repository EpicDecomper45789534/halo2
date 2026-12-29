#ifndef __XBOX_TEXTURE_CACHE_H__
#define __XBOX_TEXTURE_CACHE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/profile.h"

/* ---------- prototypes */

struct bitmap_data;

void texture_cache_new(void);
void texture_cache_delete(void);
void texture_cache_open(void);
void texture_cache_close(void);
void texture_cache_idle(void);
void texture_cache_flush(void);
void texture_cache_bitmap_new(long tag_index, struct bitmap_data *bitmap);
void texture_cache_bitmap_delete(struct bitmap_data *bitmap);
void *texture_cache_steal_memory(long size);
void texture_cache_return_memory(void);
void texture_cache_debug_render(void);
void *_texture_cache_bitmap_get_hardware_format(struct bitmap_data *bitmap, boolean block, boolean load);


/* ---------- inline code */

__inline void *texture_cache_bitmap_load(struct bitmap_data *bitmap)
{
	void *result;

#ifdef DEBUG
	profile_texture_start();
#endif
	result = _texture_cache_bitmap_get_hardware_format(bitmap, TRUE, TRUE);
#ifdef DEBUG
	profile_texture_end();
#endif

	return result;
}

#endif
