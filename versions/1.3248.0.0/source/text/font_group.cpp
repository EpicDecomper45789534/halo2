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
word decode_pixel(word pen_color, byte quantized_pixel);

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

short font_get_kerning_pair_offset(s_font_header const *header, unsigned long first_character, unsigned long second_character)
{
	short offset = 0;

	if (header && first_character && second_character &&
		first_character <= k_font_maximum_kerned_character && second_character <= k_font_maximum_kerned_character &&
		BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 650, header->character_has_kerning_pair), first_character))
	{
		long kerning_pair_index = 0;

		do
		{
			if (header->kerning_pairs[kerning_pair_index].first_character < first_character)
			{
				kerning_pair_index++;
			}
			else
			{
				if (header->kerning_pairs[kerning_pair_index].first_character == first_character)
				{
					do
					{
						if (header->kerning_pairs[kerning_pair_index].second_character < second_character)
						{
							kerning_pair_index++;
						}
						else
						{
							if (header->kerning_pairs[kerning_pair_index].second_character == second_character)
							{
								offset = header->kerning_pairs[kerning_pair_index].offset;
							}
							break;
						}
					} while (kerning_pair_index < header->kerning_pair_count && header->kerning_pairs[kerning_pair_index].first_character == first_character);
				}
				break;
			}
		} while (kerning_pair_index < header->kerning_pair_count);
	}

	return offset;
}

/* Returns the packed size. With no destination it only measures. */

/* Returns the count of pixels. With no destination it only counts. */
long font_unpack_character_pixels(long size, void *in_src, word *in_dst)
{
	long bytes_remaining = size;
	long unpacked_size = 0;
	byte *src = (byte *)in_src;
	word *dst = in_dst;
	word pen_color = k_font_pixel_color_mask;

	while (bytes_remaining > 0)
	{
		long run_length = 0;
		word run_value = 0;
		long bytes_decoded = 0;
		e_font_character_pack_mode pack_mode = (e_font_character_pack_mode)((*src >> k_font_character_pack_mode_shift) & k_font_character_pack_mode_mask);
		e_pack_single_extra extra;

		switch (pack_mode)
		{
		case _font_character_pack_rle_0:
		case _font_character_pack_rle_1:
			if ((run_length = *src & k_font_character_pack_run_length_mask) == 0 && pack_mode == _font_character_pack_rle_0)
			{
				word src_hi = src[1] << 8;
				word src_low = src[2];

				pen_color = (src_hi | src_low) & k_font_pixel_color_mask;
				if (dst)
				{
					*dst++ = src_hi | src_low;
				}
				unpacked_size++;
				bytes_decoded = 3;
			}
			else
			{
				if (dst)
				{
					run_value = decode_pixel(pen_color, pack_mode == _font_character_pack_rle_0 ? k_font_pixel_transparent : k_font_pixel_opaque);
					for (long index = 0; index < run_length; index++)
					{
						dst[index] = run_value;
					}
					dst += run_length;
				}
				unpacked_size += run_length;
				bytes_decoded = 1;
			}
			break;

		case _font_character_pack_double:
			if (dst)
			{
				*dst++ = decode_pixel(pen_color, (*src >> 3) & k_font_pixel_alpha_mask);
				*dst++ = decode_pixel(pen_color, *src & k_font_pixel_alpha_mask);
			}
			unpacked_size += 2;
			bytes_decoded = 1;
			break;

		case _font_character_pack_single:
			if (dst)
			{
				*dst++ = decode_pixel(pen_color, (*src >> 3) & k_font_pixel_alpha_mask);
			}
			unpacked_size++;

			extra = (e_pack_single_extra)(*src & 0x7);
			switch (extra)
			{
			case _pack_single_extra_normal:
				run_length = 0;
				break;
			case _pack_single_extra_5_0:
				run_length = 5;
				run_value = decode_pixel(pen_color, k_font_pixel_transparent);
				break;
			case _pack_single_extra_4_7:
				run_length = 4;
				run_value = decode_pixel(pen_color, k_font_pixel_opaque);
				break;
			case _pack_single_extra_2_0:
				run_length = 2;
				run_value = decode_pixel(pen_color, k_font_pixel_transparent);
				break;
			case _pack_single_extra_2_7:
				run_length = 2;
				run_value = decode_pixel(pen_color, k_font_pixel_opaque);
				break;
			case _pack_single_extra_3_0:
				run_length = 3;
				run_value = decode_pixel(pen_color, k_font_pixel_transparent);
				break;
			case _pack_single_extra_3_7:
				run_length = 3;
				run_value = decode_pixel(pen_color, k_font_pixel_opaque);
				break;
			case _pack_single_extra_4_0:
				run_length = 4;
				run_value = decode_pixel(pen_color, k_font_pixel_transparent);
				break;
			default:
				match_unreachable(THIS_FILE, 1091);
				break;
			}

			if (run_length != 0 && dst)
			{
				for (long index = 0; index < run_length; index++)
				{
					dst[index] = run_value;
				}
				dst += run_length;
			}
			unpacked_size += run_length;
			bytes_decoded = 1;
			break;

		default:
			match_unreachable(THIS_FILE, 1112);
		}

		bytes_remaining -= bytes_decoded;
		src += bytes_decoded;
	}

	if (dst)
	{
		match_assert(THIS_FILE, 1121, unpacked_size == (dst - in_dst));
	}

	return unpacked_size;
}

word decode_pixel(word pen_color, byte quantized_pixel)
{
	long pixel = quantized_pixel;
	word result = (pixel << k_font_pixel_alpha_shift) | ((pixel & 1) << (k_font_pixel_alpha_shift - 1)) | pen_color;

	match_assert(THIS_FILE, 754, quantized_pixel <= 0x7);

	return result;
}

e_font_index font_get_font_index(e_font_id font)
{
	e_font_index internal_index = g_font_indices[font];

	return internal_index;
}

s_file_handle font_index_get_file(e_font_index font_index)
{
	s_file_handle result;
	s_font_header const *header = font_get_header_internal(font_index);

	invalidate_file_handle(&result);
	if (header)
	{
		match_assert(THIS_FILE, 1145, IN_RANGE(font_index, 0, k_maximum_font_index_count-1));
		result = font_header_globals[font_index].file;
	}

	return result;
}

void font_invalidate_cached_fonts(void)
{
	if (global_preferences_get_last_font_language() != _language_invalid)
	{
		global_preferences_set_last_font_language(_language_invalid);
		global_preferences_flush();
	}
}

void font_header_validate(s_font_header *header)
{
	match_assert(THIS_FILE, 1178, k_font_version == header->version);
	match_assert(THIS_FILE, 1179, header->total_packed_character_size > 0);
	match_assert(THIS_FILE, 1180, header->total_packed_character_size < (128 * MEG));

	match_assert(THIS_FILE, 1182, header->character_count > 0);
	match_assert(THIS_FILE, 1183, header->character_count < (1 * MEG));
}
