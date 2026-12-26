/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "cache/texture_cache.h"
#include "cseries/debug_memory.h"
#include "main/console.h"
#include "rasterizer/dx9/d3d9_interfaces.h"
#include "rasterizer/dx9/rasterizer_dx9_main.h"
#include "rasterizer/rasterizer_globals.h"

/* ---------- constants */

#define THIS_FILE "..\\cache\\pc_texture_cache.cpp"

/* The lines of texture_cache_status_lines, those of 2004. */
enum
{
	_texture_cache_status_size = 0,
	_texture_cache_status_locked,
	_texture_cache_status_savings,
	_texture_cache_status_low_detail,
	_texture_cache_status_stab,
	_texture_cache_status_block,
	_texture_cache_status_lod_bias,
	_texture_cache_status_efficiency,
	_texture_cache_status_predicted,
	k_texture_cache_status_line_count
};

enum
{
	k_maximum_created_texture_count = 10000,

	/* a bit of bitmap_data::more_flags, the name is a guess */
	_bitmap_data_reload_bit = 2,

	/* a texture that was not used in so many frames is loaded into video memory again before it is drawn */
	k_texture_preload_frame_count = 60
};

/* ---------- globals */

texture_cache_debug_options_definition texture_cache_debug_options = { false };
bool debug_texture_cache = false;

/* Nothing uses these two any more. */
s_status_line texture_cache_status_lines[k_texture_cache_status_line_count];
s_status_line texture_usage_status_lines[k_bitmap_cache_usage_count];

/* Whoever fills them is not in this file; the names are ours. */
bitmap_data *g_created_textures[k_maximum_created_texture_count];
unsigned long g_created_texture_count;

/* ---------- code */

/* The tools have the pixels of every bitmap in memory: there is nothing to cache. */

void *texture_cache_bitmap_load(bitmap_data *bitmap, real lod_bias)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), lod_bias, 0);
}

void *texture_cache_bitmap_precache(bitmap_data *bitmap, real lod_bias, long unused)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit), lod_bias, unused);
}

void *texture_cache_bitmap_loaded(bitmap_data *bitmap, real lod_bias, long unused)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, 0, lod_bias, unused);
}

void *texture_cache_bitmap_high_resolution_load(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, 0);
}

void *texture_cache_bitmap_high_resolution_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_load_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, 0);
}

void *texture_cache_bitmap_high_resolution_important_precache(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_load_bit), 0.0f, 0);
}

void *texture_cache_bitmap_high_resolution_loaded(bitmap_data *bitmap)
{
	return _texture_cache_bitmap_get_hardware_format(bitmap, FLAG(_texture_cache_block_bit) | FLAG(_texture_cache_high_resolution_only_bit), 0.0f, 0);
}

void texture_cache_new(void)
{
}

void texture_cache_delete(void)
{
}

void *_texture_cache_bitmap_get_hardware_format(bitmap_data *bitmap, long flags, real lod_bias, long unused)
{
	match_assert(THIS_FILE, 298, bitmap);

	void *hardware_format = NULL;

	hardware_format = bitmap->hardware_format;
	if (hardware_format)
	{
		if (bitmap->frame_indices.last_used == NONE || bitmap->frame_indices.last_used - rasterizer_globals.frame_index > k_texture_preload_frame_count)
		{
			if (TEST_BIT(flags, _texture_cache_load_bit))
			{
				rasterizer_preload_texture_later(bitmap);
			}
		}
	}

	return hardware_format;
}

void texture_cache_debug_render(void)
{
}

bool texture_cache_open_pregame(void)
{
	return true;
}

void texture_cache_close_pregame(void)
{
}

bool texture_cache_open(void)
{
	return true;
}

/* The name is that of main_game.cpp, a guess: called with 0, 1, ... until the result is false. */
bool texture_cache_preload(long index, bool *error)
{
	bool result = false;

	*error = false;

	return result;
}

void texture_cache_close(void)
{
}

void texture_cache_block_for_one_frame(e_texture_cache_block_type block_type)
{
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

/* The program shows no names for the functions without content and without callers here: they are those of 2004 in its order. */
void texture_cache_update_for_render(void)
{
}

void texture_cache_idle(void)
{
}

void texture_cache_flush(void)
{
	for (unsigned long texture_index = 0; texture_index < g_created_texture_count; texture_index++)
	{
		bitmap_data *bitmap = g_created_textures[texture_index];

		if (bitmap->hardware_format)
		{
			if (bitmap->hardware_format)
			{
				((IUnknown *)bitmap->hardware_format)->Release();
				bitmap->hardware_format = NULL;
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
	return false;
}

void texture_cache_test_malloc(void)
{
}

void *texture_cache_malloc(long size, e_texture_cache_allocation allocation_speed, char const *source_file, long source_line, void *user_data, void (*idle_proc)(void *, void *), void (*termination_proc)(void *, void *))
{
	void *pointer = match_malloc(THIS_FILE, 900, size);

	return pointer;
}

void texture_cache_free(void *pointer, char const *source_file, long source_line)
{
	match_free(THIS_FILE, 920, pointer);
}

bool texture_cache_bitmap_new(long tag_index, bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 935, !TEST_BIT(bitmap->flags, _bitmap_cached_bit));
	match_assert(THIS_FILE, 936, bitmap->base_address);

	bitmap_rebuild(bitmap);

	return true;
}

void texture_cache_bitmap_delete(bitmap_data *bitmap)
{
}

void texture_cache_bitmap_reset(long tag_index, bitmap_data *bitmap)
{
}

void texture_cache_bitmap_downsample(long tag_index, bitmap_data *bitmap)
{
}

bool texture_cache_bitmap_permanently_lock(bitmap_data *bitmap)
{
	bool result = true;

	texture_cache_bitmap_high_resolution_load(bitmap);

	return result;
}

void texture_cache_list_print_string(char *buffer, long buffer_size, long block_index)
{
}
