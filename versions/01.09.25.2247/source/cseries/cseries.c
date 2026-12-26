/*
CSERIES.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/stack_walk_windows.h"
#include "math/color_math.h"
#include "memory/crc.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>

#define THIS_FILE "c:\\halo\\SOURCE\\cseries\\cseries.c"

/* ---------- constants */

#define MAXIMUM_MEMCMP_SIZE 0x10000000
#define MAXIMUM_MEMCPY_MEMMOVE_SIZE 0x10000000
#define MAXIMUM_MEMSET_SIZE 0x10000000

enum
{
	_global_color_white = 0,
	_global_color_grey,
	_global_color_black,
	_global_color_red,
	_global_color_green,
	_global_color_blue,
	_global_color_cyan,
	_global_color_yellow,
	_global_color_magenta,
	_global_color_pink,
	_global_color_lightblue,
	_global_color_orange,
	_global_color_purple,
	_global_color_aqua,
	_global_color_darkgreen,
	_global_color_salmon,
	_global_color_violet,
	NUMBER_OF_GLOBAL_COLORS
};

/* ---------- macros */

#define SWAP4(value) (((value) >> 24) | (((value) & 0x00FF0000) >> 8) | (((value) & 0x0000FF00) << 8) | ((value) << 24))

/* ---------- globals */

static real_argb_color const private_real_argb_colors[NUMBER_OF_GLOBAL_COLORS] =
{
	{ 1.0f, 1.0f, 1.0f, 1.0f }, // white
	{ 1.0f, 0.5f, 0.5f, 0.5f }, // grey
	{ 1.0f, 0.0f, 0.0f, 0.0f }, // black
	{ 1.0f, 1.0f, 0.0f, 0.0f }, // red
	{ 1.0f, 0.0f, 1.0f, 0.0f }, // green
	{ 1.0f, 0.0f, 0.0f, 1.0f }, // blue
	{ 1.0f, 0.0f, 1.0f, 1.0f }, // cyan
	{ 1.0f, 1.0f, 1.0f, 0.0f }, // yellow
	{ 1.0f, 1.0f, 0.0f, 1.0f }, // magenta
	{ 1.0f, 1.0f, 0.41f, 0.7f }, // pink
	{ 1.0f, 0.39f, 0.58f, 0.93f }, // lightblue
	{ 1.0f, 1.0f, 0.5f, 0.0f }, // orange
	{ 1.0f, 0.44f, 0.05f, 0.43f }, // purple
	{ 1.0f, 0.5f, 1.0f, 0.83f }, // aqua
	{ 1.0f, 0.0f, 0.39f, 0.0f }, // darkgreen
	{ 1.0f, 1.0f, 0.63f, 0.48f }, // salmon
	{ 1.0f, 0.81f, 0.13f, 0.56f }, // violet
};

real_argb_color const *global_real_argb_white = &private_real_argb_colors[_global_color_white];
real_argb_color const *global_real_argb_grey = &private_real_argb_colors[_global_color_grey];
real_argb_color const *global_real_argb_black = &private_real_argb_colors[_global_color_black];
real_argb_color const *global_real_argb_red = &private_real_argb_colors[_global_color_red];
real_argb_color const *global_real_argb_green = &private_real_argb_colors[_global_color_green];
real_argb_color const *global_real_argb_blue = &private_real_argb_colors[_global_color_blue];
real_argb_color const *global_real_argb_cyan = &private_real_argb_colors[_global_color_cyan];
real_argb_color const *global_real_argb_yellow = &private_real_argb_colors[_global_color_yellow];
real_argb_color const *global_real_argb_magenta = &private_real_argb_colors[_global_color_magenta];
real_argb_color const *global_real_argb_pink = &private_real_argb_colors[_global_color_pink];
real_argb_color const *global_real_argb_lightblue = &private_real_argb_colors[_global_color_lightblue];
real_argb_color const *global_real_argb_orange = &private_real_argb_colors[_global_color_orange];
real_argb_color const *global_real_argb_purple = &private_real_argb_colors[_global_color_purple];
real_argb_color const *global_real_argb_aqua = &private_real_argb_colors[_global_color_aqua];
real_argb_color const *global_real_argb_darkgreen = &private_real_argb_colors[_global_color_darkgreen];
real_argb_color const *global_real_argb_salmon = &private_real_argb_colors[_global_color_salmon];
real_argb_color const *global_real_argb_violet = &private_real_argb_colors[_global_color_violet];
real_rgb_color const *global_real_rgb_white = &private_real_argb_colors[_global_color_white].rgb;
real_rgb_color const *global_real_rgb_grey = &private_real_argb_colors[_global_color_grey].rgb;
real_rgb_color const *global_real_rgb_black = &private_real_argb_colors[_global_color_black].rgb;
real_rgb_color const *global_real_rgb_red = &private_real_argb_colors[_global_color_red].rgb;
real_rgb_color const *global_real_rgb_green = &private_real_argb_colors[_global_color_green].rgb;
real_rgb_color const *global_real_rgb_blue = &private_real_argb_colors[_global_color_blue].rgb;
real_rgb_color const *global_real_rgb_cyan = &private_real_argb_colors[_global_color_cyan].rgb;
real_rgb_color const *global_real_rgb_yellow = &private_real_argb_colors[_global_color_yellow].rgb;
real_rgb_color const *global_real_rgb_magenta = &private_real_argb_colors[_global_color_magenta].rgb;
real_rgb_color const *global_real_rgb_pink = &private_real_argb_colors[_global_color_pink].rgb;
real_rgb_color const *global_real_rgb_lightblue = &private_real_argb_colors[_global_color_lightblue].rgb;
real_rgb_color const *global_real_rgb_orange = &private_real_argb_colors[_global_color_orange].rgb;
real_rgb_color const *global_real_rgb_purple = &private_real_argb_colors[_global_color_purple].rgb;
real_rgb_color const *global_real_rgb_aqua = &private_real_argb_colors[_global_color_aqua].rgb;
real_rgb_color const *global_real_rgb_darkgreen = &private_real_argb_colors[_global_color_darkgreen].rgb;
real_rgb_color const *global_real_rgb_salmon = &private_real_argb_colors[_global_color_salmon].rgb;
real_rgb_color const *global_real_rgb_violet = &private_real_argb_colors[_global_color_violet].rgb;

/* ---------- code */

void cseries_initialize(void)
{
#ifdef DEBUG
	debug_memory_manager_initialize();
	profile_initialize();
	profile_global_enable = FALSE;
#endif

	return;
}

void cseries_dispose(void)
{
#ifdef DEBUG
	debug_dump_memory();
#endif

	return;
}

tag string_to_tag(
	char const *string)
{
	tag value;

	value = *(tag const *)string;

	return SWAP4(value);
}

char *tag_to_string(
	tag value,
	char *string)
{
	*(tag *)string = SWAP4(value);
	string[sizeof(tag)] = 0;

	return string;
}

long strnlen(
	char const *string,
	long maximum_length)
{
	long length;

	for (length = 0; length < maximum_length && *string++; length++)
	{
	}

	return length;
}

char *strnupr(
	char *string,
	long maximum_length)
{
	char *c;

	for (c = string; *c && maximum_length-- > 0; c++)
	{
		*c = (char)toupper((byte)*c);
	}

	return string;
}

char *strnlwr(
	char *string,
	long maximum_length)
{
	char *c;

	for (c = string; *c && maximum_length-- > 0; c++)
	{
		*c = (char)tolower((byte)*c);
	}

	return string;
}

char *__cdecl strupr(
	char *string)
{
	char *c;

	for (c = string; *c; c++)
	{
		*c = (char)toupper((byte)*c);
	}

	return string;
}

char *__cdecl strlwr(
	char *string)
{
	char *c;

	for (c = string; *c; c++)
	{
		*c = (char)tolower((byte)*c);
	}

	return string;
}

#ifdef DEBUG

char *csprintf(
	char *buffer,
	char const *format,
	...)
{
	va_list arguments;

	va_start(arguments, format);
	vsprintf(buffer, format, arguments);

	return buffer;
}

void display_assert(
	char const *information,
	char const *file,
	long line,
	boolean fatal)
{
	if (fatal)
	{
		stack_walk(0);
	}

	error(_error_silent, "EXCEPTION %s in %s,#%d: %s",
		fatal ? "halt" : "warn", file, line, information ? information : "<no reason given>");

	return;
}

int csmemcmp(
	void const *p1,
	void const *p2,
	unsigned long size)
{
	match_assert(THIS_FILE, 255, p1 && p2);
	match_assert(THIS_FILE, 256, size>=0 && size<=MAXIMUM_MEMCMP_SIZE);

	return memcmp(p1, p2, size);
}

void *csmemmove(
	void *destination,
	void const *source,
	unsigned long size)
{
	match_assert(THIS_FILE, 267, destination && source);
	match_assert(THIS_FILE, 268, size>=0 && size<=MAXIMUM_MEMCPY_MEMMOVE_SIZE);

	return memmove(destination, source, size);
}

void *csmemset(
	void *buffer,
	int value,
	unsigned long size)
{
	match_assert(THIS_FILE, 279, buffer);
	match_assert(THIS_FILE, 280, size>=0 && size<=MAXIMUM_MEMSET_SIZE);

	return memset(buffer, value, size);
}

char *csstrcat(
	char *s1,
	char const *s2)
{
	match_assert(THIS_FILE, 290, s1 && s2);

	return strcat(s1, s2);
}

int csstrcmp(
	char const *s1,
	char const *s2)
{
	match_assert(THIS_FILE, 300, s1 && s2);

	return strcmp(s1, s2);
}

char *csstrncat(
	char *s1,
	char const *s2,
	unsigned long size)
{
	match_assert(THIS_FILE, 311, s1 && s2);
	match_assert(THIS_FILE, 312, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncat(s1, s2, size);
}

int csstrncmp(
	char const *s1,
	char const *s2,
	unsigned long size)
{
	match_assert(THIS_FILE, 323, s1 && s2);
	match_assert(THIS_FILE, 324, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncmp(s1, s2, size);
}

char *csstrncpy(
	char *s1,
	char const *s2,
	unsigned long size)
{
	match_assert(THIS_FILE, 335, s1 && s2);
	match_assert(THIS_FILE, 336, size>=0 && size<MAXIMUM_STRING_SIZE);

	return strncpy(s1, s2, size);
}

char *csstrtok(
	char *s1,
	char const *s2)
{
	match_assert(THIS_FILE, 346, s2);

	return strtok(s1, s2);
}

unsigned long csstrlen(
	char const *s1)
{
	long size;

	match_assert(THIS_FILE, 357, s1);
	size = strlen(s1);
	match_assert(THIS_FILE, 359, size>=0 && size<MAXIMUM_STRING_SIZE);

	return size;
}

char *csstrcpy(
	char *destination,
	char const *source)
{
	long source_size;

	source_size = strlen(source);
	match_assert(THIS_FILE, 371, source_size>=0 && source_size<MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 372, source+source_size<destination || destination+source_size<source);

	return strcpy(destination, source);
}

void *csmemcpy(
	void *destination,
	void const *source,
	unsigned long size)
{
	match_assert(THIS_FILE, 383, destination && source);
	match_assert(THIS_FILE, 384, size>=0 && size<MAXIMUM_MEMCPY_MEMMOVE_SIZE);
	match_assert(THIS_FILE, 385, (byte *)source+size<=(byte *)destination || (byte *)destination+size<=(byte *)source);

	return memcpy(destination, source, size);
}
#endif

int csstrcasecmp(
	char const *s1,
	char const *s2)
{
	int c1, c2, i;

	match_assert(THIS_FILE, 397, s1 && s2);

	i = 0;
	c1 = towlower(s1[0]);
	c2 = towlower(s2[0]);
	while (c1)
	{
		if (!c2)
		{
			return c1 != 0;
		}
		if (c1 != c2)
		{
			return c1 > c2 ? 1 : -1;
		}
		i++;
		c1 = towlower(s1[i]);
		c2 = towlower(s2[i]);
	}

	return c2 ? -1 : 0;
}

char *stristr(
	char const *string,
	char const *substring)
{
	char first;

	first = *substring++;
	if (first)
	{
		long length = csstrlen(substring);

		do
		{
			char c;

			do
			{
				c = *string++;
				if (!c)
				{
					return NULL;
				}
			}
			while (c != first);
		}
		while (_strnicmp(string, substring, length));

		string--;
	}

	return (char *)string;
}

unsigned long string_hash(
	char const *string)
{
	unsigned long checksum;

	crc_new(&checksum);
	crc_checksum_buffer(&checksum, string, csstrlen(string));

	return checksum;
}
