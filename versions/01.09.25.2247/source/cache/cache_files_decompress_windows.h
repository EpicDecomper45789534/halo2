#ifndef __CACHE_FILES_DECOMPRESS_WINDOWS_H__
#define __CACHE_FILES_DECOMPRESS_WINDOWS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

void cache_copy_initialize(void);
long cache_copy_buffer_size(boolean fast);
void cache_copy_set_priority(boolean fast);
boolean cache_copy_compressed_file_complete(void);
void cache_copy_begin(void *buffer, long buffer_size, void *file, long file_size, char const *path);
short cache_copy_get_status(real *progress);
void cache_copy_queue_end(void);
void cache_copy_end(void);

#endif
