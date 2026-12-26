/*
TERMINAL.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "dialogs/edit_text.h"
#include "game/game_time.h"
#include "input/input.h"
#include "interface/interface.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/telnet_console.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\terminal.c"

enum
{
	k_output_maximum_lines = 32,
	k_terminal_printf_maximum_line_length = 255,
	k_output_linger_ticks = 4 * TICKS_PER_SECOND,
	k_output_total_ticks = 5 * TICKS_PER_SECOND,
	k_insertion_point_flash_ticks = TICKS_PER_SECOND
};

/* ---------- macros */

#define output_line_get(index) (DATUM_GET(terminal_globals.output_lines, (index), struct output_line_datum))

/* ---------- types */

struct output_line_datum
{
	short identifier;
	long newer_line_index;
	long older_line_index;
	boolean tabstop;
	char buffer[k_terminal_printf_maximum_line_length + 1];
	real_argb_color color;
	long timer;
};

struct terminal_globals
{
	boolean initialized;
	struct data_array *output_lines;
	long newest_output_line_index;
	long oldest_output_line_index;
	struct terminal_gets_state *input_state;
	boolean insertion_point_visible;
	long insertion_point_toggle_time;
};

/* ---------- prototypes */

static void terminal_remove_line(long line_index);
static boolean terminal_update_input(void);
static void terminal_update_output(void);
static long terminal_new_line(void);

/* ---------- globals */

boolean terminal_render_enable = TRUE;

static struct terminal_globals terminal_globals;

static short const terminal_tab_stops[3] = { 160, 320, 470 };

/* ---------- public code */

void terminal_initialize(void)
{
	terminal_globals.output_lines = data_new("terminal output", k_output_maximum_lines, sizeof(struct output_line_datum));
	terminal_globals.initialized = TRUE;
	data_make_valid(terminal_globals.output_lines);

	terminal_globals.input_state = NULL;
	terminal_globals.newest_output_line_index = NONE;
	terminal_globals.oldest_output_line_index = NONE;
}

void terminal_dispose(void)
{
	if (terminal_globals.output_lines)
	{
		if (terminal_globals.output_lines->valid)
		{
			data_make_invalid(terminal_globals.output_lines);
		}

		data_dispose(terminal_globals.output_lines);
	}

	terminal_globals.initialized = FALSE;
}

static void terminal_remove_line(long line_index)
{
	struct output_line_datum *line = output_line_get(line_index);

	if (line->older_line_index != NONE)
	{
		output_line_get(line->older_line_index)->newer_line_index = line->newer_line_index;
	}
	else
	{
		terminal_globals.oldest_output_line_index = line->newer_line_index;
	}

	if (line->newer_line_index != NONE)
	{
		output_line_get(line->newer_line_index)->older_line_index = line->older_line_index;
	}
	else
	{
		terminal_globals.newest_output_line_index = line->older_line_index;
	}

	datum_delete(terminal_globals.output_lines, line_index);
}

void terminal_clear(void)
{
	if (terminal_globals.initialized)
	{
		terminal_globals.newest_output_line_index = NONE;
		terminal_globals.oldest_output_line_index = NONE;
		data_delete_all(terminal_globals.output_lines);
	}
}

boolean terminal_gets_active(void)
{
	return terminal_globals.input_state != NULL;
}

boolean terminal_gets_begin(struct terminal_gets_state *state)
{
	boolean success = FALSE;

	match_assert(THIS_FILE, 195, state);

	if (!terminal_globals.input_state)
	{
		terminal_globals.input_state = state;
		state->edit.buffer = state->result;
		terminal_globals.input_state->edit.maximum_length = NUMBEROF(state->result) - 1;
		edit_text_new(&terminal_globals.input_state->edit);
		state->key_count = 0;
		success = TRUE;
	}

	return success;
}

void terminal_gets_end(struct terminal_gets_state *state)
{
	if (state == terminal_globals.input_state)
	{
		terminal_globals.input_state = NULL;
	}
}

static boolean terminal_update_input(void)
{
	boolean handled = FALSE;

	if (terminal_globals.input_state)
	{
		long time = local_time_get();
		struct key_stroke key;

		terminal_globals.input_state->key_count = 0;

		while (input_get_key(&key))
		{
			if (terminal_globals.input_state->key_count < k_terminal_gets_maximum_keys)
			{
				terminal_globals.input_state->keys[terminal_globals.input_state->key_count] = key;
				terminal_globals.input_state->key_count++;
			}

			edit_text_handle_key(&terminal_globals.input_state->edit, &key);
			terminal_globals.insertion_point_visible = TRUE;
			terminal_globals.insertion_point_toggle_time = time;
		}

		if (time > terminal_globals.insertion_point_toggle_time + k_insertion_point_flash_ticks)
		{
			terminal_globals.insertion_point_toggle_time = time;
			terminal_globals.insertion_point_visible = !terminal_globals.insertion_point_visible;
		}

		handled = TRUE;
	}

	return handled;
}

static void terminal_update_output(void)
{
	long line_index = terminal_globals.newest_output_line_index;

	while (line_index != NONE)
	{
		struct output_line_datum *line = output_line_get(line_index);
		long older_line_index = line->older_line_index;

		line->timer++;

		if (line->timer > k_output_total_ticks)
		{
			terminal_remove_line(line_index);
		}

		line_index = older_line_index;
	}
}

void terminal_draw(void)
{
	long font_tag_index = interface_get_tag_index(_interface_font_terminal);
	long line_index;
	short y;

	if (terminal_globals.initialized)
	{
		struct font_header *font = (struct font_header *)tag_get('font', font_tag_index);
		short line_height = font->ascending_height + font->descending_height + font->leading_height;

		if (terminal_globals.input_state)
		{
			char buffer[k_terminal_gets_prompt_size + k_terminal_gets_result_size];
			short output_index;
			rectangle2d bounds;

			buffer[0] = '\0';
			terminal_globals.input_state->prompt[NUMBEROF(terminal_globals.input_state->prompt) - 1] = '\0';
			csstrcat(buffer, terminal_globals.input_state->prompt);
			terminal_globals.input_state->result[NUMBEROF(terminal_globals.input_state->result) - 1] = '\0';
			output_index = (short)csstrlen(buffer);
			csstrcpy(buffer + output_index, terminal_globals.input_state->result);

			bounds.x0 = render.camera.window_bounds.x0;
			bounds.x1 = render.camera.window_bounds.x1;
			bounds.y0 = render.camera.window_bounds.y1 - line_height;
			bounds.y1 = render.camera.window_bounds.y1;

			offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);
			draw_string_set_draw_mode(font_tag_index, _text_style_plain, _text_justification_left, 0, &terminal_globals.input_state->color);

			if (terminal_globals.insertion_point_visible)
			{
				short insertion_point_index = terminal_globals.input_state->edit.insertion_point_index + output_index;

				if (buffer[insertion_point_index] == '\0')
				{
					buffer[insertion_point_index + 1] = '\0';
				}
				buffer[insertion_point_index] = '_';
			}

			rasterizer_draw_string(&bounds, NULL, NULL, 0, buffer);
		}

		if (terminal_render_enable)
		{
			y = render.camera.window_bounds.y1 - line_height;
			line_index = terminal_globals.newest_output_line_index;

			while (line_index != NONE && y - line_height > 0)
			{
				struct output_line_datum *line = output_line_get(line_index);
				real fade = k_output_linger_ticks * SECONDS_PER_TICK - line->timer * SECONDS_PER_TICK;
				real_argb_color color = line->color;
				rectangle2d bounds;

				color.alpha *= PIN(fade, 0.0f, 1.0f);

				bounds.x0 = render.camera.window_bounds.x0;
				bounds.x1 = render.camera.window_bounds.x1;
				bounds.y1 = y;
				y -= line_height;
				bounds.y0 = y;

				offset_rectangle2d(&bounds, -render.camera.viewport_bounds.x0, -render.camera.viewport_bounds.y0);

				if (line->tabstop)
				{
					draw_string_set_tab_stops(terminal_tab_stops, NUMBEROF(terminal_tab_stops));
				}

				draw_string_set_draw_mode(font_tag_index, _text_style_plain, _text_justification_left, 0, &color);
				rasterizer_draw_string(&bounds, NULL, NULL, 0, line->buffer);
				draw_string_set_tab_stops(terminal_tab_stops, 0);

				line_index = line->older_line_index;
			}
		}
	}
}

static long terminal_new_line(void)
{
	struct output_line_datum *output_line;
	long new_line_index;

	if (terminal_globals.output_lines->count == k_output_maximum_lines)
	{
		terminal_remove_line(terminal_globals.oldest_output_line_index);
	}

	new_line_index = datum_new(terminal_globals.output_lines);
	match_assert(THIS_FILE, 122, new_line_index!=NONE);

	output_line = output_line_get(new_line_index);
	output_line->newer_line_index = NONE;
	output_line->older_line_index = terminal_globals.newest_output_line_index;
	terminal_globals.newest_output_line_index = new_line_index;

	if (output_line->older_line_index != NONE)
	{
		output_line_get(output_line->older_line_index)->newer_line_index = new_line_index;
	}
	else
	{
		terminal_globals.oldest_output_line_index = new_line_index;
	}

	return new_line_index;
}

boolean terminal_update(void)
{
	boolean handled = FALSE;

	if (terminal_globals.initialized)
	{
		handled = terminal_update_input();

		if (!console_is_active())
		{
			terminal_update_output();
		}
	}

	return handled;
}

void terminal_printf(real_argb_color const *color, char const *format, ...)
{
	real_argb_color default_terminal_printf_color;

	default_terminal_printf_color.alpha = 1.0f;
	default_terminal_printf_color.red = 0.7f;
	default_terminal_printf_color.green = 0.7f;
	default_terminal_printf_color.blue = 0.7f;

	if (terminal_globals.initialized)
	{
		long line_index = terminal_new_line();

		match_assert(THIS_FILE, 397, format);

		if (line_index != NONE)
		{
			struct output_line_datum *line = output_line_get(line_index);
			va_list arglist;
			short count;

			line->timer = 0;
			line->color = color ? *color : default_terminal_printf_color;

			va_start(arglist, format);
			count = (short)(_vsnprintf(line->buffer, NUMBEROF(line->buffer) - 2, format, arglist) - 1);
			va_end(arglist);

			match_vassert(THIS_FILE, 413, count < k_terminal_printf_maximum_line_length,
				csprintf(temporary, "terminal_printf call generated %d characters; the buffer size is %d characters.", count, k_terminal_printf_maximum_line_length));

			line->tabstop = strstr(line->buffer, "|t") != NULL;
#ifdef DEBUG
			telnet_console_print(line->buffer);
#endif
		}
	}
}
