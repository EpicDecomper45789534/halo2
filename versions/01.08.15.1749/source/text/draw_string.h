#ifndef __DRAW_STRING_H__
#define __DRAW_STRING_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmaps.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "text/font_group.h"

/* ---------- constants */

enum
{
	_text_style_plain = NONE,
	_text_style_bold = 0,
	_text_style_italic,
	_text_style_condense,
	_text_style_underline,
	NUMBER_OF_TEXT_STYLES
};

enum
{
	_text_justification_left = 0,
	_text_justification_right,
	_text_justification_center,
	NUMBER_OF_TEXT_JUSTIFICATIONS
};

enum
{
	_draw_text_wrap_horizontally_bit = 0,
	_draw_text_wrap_vertically_bit,
	_draw_text_unknown_bit2,
	_draw_text_unknown_bit3,
	NUMBER_OF_TEXT_FLAGS
};

enum
{
	MAXIMUM_NUMBER_OF_TAB_STOPS = 16
};

/* ---------- types */

struct parse_string_state
{
	long base_font_index;
	struct font_header *font_header;
	unsigned char *string;
	short string_index;
	short style;
	short justification;
	unsigned short character;
	short result;
	unsigned long color;
};

typedef void (*draw_character_proc)(struct parse_string_state *parse_state, struct font_header *font_header, struct font_character *character, unsigned long color, short x0, short y0, short x, short y, short dx, short dy);

/* ---------- prototypes */

void draw_string_initialize(void);
void draw_string_initialize_for_new_map(void);
void draw_string_dispose_from_old_map(void);
void draw_string_dispose(void);
char *draw_string_get_string(short index);
void draw_string_set_tab_stops(short const *tab_stops, short count);
void draw_string_set_indents(short initial_indent, short paragraph_indent);
void draw_string_set_color(real_argb_color const *color);
void draw_string_get_color(real_argb_color *color);
void draw_string_set_font(long font_index);
void draw_string_set_format(short style, short justification, unsigned long flags);
void draw_string_set_draw_mode(long font_index, short style, short justification, unsigned long flags, real_argb_color const *color);
void draw_string_set_highlight(short start_index, short stop_index);
void draw_string(draw_character_proc draw_character, rectangle2d const *bounds, point2d *cursor_reference, rectangle2d const *clip, short height_adjust, char const *string);
void draw_unicode_string(draw_character_proc draw_character, rectangle2d const *bounds, point2d *cursor_reference, rectangle2d const *clip, short height_adjust, unsigned short const *string);
void draw_string_compute_bounds(rectangle2d const *bounds, char const *string, rectangle2d *text_bounds, rectangle2d *cursor_bounds);
void draw_unicode_string_compute_bounds(rectangle2d const *bounds, unsigned short const *string, rectangle2d *text_bounds, rectangle2d *cursor_bounds);
short draw_string_pick(rectangle2d const *bounds, char const *string, point2d const *point);
void bitmap_draw_string(struct bitmap_data *bitmap, rectangle2d const *bounds, rectangle2d const *clip, char const *string);

#endif
