/*
XBOX_TEXTURE_CACHE.C
*/

/* ---------- headers */

#include <stdio.h>
#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/sort.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "cache/xbox_texture_cache.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "interface/interface.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cache\\xbox_texture_cache.c"

enum
{
	MAXIMUM_CACHED_TEXTURES = 0x580,

	TEXTURE_CACHE_PAGE_SIZE_BITS = 14,
	TEXTURE_CACHE_PAGE_SIZE = 1 << TEXTURE_CACHE_PAGE_SIZE_BITS,
	TEXTURE_CACHE_PAGE_COUNT = 0x580,
	TEXTURE_CACHE_SIZE = TEXTURE_CACHE_PAGE_COUNT * TEXTURE_CACHE_PAGE_SIZE,

	/* Stolen memory is surrounded by pages that cannot be written. */
#ifdef DEBUG
	TEXTURE_CACHE_GUARD_PAGE_COUNT = 0x41,
#else
	TEXTURE_CACHE_GUARD_PAGE_COUNT = 1,
#endif
	TEXTURE_CACHE_GUARD_SIZE = TEXTURE_CACHE_GUARD_PAGE_COUNT * TEXTURE_CACHE_PAGE_SIZE,

	TEXTURE_CACHE_STAB_INTERVAL_MILLISECONDS = 10000,

	NUMBER_OF_TEXTURE_CACHE_USAGE_ROWS = 3
};

/* ---------- types */

struct texture_datum
{
	short identifier;
	short request_index;
	boolean available;
	boolean used;
	struct bitmap_data *bitmap;
	D3DBaseTexture hardware_format;
};

struct texture_cache_debug_options_definition
{
	boolean display_cache_graph;
	boolean display_cache_list;
};

/* ---------- prototypes */

static char const *texture_cache_name_block_proc(long block_index);
static boolean texture_cache_locked_block_proc(long block_index);
static void texture_cache_delete_block_proc(long block_index);
static void texture_cache_initialize_hardware_format(struct bitmap_data *bitmap, D3DBaseTexture *texture);
static boolean texture_cache_start_loading_bitmap(struct bitmap_data *bitmap, boolean block);
static boolean compare(long bitmap0, long bitmap1);
static void render_inverse_transform_screen_point(real_point2d const *screen_point, real_point3d *world_point, real_vector3d *view_vector);

void scenario_debug_to_file(FILE *file);

/* ---------- globals */

extern IDirect3DDevice8 *global_d3d_device;

static struct
{
	struct data_array *textures;
	void *base_address;
	struct lruv_cache *cache;
	boolean stolen_memory;
} xbox_texture_cache_globals;

struct texture_cache_debug_options_definition texture_cache_debug_options = { FALSE };
boolean debug_texture_cache = FALSE;

/* ---------- public code */

void texture_cache_delete(
	void)
{
	data_dispose(xbox_texture_cache_globals.textures);
	lruv_delete(xbox_texture_cache_globals.cache);

	return;
}

void texture_cache_open(
	void)
{
	data_make_valid(xbox_texture_cache_globals.textures);

	return;
}

void texture_cache_idle(
	void)
{
	lruv_idle(xbox_texture_cache_globals.cache);

	return;
}

void texture_cache_bitmap_new(
	long tag_index,
	struct bitmap_data *bitmap)
{
	match_assert(THIS_FILE, 157, !TEST_FLAG(bitmap->flags, _bitmap_cached_bit));

	SET_FLAG(bitmap->flags, _bitmap_cached_bit, TRUE);
	bitmap->cache_block_index = NONE;
	bitmap->base_address = NULL;
	bitmap->hardware_format = NULL;
	bitmap->pixels_offset += bitmap_group_get(tag_index)->pixel_data.file_offset;
	bitmap->pixels_size = bitmap_get_pixel_data_size(bitmap);
	bitmap->tag_index = tag_index;
	bitmap->base_address = NULL;
	bitmap->hardware_format = NULL;
	bitmap->cache_block_index = NONE;

	return;
}

void texture_cache_bitmap_delete(
	struct bitmap_data *bitmap)
{
	if (TEST_FLAG(bitmap->flags, _bitmap_cached_bit))
	{
		if (bitmap->cache_block_index != NONE)
		{
			lruv_block_delete(xbox_texture_cache_globals.cache, bitmap->cache_block_index);
		}

		SET_FLAG(bitmap->flags, _bitmap_cached_bit, FALSE);
		bitmap->cache_block_index = NONE;
		bitmap->base_address = NULL;
	}

	return;
}

void *texture_cache_steal_memory(
	long size)
{
	long page_count = size / TEXTURE_CACHE_PAGE_SIZE + 1;
	long remaining_page_count = TEXTURE_CACHE_PAGE_COUNT - 2 * TEXTURE_CACHE_GUARD_PAGE_COUNT - page_count;
	byte *guard_address = (byte *)physical_memory_get_texture_cache_base_address() + remaining_page_count * TEXTURE_CACHE_PAGE_SIZE;
	byte *stolen_address = guard_address + TEXTURE_CACHE_GUARD_SIZE;
	byte *end_address = stolen_address + page_count * TEXTURE_CACHE_PAGE_SIZE;

	match_assert(THIS_FILE, 319, remaining_page_count>0);
	match_assert(THIS_FILE, 320, !xbox_texture_cache_globals.stolen_memory);

	lruv_resize(xbox_texture_cache_globals.cache, remaining_page_count);
	XPhysicalProtect(stolen_address, page_count * TEXTURE_CACHE_PAGE_SIZE, PAGE_READWRITE);
	XPhysicalProtect(guard_address, TEXTURE_CACHE_GUARD_SIZE, PAGE_READONLY);
	XPhysicalProtect(end_address, TEXTURE_CACHE_GUARD_SIZE, PAGE_READONLY);
	xbox_texture_cache_globals.stolen_memory = TRUE;

	return stolen_address;
}

void texture_cache_return_memory(
	void)
{
	match_assert(THIS_FILE, 345, xbox_texture_cache_globals.stolen_memory);

	lruv_resize(xbox_texture_cache_globals.cache, TEXTURE_CACHE_PAGE_COUNT);
	XPhysicalProtect(physical_memory_get_texture_cache_base_address(), TEXTURE_CACHE_SIZE, PAGE_READWRITE | PAGE_WRITECOMBINE);
	xbox_texture_cache_globals.stolen_memory = FALSE;

	return;
}

long bitmap_format_to_d3d_format(
	short format,
	unsigned short flags)
{
	static long const table[NUMBER_OF_BITMAP_FORMATS] =
	{
		D3DFMT_A8, D3DFMT_L8, D3DFMT_AL8, D3DFMT_A8L8, NONE, NONE, D3DFMT_R5G6B5, NONE,
		D3DFMT_A1R5G5B5, D3DFMT_A4R4G4B4, D3DFMT_X8R8G8B8, D3DFMT_A8R8G8B8, NONE, NONE,
		D3DFMT_DXT1, D3DFMT_DXT2, D3DFMT_DXT4, D3DFMT_P8
	};

	match_assert(THIS_FILE, 481, format>=0 && format<NUMBER_OF_BITMAP_FORMATS);
	match_assert(THIS_FILE, 482, table[format]!=NONE);

	if (TEST_FLAG(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
	{
		return D3DFMT_V16U16;
	}

	return table[format];
}

long bitmap_format_to_d3d_linear_format(
	short format,
	unsigned short flags)
{
	static long const table[NUMBER_OF_BITMAP_FORMATS] =
	{
		D3DFMT_LIN_A8, D3DFMT_LIN_L8, D3DFMT_LIN_AL8, D3DFMT_LIN_A8L8, NONE, NONE, D3DFMT_LIN_R5G6B5, NONE,
		D3DFMT_LIN_A1R5G5B5, D3DFMT_LIN_A4R4G4B4, D3DFMT_LIN_X8R8G8B8, D3DFMT_LIN_A8R8G8B8, NONE, NONE,
		NONE, NONE, NONE, NONE
	};

	match_assert(THIS_FILE, 518, format>=0 && format<NUMBER_OF_BITMAP_FORMATS);
	match_assert(THIS_FILE, 519, table[format]!=NONE);

	if (TEST_FLAG(flags, _bitmap_format_v16u16_bit) && (format == _bitmap_format_x8r8g8b8 || format == _bitmap_format_a8r8g8b8))
	{
		return D3DFMT_LIN_V16U16;
	}

	return table[format];
}

static boolean compare(
	long bitmap0,
	long bitmap1)
{
	return rasterizer_xbox_bitmap_get_pixel_data_size((struct bitmap_data *)bitmap0) -
		rasterizer_xbox_bitmap_get_pixel_data_size((struct bitmap_data *)bitmap1) > 0;
}

void texture_cache_flush(
	void)
{
	IDirect3DDevice8_KickPushBuffer(global_d3d_device);
	IDirect3DDevice8_IsBusy(global_d3d_device);
	lruv_flush(xbox_texture_cache_globals.cache);

	return;
}

void texture_cache_new(
	void)
{
	xbox_texture_cache_globals.textures = data_new("xbox texture", MAXIMUM_CACHED_TEXTURES, sizeof(struct texture_datum));
	match_assert(THIS_FILE, 98, xbox_texture_cache_globals.textures);

	xbox_texture_cache_globals.cache = lruv_new("xbox texture cache", TEXTURE_CACHE_PAGE_COUNT, TEXTURE_CACHE_PAGE_SIZE_BITS,
		MAXIMUM_CACHED_TEXTURES, texture_cache_delete_block_proc, texture_cache_locked_block_proc);
	match_assert(THIS_FILE, 102, xbox_texture_cache_globals.cache);

	xbox_texture_cache_globals.base_address = physical_memory_get_texture_cache_base_address();
	match_assert(THIS_FILE, 105, xbox_texture_cache_globals.base_address);

	return;
}

void texture_cache_close(
	void)
{
	match_assert(THIS_FILE, 133, !xbox_texture_cache_globals.stolen_memory);

	texture_cache_flush();
	data_make_invalid(xbox_texture_cache_globals.textures);

	return;
}

void *_texture_cache_bitmap_get_hardware_format(
	struct bitmap_data *bitmap,
	boolean block,
	boolean load)
{
	void *hardware_format = NULL;

	match_assert(THIS_FILE, 210, load || !block);

	if (TEST_FLAG(bitmap->flags, _bitmap_cached_bit))
	{
		if (bitmap->cache_block_index == NONE && load)
		{
			texture_cache_start_loading_bitmap(bitmap, block);
		}

		if (bitmap->cache_block_index != NONE)
		{
			struct texture_datum *texture = DATUM_GET(xbox_texture_cache_globals.textures, bitmap->cache_block_index, struct texture_datum);

			lruv_block_touch(xbox_texture_cache_globals.cache, bitmap->cache_block_index);

			if (block && !texture->available)
			{
				if (debug_texture_cache)
				{
					console_warning("%s", tag_get_name(bitmap->tag_index));
				}

				cache_file_promote_read(texture->request_index);
			}

			do
			{
				if (texture->available)
				{
					if (!texture->used)
					{
						texture->used = TRUE;
					}

					hardware_format = &texture->hardware_format;
				}
				else
				{
					if (system_milliseconds() - sound_render_time() > 132)
					{
						sound_idle();
					}

					SwitchToThread();
				}
			} while (!hardware_format && block);
		}
	}
	else
	{
		hardware_format = bitmap->hardware_format;
	}

	if (block && !hardware_format)
	{
		static unsigned long last_stab_time;

		if (system_milliseconds() - last_stab_time > TEXTURE_CACHE_STAB_INTERVAL_MILLISECONDS)
		{
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
			error(_error_silent, "YOU GOT STABBED!!!! double-click \"GETSTABBED.BAT\" on your PC now!!!");
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
			lruv_debug_to_file("d:\\stabbed.txt", tag_get_name(bitmap->tag_index), bitmap->pixels_size,
				xbox_texture_cache_globals.cache, scenario_debug_to_file, texture_cache_name_block_proc);
			last_stab_time = system_milliseconds();
		}

		hardware_format = rasterizer_get_bitmap_default_hardware_format(bitmap);
		match_assert(THIS_FILE, 295, hardware_format);
	}

	return hardware_format;
}

/* ---------- private code */

static char const *texture_cache_name_block_proc(
	long block_index)
{
	struct texture_datum *texture = DATUM_GET(xbox_texture_cache_globals.textures, block_index, struct texture_datum);

	return tag_get_name(texture->bitmap->tag_index);
}

static boolean texture_cache_locked_block_proc(
	long block_index)
{
	struct texture_datum *texture = DATUM_GET(xbox_texture_cache_globals.textures, block_index, struct texture_datum);

	return !texture->available || IDirect3DBaseTexture8_IsBusy(&texture->hardware_format);
}

static void texture_cache_delete_block_proc(
	long block_index)
{
	struct texture_datum *texture = DATUM_GET(xbox_texture_cache_globals.textures, block_index, struct texture_datum);

	while (texture_cache_locked_block_proc(block_index))
	{
	}

	match_assert(THIS_FILE, 391, texture->bitmap->cache_block_index==block_index);

	texture->bitmap->cache_block_index = NONE;
	texture->bitmap->base_address = NULL;
	datum_delete(xbox_texture_cache_globals.textures, block_index);

	return;
}

static void texture_cache_initialize_hardware_format(
	struct bitmap_data *bitmap,
	D3DBaseTexture *texture)
{
	match_assert(THIS_FILE, 532, bitmap);
	match_assert(THIS_FILE, 533, texture);

	texture->Data = 0;
	texture->Lock = 0;
	texture->Common = D3DCOMMON_TYPE_TEXTURE | 1;

	if (TEST_FLAG(bitmap->flags, _bitmap_linear_bit))
	{
		texture->Format = (bitmap_format_to_d3d_linear_format(bitmap->format, bitmap->flags) << 8) | 0x10029;
		texture->Size = (((bitmap_mipmap_get_row_pitch(bitmap, 0) / 64 - 1) << 12 | (bitmap->height - 1)) << 12) | (bitmap->width - 1);
	}
	else
	{
		texture->Format =
			((((((floor_log2(bitmap->depth) << 4) | floor_log2(bitmap->height)) << 4 | floor_log2(bitmap->width)) << 12
			| bitmap_format_to_d3d_format(bitmap->format, bitmap->flags)) << 4
			| (bitmap->type == _bitmap_type_3d ? 3 : 2)) << 4)
			| ((rasterizer_xbox_bitmap_get_max_mipmap_count(bitmap) + 1) << 16)
			| (bitmap->type == _bitmap_type_cube_map ? 4 : 0)
			| 9;
		texture->Size = 0;
	}
	IDirect3DBaseTexture8_Register(texture, bitmap->base_address);

	return;
}

static boolean texture_cache_start_loading_bitmap(
	struct bitmap_data *bitmap,
	boolean block)
{
	long size = rasterizer_xbox_bitmap_get_pixel_data_size(bitmap);
	long cache_block_index = lruv_block_new(xbox_texture_cache_globals.cache, MAX(size, bitmap->pixels_size));

	if (cache_block_index != NONE)
	{
		byte *base_address = (byte *)xbox_texture_cache_globals.base_address
			+ lruv_block_get_address(xbox_texture_cache_globals.cache, cache_block_index);
		long new_texture_index = datum_new_at_index(xbox_texture_cache_globals.textures, cache_block_index);
		struct texture_datum *texture = DATUM_GET(xbox_texture_cache_globals.textures, cache_block_index, struct texture_datum);

		match_assert(THIS_FILE, 431, new_texture_index==cache_block_index);

		bitmap->cache_block_index = cache_block_index;
		bitmap->base_address = base_address;
		texture->bitmap = bitmap;
		texture_cache_initialize_hardware_format(bitmap, &texture->hardware_format);
		texture->request_index = cache_file_read(bitmap->tag_index, bitmap->pixels_offset, bitmap->pixels_size, base_address,
			&texture->available, block);

		return TRUE;
	}

	return FALSE;
}

static void render_inverse_transform_screen_point(
	real_point2d const *screen_point,
	real_point3d *world_point,
	real_vector3d *view_vector)
{
	real u = screen_point->x * (1.0f / 640);
	real v = 1.0f - screen_point->y * (1.0f / 480);
	real_vector3d u_axis;
	real_vector3d v_axis;
	real_point3d point;

	add_vectors3d((real_vector3d const *)&render.frustum.world_vertices[4], global_zero_vector3d, (real_vector3d *)world_point);
	vector_from_points3d(&render.frustum.world_vertices[0], &render.frustum.world_vertices[1], &u_axis);
	vector_from_points3d(&render.frustum.world_vertices[0], &render.frustum.world_vertices[2], &v_axis);
	point_from_line3d(&render.frustum.world_vertices[0], &u_axis, u, &point);
	point_from_line3d(&point, &v_axis, v, &point);
	vector_from_points3d(world_point, &point, view_vector);

	return;
}

void texture_cache_debug_render(
	void)
{
	if (texture_cache_debug_options.display_cache_graph)
	{
		short view_width = render.camera.window_bounds.x1 - render.camera.window_bounds.x0;
		real_argb_color const *colors[4] =
		{
			global_real_argb_red,
			global_real_argb_green,
			global_real_argb_blue
		};
		byte page_usage[TEXTURE_CACHE_PAGE_COUNT];
		long page_index;

		lruv_cache_get_page_usage(xbox_texture_cache_globals.cache, page_usage);
		for (page_index = 0; page_index < TEXTURE_CACHE_PAGE_COUNT; page_index++)
		{
			short x_offset = render.camera.window_bounds.x0 - render.camera.viewport_bounds.x0;
			short y_offset = 4 * (render.camera.window_bounds.y0 - render.camera.viewport_bounds.y0);
			long row;

			for (row = 0; row < NUMBER_OF_TEXTURE_CACHE_USAGE_ROWS; row++)
			{
				if (page_usage[page_index] & FLAG(row))
				{
					real_point2d screen_points[2];
					real_point3d world_points[2];
					short i;

					set_real_point2d(&screen_points[0], (real)(x_offset + page_index % view_width),
						(real)(y_offset + (page_index / view_width * 4 + row) * 10));
					set_real_point2d(&screen_points[1], (real)(x_offset + page_index % view_width),
						(real)(y_offset + (page_index / view_width * 4 + row) * 10 + 10));

					for (i = 0; i < 2; i++)
					{
						real_vector3d view_vector;

						render_inverse_transform_screen_point(&screen_points[i], &world_points[i], &view_vector);
						point_from_line3d(&world_points[i], &view_vector,
							(render.camera.z_near + 0.001f) / dot_product3d(&view_vector, &render.camera.forward), &world_points[i]);
					}
					render_debug_line(TRUE, &world_points[0], &world_points[1], colors[row]);
				}
			}
		}
	}

	if (texture_cache_debug_options.display_cache_list)
	{
		static long bitmaps[MAXIMUM_CACHED_TEXTURES];
		struct data_iterator iterator;
		struct texture_datum *texture;
		short bitmap_count = 0;
		long font_index;
		short tab_stops[2];
		long bitmap_index;

		data_iterator_new(&iterator, xbox_texture_cache_globals.textures);
		while ((texture = (struct texture_datum *)data_iterator_next(&iterator)) != NULL)
		{
			if (texture->bitmap->tag_index != NONE)
			{
				bitmaps[bitmap_count++] = (long)texture->bitmap;
			}
		}
		qsort_4byte(bitmaps, bitmap_count, compare);

		font_index = interface_get_tag_index(_interface_font_terminal);
		tab_stops[0] = rasterizer_globals.frame_bounds.x0;
		tab_stops[1] = rasterizer_globals.frame_bounds.x0 + 110;
		draw_string_set_tab_stops(tab_stops, 2);
		if (font_index != NONE)
		{
			draw_string_set_font(font_index);
		}

		for (bitmap_index = bitmap_count - 1; bitmap_index >= 0; bitmap_index--)
		{
			char buffer[1024];
			rectangle2d bounds;

			sprintf(buffer, "|t%d|t%s%s", rasterizer_xbox_bitmap_get_pixel_data_size((struct bitmap_data *)bitmaps[bitmap_index]),
				lruv_block_touched(xbox_texture_cache_globals.cache, ((struct bitmap_data *)bitmaps[bitmap_index])->cache_block_index) ? "" : "*",
				tag_get_name(((struct bitmap_data *)bitmaps[bitmap_index])->tag_index));
			bounds.y0 = (bitmap_count - bitmap_index) * 10 + 35;
			bounds.x0 = 10;
			bounds.x1 = SHORT_MAX;
			bounds.y1 = SHORT_MAX;
			draw_string_set_color(global_real_argb_yellow);
			rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer);
		}
	}

	return;
}
