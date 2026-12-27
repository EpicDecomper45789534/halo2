#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "geometry/geometry_block.h"
#include "geometry/geometry_definitions_new.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "tag_files/tag_groups.h"

#ifdef TAG_BUILD
#include "cache/cache_file_builder.h"
#include "cache/cache_file_dynamic.h"
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "tag_files/tag_field_scan.h"
#endif

#include "cseries/system_headers.h"

#include "architect/h2alang/h2alang.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\geometry\\geometry_block.cpp"

#define GEOMETRY_BLOCK_HEADER_SIGNATURE 'blkh'
#define GEOMETRY_BLOCK_RESOURCE_SIGNATURE 'rsrc'
#define GEOMETRY_BLOCK_FOOTER_SIGNATURE 'blkf'

/* ---------- macros */

/* A block is a header, the section data, the resource data and a footer. Every resource has a signature in front of it. */
#define block_get_section_data_base(block_info) \
	(sizeof(geometry_block_header))
#define block_get_resource_data_base(block_info) \
	(block_get_section_data_base(block_info) + (block_info)->section_data_size)
#define block_get_footer_base(block_info) \
	(block_get_resource_data_base(block_info) + (block_info)->resource_data_size)
#define block_get_total_size(block_info) \
	(block_get_footer_base(block_info) + sizeof(geometry_block_footer))

/* ---------- globals */

#ifdef TAG_BUILD
long const _tag_file_cache_invalid = NONE;
#endif

#ifdef TAG_BUILD
/* nothing in the tools sets it; the name is ours */
static bool vertex_buffers_are_idle;
#endif

/* ---------- structures */

struct geometry_block_header
{
	unsigned long signature;
	long resource_data_size;
};

struct geometry_block_resource_header
{
	unsigned long signature;
};

struct geometry_block_footer
{
	unsigned long signature;
};

/* ---------- classes */

#ifdef TAG_BUILD

/* Blocks that are made while a program runs go to the dynamic cache file. */
class c_dynamic_cache_file_writer :
	public c_tag_file_cache_writer
{
public:
	virtual long round_up_read_size(long size)
	{
		return align_up(size, 9);
	}

	virtual void *get_scratch_space(long size, long *actual_size)
	{
		void *scratch_space = dynamic_cache_file_get_scratch_space(size);

		*actual_size = scratch_space ? size : 0;

		return scratch_space;
	}

	virtual bool write(long cache_file_type, void const *data, long size, long *offset)
	{
		long result = dynamic_cache_file_add_resource(data, size, offset);

		return result != _add_resource_failed;
	}
};

#endif

/* ---------- prototypes */

#ifdef TAG_BUILD
void tag_block_restore_definitions(tag_block *block);
#endif
void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, geometry_block_resource const *resource, long block_data_size, byte const *block_data);

/* ---------- public code */

#ifdef TAG_BUILD

/* In a block of a file the blocks and data have no definitions, because these are addresses of the program. */

#endif

bool geometry_block_info_valid(geometry_block_info const *block_info)
{
	bool valid = true;

	valid = valid && block_info;
	valid = valid && block_info->section_data_size > 0;
	valid = valid && block_info->resource_data_size >= 0;

	return valid;
}

#ifdef TAG_BUILD
void geometry_section_reconstruct_from_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
#else
/* the name of the last parameter is a guess: it is a flag of the query */
void geometry_section_reconstruct_from_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data, bool without_index_buffer)
#endif
{
	tag_block *section_block;
	byte *section_address;

	match_assert(THIS_FILE, 1183, block_info);
	match_assert(THIS_FILE, 1184, geometry_block_info_valid(block_info));
	match_assert(THIS_FILE, 1187, block_data);
	match_assert(THIS_FILE, 1188, (size_t)block_data_size==block_get_total_size(block_info));
	match_assert(THIS_FILE, 1192, pointer_is_aligned((void *) block_data, 6));
	match_assert(THIS_FILE, 1195, block_info->owner_tag_index!=NONE);

	if (block_info->owner_tag_section_offset <= -(long)sizeof(tag_block))
	{
		/* the section block is before the block info */
	}
	else if (block_info->owner_tag_section_offset >= sizeof(geometry_block_info))
	{
		/* the section block is after the block info */
	}
	else
	{
		match_vassert(THIS_FILE, 1210, false, "geometry_section_reconstruct_from_block: you must call geometry_block_link before reconstructing a block");
	}

	match_assert(THIS_FILE, 1215, block_info->section_data_size>0 && block_info->section_data_size+block_get_section_data_base(block_info)<block_data_size);
	section_address = (byte *)block_data + block_get_section_data_base(block_info);
	section_block = (tag_block *)((byte *)block_info + block_info->owner_tag_section_offset);
	match_assert(THIS_FILE, 1220, section_block->count==0);

	section_block->count = 1;
	section_block->offset_from_base_address = tag_address_to_offset(section_address);
#ifdef TAG_BUILD
	tag_block_restore_definitions(section_block);
#endif

	for (long resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

		if (resource->resource_data_offset != NONE)
		{
			void *resource_pointer = geometry_section_get_resource_pointer(block_info, resource, block_data_size, block_data);

			switch (resource->type)
			{
				case _geometry_block_resource_tag_block:
				{
					tag_block *block;
					long block_element_size;

					match_assert(THIS_FILE, 1252, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
					block = (tag_block *)(section_address + resource->primary_locator);
					block_element_size = resource->secondary_locator;
					match_assert(THIS_FILE, 1257, block_element_size>0);
					match_assert(THIS_FILE, 1258, resource->resource_data_size % block_element_size == 0);

					block->count = resource->resource_data_size / block_element_size;
					block->offset_from_base_address = tag_address_to_offset(resource_pointer);
#ifdef TAG_BUILD
					tag_block_restore_definitions(block);
#endif
					break;
				}
				case _geometry_block_resource_tag_data:
				{
					tag_data *data;

					match_assert(THIS_FILE, 1273, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_data)<=block_info->section_data_size);
					data = (tag_data *)(section_address + resource->primary_locator);

					data->size = resource->resource_data_size;
					data->offset_from_base_address = tag_address_to_offset(resource_pointer);
#ifdef TAG_BUILD
					data->stream_position = NONE;
#endif
					break;
				}
				case _geometry_block_resource_vertex_buffer:
				{
					rasterizer_vertex_buffer *vertex_buffer;
					long vertex_count;

					if (resource->secondary_locator == (word)NONE)
					{
						match_assert(THIS_FILE, 1293, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct rasterizer_vertex_buffer)<=block_info->section_data_size);
						vertex_buffer = (rasterizer_vertex_buffer *)(section_address + resource->primary_locator);
					}
					else
					{
						tag_block *vertex_buffers;

						match_assert(THIS_FILE, 1301, resource->primary_locator>=0 && resource->primary_locator+sizeof(struct tag_block)<=block_info->section_data_size);
						vertex_buffers = (tag_block *)(section_address + resource->primary_locator);
						vertex_buffer = TAG_BLOCK_GET_ELEMENT(vertex_buffers, resource->secondary_locator, rasterizer_vertex_buffer);
					}

					match_assert(THIS_FILE, 1308, vertex_buffer);
					match_assert(THIS_FILE, 1310, vertex_buffer->stride>0);
					match_assert(THIS_FILE, 1311, resource->resource_data_size%vertex_buffer->stride == 0);
					match_assert(THIS_FILE, 1312, vertex_buffer->default_vertex_offset_bytes%vertex_buffer->stride == 0);

					vertex_count = (resource->resource_data_size - vertex_buffer->default_vertex_offset_bytes) / vertex_buffer->stride;

					bool success;
					rasterizer_vertex_declaration const *vertex_declaration = rasterizer_vertex_get_declaration(vertex_buffer->type);

					match_assert(THIS_FILE, 1329, vertex_declaration);
					success = rasterizer_vertex_buffer_new(vertex_buffer, vertex_declaration, vertex_count, vertex_buffer->actual_vertex_offset_bytes, vertex_buffer->default_vertex_offset_bytes, false, resource_pointer, resource->resource_data_size, block_info->owner_tag_index);
					break;
				}
				default:
					match_unreachable(THIS_FILE, 1350);
					break;
			}
		}
	}

#ifndef TAG_BUILD
	if (!block_info->flags.test(_geometry_block_is_not_section_bit))
	{
		geometry_section *section = (geometry_section *)section_address;

		match_assert(THIS_FILE, 1362, section);

		if (section->indices.count != 0 && !without_index_buffer)
		{
			void const *indices = tag_block_get_address(&section->indices);

			geometry_section_index_buffer_new(section);
			rasterizer_index_buffer_new(section->indices.count, indices, &section->index_buffer->hardware_index_buffer);
		}
		else
		{
			section->index_buffer = NULL;
		}
	}
#endif
}

bool geometry_section_verify_block(geometry_block_info const *block_info, long block_data_size, byte const *block_data)
{
	bool valid = true;

	match_assert(THIS_FILE, 1665, block_info);
	match_assert(THIS_FILE, 1666, block_data);

	valid = valid && geometry_block_info_valid(block_info);
	valid = valid && (size_t)block_data_size == block_get_total_size(block_info);

	{
		geometry_block_header const *header = (geometry_block_header const *)block_data;

		valid = valid && header->signature == GEOMETRY_BLOCK_HEADER_SIGNATURE;
		valid = valid && header->resource_data_size == block_info->resource_data_size;
	}

	for (long resource_index = 0; resource_index < block_info->resources.count; resource_index++)
	{
		geometry_block_resource const *resource = TAG_BLOCK_GET_ELEMENT(&block_info->resources, resource_index, geometry_block_resource);

		if (resource->resource_data_offset != NONE)
		{
			void *resource_pointer = geometry_section_get_resource_pointer(block_info, resource, block_data_size, block_data);
			geometry_block_resource_header const *resource_header = (geometry_block_resource_header const *)resource_pointer - 1;

			valid = valid && resource_header->signature == GEOMETRY_BLOCK_RESOURCE_SIGNATURE;
		}
	}

	{
		geometry_block_footer const *footer = (geometry_block_footer const *)(block_data + block_get_footer_base(block_info));

		valid = valid && footer->signature == GEOMETRY_BLOCK_FOOTER_SIGNATURE;
	}

	return valid;
}

void *geometry_section_get_resource_pointer(geometry_block_info const *block_info, geometry_block_resource const *resource, long block_data_size, byte const *block_data)
{
	void *resource_pointer;

	match_assert(THIS_FILE, 1799, resource->resource_data_offset!=NONE);
	match_assert(THIS_FILE, 1800, resource->resource_data_offset>=0 && resource->resource_data_offset+resource->resource_data_size<=block_info->resource_data_size);

	resource_pointer = (void *)(block_data + (block_get_resource_data_base(block_info) + resource->resource_data_offset));
	match_assert(THIS_FILE, 1803, align_pointer(resource_pointer, resource->alignment_bits)==resource_pointer);

	return resource_pointer;
}
