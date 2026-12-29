#ifndef __CACHE_FILES_H__
#define __CACHE_FILES_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_cache_file_header_signature = 'head',
	k_cache_file_footer_signature = 'foot',
	k_cache_file_tags_header_signature = 'tags',
	CACHE_FILE_STRUCTURE_BSP_HEADER_SIGNATURE = 'sbsp',
	k_cache_file_version = 5,
	k_maximum_cache_file_size = 0x11600000,
	k_tag_cache_size = 0x1600000
};

/* ---------- types */

struct cache_file_header
{
	long header_signature;
	long version;
	long size;
	long compressed_file_padding;
	long tags_offset;
	long tags_size;
	long unknown_18[2];
	char name[32];
	char build_number[32];
	short scenario_type;
	unsigned long checksum;
	byte unknown_68[0x794];
	long footer_signature;
};

struct cache_file_tags_header
{
	struct cache_file_tag_instance *tag_instances;
	long scenario_tag_index;
	unsigned long tags_checksum;
	long tag_count;
	long vertex_buffer_count;
	struct D3DVertexBuffer *vertex_buffers;
	long index_buffer_count;
	struct D3DIndexBuffer *index_buffers;
	unsigned long signature;
};

struct cache_file_structure_bsp_header
{
	void *structure_bsp;
	long vertex_buffer_count;
	struct D3DVertexBuffer *vertex_buffers;
	long lightmap_vertex_buffer_count;
	struct D3DVertexBuffer *lightmap_vertex_buffers;
	unsigned long signature;
};

struct cache_file_tag_instance
{
	tag group_tag;
	tag parent_group_tags[2];
	long tag_index;
	char *name;
	void *base_address;
	unsigned long unknown_18[2];
};

/* ---------- prototypes */

struct scenario_structure_bsp_reference;

char const *cache_files_map_directory(void);
boolean cache_file_header_verify(struct cache_file_header const *header, char const *name, boolean fatal);
boolean cache_files_give_time_to_precache(char const *name);
long scenario_tags_load(char const *scenario_name);
void scenario_tags_unload(void);
boolean scenario_structure_bsp_load(struct scenario_structure_bsp_reference *reference);
void scenario_structure_bsp_unload(struct scenario_structure_bsp_reference *reference);
void tag_files_open(void);
void tag_files_close(void);
unsigned long cache_files_get_checksum(void);
void cache_files_enable_writes(void);
void cache_files_disable_writes(void);

/* ---------- globals */

struct cache_file_tag_instance *global_tag_instances;

#endif
