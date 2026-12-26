#include "cseries/cseries.h"
#include "text/international_strings.h"

#define THIS_FILE "c:\\halo\\SOURCE\\text\\international_strings.c"

/* ---------- constants */

enum
{
	_language_english = 0,
	_language_japanese,
	_language_korean,
	_language_taiwanese,
	_language_chinese,
	_language_thai,
	NUMBER_OF_LANGUAGES
};

/* ---------- globals */

static short language_code;

/* ---------- code */

void set_language_code(
	short code)
{
	if (code < 0 || code >= NUMBER_OF_LANGUAGES)
	{
		code = 0;
	}
	language_code = code;
}

boolean double_byte_character(
	unsigned char *string)
{
	unsigned char first = string[0];
	boolean result = FALSE;

	if (first)
	{
		unsigned char second = string[1];

		if (first == '|' && second && strchr("ibukprlctn", second))
		{
			result = TRUE;
		}
		else
		{
			switch (language_code)
			{
			case _language_japanese:
				if (((first >= 0x81 && first <= 0x9f) || (first >= 0xe0 && first <= 0xfe)) &&
					second >= 0x40 && second <= 0xfc && second != 0x7f)
				{
					result = TRUE;
				}
				break;

			case _language_korean:
				if (first >= 0xa1 && first <= 0xfe && second >= 0xa1 && second <= 0xfe)
				{
					result = TRUE;
				}
				break;

			case _language_taiwanese:
				if (first >= 0x81 && first <= 0xfe &&
					((second >= 0x40 && second <= 0x7e) || (second >= 0xa1 && second <= 0xfe)))
				{
					result = TRUE;
				}
				break;

			case _language_chinese:
				if (first >= 0x81 && first <= 0xfe &&
					((second >= 0x41 && second <= 0x5a) || (second >= 0x61 && second <= 0x7a) || (second >= 0x81 && second <= 0xfe)))
				{
					result = TRUE;
				}
				break;

			case _language_thai:
				if (((first >= 0x84 && first <= 0xd3) || (first >= 0xd8 && first <= 0xde) || (first >= 0xe0 && first <= 0xf9)) &&
					((second >= 0x41 && second <= 0x7e) || (second >= 0x81 && second <= 0xfe)))
				{
					result = TRUE;
				}
				break;
			}
		}
	}

	return result;
}

unsigned short get_next_character(
	unsigned char *string,
	short *index)
{
	unsigned short character;

	match_vassert(THIS_FILE, 32, *index >= 0 && *index <= csstrlen((char *)string),
		csprintf(temporary, "#%d is out of range in string @%p", *index, string));

	string += *index;
	if (double_byte_character(string))
	{
		character = (string[0] << 8) | string[1];
		*index += 2;
	}
	else
	{
		character = string[0];
		(*index)++;
	}

	return character;
}

unsigned short get_previous_character(
	unsigned char *string,
	short *index)
{
	short current_index;
	short previous_index;
	unsigned short character;

	match_vassert(THIS_FILE, 55, *index > 0 && *index <= csstrlen((char *)string),
		csprintf(temporary, "#%d is out of range in string @%p", *index, string));

	current_index = 0;
	do
	{
		previous_index = current_index;
		character = get_next_character(string, &current_index);
	}
	while (current_index < *index);

	match_vwarn(THIS_FILE, 67, current_index == *index,
		csprintf(temporary, "index #%d is inbetween characters in string %p", *index, string));

	*index = previous_index;

	return character;
}

void align_to_character(
	unsigned char *string,
	short *index)
{
	short current_index;

	match_vassert(THIS_FILE, 85, *index >= 0 && *index <= csstrlen((char *)string),
		csprintf(temporary, "#%d is out of range in string @%p", *index, string));

	current_index = 0;
	while (current_index < *index)
	{
		get_next_character(string, &current_index);
	}
	*index = current_index;
}

boolean character_in_pattern(
	unsigned short character,
	char *pattern)
{
	boolean result = FALSE;
	short index = 0;
	unsigned short pattern_character;

	while ((pattern_character = get_next_character((unsigned char *)pattern, &index)) != 0 && pattern_character != character)
		;
	if (pattern_character)
	{
		result = TRUE;
	}

	return result;
}
