/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "render/render.h"
#include "shaders/shader_definitions.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\rasterizer\\rasterizer_text.c"

enum
{
	MAXIMUM_HARDWARE_CHARACTERS = 256,
	MAXIMUM_HARDWARE_CHARACTER_MASK = MAXIMUM_HARDWARE_CHARACTERS - 1,
	HARDWARE_CHARACTER_CACHE_BITMAP_WIDTH = 128,
	HARDWARE_CHARACTER_CACHE_BITMAP_HEIGHT = 128
};

/* ---------- types */

struct hardware_character
{
	struct font_character *character;
	short x0;
	short y0;
};

struct hardware_character_cache_globals
{
	boolean initialized;
	short read_index;
	short write_index;
	short x0;
	short y0;
	short maximum_character_height;
	struct bitmap_data *bitmap;
	struct hardware_character characters[MAXIMUM_HARDWARE_CHARACTERS];
};

/* ---------- prototypes */

static __inline void lock_rasterizer_text_data(void);
static __inline void unlock_rasterizer_text_data(void);
static struct bitmap_data *hardware_character_cache_get_bitmap(void);
static void hardware_character_cache_get_origin(short hardware_character_index, short *x0, short *y0);
static void flush_hardware_character(struct hardware_character *hardware_character);
static void cache_hardware_format_character(struct font_header *font_header, struct font_character *font_character);
static void rasterizer_draw_character(struct parse_string_state *parse_state, struct font_header *font_header, struct font_character *font_character, unsigned long color, short x0, short y0, short x, short y, short dx, short dy);
static void rasterizer_draw_character_with_dropshadow(struct parse_string_state *parse_state, struct font_header *font_header, struct font_character *font_character, unsigned long color, short x0, short y0, short x, short y, short dx, short dy);

/* ---------- globals */

static struct hardware_character_cache_globals hardware_character_cache;
static short magic_number = 12;
static unsigned long global_shadow_color;

/* ---------- public code */

static __inline void lock_rasterizer_text_data(void)
{
}

static __inline void unlock_rasterizer_text_data(void)
{
}

boolean rasterizer_text_cache_initialize(void)
{
	boolean success = TRUE;
	struct bitmap_data *bitmap;

	match_assert(THIS_FILE, 113, !hardware_character_cache.initialized);

	bitmap = bitmap_2d_new(HARDWARE_CHARACTER_CACHE_BITMAP_WIDTH, HARDWARE_CHARACTER_CACHE_BITMAP_HEIGHT, 0, _bitmap_format_a4r4g4b4);
	if (bitmap)
	{
		csmemset(&hardware_character_cache, 0, sizeof(hardware_character_cache));
		if (rasterizer_bitmap_new(bitmap))
		{
			hardware_character_cache.bitmap = bitmap;
			hardware_character_cache.initialized = TRUE;
		}
		else
		{
			error(_error_silent, "### ERROR failed to initialize hardware text cache");
			success = FALSE;
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to initialize hardware text cache");
		success = FALSE;
	}
	unlock_rasterizer_text_data();

	return success;
}

void rasterizer_text_set_shadow_color(unsigned long color)
{
	global_shadow_color = color;
}

void rasterizer_text_cache_flush(void)
{
	lock_rasterizer_text_data();
	if (hardware_character_cache.initialized)
	{
		short hardware_character_index;

		for (hardware_character_index = 0; hardware_character_index < MAXIMUM_HARDWARE_CHARACTERS; hardware_character_index++)
		{
			if (hardware_character_cache.characters[hardware_character_index].character)
			{
				hardware_character_cache.characters[hardware_character_index].character->hardware_character_index = NONE;
			}
			hardware_character_cache.characters[hardware_character_index].character = NULL;
		}
	}
	unlock_rasterizer_text_data();
}

void rasterizer_text_cache_dispose(void)
{
	lock_rasterizer_text_data();
	if (hardware_character_cache.initialized)
	{
		rasterizer_text_cache_flush();
		bitmap_delete(hardware_character_cache.bitmap);
		hardware_character_cache.initialized = FALSE;
	}
	unlock_rasterizer_text_data();
}

/* ---------- private code */

static struct bitmap_data *hardware_character_cache_get_bitmap(void)
{
	return hardware_character_cache.initialized ? hardware_character_cache.bitmap : NULL;
}

static void hardware_character_cache_get_origin(short hardware_character_index, short *x0, short *y0)
{
	struct hardware_character *hardware_character = &hardware_character_cache.characters[hardware_character_index];

	match_assert(THIS_FILE, 564, hardware_character_cache.initialized);
	match_assert(THIS_FILE, 565, hardware_character_index>=0 && hardware_character_index<MAXIMUM_HARDWARE_CHARACTERS);
	match_assert(THIS_FILE, 566, x0 && y0);

	*x0 = hardware_character->x0;
	*y0 = hardware_character->y0;
}

static void flush_hardware_character(struct hardware_character *hardware_character)
{
	match_assert(THIS_FILE, 577, hardware_character);

	if (hardware_character->character)
	{
		hardware_character->character->hardware_character_index = NONE;
		if ((short)hardware_character->character->pad == magic_number)
		{
			error(_error_log, "font cache overwrote character in use");
		}
	}
	hardware_character->character = NULL;
}

static void cache_hardware_format_character(struct font_header *font_header, struct font_character *font_character)
{
	match_assert(THIS_FILE, 600, hardware_character_cache.initialized);

	if (font_character->hardware_character_index != NONE)
	{
		match_assert(THIS_FILE, 604, font_character->hardware_character_index>=0 && font_character->hardware_character_index<MAXIMUM_HARDWARE_CHARACTERS);
		match_assert(THIS_FILE, 605, font_character==hardware_character_cache.characters[font_character->hardware_character_index].character);
	}
	else
	{
		match_assert(THIS_FILE, 612, font_character->bitmap_width<=HARDWARE_CHARACTER_CACHE_BITMAP_WIDTH);
		match_assert(THIS_FILE, 613, font_character->bitmap_height<=HARDWARE_CHARACTER_CACHE_BITMAP_HEIGHT);

		font_character->pad = magic_number;

		if (hardware_character_cache.x0 + font_character->bitmap_width > HARDWARE_CHARACTER_CACHE_BITMAP_WIDTH)
		{
			hardware_character_cache.x0 = 0;
			hardware_character_cache.y0 += hardware_character_cache.maximum_character_height;
			hardware_character_cache.maximum_character_height = 0;
		}

		if (hardware_character_cache.y0 + font_character->bitmap_height > HARDWARE_CHARACTER_CACHE_BITMAP_HEIGHT)
		{
			hardware_character_cache.y0 = 0;
			hardware_character_cache.x0 = 0;
			hardware_character_cache.maximum_character_height = 0;

			for (; hardware_character_cache.read_index != hardware_character_cache.write_index; hardware_character_cache.read_index = (hardware_character_cache.read_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK)
			{
				struct hardware_character *read_character = &hardware_character_cache.characters[hardware_character_cache.read_index];

				if (read_character->y0 > 0)
				{
					flush_hardware_character(read_character);
				}
				else
				{
					break;
				}
			}
		}

		if (font_character->bitmap_height > hardware_character_cache.maximum_character_height)
		{
			short y0 = hardware_character_cache.y0 + hardware_character_cache.maximum_character_height;
			short y1 = hardware_character_cache.y0 + font_character->bitmap_height;

			for (; hardware_character_cache.read_index != hardware_character_cache.write_index; hardware_character_cache.read_index = (hardware_character_cache.read_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK)
			{
				struct hardware_character *read_character = &hardware_character_cache.characters[hardware_character_cache.read_index];

				if (read_character->y0 >= y0 && read_character->y0 < y1)
				{
					flush_hardware_character(read_character);
				}
				else
				{
					break;
				}
			}
			hardware_character_cache.maximum_character_height = font_character->bitmap_height;
		}

		{
			short next_write_index = (hardware_character_cache.write_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK;

			if (next_write_index == hardware_character_cache.read_index)
			{
				flush_hardware_character(&hardware_character_cache.characters[hardware_character_cache.read_index]);
				hardware_character_cache.read_index = (hardware_character_cache.read_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK;
			}
		}

		{
			struct hardware_character *hardware_character;
			unsigned char const *pixels;
			short y;

			font_character->hardware_character_index = hardware_character_cache.write_index;
			hardware_character = &hardware_character_cache.characters[hardware_character_cache.write_index];
			hardware_character->character = font_character;
			hardware_character->x0 = hardware_character_cache.x0;
			hardware_character->y0 = hardware_character_cache.y0;

			pixels = (unsigned char const *)font_header->pixels.address + font_character->pixels_offset;
			for (y = 0; y < font_character->bitmap_height; y++)
			{
				unsigned short *destination = bitmap_2d_address(hardware_character_cache.bitmap, hardware_character->x0, (short)(hardware_character->y0 + y), 0);
				short x;

				for (x = 0; x < font_character->bitmap_width; x++)
				{
					*destination++ = (*pixels++ << 8) | 0x0FFF;
				}
			}

			rasterizer_bitmap_changed(hardware_character_cache.bitmap);
			hardware_character_cache.x0 += font_character->bitmap_width;
			hardware_character_cache.write_index = (hardware_character_cache.write_index + 1) & MAXIMUM_HARDWARE_CHARACTER_MASK;
		}
	}
}

static void rasterizer_draw_character(struct parse_string_state *parse_state, struct font_header *font_header, struct font_character *font_character, unsigned long color, short x0, short y0, short x, short y, short dx, short dy)
{
	cache_hardware_format_character(font_header, font_character);
	if ((unsigned short)font_character->hardware_character_index != 0xFFFF)
	{
		struct dynamic_screen_vertex vertices[4];
		short cache_bitmap_x0;
		short cache_bitmap_y0;

		hardware_character_cache_get_origin(font_character->hardware_character_index, &cache_bitmap_x0, &cache_bitmap_y0);
		cache_bitmap_x0 += x;
		cache_bitmap_y0 += y;
		vertices[0].color = vertices[1].color = vertices[2].color = vertices[3].color = color;
		vertices[0].position.x = vertices[3].position.x = x0;
		vertices[1].position.x = vertices[2].position.x = x0 + dx;
		vertices[0].position.y = vertices[1].position.y = y0;
		vertices[2].position.y = vertices[3].position.y = y0 + dy;
		vertices[0].texcoord.x = vertices[3].texcoord.x = cache_bitmap_x0;
		vertices[1].texcoord.x = vertices[2].texcoord.x = cache_bitmap_x0 + dx;
		vertices[0].texcoord.y = vertices[1].texcoord.y = cache_bitmap_y0;
		vertices[2].texcoord.y = vertices[3].texcoord.y = cache_bitmap_y0 + dy;
		rasterizer_text_draw_character(vertices);
	}
}

static void rasterizer_draw_character_with_dropshadow(struct parse_string_state *parse_state, struct font_header *font_header, struct font_character *font_character, unsigned long color, short x0, short y0, short x, short y, short dx, short dy)
{
	cache_hardware_format_character(font_header, font_character);
	if (font_character->hardware_character_index != NONE)
	{
		struct dynamic_screen_vertex vertices[4];
		short cache_bitmap_x0;
		short cache_bitmap_y0;
		real_vector2d shadow_offset;
		unsigned long shadow_color;
		boolean shadow;

		shadow_offset.i = 1.0f;
		shadow_offset.j = 1.0f;
		shadow_color = global_shadow_color ? global_shadow_color : color & 0xFF000000;
		shadow = TRUE;

		for (;;)
		{
			hardware_character_cache_get_origin(font_character->hardware_character_index, &cache_bitmap_x0, &cache_bitmap_y0);
			cache_bitmap_x0 += x;
			cache_bitmap_y0 += y;

			vertices[0].color = vertices[1].color = vertices[2].color = vertices[3].color = shadow ? shadow_color : color;
			vertices[0].position.x = vertices[3].position.x = x0 + shadow_offset.i;
			vertices[1].position.x = vertices[2].position.x = x0 + dx + shadow_offset.i;
			vertices[0].position.y = vertices[1].position.y = y0 + shadow_offset.j;
			vertices[2].position.y = vertices[3].position.y = y0 + dy + shadow_offset.j;
			vertices[0].texcoord.x = vertices[3].texcoord.x = cache_bitmap_x0;
			vertices[1].texcoord.x = vertices[2].texcoord.x = cache_bitmap_x0 + dx;
			vertices[0].texcoord.y = vertices[1].texcoord.y = cache_bitmap_y0;
			vertices[2].texcoord.y = vertices[3].texcoord.y = cache_bitmap_y0 + dy;
			rasterizer_text_draw_character(vertices);

			if (!shadow)
			{
				break;
			}
			shadow = FALSE;
			shadow_offset.i = shadow_offset.j = 0.0f;
		}
	}
}

/* ---------- public code */

void rasterizer_draw_string(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, char const *string)
{
	lock_rasterizer_text_data();
	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		struct bitmap_data *bitmap;

		magic_number++;
		match_assert(THIS_FILE, 174, string);

		bitmap = hardware_character_cache_get_bitmap();
		if (bitmap && string[0])
		{
			struct rasterizer_dynamic_screen_geometry_parameters parameters;
			rectangle2d adjusted_bounds;
			rectangle2d clipped_bounds;
			long length = csstrlen(string);
			boolean dropshadow = TRUE;

			if (!bounds)
			{
				adjusted_bounds = render.camera.window_bounds;
				offset_rectangle2d(&adjusted_bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			}
			else
			{
				adjusted_bounds = *bounds;
			}

			if (!clip)
			{
				clipped_bounds = render.camera.viewport_bounds;
				offset_rectangle2d(&clipped_bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			}
			else
			{
				set_rectangle2d(&clipped_bounds,
					FLOOR(clip->x0, 0),
					FLOOR(clip->y0, 0),
					MIN(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0, clip->x1),
					MIN(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0, clip->y1));
			}

			csmemset(&parameters, 0, sizeof(parameters));
			parameters.map_texture_scale[0].i = 1.0f / bitmap->width;
			parameters.map_texture_scale[0].j = 1.0f / bitmap->height;
			parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
			parameters.meter_parameters = NULL;
			parameters.point_sampled = FALSE;
			parameters.framebuffer_blend_function = 0;
			parameters.map[0] = bitmap;

			rasterizer_text_begin(&parameters);
			draw_string(dropshadow ? rasterizer_draw_character_with_dropshadow : rasterizer_draw_character, &adjusted_bounds, cursor_reference, &clipped_bounds, height_adjust, string);
			rasterizer_text_end();
		}
	}
	unlock_rasterizer_text_data();
}

void rasterizer_draw_unicode_string(rectangle2d const *bounds, rectangle2d const *clip, point2d *cursor_reference, short height_adjust, unsigned short const *string)
{
	lock_rasterizer_text_data();
	if (rasterizer_debug_options.draw_dynamic_screen_geometry && global_window_parameters.rasterizer_target == _rasterizer_target_render_primary)
	{
		struct bitmap_data *bitmap;

		magic_number++;
		match_assert(THIS_FILE, 298, string);

		bitmap = hardware_character_cache_get_bitmap();
		if (bitmap && string[0])
		{
			struct rasterizer_dynamic_screen_geometry_parameters parameters;
			rectangle2d adjusted_bounds;
			rectangle2d clipped_bounds;
			long length = ustrlen(string);
			boolean dropshadow = TRUE;

			if (!bounds)
			{
				adjusted_bounds = render.camera.window_bounds;
				offset_rectangle2d(&adjusted_bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			}
			else
			{
				adjusted_bounds = *bounds;
			}

			if (!clip)
			{
				clipped_bounds = render.camera.viewport_bounds;
				offset_rectangle2d(&clipped_bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			}
			else
			{
				set_rectangle2d(&clipped_bounds,
					FLOOR(clip->x0, 0),
					FLOOR(clip->y0, 0),
					MIN(render.camera.viewport_bounds.x1 - render.camera.viewport_bounds.x0, clip->x1),
					MIN(render.camera.viewport_bounds.y1 - render.camera.viewport_bounds.y0, clip->y1));
			}

			csmemset(&parameters, 0, sizeof(parameters));
			parameters.map_texture_scale[0].i = 1.0f / bitmap->width;
			parameters.map_texture_scale[0].j = 1.0f / bitmap->height;
			parameters.map_scale[0].i = parameters.map_scale[0].j = 1.0f;
			parameters.meter_parameters = NULL;
			parameters.point_sampled = FALSE;
			parameters.framebuffer_blend_function = 0;
			parameters.map[0] = bitmap;

			rasterizer_text_begin(&parameters);
			draw_unicode_string(dropshadow ? rasterizer_draw_character_with_dropshadow : rasterizer_draw_character, &adjusted_bounds, cursor_reference, &clipped_bounds, height_adjust, string);
			rasterizer_text_end();
		}
	}
	unlock_rasterizer_text_data();
}
