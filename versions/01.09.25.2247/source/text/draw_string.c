/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "bitmaps/bitmaps.h"
#include "interface/interface.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/international_strings.h"
#include "text/text_group.h"

#include <ctype.h>
#include <limits.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\text\\draw_string.c"

enum
{
	_interface_tag_string_list_localization = 10
};

enum
{
	_string_localization_language_code = 0,
	_string_localization_cannot_end = 4,
	_string_localization_double_byte_cannot_end,
	_string_localization_cannot_begin,
	_string_localization_text_strings
};

enum
{
	NUMBER_OF_TEXT_STRINGS = 1
};

enum
{
	_parsed_end_of_string = 0,
	_parsed_end_of_line,
	_parsed_end_of_word,
	_parsed_end_of_column,
	_parsed_justification_change,
	_parsed_ignored,
	_parsed_character,
	_parsed_style_change
};

/* ---------- macros */

#define REAL_ARGB_COLOR_TO_PIXEL32(color) \
	(((((((unsigned long)(255.0f * (color)->alpha) << 8) | \
	(unsigned long)(255.0f * (color)->red)) << 8) | \
	(unsigned long)(255.0f * (color)->green)) << 8) | \
	(unsigned long)(255.0f * (color)->blue))

/* ---------- types */

struct font_drawing_globals
{
	long string_list_index;
	long current_font_index;
	unsigned long current_flags;
	short current_style;
	short current_justification;
	real_argb_color current_color;
	short tab_stop_count;
	short tab_stops[MAXIMUM_NUMBER_OF_TAB_STOPS];
	short highlight_start_index;
	short highlight_stop_index;
	short initial_indent;
	short paragraph_indent;
};

struct text_bounds_globals
{
	rectangle2d bounds;
	struct font_header *font_header;
};

struct text_pick_globals
{
	point2d point;
	short result;
	short distance;
	short last_string_index;
};

struct draw_character_software_globals
{
	struct bitmap_data *bitmap;
	short bytes_per_pixel_shift;
};

/* ---------- prototypes */

static void text_bounds_draw_character(struct parse_string_state *parse_state, struct font_header *font_header, struct font_character *character, unsigned long color, short x0, short y0, short x, short y, short dx, short dy);
static void text_pick_draw_character(struct parse_string_state *parse_state, struct font_header *font_header, struct font_character *character, unsigned long color, short x0, short y0, short x, short y, short dx, short dy);
static void bitmap_draw_character(struct parse_string_state *parse_state, struct font_header *font_header, struct font_character *character, unsigned long color, short x0, short y0, short x, short y, short dx, short dy);
static struct font_header *styled_font_get(long font_index, short style);
static void parse_string_new(struct parse_string_state *state, char const *string, long base_font_index, short style, short justification, real_argb_color const *color);
static short parse_string(struct parse_string_state *state);
static short parse_unicode_string(struct parse_string_state *state);
static void draw_string_partial(draw_character_proc draw_character, point2d *cursor, rectangle2d const *bounds, rectangle2d const *clip, unsigned long color, char const *string, short string_index, short string_length);
static void draw_unicode_string_partial(draw_character_proc draw_character, point2d *cursor, rectangle2d const *bounds, rectangle2d const *clip, unsigned long color, unsigned short const *string, short string_index, short string_length);

/* ---------- globals */

static struct font_drawing_globals font_drawing_globals;
static struct text_bounds_globals text_bounds_globals;
static struct text_pick_globals text_pick_globals;
static struct draw_character_software_globals draw_character_software_globals;

/* ---------- code */

void draw_string_initialize(
	void)
{
}

void draw_string_initialize_for_new_map(
	void)
{
	font_drawing_globals.string_list_index = interface_get_tag_index(_interface_tag_string_list_localization);
	if (font_drawing_globals.string_list_index != NONE)
	{
		set_language_code((short)atoi(string_list_get_string(font_drawing_globals.string_list_index, _string_localization_language_code)));

		font_drawing_globals.current_font_index = NONE;
		font_drawing_globals.tab_stop_count = 0;
		font_drawing_globals.current_flags = 0;
		font_drawing_globals.current_justification = _text_justification_left;
		font_drawing_globals.initial_indent = 0;
		font_drawing_globals.paragraph_indent = 0;
	}
	else
	{
		error(0, "internal string localization tag is missing.");
	}
}

void draw_string_dispose_from_old_map(
	void)
{
	font_drawing_globals.string_list_index = NONE;
}

void draw_string_dispose(
	void)
{
}

static void text_bounds_draw_character(
	struct parse_string_state *parse_state,
	struct font_header *font_header,
	struct font_character *character,
	unsigned long color,
	short x0,
	short y0,
	short x,
	short y,
	short dx,
	short dy)
{
	short x1 = x0 + dx;
	short y1 = y0 + dy;

	if (x0 < text_bounds_globals.bounds.x0)
	{
		text_bounds_globals.bounds.x0 = x0;
	}
	if (y0 < text_bounds_globals.bounds.y0)
	{
		text_bounds_globals.bounds.y0 = y0;
	}
	if (x1 > text_bounds_globals.bounds.x1)
	{
		text_bounds_globals.bounds.x1 = x1;
	}
	if (y1 > text_bounds_globals.bounds.y1)
	{
		text_bounds_globals.bounds.y1 = y1;
	}
	text_bounds_globals.font_header = font_header;
}

static void text_pick_draw_character(
	struct parse_string_state *parse_state,
	struct font_header *font_header,
	struct font_character *character,
	unsigned long color,
	short x0,
	short y0,
	short x,
	short y,
	short dx,
	short dy)
{
	short x1 = x0 + dx;
	short y1 = y0 + dy;
	short left = x0 - text_pick_globals.point.x;
	short right = x1 - text_pick_globals.point.x;
	short top = y0 - text_pick_globals.point.y;
	short bottom = y1 - text_pick_globals.point.y;
	short distance;

	left = ABS(left);
	right = ABS(right);
	top = ABS(top);
	bottom = ABS(bottom);

	distance = MAX(left, right);
	distance = MAX(distance, top);
	distance = MAX(distance, bottom);

	if (distance < text_pick_globals.distance)
	{
		text_pick_globals.distance = distance;
		if (text_pick_globals.point.x - x0 < (x1 - x0) >> 1)
		{
			text_pick_globals.result = text_pick_globals.last_string_index;
		}
		else
		{
			text_pick_globals.result = parse_state->string_index;
		}
	}
	text_pick_globals.last_string_index = parse_state->string_index;
}

char *draw_string_get_string(
	short index)
{
	match_assert(THIS_FILE, 341, index>=0 && index<NUMBER_OF_TEXT_STRINGS);

	return string_list_get_string(font_drawing_globals.string_list_index, index + _string_localization_text_strings);
}

void draw_string_set_tab_stops(
	short const *tab_stops,
	short count)
{
	match_assert(THIS_FILE, 350, count>=0 && count<MAXIMUM_NUMBER_OF_TAB_STOPS);

	font_drawing_globals.tab_stop_count = MIN(count, MAXIMUM_NUMBER_OF_TAB_STOPS);
	if (font_drawing_globals.tab_stop_count > 0)
	{
		csmemcpy(font_drawing_globals.tab_stops, tab_stops, font_drawing_globals.tab_stop_count * sizeof(short));
	}
}

void draw_string_set_indents(
	short initial_indent,
	short paragraph_indent)
{
	match_assert(THIS_FILE, 366, initial_indent>=0);
	match_assert(THIS_FILE, 367, paragraph_indent>=0);

	font_drawing_globals.initial_indent = initial_indent;
	font_drawing_globals.paragraph_indent = paragraph_indent;
}

void draw_string_set_color(
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 378, color);
	match_assert(THIS_FILE, 379, (color->alpha >= 0.f) && (color->alpha <= 1.f));
	match_assert(THIS_FILE, 380, (color->red >= 0.f) && (color->red <= 1.f));
	match_assert(THIS_FILE, 381, (color->green >= 0.f) && (color->green <= 1.f));
	match_assert(THIS_FILE, 382, (color->blue >= 0.f) && (color->blue <= 1.f));

	font_drawing_globals.current_color = *color;
}

void draw_string_get_color(
	real_argb_color *color)
{
	match_assert(THIS_FILE, 392, color);

	*color = font_drawing_globals.current_color;
}

void draw_string_set_font(
	long font_index)
{
	tag_get(FONT_TAG, font_index);
	font_drawing_globals.current_font_index = font_index;
}

void draw_string_set_format(
	short style,
	short justification,
	unsigned long flags)
{
	match_assert(THIS_FILE, 410, VALID_FLAGS(flags, NUMBER_OF_TEXT_FLAGS));
	match_assert(THIS_FILE, 411, style==_text_style_plain || (style>=0 && style<NUMBER_OF_TEXT_STYLES));
	match_assert(THIS_FILE, 412, justification>=0 && justification<NUMBER_OF_TEXT_JUSTIFICATIONS);

	font_drawing_globals.current_style = style;
	font_drawing_globals.current_justification = justification;
	font_drawing_globals.current_flags = flags;
}

void draw_string_set_draw_mode(
	long font_index,
	short style,
	short justification,
	unsigned long flags,
	real_argb_color const *color)
{
	draw_string_set_font(font_index);
	draw_string_set_color(color);
	draw_string_set_format(style, justification, flags);
}

void draw_string_set_highlight(
	short start_index,
	short stop_index)
{
	font_drawing_globals.highlight_start_index = start_index;
	font_drawing_globals.highlight_stop_index = stop_index;
}

static void bitmap_draw_character(
	struct parse_string_state *parse_state,
	struct font_header *font_header,
	struct font_character *character,
	unsigned long color,
	short x0,
	short y0,
	short x,
	short y,
	short dx,
	short dy)
{
	unsigned char *pixels = (unsigned char *)font_header->pixels.address + character->pixels_offset;
	short format = draw_character_software_globals.bitmap->format;
	unsigned short alpha = (unsigned short)(color >> 24);
	unsigned short color16;
	short row;

	if (format == _bitmap_format_r5g6b5)
	{
		color16 = (unsigned short)(((((color >> 16) & 0xfff8) << 5 | ((color >> 8) & 0xfc)) << 3) | ((color >> 3) & 0x1f));
	}

	for (row = 0; row < dy; row++, y++, y0++)
	{
		long pitch = draw_character_software_globals.bitmap->width * bitmap_format_get_bits_per_pixel(draw_character_software_globals.bitmap->format) / 8;
		unsigned char *destination = (unsigned char *)draw_character_software_globals.bitmap->base_address +
			((long)x0 << draw_character_software_globals.bytes_per_pixel_shift) + y0 * pitch;
		unsigned char *source = pixels + character->bitmap_width * y + x;
		short column;

		match_assert(THIS_FILE, 486, y0>=0 && y0<=draw_character_software_globals.bitmap->height);
		match_assert(THIS_FILE, 487, x0>=0 && x0+dx<=draw_character_software_globals.bitmap->width);

		switch (format)
		{
		case _bitmap_format_a8:
		case _bitmap_format_y8:
		case _bitmap_format_ay8:
			for (column = 0; column < dx; column++)
			{
				short source_alpha = *source;

				if (source_alpha)
				{
					unsigned char destination_alpha = *destination;
					short value = (short)((source_alpha * (short)alpha) >> 8);

					*destination = MIN(value, destination_alpha);
				}
				source++;
				destination++;
			}
			break;

		case _bitmap_format_r5g6b5:
			for (column = 0; column < dx; column++)
			{
				unsigned char source_alpha = *source;

				if (source_alpha)
				{
					unsigned short destination_color = *(unsigned short *)destination;
					short value = (short)((source_alpha * (short)alpha) >> 8);
					short inverse = 0xff - value;

					*(unsigned short *)destination = (unsigned short)(
						((((color16 & 0x7ff) * value + (destination_color & 0x7ff) * inverse) >> 8) & 0x7e0) |
						((((color16 & 0x1f) * value + (destination_color & 0x1f) * inverse) >> 8) & 0x1f) |
						(((color16 * value + destination_color * inverse) >> 8) & 0xf800));
				}
				source++;
				destination += 2;
			}
			break;

		case _bitmap_format_a8r8g8b8:
			for (column = 0; column < dx; column++)
			{
				short source_alpha = *source;

				if (source_alpha)
				{
					unsigned long destination_color = *(unsigned long *)destination;
					short value = (short)((source_alpha * (short)alpha) >> 8);
					short inverse = 0xff - value;
					unsigned long new_alpha = MAX((unsigned long)value, destination_color >> 24);

					*(unsigned long *)destination = (new_alpha << 24) |
						(((((color >> 16) & 0xff) * value & 0xffffff00) + (((destination_color >> 16) & 0xff) * inverse & 0xffffff00)) << 8) |
						((((color >> 8) & 0xff) * value & 0xffffff00) + (((destination_color >> 8) & 0xff) * inverse & 0xffffff00)) |
						((((color & 0xff) * value) >> 8) + (((destination_color & 0xff) * inverse) >> 8));
				}
				source++;
				destination += 4;
			}
			break;

		default:
			match_vassert(THIS_FILE, 556, FALSE, "### ERROR unsupported bitmap format");
		}
	}
}

void draw_string(
	draw_character_proc draw_character,
	rectangle2d const *bounds,
	point2d *cursor_reference,
	rectangle2d const *clip,
	short height_adjust,
	char const *string)
{
	struct parse_string_state parse_state;
	point2d cursor;
	short tab_stop_index = 0;
	short line_count = 0;
	short tab_stop_line_count = 0;
	short maximum_tab_stop_line_count = 0;

	match_assert(THIS_FILE, 639, bounds);
	match_assert(THIS_FILE, 640, string);

	cursor.x = bounds->x0;
	cursor.y = bounds->y0;

	parse_string_new(&parse_state, (char const *)string, font_drawing_globals.current_font_index, font_drawing_globals.current_style,
		font_drawing_globals.current_justification, &font_drawing_globals.current_color);

	do
	{
		short line_length;
		short line_width = 0;
		short word_wrap_length = 0;
		short word_wrap_width;
		short last_parse_state_result = NONE;
		short justification = parse_state.justification;
		short string_index = parse_state.string_index;
		boolean done = FALSE;
		rectangle2d local_bounds = *bounds;

		if (font_drawing_globals.tab_stop_count > 0)
		{
			match_assert(THIS_FILE, 672, tab_stop_index>=0 && tab_stop_index<=font_drawing_globals.tab_stop_count);

			if (tab_stop_index)
			{
				local_bounds.x0 = font_drawing_globals.tab_stops[tab_stop_index - 1];
			}
			else if (line_count)
			{
				local_bounds.x0 += font_drawing_globals.paragraph_indent;
			}
			else
			{
				local_bounds.x0 += font_drawing_globals.initial_indent;
			}

			if (tab_stop_index < font_drawing_globals.tab_stop_count)
			{
				local_bounds.x1 = font_drawing_globals.tab_stops[tab_stop_index];
			}
		}
		else
		{
			if (line_count)
			{
				local_bounds.x0 += font_drawing_globals.paragraph_indent;
			}
			else
			{
				local_bounds.x0 += font_drawing_globals.initial_indent;
			}
		}

		cursor.x = local_bounds.x0 + parse_state.font_header->leading_width;
		cursor.y = local_bounds.y0 + parse_state.font_header->ascending_height + (line_count + tab_stop_line_count) *
			(parse_state.font_header->ascending_height + parse_state.font_header->descending_height + height_adjust + parse_state.font_header->leading_height);

		while (!done)
		{
			boolean wrap = FALSE;

			parse_string(&parse_state);
			if (parse_state.result == _parsed_end_of_word || parse_state.result == _parsed_character)
			{
				struct font_character *character = font_get_character_by_ascii_code(parse_state.font_header, parse_state.character);

				if (character)
				{
					if (parse_state.result != _parsed_end_of_word && last_parse_state_result == _parsed_end_of_word)
					{
						word_wrap_length = line_length;
						word_wrap_width = line_width;
					}

					if (cursor.x + character->bitmap_width + line_width < local_bounds.x1)
					{
						line_width += character->character_width;
					}
					else if (TEST_FLAG(font_drawing_globals.current_flags, _draw_text_wrap_horizontally_bit))
					{
						if (word_wrap_length > 0)
						{
							line_length = word_wrap_length;
							line_width = word_wrap_width;
							wrap = TRUE;
						}
						done = TRUE;
					}
				}
			}
			else
			{
				done = TRUE;
			}

			if (!wrap)
			{
				line_length = parse_state.string_index;
			}
			last_parse_state_result = parse_state.result;
		}

		switch (justification)
		{
		case _text_justification_center:
			cursor.x = local_bounds.x0 + ((rectangle2d_width(&local_bounds) - line_width) >> 1);
			break;

		case _text_justification_right:
			cursor.x = local_bounds.x0 + rectangle2d_width(&local_bounds) - line_width - parse_state.font_header->leading_width;
			break;
		}

		if (TEST_FLAG(font_drawing_globals.current_flags, _draw_text_wrap_vertically_bit) || cursor.y < local_bounds.y1)
		{
			draw_string_partial(draw_character, &cursor, &local_bounds, clip, parse_state.color, string, string_index, line_length);
		}
		parse_state.string_index = line_length;

		switch (parse_state.result)
		{
		case _parsed_end_of_word:
		case _parsed_character:
			tab_stop_line_count++;
			if (tab_stop_line_count > maximum_tab_stop_line_count)
			{
				maximum_tab_stop_line_count = tab_stop_line_count;
			}
			break;

		case _parsed_end_of_column:
			if (tab_stop_index < font_drawing_globals.tab_stop_count)
			{
				tab_stop_index++;
				tab_stop_line_count = 0;
			}
			break;

		case _parsed_justification_change:
			tab_stop_line_count = 0;
			break;

		case _parsed_end_of_line:
			tab_stop_index = 0;
			tab_stop_line_count = 0;
			line_count += maximum_tab_stop_line_count + 1;
			break;

		case _parsed_end_of_string:
		case _parsed_ignored:
			break;

		default:
			match_halt(THIS_FILE, 808);
		}
	}
	while (parse_state.result != _parsed_end_of_string);

	font_drawing_globals.highlight_start_index = font_drawing_globals.highlight_stop_index = 0;

	if (cursor_reference)
	{
		*cursor_reference = cursor;
	}
}

void draw_unicode_string(
	draw_character_proc draw_character,
	rectangle2d const *bounds,
	point2d *cursor_reference,
	rectangle2d const *clip,
	short height_adjust,
	unsigned short const *string)
{
	struct parse_string_state parse_state;
	point2d cursor;
	short tab_stop_index = 0;
	short line_count = 0;
	short tab_stop_line_count = 0;
	short maximum_tab_stop_line_count = 0;

	match_assert(THIS_FILE, 839, bounds);
	match_assert(THIS_FILE, 840, string);

	cursor.x = bounds->x0;
	cursor.y = bounds->y0;

	parse_string_new(&parse_state, (char const *)string, font_drawing_globals.current_font_index, font_drawing_globals.current_style,
		font_drawing_globals.current_justification, &font_drawing_globals.current_color);

	do
	{
		short line_length;
		short line_width = 0;
		short word_wrap_length = 0;
		short word_wrap_width;
		short last_parse_state_result = NONE;
		short justification = parse_state.justification;
		short string_index = parse_state.string_index;
		boolean done = FALSE;
		rectangle2d local_bounds = *bounds;

		if (font_drawing_globals.tab_stop_count > 0)
		{
			match_assert(THIS_FILE, 872, tab_stop_index>=0 && tab_stop_index<=font_drawing_globals.tab_stop_count);

			if (tab_stop_index)
			{
				local_bounds.x0 = font_drawing_globals.tab_stops[tab_stop_index - 1];
			}
			else if (line_count)
			{
				local_bounds.x0 += font_drawing_globals.paragraph_indent;
			}
			else
			{
				local_bounds.x0 += font_drawing_globals.initial_indent;
			}

			if (tab_stop_index < font_drawing_globals.tab_stop_count)
			{
				local_bounds.x1 = font_drawing_globals.tab_stops[tab_stop_index];
			}
		}
		else
		{
			if (line_count)
			{
				local_bounds.x0 += font_drawing_globals.paragraph_indent;
			}
			else
			{
				local_bounds.x0 += font_drawing_globals.initial_indent;
			}
		}

		cursor.x = local_bounds.x0 + parse_state.font_header->leading_width;
		cursor.y = local_bounds.y0 + parse_state.font_header->ascending_height + (line_count + tab_stop_line_count) *
			(parse_state.font_header->ascending_height + parse_state.font_header->descending_height + height_adjust + parse_state.font_header->leading_height);

		while (!done)
		{
			boolean wrap = FALSE;

			parse_unicode_string(&parse_state);
			if (parse_state.result == _parsed_end_of_word || parse_state.result == _parsed_character)
			{
				struct font_character *character = font_get_character_by_ascii_code(parse_state.font_header, parse_state.character);

				if (character)
				{
					if (parse_state.result != _parsed_end_of_word && last_parse_state_result == _parsed_end_of_word)
					{
						word_wrap_length = line_length;
						word_wrap_width = line_width;
					}

					if (character->bitmap_width + cursor.x + line_width < local_bounds.x1)
					{
						line_width += character->character_width;
					}
					else if (TEST_FLAG(font_drawing_globals.current_flags, _draw_text_wrap_horizontally_bit))
					{
						if (word_wrap_length > 0)
						{
							line_length = word_wrap_length;
							line_width = word_wrap_width;
							wrap = TRUE;
						}
						done = TRUE;
					}
				}
			}
			else
			{
				done = TRUE;
			}

			if (!wrap)
			{
				line_length = parse_state.string_index;
			}
			last_parse_state_result = parse_state.result;
		}

		switch (justification)
		{
		case _text_justification_center:
			cursor.x = local_bounds.x0 + ((rectangle2d_width(&local_bounds) - line_width) >> 1);
			break;

		case _text_justification_right:
			cursor.x = local_bounds.x0 + rectangle2d_width(&local_bounds) - line_width - parse_state.font_header->leading_width;
			break;
		}

		if (TEST_FLAG(font_drawing_globals.current_flags, _draw_text_wrap_vertically_bit) || cursor.y < local_bounds.y1)
		{
			draw_unicode_string_partial(draw_character, &cursor, &local_bounds, clip, parse_state.color, string, string_index, line_length);
		}
		parse_state.string_index = line_length;

		switch (parse_state.result)
		{
		case _parsed_end_of_word:
		case _parsed_character:
			tab_stop_line_count++;
			if (tab_stop_line_count > maximum_tab_stop_line_count)
			{
				maximum_tab_stop_line_count = tab_stop_line_count;
			}
			break;

		case _parsed_end_of_column:
			if (tab_stop_index < font_drawing_globals.tab_stop_count)
			{
				tab_stop_index++;
				tab_stop_line_count = 0;
			}
			break;

		case _parsed_justification_change:
			tab_stop_line_count = 0;
			break;

		case _parsed_end_of_line:
			tab_stop_index = 0;
			tab_stop_line_count = 0;
			line_count += maximum_tab_stop_line_count + 1;
			break;

		case _parsed_end_of_string:
		case _parsed_ignored:
			break;

		default:
			match_halt(THIS_FILE, 1008);
		}
	}
	while (parse_state.result != _parsed_end_of_string);

	font_drawing_globals.highlight_start_index = font_drawing_globals.highlight_stop_index = 0;

	if (cursor_reference)
	{
		*cursor_reference = cursor;
	}
}

void draw_string_compute_bounds(
	rectangle2d const *bounds,
	char const *string,
	rectangle2d *text_bounds,
	rectangle2d *cursor_bounds)
{
	point2d cursor;

	text_bounds_globals.bounds.x0 = text_bounds_globals.bounds.y0 = SHRT_MAX;
	text_bounds_globals.bounds.x1 = text_bounds_globals.bounds.y1 = SHRT_MIN;
	text_bounds_globals.font_header = styled_font_get(font_drawing_globals.current_font_index, font_drawing_globals.current_style);

	draw_string(text_bounds_draw_character, bounds, &cursor, NULL, 0, string);

	cursor_bounds->x0 = cursor.x;
	cursor_bounds->x1 = cursor.x + 1;
	cursor_bounds->y0 = cursor.y - text_bounds_globals.font_header->ascending_height;
	cursor_bounds->y1 = cursor.y + text_bounds_globals.font_header->descending_height;

	text_bounds->x0 = text_bounds_globals.bounds.x0;
	text_bounds->y0 = bounds->y0;
	text_bounds->x1 = text_bounds_globals.bounds.x1;
	text_bounds->y1 = cursor_bounds->y1;
}

void draw_unicode_string_compute_bounds(
	rectangle2d const *bounds,
	unsigned short const *string,
	rectangle2d *text_bounds,
	rectangle2d *cursor_bounds)
{
	point2d cursor;

	text_bounds_globals.bounds.x0 = text_bounds_globals.bounds.y0 = SHRT_MAX;
	text_bounds_globals.bounds.x1 = text_bounds_globals.bounds.y1 = SHRT_MIN;
	text_bounds_globals.font_header = styled_font_get(font_drawing_globals.current_font_index, font_drawing_globals.current_style);

	draw_unicode_string(text_bounds_draw_character, bounds, &cursor, NULL, 0, string);

	cursor_bounds->x0 = cursor.x;
	cursor_bounds->x1 = cursor.x + 1;
	cursor_bounds->y0 = cursor.y - text_bounds_globals.font_header->ascending_height;
	cursor_bounds->y1 = cursor.y + text_bounds_globals.font_header->descending_height;

	text_bounds->x0 = text_bounds_globals.bounds.x0;
	text_bounds->y0 = bounds->y0;
	text_bounds->x1 = text_bounds_globals.bounds.x1;
	text_bounds->y1 = cursor_bounds->y1;
}

short draw_string_pick(
	rectangle2d const *bounds,
	char const *string,
	point2d const *point)
{
	text_pick_globals.point = *point;
	text_pick_globals.result = 0;
	text_pick_globals.last_string_index = 0;
	text_pick_globals.distance = SHRT_MAX;

	draw_string(text_pick_draw_character, bounds, NULL, NULL, 0, string);

	return text_pick_globals.result;
}

void bitmap_draw_string(
	struct bitmap_data *bitmap,
	rectangle2d const *bounds,
	rectangle2d const *clip,
	char const *string)
{
	draw_character_software_globals.bitmap = bitmap;

	switch (bitmap->format)
	{
	case _bitmap_format_a8:
	case _bitmap_format_y8:
	case _bitmap_format_ay8:
	case _bitmap_format_r5g6b5:
	case _bitmap_format_a8r8g8b8:
	{
		rectangle2d bitmap_bounds;
		rectangle2d bitmap_clip;

		if (!bounds)
		{
			set_rectangle2d(&bitmap_bounds, MAX(0, bounds->x0), MAX(0, bounds->y0), MIN(bitmap->width, bounds->x1), MIN(bitmap->height, bounds->y1));
			bounds = &bitmap_bounds;
		}
		if (clip)
		{
			set_rectangle2d(&bitmap_clip, MAX(0, clip->x0), MAX(0, clip->y0), MIN(bitmap->width, clip->x1), MIN(bitmap->height, clip->y1));
			clip = &bitmap_clip;
		}

		draw_string(bitmap_draw_character, bounds, NULL, clip, 0, string);
		break;
	}
	}
}

static struct font_header *styled_font_get(
	long font_index,
	short style)
{
	long styled_font_index;

	match_assert(THIS_FILE, 1030, style==_text_style_plain || (style>=0 && style<NUMBER_OF_TEXT_STYLES));

	styled_font_index = style == _text_style_plain ? font_index : ((struct font_header *)tag_get(FONT_TAG, font_index))->style_fonts[style].index;

	return (struct font_header *)tag_get(FONT_TAG, styled_font_index == NONE ? font_index : styled_font_index);
}

static void parse_string_new(
	struct parse_string_state *state,
	char const *string,
	long base_font_index,
	short style,
	short justification,
	real_argb_color const *color)
{
	match_assert(THIS_FILE, 1045, style==_text_style_plain || (style>=0 && style<NUMBER_OF_TEXT_STYLES));
	match_assert(THIS_FILE, 1046, justification>=0 && justification<NUMBER_OF_TEXT_JUSTIFICATIONS);

	state->base_font_index = base_font_index;
	state->string = (unsigned char *)string;
	state->justification = justification;
	state->string_index = 0;
	state->style = style;
	state->color = REAL_ARGB_COLOR_TO_PIXEL32(color);
	state->font_header = styled_font_get(base_font_index, style);
}

static short parse_string(
	struct parse_string_state *state)
{
	unsigned short character;
	short result;

	do
	{
		character = get_next_character(state->string, &state->string_index);
		result = NONE;

		if ((character & 0xff00) == ('|' << 8))
		{
			switch (tolower(character & 0xff))
			{
			case 'p': state->style = _text_style_plain; result = _parsed_style_change; break;
			case 'i': state->style = _text_style_italic; result = _parsed_style_change; break;
			case 'b': state->style = _text_style_bold; result = _parsed_style_change; break;
			case 'k': state->style = _text_style_condense; result = _parsed_style_change; break;
			case 'u': state->style = _text_style_underline; result = _parsed_style_change; break;
			case 'l': state->justification = _text_justification_left; result = _parsed_justification_change; break;
			case 'r': state->justification = _text_justification_right; result = _parsed_justification_change; break;
			case 'c': state->justification = _text_justification_center; result = _parsed_justification_change; break;
			case 'n': result = _parsed_end_of_line; break;
			case 't': result = _parsed_end_of_column; break;
			}
		}

		switch (result)
		{
		case NONE:
			switch (character)
			{
			default:
			{
				short next_string_index = state->string_index;
				long next_character = get_next_character(state->string, &next_string_index);
				char *cannot_end = string_list_get_string(font_drawing_globals.string_list_index, _string_localization_cannot_end);
				char *double_byte_cannot_end = string_list_get_string(font_drawing_globals.string_list_index, _string_localization_double_byte_cannot_end);
				char *cannot_begin = string_list_get_string(font_drawing_globals.string_list_index, _string_localization_cannot_begin);

				if (((character & 0xff00) || character_in_pattern(character, cannot_end)) &&
					(!(character & 0xff00) || !character_in_pattern(character, double_byte_cannot_end)) &&
					!character_in_pattern((unsigned short)next_character, cannot_begin))
				{
					result = _parsed_end_of_word;
				}
				else
				{
					result = _parsed_character;
				}
				break;
			}

			case '\r':
				result = _parsed_end_of_line;
				break;

			case '\t':
				result = _parsed_end_of_column;
				break;

			case '\0':
				result = _parsed_end_of_string;
				break;
			}
			break;

		case _parsed_style_change:
			state->font_header = styled_font_get(state->base_font_index, state->style);
			break;
		}
	}
	while (result == _parsed_style_change || result == _parsed_ignored);

	match_assert(THIS_FILE, 1194, result!=NONE);

	state->character = character;
	state->result = result;

	return result;
}

static short parse_unicode_string(
	struct parse_string_state *state)
{
	unsigned short character = ((unsigned short *)state->string)[state->string_index++];

	state->character = character;

	switch (state->character)
	{
	case '|':
		if (((unsigned short *)state->string)[state->string_index++] == 'n')
		{
			state->character = '\r';
			state->result = _parsed_end_of_line;
		}
		break;

	case '\r':
		state->result = _parsed_end_of_line;
		break;

	case '\0':
		state->result = _parsed_end_of_string;
		break;

	case '\t':
		state->result = _parsed_end_of_column;
		break;

	default:
		state->result = _parsed_character;
		break;
	}

	return state->result;
}

static void draw_string_partial(
	draw_character_proc draw_character,
	point2d *cursor,
	rectangle2d const *bounds,
	rectangle2d const *clip,
	unsigned long color,
	char const *string,
	short string_index,
	short string_length)
{
	short clip_left = SHRT_MIN;
	short clip_top = SHRT_MIN;
	short clip_right = SHRT_MAX;
	short clip_bottom = SHRT_MAX;

	if (bounds)
	{
		if (bounds->x0 > clip_left) clip_left = bounds->x0;
		if (bounds->x1 < clip_right) clip_right = bounds->x1;
		if (bounds->y0 > clip_top) clip_top = bounds->y0;
		if (bounds->y1 < clip_bottom) clip_bottom = bounds->y1;
	}

	if (clip)
	{
		if (clip->x0 > clip_left) clip_left = clip->x0;
		if (clip->x1 < clip_right) clip_right = clip->x1;
		if (clip->y0 > clip_top) clip_top = clip->y0;
		if (clip->y1 < clip_bottom) clip_bottom = clip->y1;
	}

	if (clip_left < clip_right && clip_top < clip_bottom)
	{
		struct parse_string_state parse_state;

		parse_string_new(&parse_state, (char const *)string, font_drawing_globals.current_font_index, font_drawing_globals.current_style,
			font_drawing_globals.current_justification, &font_drawing_globals.current_color);
		parse_state.string_index = string_index;

		while (parse_state.string_index < string_length)
		{
			unsigned long character_color = (parse_state.string_index >= font_drawing_globals.highlight_start_index &&
				parse_state.string_index < font_drawing_globals.highlight_stop_index) ? color ^ 0xffffff : color;
			struct font_character *character;

			parse_string(&parse_state);

			character = font_get_character_by_ascii_code(parse_state.font_header, parse_state.character);
			if (character)
			{
				short x = cursor->x - character->bitmap_origin_x;
				short y = cursor->y - character->bitmap_origin_y;
				short width = character->bitmap_width;
				short source_x = 0;
				short source_y = 0;
				short height = character->bitmap_height;

				cursor->x += character->character_width;

				if (x + width > clip_right)
				{
					width = clip_right - x;
				}
				if (x < clip_left)
				{
					source_x = clip_left - x;
					x = clip_left;
					width -= source_x;
				}

				if (y + height > clip_bottom)
				{
					height = clip_bottom - y;
				}
				if (y < clip_top)
				{
					source_y = clip_top - y;
					y = clip_top;
					height -= source_y;
				}

				if (width > 0 && height > 0)
				{
					draw_character(&parse_state, parse_state.font_header, character, character_color, x, y, source_x, source_y, width, height);
				}
			}
		}
	}
}

static void draw_unicode_string_partial(
	draw_character_proc draw_character,
	point2d *cursor,
	rectangle2d const *bounds,
	rectangle2d const *clip,
	unsigned long color,
	unsigned short const *string,
	short string_index,
	short string_length)
{
	short clip_left = SHRT_MIN;
	short clip_top = SHRT_MIN;
	short clip_right = SHRT_MAX;
	short clip_bottom = SHRT_MAX;

	if (bounds)
	{
		if (bounds->x0 > clip_left) clip_left = bounds->x0;
		if (bounds->x1 < clip_right) clip_right = bounds->x1;
		if (bounds->y0 > clip_top) clip_top = bounds->y0;
		if (bounds->y1 < clip_bottom) clip_bottom = bounds->y1;
	}

	if (clip)
	{
		if (clip->x0 > clip_left) clip_left = clip->x0;
		if (clip->x1 < clip_right) clip_right = clip->x1;
		if (clip->y0 > clip_top) clip_top = clip->y0;
		if (clip->y1 < clip_bottom) clip_bottom = clip->y1;
	}

	if (clip_left < clip_right && clip_top < clip_bottom)
	{
		struct parse_string_state parse_state;

		parse_string_new(&parse_state, (char const *)string, font_drawing_globals.current_font_index, font_drawing_globals.current_style,
			font_drawing_globals.current_justification, &font_drawing_globals.current_color);
		parse_state.string_index = string_index;

		while (parse_state.string_index < string_length)
		{
			unsigned long character_color = (parse_state.string_index >= font_drawing_globals.highlight_start_index &&
				parse_state.string_index < font_drawing_globals.highlight_stop_index) ? color ^ 0xffffff : color;
			struct font_character *character;

			parse_unicode_string(&parse_state);

			character = font_get_character_by_ascii_code(parse_state.font_header, parse_state.character);
			if (character)
			{
				short x = cursor->x - character->bitmap_origin_x;
				short y = cursor->y - character->bitmap_origin_y;
				short width = character->bitmap_width;
				short source_x = 0;
				short source_y = 0;
				short height = character->bitmap_height;

				cursor->x += character->character_width;

				if (x + width > clip_right)
				{
					width = clip_right - x;
				}
				if (x < clip_left)
				{
					source_x = clip_left - x;
					x = clip_left;
					width -= source_x;
				}

				if (y + height > clip_bottom)
				{
					height = clip_bottom - y;
				}
				if (y < clip_top)
				{
					source_y = clip_top - y;
					y = clip_top;
					height -= source_y;
				}

				if (width > 0 && height > 0)
				{
					draw_character(&parse_state, parse_state.font_header, character, character_color, x, y, source_x, source_y, width, height);
				}
			}
		}
	}
}
