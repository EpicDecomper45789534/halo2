/*
CONSOLE.C
*/

/* ---------- headers */

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/profile.h"
#include "editor/editor_stubs.h"
#include "hs/hs.h"
#include "input/input.h"
#include "interface/terminal.h"
#include "main/console.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\main\\console.c"

enum
{
	NUMBER_OF_CONSOLE_HISTORY_ENTRIES = 8,
	MAXIMUM_CONSOLE_HISTORY_STRING_LENGTH = 255,
	MAXIMUM_CONSOLE_MATCHING_ITEMS = 256,
	CONSOLE_COMPLETION_COLUMNS = 4,
	MAXIMUM_CONSOLE_UNCOLUMNIZED_ITEMS = 16
};

/* ---------- types */

struct console_globals_t
{
	boolean active;
	struct terminal_gets_state input_state;
	char history[NUMBER_OF_CONSOLE_HISTORY_ENTRIES][MAXIMUM_CONSOLE_HISTORY_STRING_LENGTH];
	short history_count;
	short history_newest_index;
	short history_selected_index;
};

/* ---------- prototypes */

static boolean console_process_command(char const *command);
static char *console_get_token(void);
static void console_complete(void);

/* ---------- globals */

boolean console_dump_to_file = FALSE;

static struct console_globals_t console_globals;
static real_argb_color console_prompt_color = { 1.0f, 1.0f, 0.3f, 1.0f };

/* ---------- code */

void console_initialize(void)
{
	console_globals.input_state.color = console_prompt_color;
	csstrcpy(console_globals.input_state.prompt, "halo( ");
	console_globals.input_state.result[0] = 0;
	console_globals.history_newest_index = NONE;
	console_globals.history_count = 0;
	console_globals.history_selected_index = NONE;

	return;
}

void console_initialize_for_new_map(void)
{
	return;
}

void console_open(void)
{
	if (!console_globals.active)
	{
		console_globals.input_state.result[0] = 0;
		console_globals.active = terminal_gets_begin(&console_globals.input_state);
#ifdef DEBUG
		profile_global_enable = FALSE;
#endif
	}

	return;
}

void console_close(void)
{
	if (console_globals.active)
	{
		terminal_gets_end(&console_globals.input_state);
		console_globals.active = FALSE;
	}

	return;
}

boolean console_is_active(void)
{
	return console_globals.active;
}

void console_printf(boolean clear, char const *format, ...)
{
	char string[1024];
	va_list arguments;

	if (clear)
	{
		terminal_clear();
	}

	va_start(arguments, format);
	vsprintf(string, format, arguments);
	string[255] = 0;

	terminal_printf(NULL, "%s", string);

	if (console_dump_to_file)
	{
		csstrncat(string, "\r\n", sizeof(string));
		write_to_error_file(string, TRUE);
	}

	return;
}

void console_warning(char const *format, ...)
{
	char string[1024];
	va_list arguments;

	va_start(arguments, format);
	vsprintf(string, format, arguments);
	string[255] = 0;

	terminal_printf(global_real_argb_red, "%s", string);

	if (console_dump_to_file)
	{
		csstrncat(string, "\r\n", sizeof(string));
		write_to_error_file(string, TRUE);
	}

	return;
}

static boolean console_process_command(char const *command)
{
	console_globals.history_newest_index = (console_globals.history_newest_index + 1) % NUMBER_OF_CONSOLE_HISTORY_ENTRIES;
	csstrcpy(console_globals.history[console_globals.history_newest_index], command);
	console_globals.history_count = MIN(console_globals.history_count + 1, NUMBER_OF_CONSOLE_HISTORY_ENTRIES);
	console_globals.history_selected_index = NONE;

	return hs_compile_and_evaluate(command);
}

static char *console_get_token(void)
{
	char *token = console_globals.input_state.result;
	char *space = strrchr(token, ' ') + 1;
	char *parenthesis = strrchr(token, '(') + 1;
	char *quote = strrchr(token, '"') + 1;

	token = FLOOR(space, token);
	token = MAX(token, parenthesis);
	token = MAX(token, quote);

	return token;
}

static void console_complete(void)
{
	char *matching_items[MAXIMUM_CONSOLE_MATCHING_ITEMS];
	char print_buffer[1024];
	char *token = console_get_token();
	short count = hs_tokens_enumerate(token, NONE, matching_items, MAXIMUM_CONSOLE_MATCHING_ITEMS);

	if (count)
	{
		short last_similar_character_index = SHORT_MAX;
		boolean columnize = count > MAXIMUM_CONSOLE_UNCOLUMNIZED_ITEMS;
		short item_index;

		print_buffer[0] = 0;
		console_printf(FALSE, "");

		for (item_index = 0; item_index < count; item_index++)
		{
			short character_index;
			short maximum_index = MIN(last_similar_character_index, csstrlen(matching_items[item_index]) - 1);

			for (character_index = 0; tolower(matching_items[item_index][character_index]) == tolower(matching_items[0][character_index]); character_index++)
			{
				if (character_index > maximum_index)
				{
					break;
				}
			}

			last_similar_character_index = character_index - 1;

			if (columnize)
			{
				csstrcat(print_buffer, matching_items[item_index]);
				csstrcat(print_buffer, "|t");

				if (item_index % CONSOLE_COMPLETION_COLUMNS == CONSOLE_COMPLETION_COLUMNS - 1)
				{
					console_printf(FALSE, print_buffer);
					print_buffer[0] = 0;
				}
			}
			else
			{
				console_printf(FALSE, matching_items[item_index]);
			}
		}

		if (columnize && (item_index - 1) % CONSOLE_COMPLETION_COLUMNS != CONSOLE_COMPLETION_COLUMNS - 1)
		{
			console_printf(FALSE, print_buffer);
		}

		csstrncpy(token, matching_items[0], last_similar_character_index + 1);
		token[last_similar_character_index + 1] = 0;
		console_globals.input_state.edit.insertion_point_index = (short)(token - console_globals.input_state.result) + last_similar_character_index + 1;
	}

	return;
}

void console_startup(void)
{
	FILE *file;

	if (!game_in_editor())
	{
		file = fopen("d:\\init.txt", "r");
	}
	else
	{
		file = fopen("editor_d:\\init.txt", "r");
	}

	if (file)
	{
		char line[200];

		while (fgets(line, sizeof(line) - 1, file))
		{
			csstrtok(line, "\r\n\t");

			if (console_process_command(line))
			{
				error(3, "init: %s", line);
			}
		}

		fclose(file);
	}

	return;
}

void console_dispose(void)
{
	console_close();

	return;
}

boolean console_update(void)
{
	if (console_globals.active)
	{
		short key_index;

		for (key_index = 0; key_index < console_globals.input_state.key_count; key_index++)
		{
			struct key_stroke const *key = &console_globals.input_state.keys[key_index];

			match_assert(THIS_FILE, 184, key->key_code!=NONE);

			switch (key->key_code)
			{
			case _key_backquote:
				console_close();
				break;

			case _key_return:
			case _keypad_enter:
				if (console_globals.input_state.result[0])
				{
					console_process_command(console_globals.input_state.result);
					console_globals.input_state.result[0] = 0;
				}
				else
				{
					console_close();
				}
				break;

			case _key_tab:
				console_complete();
				break;

			case _key_up_arrow:
				console_globals.history_selected_index += 2;
				/* fall through */

			case _key_down_arrow:
				console_globals.history_selected_index--;
				console_globals.history_selected_index = MAX(console_globals.history_selected_index, 0);
				console_globals.history_selected_index = MIN(console_globals.history_selected_index, console_globals.history_count - 1);

				if (console_globals.history_selected_index != NONE)
				{
					csstrcpy(console_globals.input_state.result,
						console_globals.history[(console_globals.history_newest_index - console_globals.history_selected_index + NUMBER_OF_CONSOLE_HISTORY_ENTRIES) % NUMBER_OF_CONSOLE_HISTORY_ENTRIES]);
					edit_text_selection_reset(&console_globals.input_state.edit);
				}
				break;
			}
		}
	}
	else if (input_key_is_down(_key_backquote) == 1)
	{
		console_open();
	}

	return console_globals.active;
}
