#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/threads.h"
#include "debug/menu/debug_menu_main.h"
#include "dialogs/edit_text.h"
#include "hs/hs.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "main/debug_keys.h"
#include "main/main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_text.h"
#include "render/render.h"
#include "shell/shell.h"
#include "text/draw_string.h"
#include "text/font_group.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "architect/h2alang/h2alang.h"

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\console.cpp"

#ifdef _XBOX
#define INIT_FILE_NAME "d:\\init.txt"
#else
#define INIT_FILE_NAME "init.txt"
#endif

#define EOL_STRING "\r\n"

enum
{
	_console_key = _key_backquote,

	MAXIMUM_CONSOLE_LINE_LENGTH = 255,
	MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS = 8,

	MAXIMUM_COMPLETION_ITEMS = 256,
	MAXIMUM_UNCOLUMNIZED_COMPLETION_ITEMS = 16,
	NUMBER_OF_COMPLETION_COLUMNS = 4,

	NUMBER_OF_STATUS_STRINGS = 20,
	MAXIMUM_FULL_SIZE_STATUS_LINES = 10
};

/* ---------- types */

struct s_console_globals
{
	bool active;
	bool status_render;
	real open_timeout_seconds;
	terminal_gets_state input_state;
	char previous_commands[MAXIMUM_NUMBER_OF_PREVIOUS_COMMANDS][MAXIMUM_CONSOLE_LINE_LENGTH];
	short previous_command_count;
	short newest_previous_command_index;
	short selected_previous_command_index;
};

struct s_status_string
{
	c_static_string<256> format_string;
	unsigned long time_created;
	s_status_line line;
};

/* Consecutive status lines that look the same are drawn as one string. */
struct s_string_cache
{
	c_static_string<4096> string;
	long line_count;
	real alpha;
	real_rgb_color color;
	e_text_justification justification;
	e_font_id font;
	long line_height;
};

/* ---------- prototypes */

static void status_line_add_single(s_status_line *inStatusLine);
static void status_printf_va(char const *format, char *argument_list);
static void status_string_internal(char const *format_string, char const *string);

/* ---------- globals */

static real_argb_color console_color = { 1.0f, 1.0f, 0.3f, 1.0f };

static s_console_globals console_globals;

bool *console_status_render = &console_globals.status_render;
bool console_dump_to_file = false;
bool console_dump_to_debug_display = false;
s_status_line *g_status_line_head = NULL;
s_status_line *g_status_line_tail = NULL;
s_status_string g_status_strings[NUMBER_OF_STATUS_STRINGS];

/* ---------- code */

void console_dispose(void)
{
	static bool x_once = true;

	if (x_once)
	{
		console_close();
		debug_keys_dispose();
		terminal_dispose();

		x_once = false;
	}
}

void console_close(void)
{
	if (console_globals.active)
	{
		terminal_gets_end(&console_globals.input_state);
		console_globals.active = false;
		console_globals.open_timeout_seconds = 0.1f;
	}
	else
	{
		debug_menu_close();
	}
}

bool console_is_active(void)
{
	return console_globals.active || debug_menu_get_active();
}

void console_printf(char const *format, ...)
{
	if (is_main_thread())
	{
		char buffer[MAXIMUM_CONSOLE_LINE_LENGTH + sizeof(EOL_STRING)];
		va_list arglist;

		va_start(arglist, format);
		cvsnzprintf(buffer, MAXIMUM_CONSOLE_LINE_LENGTH, format, arglist);
		va_end(arglist);

		terminal_printf(NULL, "%s", buffer);

		if (console_dump_to_file)
		{
			csstrnzcat(buffer, EOL_STRING, sizeof(buffer));
			write_to_error_file(_error_category_generic, _error_delayed, buffer, true);
		}

		if (console_dump_to_debug_display)
		{
			display_debug_string(buffer);
		}
	}
}

void console_clear(void)
{
	terminal_clear();
}

void console_warning(char const *format, ...)
{
	if (is_main_thread())
	{
		char buffer[MAXIMUM_CONSOLE_LINE_LENGTH + sizeof(EOL_STRING)];
		va_list arglist;

		va_start(arglist, format);
		cvsnzprintf(buffer, MAXIMUM_CONSOLE_LINE_LENGTH, format, arglist);
		va_end(arglist);

		terminal_printf(global_real_argb_red, "%s", buffer);

		if (console_dump_to_file)
		{
			match_assert(THIS_FILE, 1003, strlen(EOL_STRING) <= 2);

			csstrnzcat(buffer, EOL_STRING, sizeof(buffer));
			write_to_error_file(_error_category_generic, _error_silent, buffer, true);
		}
	}
}

void status_lines_initialize(s_status_line *status_line, bool *flag, long count)
{
	memset(status_line, 0, sizeof(*status_line) * count);

	for (long index = 0; index < count; index++)
	{
		s_status_line *line = &status_line[index];

		line->in_use = flag;
		line->color = *global_real_rgb_white;
		line->alpha = 1.0f;
		status_line_add_single(line);
	}
}

static void status_line_add_single(s_status_line *inStatusLine)
{
	match_assert(THIS_FILE, 119, NULL == inStatusLine->prev);
	match_assert(THIS_FILE, 120, NULL == inStatusLine->next);

	inStatusLine->prev = g_status_line_tail;
	inStatusLine->next = NULL;

	if (inStatusLine->prev == NULL)
	{
		g_status_line_head = inStatusLine;
	}
	else
	{
		inStatusLine->prev->next = inStatusLine;
	}

	if (inStatusLine->next == NULL)
	{
		g_status_line_tail = inStatusLine;
	}
	else
	{
		inStatusLine->next->prev = inStatusLine;
	}
}

void status_printf(char const *format, ...)
{
	if (is_main_thread())
	{
		va_list argument_list;

		va_start(argument_list, format);
		status_printf_va(format, argument_list);
		va_end(argument_list);
	}
}

static void status_printf_va(char const *format, char *argument_list)
{
	char buffer[1024];

	cvsnzprintf(buffer, sizeof(buffer), format, argument_list);
	status_string_internal(format, buffer);
}

static void status_string_internal(char const *format_string, char const *string)
{
	long count = NUMBEROF(g_status_strings);
	bool found = false;

	for (long index = 0; index < count; index++)
	{
		s_status_string *status_string = &g_status_strings[index];

		if (!status_string->line.text.is_empty() && status_string->format_string.is_equal(format_string))
		{
			status_string->time_created = system_milliseconds();
			status_string->line.text.set(string);
			found = true;
			break;
		}
	}

	if (!found)
	{
		for (long index = 0; index < count; index++)
		{
			s_status_string *status_string = &g_status_strings[index];
			s_status_line *line = &status_string->line;

			if (line->text.is_empty())
			{
				status_string->time_created = system_milliseconds();
				line->text.set(string);
				status_string->format_string.set(format_string);
				break;
			}
		}
	}
}

void status_strings(char const *unique_string, char const *string)
{
	if (is_main_thread())
	{
		char buffer[1024];
		csstrtok_data data;
		long count = 0;

		csstrnzcpy(buffer, string, sizeof(buffer));

		for (char *current_string = csstrtok(buffer, "\r\n", true, &data);
			current_string;
			current_string = csstrtok(NULL, "\r\n", true, &data))
		{
			c_static_string<256> current_unique_string;

			current_unique_string.print("%d%s", count, unique_string);
			status_string_internal(current_unique_string.get_string(), current_string);
			count++;
		}
	}
}
