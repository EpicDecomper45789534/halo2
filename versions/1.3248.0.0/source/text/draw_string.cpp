#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "interface/user_interface.h"
#include "memory/static_arrays.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"
#include "text/draw_string.h"
#include "text/font_cache.h"
#include "text/font_group.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\text\\draw_string.cpp"

/* a variable in the game, a literal in the tools; the name is ours */
static wchar_t const empty_string[] = L"";
#define EMPTY_STRING empty_string

enum
{
	k_maximum_draw_string_buffer_size = 2048,
	k_maximum_ellipses_text_length = 4,

	k_low_resolution_screen_width = 800,
	k_low_resolution_screen_height = 600
};

enum e_parse_string_state
{
	_parsed_none = NONE,
	_parsed_end_of_string = 0,
	_parsed_end_of_line,
	_parsed_end_of_column,
	_parsed_justification_change,
	_parsed_character,
	/* the text on the icon of a keyboard key (these four names are ours) */
	_parsed_key_text_measuring,
	_parsed_key_text_drawing,
	_parsed_key_text_done,
	_parsed_key_text_none,

	k_parse_string_states_count
};

/* ---------- macros */

#define REAL_ARGB_TO_PIXEL32(alpha, red, green, blue) \
	(((unsigned long)(255.0f * alpha) << 24) | \
	((unsigned long)(255.0f * red) << 16) | \
	((unsigned long)(255.0f * green) << 8) | \
	(unsigned long)(255.0f * blue))

static real const k_truncated_space = 32.0f;

/* ---------- types */

struct s_parse_string_state
{
	e_font_id font;
	s_font_header const *font_header;
	utf32 const *string;
	short string_index;
	short truncated_string_index;
	short style;
	short justification;
	utf32 character;
	utf32 previous_character;
	bool can_line_break_before_current_character;
	bool wrap_horizontally;
	e_parse_string_state result;
	e_parse_string_state previous_result;

	/* the text on the icon of a keyboard key is measured first, then drawn in the middle of the icon */
	e_parse_string_state key_text_state;
	real key_text_width;
	real key_icon_width;
	long key_text_string_index;
	real key_icon_end_x;

	unsigned long color;
	unsigned long shadow_color;
};

struct s_line_results
{
	real width;
	long length;
};

struct s_text_bounds_globals
{
	rectangle2d bounds;
	short ascending_height;
	short descending_height;
};

/* ---------- prototypes */

/* of rasterizer_settings.cpp */
long rasterizer_settings_get_screen_width(void);
long rasterizer_settings_get_screen_height(void);

void color_reduce_overbright(real_argb_color *color);
e_parse_string_state parse_string(s_parse_string_state *parse_state);

/* ---------- globals */

static s_text_bounds_globals text_bounds_globals;
s_font_drawing_globals font_drawing_globals;

/* ---------- code */

/* Every font stands for itself: the table is there, but nothing is in it. */

void draw_string_set_indents(short initial_indent, short paragraph_indent)
{
	match_assert(THIS_FILE, 411, initial_indent>=0);
	match_assert(THIS_FILE, 412, paragraph_indent>=0);

	font_drawing_globals.initial_indent = initial_indent;
	font_drawing_globals.paragraph_indent = paragraph_indent;
}

void draw_string_set_color_allow_overbright(real_argb_color const *color)
{
	bool valid_color;

	match_assert(THIS_FILE, 423, color);

	valid_color = color->alpha >= 0.0f && color->alpha <= 1.0f
		&& color->red >= 0.0f && color->red <= 1.0f
		&& color->green >= 0.0f && color->green <= 1.0f
		&& color->blue >= 0.0f && color->blue <= 1.0f;
	font_drawing_globals.current_color = *color;

	if (!valid_color)
	{
		match_vwarn(THIS_FILE, 431, valid_color, "draw_string_set_color was given an out of range color");

		font_drawing_globals.current_color.alpha = PIN(font_drawing_globals.current_color.alpha, 0.0f, 1.0f);
		font_drawing_globals.current_color.red = PIN(font_drawing_globals.current_color.red, 0.0f, 1.0f);
		font_drawing_globals.current_color.green = PIN(font_drawing_globals.current_color.green, 0.0f, 1.0f);
		font_drawing_globals.current_color.blue = PIN(font_drawing_globals.current_color.blue, 0.0f, 1.0f);
	}
}

void color_reduce_overbright(real_argb_color *color)
{
	real intensity_threshold = 0.68f;
	bool is_overbright = true;

	is_overbright &= color->red > intensity_threshold;
	is_overbright &= color->green > intensity_threshold;
	is_overbright &= color->blue > intensity_threshold;

	if (is_overbright)
	{
		real white = MIN(color->red, MIN(color->green, color->blue));
		real adjustment;

		white = PIN(white, intensity_threshold, 1.0f);
		adjustment = intensity_threshold / white;
		color->red *= adjustment;
		color->green *= adjustment;
		color->blue *= adjustment;
	}
}

void draw_string_set_color(real_argb_color const *in_color)
{
	real_argb_color color = *in_color;

	color_reduce_overbright(&color);
	draw_string_set_color_allow_overbright(&color);
}

void draw_string_set_shadow_color(real_argb_color const *shadow_color)
{
	if (shadow_color)
	{
		match_assert(THIS_FILE, 483, (shadow_color->alpha >= 0.f) && (shadow_color->alpha <= 1.f));
		match_assert(THIS_FILE, 484, (shadow_color->red >= 0.f) && (shadow_color->red <= 1.f));
		match_assert(THIS_FILE, 485, (shadow_color->green >= 0.f) && (shadow_color->green <= 1.f));
		match_assert(THIS_FILE, 486, (shadow_color->blue >= 0.f) && (shadow_color->blue <= 1.f));

		font_drawing_globals.has_shadow_color = true;
		font_drawing_globals.current_shadow_color = *shadow_color;
	}
	else
	{
		font_drawing_globals.has_shadow_color = false;
	}
}

void draw_string_get_color(real_argb_color *color)
{
	match_assert(THIS_FILE, 512, color);

	*color = font_drawing_globals.current_color;
}

bool draw_string_get_shadow_color(real_argb_color *color)
{
	match_assert(THIS_FILE, 519, color);

	*color = font_drawing_globals.current_shadow_color;

	return font_drawing_globals.has_shadow_color;
}

/* Nobody calls it; the name and the first two parameters are ours. */

e_parse_string_state parse_string(s_parse_string_state *parse_state)
{
	e_parse_string_state result = _parsed_none;
	utf32 character;

	do
	{
		character = parse_state->string[parse_state->string_index];
		parse_state->string_index++;

		switch (character.character)
		{
		case _unicode_private_use_justification_left:
			parse_state->justification = _text_justification_left;
			result = _parsed_justification_change;
			break;

		case _unicode_private_use_justification_right:
			parse_state->justification = _text_justification_right;
			result = _parsed_justification_change;
			break;

		case _unicode_private_use_justification_center:
			parse_state->justification = _text_justification_center;
			result = _parsed_justification_change;
			break;

		case _unicode_end_of_line:
			result = _parsed_end_of_line;
			break;

		case _unicode_end_of_column:
			result = _parsed_end_of_column;
			break;

		case _unicode_newline_ignored:
			break;

		case _unicode_end_of_string:
			result = _parsed_end_of_string;
			break;

		default:
			if (parse_state->wrap_horizontally)
			{
				parse_state->can_line_break_before_current_character = utf32_can_line_break(parse_state->character, character);
			}
			else
			{
				parse_state->can_line_break_before_current_character = false;
			}
			result = _parsed_character;
			break;
		}
	}
	while (result == _parsed_none);

	match_assert(THIS_FILE, 1085, result!=_parsed_none);

	switch (parse_state->previous_result)
	{
	case _parsed_character:
		parse_state->previous_character = parse_state->character;
		break;

	default:
		parse_state->previous_character.character = _unicode_end_of_string;
		break;
	}

	parse_state->previous_result = parse_state->string_index - 1 != 0 ? parse_state->result : result;
	parse_state->character = character;
	parse_state->result = result;

	return result;
}

/* The text that ends a line that is too long. The name of the function is ours. */
