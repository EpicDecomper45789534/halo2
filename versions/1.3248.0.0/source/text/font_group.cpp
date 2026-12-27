#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/async.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "interface/damaged_media.h"
#include "main/game_preferences.h"
#include "memory/static_arrays.h"
#include "tag_files/files.h"
#include "text/font_cache.h"
#include "text/font_fallback.h"
#include "text/font_group.h"

#include "cseries/system_headers.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\text\\font_group.cpp"

enum
{
	k_maximum_font_name = 31,
	k_maximum_font_table_size = 2048,
	k_font_file_public_header_offset = 0x200,
	k_default_font_line_height_pixels = 10
};

/* A pixel has 12 bits of color, and an alpha of which only the upper 3 bits are kept. */
enum
{
	k_font_pixel_color_mask = 0xFFF,
	k_font_pixel_alpha_shift = 13,
	k_font_pixel_alpha_mask = 0x7,
	k_font_pixel_transparent = 0x0,
	k_font_pixel_opaque = 0x7
};

/* The upper 2 bits of a packed byte. */
enum e_font_character_pack_mode
{
	/* The lower 6 bits are the length of the run. A transparent run of no length is a new color. */
	_font_character_pack_rle_0 = 0,
	_font_character_pack_rle_1,

	/* a pixel, and a short run after it */
	_font_character_pack_single,

	/* two pixels */
	_font_character_pack_double,

	k_font_character_pack_mode_shift = 6,
	k_font_character_pack_mode_mask = 0x3,
	k_font_character_pack_run_length_mask = 0x3F
};

/* The run after a single pixel: its length and its alpha. */
enum e_pack_single_extra
{
	_pack_single_extra_normal = 0,
	_pack_single_extra_4_7,
	_pack_single_extra_3_7,
	_pack_single_extra_2_7,
	_pack_single_extra_5_0,
	_pack_single_extra_4_0,
	_pack_single_extra_3_0,
	_pack_single_extra_2_0
};

/* ---------- types */

struct s_font_header_global
{
	s_font_header public_header;
	s_file_handle file;
	bool volatile loading_finished;
	bool volatile loading_started;
	long task_id;
};

struct font_load_task
{
	e_font_index font;
	long unused;
	char filename[k_maximum_font_name + 1];
	long unused2[2];
};

/* ---------- prototypes */

e_async_completion font_load_callback(s_async_task *in_task);
s_font_header const *font_get_header_internal(e_font_index internal_index);

/* ---------- globals */

char const *k_hard_drive_font_directory = "maps\\fonts\\";
char const *k_dvd_font_directory = "maps\\fonts\\";

static e_language g_font_table_language = _language_invalid;
static e_font_index g_font_indices[k_public_font_id_count];
static s_font_header_global font_header_globals[k_maximum_font_index_count];
static bool g_fonts_initialized;

/* ---------- code */

void font_initialize_emergancy(void)
{
	font_cache_flush();

	for (long font = 0; font < NUMBEROF(g_font_indices); font++)
	{
		g_font_indices[font] = _font_index_fallback;
	}
}

/* the fonts are read where they are */

e_async_completion font_load_callback(s_async_task *in_task);

s_font_header const *font_get_header(e_font_id font)
{
	e_font_index internal_index = g_font_indices[font];
	s_font_header const *header = font_get_header_internal(internal_index);

	return header;
}

s_font_header const *font_get_header_internal(e_font_index internal_index)
{
	s_font_header_global *font_header_global = &font_header_globals[internal_index];
	s_font_header const *header = NULL;

	if (internal_index >= 0 && internal_index < k_maximum_font_index_count)
	{
		if (font_header_global->loading_finished || font_header_global->loading_started)
		{
			if (!font_header_global->loading_finished)
			{
				async_task_change_priority(font_header_global->task_id, _async_priority_blocking_generic);
				async_yield_until_done_attributed(&font_header_global->loading_finished, false, _yield_for_font_cache);
			}
			header = &font_header_global->public_header;
		}
	}
	else if (internal_index == _font_index_fallback)
	{
		header = k_fallback_font_header;
	}

	return header;
}

long font_get_line_height(e_font_id font)
{
	s_font_header const *header = font_get_header(font);
	long line_height = k_default_font_line_height_pixels;

	if (header)
	{
		line_height = header->ascending_height + header->descending_height + header->leading_height;
	}

	return line_height;
}

/* Returns the packed size. With no destination it only measures. */

/* Returns the count of pixels. With no destination it only counts. */

e_font_index font_get_font_index(e_font_id font)
{
	e_font_index internal_index = g_font_indices[font];

	return internal_index;
}

void font_invalidate_cached_fonts(void)
{
	if (global_preferences_get_last_font_language() != _language_invalid)
	{
		global_preferences_set_last_font_language(_language_invalid);
		global_preferences_flush();
	}
}
