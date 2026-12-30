#ifndef __CACHE_FILES_WINDOWS_H__
#define __CACHE_FILES_WINDOWS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

struct cache_file_header;
struct cache_file_tags_header;
struct cache_file_structure_bsp_header;

void cache_files_initialize(void);
void cache_files_dispose(void);

void cache_files_precache_set_priority(boolean priority);
boolean cache_files_precache_in_progress(void);
boolean cache_files_precache_is_copying_map(char const *name);
void cache_files_precache_map_queue_end(void);
short cache_files_precache_map_status(real *progress);
boolean cache_files_precache_map_loaded(char const *name);
boolean cache_files_precache_map_begin(char const *name, boolean fatal);
void cache_files_precache_map_end(void);

boolean cache_file_open(char const *name, struct cache_file_header *header);
void cache_file_close(void);
short cache_file_read(long tag_index, long offset, long size, void *buffer, boolean *completion_flag_reference, boolean blocking);
void cache_file_promote_read(short request_index);
void cache_file_block_until_not_busy(void);

void tags_header_register_vertex_and_index_buffers(struct cache_file_tags_header *tags_header);
void tags_header_deregister_vertex_and_index_buffers(struct cache_file_tags_header *tags_header);
void structure_bsp_header_register_vertex_buffers(struct cache_file_structure_bsp_header *header);
void structure_bsp_header_deregister_vertex_buffers(struct cache_file_structure_bsp_header *header);

#endif
