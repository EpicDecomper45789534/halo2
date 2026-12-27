#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/physical_memory_map.h"
#include "game/game_globals.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\text\\text_group.cpp"

enum
{
	k_missing_string_buffer_count = 16,
	k_missing_string_buffer_size = 64
};

#ifdef TAG_BUILD
enum
{
	k_maximum_multilingual_unicode_strings_per_string_list = 9216,
	k_normal_text_count = 256
};
#endif

/* ---------- macros */

/* the characters of the files have the order of this machine */
#define UNICODE_FILE_CHARACTER(character) (character)

/* ---------- globals */

s_format_table g_printf_format_table[] =
{
	{ L"c", _format_type_wide_char },
	{ L"C", _format_type_char },
	{ L"d", _format_type_long },
	{ L"i", _format_type_long },
	{ L"o", _format_type_long },
	{ L"u", _format_type_long },
	{ L"x", _format_type_long },
	{ L"X", _format_type_long },
	{ L"e", _format_type_double },
	{ L"E", _format_type_double },
	{ L"f", _format_type_double },
	{ L"g", _format_type_double },
	{ L"G", _format_type_double },
	{ L"s", _format_type_wide_string },
	{ L"S", _format_type_string },
	{ L"I64d", _format_type_int64 },
	{ L"hd", _format_type_short },
	{ L"ld", _format_type_long },
	{ L"lu", _format_type_long },
	{ L"hs", _format_type_string },
	{ L"hS", _format_type_string },
	{ L"hc", _format_type_char },
	{ L"hC", _format_type_char },
	{ L"lc", _format_type_wide_char },
	{ L"lC", _format_type_wide_char },
	{ L"ls", _format_type_wide_string },
	{ L"lS", _format_type_wide_string },
	{ L"ws", _format_type_wide_string },
	{ L"wc", _format_type_char },
	{ NULL, _format_type_invalid }
};

#ifdef TAG_BUILD

#else

/* an original bug: these two ignore the language, so every language gets the string of the current one */

#endif

/* The string of a cache file, whose strings are in the language packs of the globals. Nobody calls it in the tag programs; the name is ours. */

e_format_type find_format_type(s_format_table const *table, wchar_t const *string)
{
	e_format_type result = _format_type_invalid;

	for (long index = 0; table[index].string != NULL; index++)
	{
		wchar_t const *table_string = table[index].string;
		long length = ustrlen(table_string);

		if (ustrncmp(string, table_string, length) == 0)
		{
			result = table[index].type;
			break;
		}
	}

	return result;
}

wchar_t const *wchar_printf_string_find_next_format(wchar_t const *string, e_format_type *out_type)
{
	wchar_t const *current_string = string;
	bool scanning_flags;
	bool scanning_width;
	bool scanning_precision;

	*out_type = _format_type_invalid;

	while (*current_string != L'\0')
	{
		if (*current_string == L'%' && current_string[1] != L'%')
		{
			break;
		}
		else if (*current_string == L'%' && current_string[1] == L'%')
		{
			current_string += 2;
		}
		else
		{
			current_string++;
		}
	}

	if (*current_string != L'%')
	{
		goto finished;
	}

	current_string++;

	scanning_flags = true;

	while (scanning_flags)
	{
		switch (*current_string)
		{
		case L' ':
		case L'+':
		case L'-':
		case L'0':
			current_string++;
			break;
		default:
			scanning_flags = false;
			break;
		}
	}

	scanning_width = true;

	while (scanning_width)
	{
		if (*current_string >= L'0' && *current_string <= L'9')
		{
			current_string++;
		}
		else
		{
			scanning_width = false;
		}
	}

	if (*current_string == L'.')
	{
		current_string++;

		scanning_precision = true;

		while (scanning_precision)
		{
			if (*current_string >= L'0' && *current_string <= L'9')
			{
				current_string++;
			}
			else
			{
				scanning_precision = false;
			}
		}
	}

	*out_type = find_format_type(g_printf_format_table, current_string);

finished:

	return current_string;
}

/* The strings of a tag are in the tag itself: a language pack is something of a cache file. */

/* A custom map brings strings of its own: they are put behind those of the shared tags. */
