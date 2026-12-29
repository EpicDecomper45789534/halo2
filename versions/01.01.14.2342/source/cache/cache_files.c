/*
CACHE_FILES.C
*/

/* ---------- headers */

#include <xtl.h>
#include <string.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cache/xbox_sound_cache.h"
#include "cache/xbox_texture_cache.h"
#include "interface/ui_widget.h"
#include "scenario/scenario.h"
#include "sound/sound_manager.h"
#include "cseries/cseries_windows.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "tag_files/files.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cache\\cache_files.c"

#define BUILD_NUMBER "01.01.14.2342"
#define STRUCTURE_BSP_TAG 'sbsp'
#define TAG_CACHE_BASE_ADDRESS ((void *)0x803a6000)

/* ---------- prototypes */

static struct cache_file_tag_instance *cache_file_tag_instance_get(long tag_index);

/* ---------- globals */

static struct
{
	boolean tags_loaded;
	struct cache_file_header header;
	struct cache_file_tags_header *tags_header;
	struct cache_file_structure_bsp_header *structure_bsp_header;
} cache_file_globals;

static char const *map_directories[] =
{
	"d:\\maps_de\\",
	"d:\\maps_fr\\",
	"d:\\maps_es\\",
	"d:\\maps_it\\",
	"d:\\maps\\",
	NULL
};

/* ---------- public code */

char const *cache_files_map_directory(
	void)
{
	char const *directory;
	struct file_reference file;

	switch (XGetLanguage())
	{
	case XC_LANGUAGE_GERMAN:
		directory = "d:\\maps_de\\";
		break;
	case XC_LANGUAGE_FRENCH:
		directory = "d:\\maps_fr\\";
		break;
	case XC_LANGUAGE_SPANISH:
		directory = "d:\\maps_es\\";
		break;
	case XC_LANGUAGE_ITALIAN:
		directory = "d:\\maps_it\\";
		break;
	default:
		directory = "d:\\maps\\";
		break;
	}

	if (!file_exists(file_reference_create_from_path(&file, directory, TRUE)))
	{
		long index;

		for (index = 0; map_directories[index]; index++)
		{
			if (file_exists(file_reference_create_from_path(&file, map_directories[index], TRUE)))
			{
				directory = map_directories[index];
				break;
			}
		}

		match_vassert(THIS_FILE, 60, map_directories[index], "no valid map directory exists");
	}

	return directory;
}

void scenario_tags_unload(
	void)
{
	sound_cache_close();
	texture_cache_close();
	cache_file_close();
	tags_header_deregister_vertex_and_index_buffers(cache_file_globals.tags_header);
	cache_file_globals.tags_loaded = FALSE;
	global_tag_instances = NULL;

	return;
}

void tag_files_open(
	void)
{
	cache_files_initialize();

	return;
}

void tag_files_close(
	void)
{
	cache_files_dispose();

	return;
}

unsigned long tag_groups_checksum(
	void)
{
	match_assert(THIS_FILE, 327, cache_file_globals.tags_loaded);

	return cache_file_globals.tags_header->tags_checksum;
}

unsigned long cache_files_get_checksum(
	void)
{
	return cache_file_globals.header.checksum;
}

long tag_loaded(
	tag group_tag,
	char const *name)
{
	long tag_index = NONE;

	if (cache_file_globals.tags_loaded)
	{
		short index;

		match_assert(THIS_FILE, 346, global_tag_instances);

		for (index = 0; index < cache_file_globals.tags_header->tag_count; index++)
		{
			struct cache_file_tag_instance *instance = &global_tag_instances[index];

			if (group_tag == instance->group_tag && !stricmp(name, instance->name))
			{
				tag_index = global_tag_instances[index].tag_index;
				break;
			}
		}
	}

	return tag_index;
}

void cache_files_enable_writes(
	void)
{
	XPhysicalProtect(TAG_CACHE_BASE_ADDRESS, k_tag_cache_size, PAGE_READWRITE);

	return;
}

void cache_files_disable_writes(
	void)
{
	XPhysicalProtect(TAG_CACHE_BASE_ADDRESS, k_tag_cache_size, PAGE_READONLY);
	XPhysicalProtect(cache_file_globals.tags_header->vertex_buffers, cache_file_globals.tags_header->vertex_buffer_count * sizeof(D3DVertexBuffer), PAGE_READWRITE);
	XPhysicalProtect(cache_file_globals.tags_header->index_buffers, cache_file_globals.tags_header->index_buffer_count * sizeof(D3DIndexBuffer), PAGE_READWRITE);

	if (cache_file_globals.structure_bsp_header)
	{
		XPhysicalProtect(cache_file_globals.structure_bsp_header->vertex_buffers, cache_file_globals.structure_bsp_header->vertex_buffer_count * sizeof(D3DVertexBuffer), PAGE_READWRITE);
		XPhysicalProtect(cache_file_globals.structure_bsp_header->lightmap_vertex_buffers, cache_file_globals.structure_bsp_header->lightmap_vertex_buffer_count * sizeof(D3DVertexBuffer), PAGE_READWRITE);
	}

	return;
}

boolean tag_block_resize(
	struct tag_block *block,
	long new_count)
{
	error(_error_silent, "tag_block_resize() is not supported with a cache file active");

	return FALSE;
}

boolean tag_data_resize(
	struct tag_data *data,
	long new_size)
{
	error(_error_silent, "tag_data_resize() is not supported with a cache file active");

	return FALSE;
}

long tag_block_add_element(
	struct tag_block *block)
{
	error(_error_silent, "tag_block_add_element() is not supported with a cache file active");

	return NONE;
}

void tag_block_delete_element(
	struct tag_block *block,
	long element_index)
{
	error(_error_silent, "tag_block_delete_element() is not supported with a cache file active");

	return;
}

long tag_load(
	tag group_tag,
	char const *name,
	unsigned long flags)
{
	error(_error_silent, "tag_load() is not supported with a cache file active");

	return NONE;
}

void tag_unload(
	long tag_index)
{
	error(_error_silent, "tag_unload() is not supported with a cache file active");

	return;
}

void tag_file_get_path(
	tag group_tag,
	char const *name,
	char *path)
{
	error(_error_silent, "tag_file_get_path() is not supported with a cache file active");
	*path = 0;

	return;
}

void tag_reference_set(
	struct tag_reference *reference,
	tag group_tag,
	char const *name)
{
	error(_error_silent, "tag_reference_set() is not supported with a cache file active");

	return;
}

void tag_iterator_new(
	struct tag_iterator *iterator,
	tag group_tag)
{
	iterator->iterator.absolute_index = 0;
	iterator->group_tag = group_tag;

	return;
}

long tag_iterator_next(
	struct tag_iterator *iterator)
{
	long tag_index = NONE;

	while (iterator->iterator.absolute_index < cache_file_globals.tags_header->tag_count)
	{
		struct cache_file_tag_instance *instance = &global_tag_instances[iterator->iterator.absolute_index++];

		if (instance && (iterator->group_tag == NONE
			|| iterator->group_tag == instance->group_tag
			|| iterator->group_tag == instance->parent_group_tags[0]
			|| iterator->group_tag == instance->parent_group_tags[1]))
		{
			tag_index = instance->tag_index;
			break;
		}
	}

	return tag_index;
}

boolean cache_file_header_verify(
	struct cache_file_header const *header,
	char const *name,
	boolean fatal)
{
	if (header->header_signature == k_cache_file_header_signature
		&& header->footer_signature == k_cache_file_footer_signature
		&& header->size >= 0
		&& header->size <= k_maximum_cache_file_size
		&& csstrlen(header->name) <= 31)
	{
		if (header->version != k_cache_file_version)
		{
			match_vassert(THIS_FILE, 548, !fatal, csprintf(temporary, "the cache file '%s' is an old version", name));
		}
		else if (csstrcmp(header->build_number, BUILD_NUMBER))
		{
			match_vassert(THIS_FILE, 553, !fatal, csprintf(temporary, "the cache file '%s' belongs to a different build (%s)", header->name, header->build_number));
		}
		else
		{
			return TRUE;
		}
	}
	else
	{
		match_vassert(THIS_FILE, 544, !fatal, csprintf(temporary, "'%s' does not appear to be a cache file", name));
	}

	return FALSE;
}

boolean cache_files_give_time_to_precache(
	char const *name)
{
	boolean result = FALSE;

	if (cache_files_precache_map_loaded(name))
	{
		result = TRUE;
	}
	else
	{
		if (cache_files_precache_in_progress() && !cache_files_precache_is_copying_map(name))
		{
			cache_files_precache_map_end();
		}

		if (cache_files_precache_in_progress())
		{
			real progress;
			short status = cache_files_precache_map_status(&progress);

			if (status == 2 || status == 1)
			{
				cache_files_precache_map_end();
			}
		}
		else
		{
			cache_files_precache_set_priority(0);
			if (!cache_files_precache_map_begin(name, FALSE))
			{
				display_error_damaged_media();
			}
		}
	}

	return result;
}

long scenario_tags_load(
	char const *scenario_name)
{
	char const *map_name = tag_name_strip_path(scenario_name);
	long scenario_tag_index = NONE;

	texture_cache_open();
	sound_cache_open();

	if (cache_file_open(map_name, &cache_file_globals.header))
	{
		void *address = physical_memory_get_tag_cache_base_address();

		if (cache_file_header_verify(&cache_file_globals.header, scenario_name, TRUE))
		{
			boolean done;

#ifdef DEBUG
			csmemset(address, 0xcd, k_tag_cache_size);
#endif
			cache_file_read(NONE, cache_file_globals.header.tags_offset, cache_file_globals.header.tags_size, address, &done, TRUE);
			while (!done)
			{
				SwitchToThread();
			}

			cache_file_globals.tags_header = (struct cache_file_tags_header *)address;
			match_vassert(THIS_FILE, 148, cache_file_globals.tags_header->signature == k_cache_file_tags_header_signature,
				csprintf(temporary, "signature is '%c%c%c%c', should be '%c%c%c%c'",
					((char const *)&cache_file_globals.tags_header->signature)[3], ((char const *)&cache_file_globals.tags_header->signature)[2],
					((char const *)&cache_file_globals.tags_header->signature)[1], ((char const *)&cache_file_globals.tags_header->signature)[0],
					't', 'a', 'g', 's'));
			global_tag_instances = cache_file_globals.tags_header->tag_instances;
			tags_header_register_vertex_and_index_buffers(cache_file_globals.tags_header);
			cache_file_globals.tags_loaded = TRUE;
			scenario_tag_index = cache_file_globals.tags_header->scenario_tag_index;
		}
	}

	return scenario_tag_index;
}

boolean scenario_structure_bsp_load(
	struct scenario_structure_bsp_reference *reference)
{
	struct cache_file_tag_instance *tag_instance;
#ifdef DEBUG
	byte *address = (byte *)physical_memory_get_tag_cache_base_address();
#endif
	boolean done;

#ifdef DEBUG
	csmemset(address + cache_file_globals.header.tags_size, 0xcd, k_tag_cache_size - cache_file_globals.header.tags_size);
#endif
	cache_file_read(NONE, reference->offset, reference->size, reference->address, &done, TRUE);
	while (!done)
	{
		unsigned long render_time;

		SwitchToThread();
		render_time = sound_render_time();
		if (system_milliseconds() - render_time > 33)
		{
			sound_idle();
		}
	}

	cache_file_globals.structure_bsp_header = (struct cache_file_structure_bsp_header *)reference->address;
	match_assert(THIS_FILE, 224, cache_file_globals.structure_bsp_header->signature==CACHE_FILE_STRUCTURE_BSP_HEADER_SIGNATURE);
	structure_bsp_header_register_vertex_buffers(cache_file_globals.structure_bsp_header);

	tag_instance = cache_file_tag_instance_get(reference->structure_bsp.index);
	match_assert(THIS_FILE, 234, !tag_instance->base_address);
	match_assert(THIS_FILE, 235, tag_instance->group_tag==STRUCTURE_BSP_TAG);
	tag_instance->base_address = cache_file_globals.structure_bsp_header->structure_bsp;

	return TRUE;
}

void scenario_structure_bsp_unload(
	struct scenario_structure_bsp_reference *reference)
{
	struct cache_file_tag_instance *tag_instance;

	structure_bsp_header_deregister_vertex_buffers(cache_file_globals.structure_bsp_header);

	tag_instance = cache_file_tag_instance_get(reference->structure_bsp.index);
	match_assert(THIS_FILE, 256, tag_instance->base_address);
	match_assert(THIS_FILE, 257, tag_instance->group_tag==STRUCTURE_BSP_TAG);
	tag_instance->base_address = NULL;
	cache_file_globals.structure_bsp_header = NULL;

	return;
}

#ifdef DEBUG
void *tag_get(
	tag group_tag,
	long tag_index)
{
	struct cache_file_tag_instance *instance = cache_file_tag_instance_get(tag_index);
	char expected_tag_string[16];
	char actual_tag_string[16];

	match_vassert(THIS_FILE, 298,
		instance->group_tag == group_tag || instance->parent_group_tags[0] == group_tag || instance->parent_group_tags[1] == group_tag,
		csprintf(temporary, "expected tag group '%s' but got '%s' for %08x",
			tag_to_string(group_tag, expected_tag_string), tag_to_string(instance->group_tag, actual_tag_string), tag_index));
	match_vassert(THIS_FILE, 302, instance->base_address, csprintf(temporary, "can't get() a tag with a base address!"));

	return instance->base_address;
}
#endif

char *tag_get_name(
	long tag_index)
{
	return cache_file_tag_instance_get(tag_index)->name;
}

tag tag_get_group_tag(
	long tag_index)
{
	return cache_file_tag_instance_get(tag_index)->group_tag;
}

/* ---------- private code */

static struct cache_file_tag_instance *cache_file_tag_instance_get(
	long tag_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(tag_index);
	struct cache_file_tag_instance *instance;

	match_assert(THIS_FILE, 518, cache_file_globals.tags_loaded);
	match_assert(THIS_FILE, 519, global_tag_instances);
	match_vassert(THIS_FILE, 522, absolute_index >= 0 && absolute_index < cache_file_globals.tags_header->tag_count,
		csprintf(temporary, "i don't think %08x is a tag index", tag_index));

	instance = &global_tag_instances[absolute_index];
	match_vassert(THIS_FILE, 526, !(tag_index & 0xffff0000) || instance->tag_index == tag_index,
		csprintf(temporary, "i don't think %08x is a tag index", tag_index));

	return instance;
}
