#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#ifndef TAG_BUILD
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#endif
#include "cache/texture_cache.h"
#ifndef TAG_BUILD
#include "cache/wdp.h"
#include "cseries/async.h"
#include "cseries/cseries_errors.h"
#endif
#include "cseries/debug_memory.h"
#include "main/console.h"
#ifndef TAG_BUILD
#include "memory/data.h"
#endif
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
#include "rasterizer/rasterizer_globals.h"
#ifndef TAG_BUILD
#include "shell/shell.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#endif

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\pc_texture_cache.cpp"

enum
{
	k_maximum_created_texture_count = 10000,
#ifndef TAG_BUILD
	k_maximum_predicted_texture_count = 200,
	k_maximum_preloading_texture_count = 128,
	k_texture_cache_block_frame_count = 3,
#endif

	/* bits of bitmap_data::more_flags, the names are guesses */
#ifndef TAG_BUILD
	_bitmap_data_created_bit = 1,
#endif
	_bitmap_data_reload_bit = 2,

	/* a texture that was not used in so many frames is loaded into video memory again before it is drawn */
	k_texture_preload_frame_count = 60
};

/* ---------- types */

/* the last parameter of _texture_cache_bitmap_get_hardware_format, which the tools do not use */
#ifdef TAG_BUILD
typedef long t_out_failed;
#else
typedef bool *t_out_failed;
#endif

#ifndef TAG_BUILD

struct s_texture_predict_datum :
	s_datum_header
{
	bitmap_data *bitmap;
};

/* Assertions name predicted_textures, created_textures and created_texture_count. */
struct s_pc_texture_cache_globals
{
	long unused[2];
	s_data_array *predicted_textures;
	long blocking_frame_count;
	e_texture_cache_block_type blocking_block_type;
	bool closed;
	bool unused_flag;
	bool never_block;
	long unused2[12];
	bitmap_data *created_textures[k_maximum_created_texture_count];
	unsigned long created_texture_count;
};

#endif

/* ---------- globals */

texture_cache_debug_options_definition texture_cache_debug_options = { false };
bool debug_texture_cache = false;

#ifdef TAG_BUILD
/* Whoever fills them is not in this file; the names are ours. */
bitmap_data *g_created_textures[k_maximum_created_texture_count];
unsigned long g_created_texture_count;
#else
long g_texture_cache_lruv_age;

static s_pc_texture_cache_globals pc_texture_cache_globals;

/* the names that the maps of the tools have */
#define g_created_textures pc_texture_cache_globals.created_textures
#define g_created_texture_count pc_texture_cache_globals.created_texture_count
#endif

/* ---------- code */

/* The tools have the pixels of every bitmap in memory: there is nothing to cache. */

void *texture_cache_bitmap_load(bitmap_data *bitmap, real lod_bias)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), lod_bias, NULL);
}

void *texture_cache_bitmap_precache(bitmap_data *bitmap, real lod_bias, t_out_failed out_failed)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit), lod_bias, out_failed);
}

void *texture_cache_bitmap_loaded(bitmap_data *bitmap, real lod_bias, t_out_failed out_failed)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, 0, lod_bias, out_failed);
}

void *texture_cache_bitmap_high_resolution_load(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_important_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), 0.0f, NULL);
}

void *texture_cache_bitmap_high_resolution_loaded(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, NULL);
}

void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias, t_out_failed out_failed);

bool texture_cache_open_pregame(void)
{
#ifndef TAG_BUILD
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
#else
	return true;
#endif
}

void texture_cache_block_for_one_frame(e_texture_cache_block_type block_type)
{
#ifndef TAG_BUILD
	pc_texture_cache_globals.blocking_frame_count = k_texture_cache_block_frame_count;
	pc_texture_cache_globals.blocking_block_type = block_type;
#endif
}

bool texture_cache_predict(bitmap_data *bitmap)
{
	return (bool)texture_cache_bitmap_precache(bitmap, 0.0f);
}

void texture_cache_get_created_textures(bitmap_data ***textures, unsigned long *count)
{
	*textures = g_created_textures;
	*count = g_created_texture_count;
}

bool texture_cache_bitmap_permanently_lock(bitmap_data *bitmap)
{
	bool result = true;

	texture_cache_bitmap_high_resolution_load(bitmap);

	return result;
}

void texture_cache_new(void)
{
#ifndef TAG_BUILD
	g_created_texture_count = 0;

	pc_texture_cache_globals.predicted_textures = data_new("pc predicted texture", k_maximum_predicted_texture_count, sizeof(s_texture_predict_datum), 0, THIS_FILE, 196, g_normal_allocation);
	match_assert(THIS_FILE, 197, pc_texture_cache_globals.predicted_textures);
#endif
}

void texture_cache_delete(void)
{
#ifndef TAG_BUILD
	if (pc_texture_cache_globals.predicted_textures)
	{
		data_dispose(pc_texture_cache_globals.predicted_textures, THIS_FILE, 226);
		pc_texture_cache_globals.predicted_textures = NULL;
	}
#endif
}

void texture_cache_debug_render(void)
{
}

void texture_cache_close_pregame(void)
{
#ifndef TAG_BUILD
	texture_cache_close();
#endif
}

bool texture_cache_open(void)
{
#ifndef TAG_BUILD
	pc_texture_cache_globals.never_block = false;
	pc_texture_cache_globals.closed = false;
	pc_texture_cache_globals.blocking_frame_count = 0;
	g_texture_cache_lruv_age = 4;
	data_make_valid(pc_texture_cache_globals.predicted_textures);

	return true;
#else
	return true;
#endif
}

void rasterizer_bitmap_free_pixels(bitmap_data *bitmap);

void texture_cache_close(void)
{
#ifndef TAG_BUILD
	pc_texture_cache_globals.closed = true;

	if (pc_texture_cache_globals.predicted_textures->valid)
	{
		c_data_iterator<s_texture_predict_datum> iterator;
		iterator.begin(pc_texture_cache_globals.predicted_textures);
		while (iterator.next())
		{
			s_texture_predict_datum *predict_datum = iterator.get_datum();

			match_assert(THIS_FILE, 668, predict_datum->bitmap!=NULL);
			match_assert(THIS_FILE, 669, TEST_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit));

			SET_BIT(predict_datum->bitmap->flags, _bitmap_predicted_bit, false);
			datum_delete(pc_texture_cache_globals.predicted_textures, iterator.get_index());
		}
	}

	for (unsigned long texture_index = 0; texture_index < g_created_texture_count; texture_index++)
	{
		bitmap_data *bitmap = g_created_textures[texture_index];

		if (bitmap)
		{
			if (bitmap->hardware_format)
			{
				rasterizer_deallocate_texture(bitmap->hardware_format);
			}

			if (bitmap->base_address)
			{
				rasterizer_bitmap_free_pixels(bitmap);
			}

			if (bitmap->load_state)
			{
				match_free(THIS_FILE, 689, bitmap->load_state);
			}

			bitmap->load_state = NULL;
			bitmap->hardware_format = NULL;
			bitmap->base_address = NULL;
			bitmap->frame_indices.hardware_format_created = NONE;
			bitmap->frame_indices.last_used = NONE;
			g_created_textures[texture_index] = NULL;
		}
	}

	g_created_texture_count = 0;
	data_make_invalid(pc_texture_cache_globals.predicted_textures);
#endif
}

void texture_cache_set_blocking(bool blocking)
{
	pc_texture_cache_globals.never_block = !blocking;
}

void texture_cache_flush(void)
{
	for (unsigned long texture_index = 0; texture_index < g_created_texture_count; texture_index++)
	{
		bitmap_data *bitmap = g_created_textures[texture_index];

		if (bitmap->hardware_format)
		{
			IUnknown *texture = (IUnknown *)bitmap->hardware_format;
			debug_track_nonheap_free(texture, THIS_FILE, 772);
			if (texture)
			{
				texture->Release();
			}
			bitmap->hardware_format = NULL;

			SET_BIT(bitmap->more_flags, _bitmap_data_reload_bit, true);
			bitmap->pixels_size[0] = bitmap->pixels_size[1];
			texture_cache_bitmap_load(bitmap, 0.0f);
		}
	}

	rasterizer_preload_created_textures();
}

bool texture_cache_is_blocking(void)
{
#ifndef TAG_BUILD
	return true;
#else
	return false;
#endif
}

void *texture_cache_malloc(size_t size, e_texture_cache_allocation allocation_speed, char const *source_file, long source_line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *))
{
	void *pointer = match_malloc(THIS_FILE, 938, size);

	return pointer;
}

void texture_cache_free(void *pointer, char const *source_file, long source_line)
{
	match_free(THIS_FILE, 958, pointer);
}

bool texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 969, !TEST_BIT(bitmap->flags, _bitmap_cached_bit));
	match_assert(THIS_FILE, 970, bitmap->base_address);

	bitmap_rebuild(bitmap);

	return true;
}

void texture_cache_bitmap_reset(long tag_index, bitmap_data *bitmap)
{
#ifndef TAG_BUILD
	for (e_texture_size texture_size = k_texture_size_first; texture_size < k_texture_size_count; texture_size++)
	{
		bitmap->cache_block_index[texture_size] = NONE;
		bitmap->cache_base_address[texture_size] = NULL;
	}

	bitmap->tag_index = tag_index;
#endif
}
