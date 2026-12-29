#include "cseries/cseries.h"
#include "text/unicode.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#define THIS_FILE "c:\\halo\\SOURCE\\text\\unicode.c"

/* ---------- constants */

/* longer than the strings of cseries */
#undef MAXIMUM_STRING_SIZE

enum
{
	MAXIMUM_STRING_SIZE = 0x8000,
	MAXIMUM_MODE_STRING_SIZE = 4,
	MAXIMUM_MEMCMP_SIZE = 0x10000000,
	MAXIMUM_MEMCPY_MEMMOVE_SIZE = 0x10000000,
	MAXIMUM_MEMSET_SIZE = 0x10000000
};

/* ---------- code */

void *umemchr(
	void const *buffer,
	int character,
	size_t count)
{
	match_assert(THIS_FILE, 84, buffer);
	match_assert(THIS_FILE, 85, count < MAXIMUM_MEMCMP_SIZE);

	return memchr(buffer, character, count);
}

void *umemcpy(
	void *dest,
	void const *src,
	size_t count)
{
	match_assert(THIS_FILE, 96, dest && src);
	match_assert(THIS_FILE, 97, (count >= 0) && (count < MAXIMUM_MEMCPY_MEMMOVE_SIZE));
	match_assert(THIS_FILE, 98, (((char *)src+count) <= (char *)dest) || (((char *)dest+count) <= (char *)src));

	return csmemcpy(dest, src, count);
}

int umemcmp(
	void const *buffer1,
	void const *buffer2,
	size_t count)
{
	match_assert(THIS_FILE, 109, buffer1 && buffer2);
	match_assert(THIS_FILE, 110, (count >= 0) && (count <= MAXIMUM_MEMCMP_SIZE));

	return csmemcmp(buffer1, buffer2, count);
}

void *umemmove(
	void *dest,
	void const *src,
	size_t count)
{
	match_assert(THIS_FILE, 121, dest && src);
	match_assert(THIS_FILE, 122, (count >= 0) && (count <= MAXIMUM_MEMCPY_MEMMOVE_SIZE));

	return csmemmove(dest, src, count);
}

void *umemset(
	void *buffer,
	int character,
	size_t count)
{
	match_assert(THIS_FILE, 133, buffer);
	match_assert(THIS_FILE, 134, (count >= 0) && (count <= MAXIMUM_MEMSET_SIZE));

	return csmemset(buffer, character, count);
}

wchar_t *ustrcpy(
	wchar_t *dest,
	wchar_t const *src)
{
	size_t source_size = wcslen(src);

	match_assert(THIS_FILE, 146, (source_size >= 0) && (source_size < MAXIMUM_STRING_SIZE));
	match_assert(THIS_FILE, 147, ((src+source_size) < dest) || ((dest + source_size) < src));

	return wcscpy(dest, src);
}

wchar_t *ustrcat(
	wchar_t *dest,
	wchar_t const *src)
{
	match_assert(THIS_FILE, 157, dest && src);
	match_assert(THIS_FILE, 158, wcslen(dest) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 159, wcslen(src) < MAXIMUM_STRING_SIZE);

	return wcscat(dest, src);
}

int ustrcmp(
	wchar_t const *string1,
	wchar_t const *string2)
{
	match_assert(THIS_FILE, 181, string1 && string2);
	match_assert(THIS_FILE, 182, wcslen(string1) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 183, wcslen(string2) < MAXIMUM_STRING_SIZE);

	return wcscmp(string1, string2);
}

size_t ustrlen(
	wchar_t const *string)
{
	size_t size;

	match_assert(THIS_FILE, 194, string);

	size = wcslen(string);

	match_assert(THIS_FILE, 196, size < MAXIMUM_STRING_SIZE);

	return size;
}

size_t ustrnlen(
	wchar_t const *string,
	size_t count)
{
	size_t size = 0;

	match_assert(THIS_FILE, 208, string);

	for (; size < count; size++)
	{
		if (!*string++) break;
	}

	match_assert(THIS_FILE, 214, size < MAXIMUM_STRING_SIZE);

	return size;
}

wchar_t *ustrchr(
	wchar_t const *string,
	wchar_t character)
{
	match_assert(THIS_FILE, 224, string);
	match_assert(THIS_FILE, 225, wcslen(string) < MAXIMUM_STRING_SIZE);

	return wcschr(string, character);
}

int ustrcoll(
	wchar_t const *string1,
	wchar_t const *string2)
{
	match_assert(THIS_FILE, 235, string1 && string2);
	match_assert(THIS_FILE, 236, wcslen(string1) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 237, wcslen(string2) < MAXIMUM_STRING_SIZE);

	return wcscoll(string1, string2);
}

size_t ustrcspn(
	wchar_t const *string,
	wchar_t const *character_set)
{
	match_assert(THIS_FILE, 247, string && character_set);
	match_assert(THIS_FILE, 248, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 249, wcslen(character_set) < MAXIMUM_STRING_SIZE);

	return wcscspn(string, character_set);
}

wchar_t *ustrncat(
	wchar_t *dest,
	wchar_t const *src,
	size_t count)
{
	match_assert(THIS_FILE, 273, dest && src);
	match_assert(THIS_FILE, 274, wcslen(dest) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 275, (count >= 0) && (count < MAXIMUM_STRING_SIZE));

	return wcsncat(dest, src, count);
}

int ustrncmp(
	wchar_t const *string1,
	wchar_t const *string2,
	size_t count)
{
	match_assert(THIS_FILE, 298, string1 && string2);
	match_assert(THIS_FILE, 299, (count >= 0) && (count < MAXIMUM_STRING_SIZE));

	return wcsncmp(string1, string2, count);
}

wchar_t *ustrncpy(
	wchar_t *dest,
	wchar_t const *src,
	size_t count)
{
	match_assert(THIS_FILE, 310, dest && src);
	match_assert(THIS_FILE, 311, (count >= 0) && (count < MAXIMUM_STRING_SIZE));

	return wcsncpy(dest, src, count);
}

wchar_t *ustrpbrk(
	wchar_t const *string,
	wchar_t const *character_set)
{
	match_assert(THIS_FILE, 321, string && character_set);
	match_assert(THIS_FILE, 322, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 323, wcslen(character_set) < MAXIMUM_STRING_SIZE);

	return wcspbrk(string, character_set);
}

wchar_t *ustrrchr(
	wchar_t const *string,
	wchar_t character)
{
	match_assert(THIS_FILE, 333, string);
	match_assert(THIS_FILE, 334, wcslen(string) < MAXIMUM_STRING_SIZE);

	return wcsrchr(string, character);
}

size_t ustrspn(
	wchar_t const *string,
	wchar_t const *character_set)
{
	match_assert(THIS_FILE, 344, string && character_set);
	match_assert(THIS_FILE, 345, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 346, wcslen(character_set) < MAXIMUM_STRING_SIZE);

	return wcsspn(string, character_set);
}

wchar_t *ustrstr(
	wchar_t const *string,
	wchar_t const *character_set)
{
	match_assert(THIS_FILE, 356, string && character_set);
	match_assert(THIS_FILE, 357, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 358, wcslen(character_set) < MAXIMUM_STRING_SIZE);

	return wcsstr(string, character_set);
}

wchar_t *ustrtok(
	wchar_t *string,
	wchar_t const *delimiters)
{
	match_assert(THIS_FILE, 368, delimiters);
	match_assert(THIS_FILE, 369, wcslen(delimiters) < MAXIMUM_STRING_SIZE);

	return wcstok(string, delimiters);
}

size_t ustrxfrm(
	wchar_t *dest,
	wchar_t const *src,
	size_t count)
{
	match_assert(THIS_FILE, 380, dest && src);
	match_assert(THIS_FILE, 381, wcslen(dest) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 382, wcslen(src) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 383, count < MAXIMUM_STRING_SIZE);

	return wcsxfrm(dest, src, count);
}

wchar_t *ustrlwr(
	wchar_t *string)
{
	match_assert(THIS_FILE, 392, string);
	match_assert(THIS_FILE, 393, wcslen(string) < MAXIMUM_STRING_SIZE);

	return _wcslwr(string);
}

wchar_t *ustrupr(
	wchar_t *string)
{
	match_assert(THIS_FILE, 402, string);
	match_assert(THIS_FILE, 403, wcslen(string) < MAXIMUM_STRING_SIZE);

	return _wcsupr(string);
}

wchar_t *ustrnlwr(
	wchar_t *string,
	size_t count)
{
	wchar_t *character;

	match_assert(THIS_FILE, 415, string);
	match_assert(THIS_FILE, 416, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 417, count < MAXIMUM_STRING_SIZE);

	for (character = string; *character; character++)
	{
		*character = towupper(*character);
	}

	return string;
}

wchar_t *ustrnupr(
	wchar_t *string,
	size_t count)
{
	wchar_t *character;

	match_assert(THIS_FILE, 435, string);
	match_assert(THIS_FILE, 436, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 437, count < MAXIMUM_STRING_SIZE);

	for (character = string; *character; character++)
	{
		*character = towlower(*character);
	}

	return string;
}

int ustrcasecmp(
	wchar_t const *string1,
	wchar_t const *string2)
{
	match_assert(THIS_FILE, 455, string1 && string2);
	match_assert(THIS_FILE, 456, wcslen(string1) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 457, wcslen(string2) < MAXIMUM_STRING_SIZE);

	return _wcsicmp(string1, string2);
}

int ustrncasecmp(
	wchar_t const *string1,
	wchar_t const *string2,
	size_t count)
{
	match_assert(THIS_FILE, 472, string1 && string2);
	match_assert(THIS_FILE, 473, wcslen(string1) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 474, wcslen(string2) < MAXIMUM_STRING_SIZE);

	return _wcsnicmp(string1, string2, count);
}

int uisalpha(
	wint_t character)
{
	return iswalpha(character);
}

int uisupper(
	wint_t character)
{
	return iswupper(character);
}

int uislower(
	wint_t character)
{
	return iswlower(character);
}

int uisdigit(
	wint_t character)
{
	return iswdigit(character);
}

int uisxdigit(
	wint_t character)
{
	return iswxdigit(character);
}

int uisspace(
	wint_t character)
{
	return iswspace(character);
}

int uispunct(
	wint_t character)
{
	return iswpunct(character);
}

int uisalnum(
	wint_t character)
{
	return iswalnum(character);
}

int uisprint(
	wint_t character)
{
	return iswprint(character);
}

int uisgraph(
	wint_t character)
{
	return iswgraph(character);
}

int uiscntrl(
	wint_t character)
{
	return iswcntrl(character);
}

int utoupper(
	wint_t character)
{
	return towupper(character);
}

int utolower(
	wint_t character)
{
	return towlower(character);
}

wint_t ufgetc(
	FILE *stream)
{
	match_assert(THIS_FILE, 589, stream);

	return fgetwc(stream);
}

wint_t ufputc(
	wint_t character,
	FILE *stream)
{
	match_assert(THIS_FILE, 599, stream);

	return fputwc(character, stream);
}

wint_t uungetc(
	wint_t character,
	FILE *stream)
{
	match_assert(THIS_FILE, 609, stream);

	return ungetwc(character, stream);
}

wchar_t *ufgets(
	wchar_t *string,
	int size,
	FILE *stream)
{
	match_assert(THIS_FILE, 620, string);
	match_assert(THIS_FILE, 621, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 622, size < MAXIMUM_STRING_SIZE);

	return fgetws(string, size, stream);
}

int ufputs(
	wchar_t const *string,
	FILE *stream)
{
	match_assert(THIS_FILE, 632, string);
	match_assert(THIS_FILE, 633, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 634, stream);

	return fputws(string, stream);
}

wchar_t *ugets(
	wchar_t *string)
{
	match_assert(THIS_FILE, 643, string);
	match_assert(THIS_FILE, 644, wcslen(string) < MAXIMUM_STRING_SIZE);

	return _getws(string);
}

int uputs(
	wchar_t const *string)
{
	match_assert(THIS_FILE, 665, string);
	match_assert(THIS_FILE, 666, wcslen(string) < MAXIMUM_STRING_SIZE);

	return _putws(string);
}

int ufprintf(
	FILE *stream,
	wchar_t const *format,
	...)
{
	va_list arguments;

	match_assert(THIS_FILE, 680, stream);
	match_assert(THIS_FILE, 681, format);
	match_assert(THIS_FILE, 682, wcslen(format) < MAXIMUM_STRING_SIZE);

	va_start(arguments, format);

	return vfwprintf(stream, format, arguments);
}

int uprintf(
	wchar_t const *format,
	...)
{
	va_list arguments;

	match_assert(THIS_FILE, 699, format);
	match_assert(THIS_FILE, 700, wcslen(format) < MAXIMUM_STRING_SIZE);

	va_start(arguments, format);

	return vwprintf(format, arguments);
}

int usnprintf(
	wchar_t *string,
	size_t size,
	wchar_t const *format,
	...)
{
	va_list arguments;

	match_assert(THIS_FILE, 719, string);
	match_assert(THIS_FILE, 720, (size > 0) && (size <= MAXIMUM_STRING_SIZE));
	match_assert(THIS_FILE, 721, wcslen(format) < MAXIMUM_STRING_SIZE);

	va_start(arguments, format);

	return _vsnwprintf(string, size, format, arguments);
}

int usprintf(
	wchar_t *string,
	wchar_t const *format,
	...)
{
	va_list arguments;

	match_assert(THIS_FILE, 751, string && format);
	match_assert(THIS_FILE, 752, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 753, wcslen(format) < MAXIMUM_STRING_SIZE);

	va_start(arguments, format);

	return vswprintf(string, format, arguments);
}

int uvfprintf(
	FILE *stream,
	wchar_t const *format,
	va_list arguments)
{
	match_assert(THIS_FILE, 792, stream && format);
	match_assert(THIS_FILE, 793, wcslen(format) < MAXIMUM_STRING_SIZE);

	return vfwprintf(stream, format, arguments);
}

int uvprintf(
	wchar_t const *format,
	va_list arguments)
{
	match_assert(THIS_FILE, 803, format);
	match_assert(THIS_FILE, 804, wcslen(format) < MAXIMUM_STRING_SIZE);

	return vwprintf(format, arguments);
}

int uvsnprintf(
	wchar_t *string,
	size_t size,
	wchar_t const *format,
	va_list arguments)
{
	match_assert(THIS_FILE, 816, string && format);
	match_assert(THIS_FILE, 817, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 818, wcslen(format) < MAXIMUM_STRING_SIZE);

	return _vsnwprintf(string, size, format, arguments);
}

int uvsprintf(
	wchar_t *string,
	wchar_t const *format,
	va_list arguments)
{
	match_assert(THIS_FILE, 841, string && format);
	match_assert(THIS_FILE, 842, wcslen(string) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 843, wcslen(format) < MAXIMUM_STRING_SIZE);

	return vswprintf(string, format, arguments);
}

FILE *ufdopen(
	int fd,
	wchar_t const *path)
{
	match_assert(THIS_FILE, 877, path);
	match_assert(THIS_FILE, 878, wcslen(path) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 879, fd > 0);

	return _wfdopen(fd, path);
}

FILE *ufopen(
	wchar_t const *path,
	wchar_t const *mode)
{
	match_assert(THIS_FILE, 889, path && mode);
	match_assert(THIS_FILE, 890, wcslen(path) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 891, wcslen(mode) < MAXIMUM_MODE_STRING_SIZE);

	return _wfopen(path, mode);
}

int ufclose(
	FILE *stream)
{
	match_assert(THIS_FILE, 900, stream);

	return fclose(stream);
}

FILE *ufreopen(
	wchar_t const *path,
	wchar_t const *mode,
	FILE *stream)
{
	match_assert(THIS_FILE, 911, path && mode);
	match_assert(THIS_FILE, 912, wcslen(path) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 913, wcslen(mode) < MAXIMUM_MODE_STRING_SIZE);

	return _wfreopen(path, mode, stream);
}

void uperror(
	wchar_t const *string)
{
	match_assert(THIS_FILE, 922, string);
	match_assert(THIS_FILE, 923, wcslen(string) < MAXIMUM_STRING_SIZE);

	_wperror(string);
}

FILE *upopen(
	wchar_t const *command,
	wchar_t const *mode)
{
	match_assert(THIS_FILE, 935, command && mode);
	match_assert(THIS_FILE, 936, wcslen(command) < MAXIMUM_STRING_SIZE);
	match_assert(THIS_FILE, 937, wcslen(mode) < MAXIMUM_MODE_STRING_SIZE);

	return NULL;
}

int uremove(
	wchar_t const *path)
{
	match_assert(THIS_FILE, 946, path);
	match_assert(THIS_FILE, 947, wcslen(path) < MAXIMUM_STRING_SIZE);

	return _wremove(path);
}

wchar_t *utmpnam(
	wchar_t *string)
{
	return _wtmpnam(string);
}

long ustrtol(
	wchar_t const *nptr,
	wchar_t **endptr,
	int base)
{
	match_assert(THIS_FILE, 967, nptr);
	match_assert(THIS_FILE, 968, wcslen(nptr) < MAXIMUM_STRING_SIZE);

	return wcstol(nptr, endptr, base);
}

unsigned long ustrtoul(
	wchar_t const *nptr,
	wchar_t **endptr,
	int base)
{
	match_assert(THIS_FILE, 979, nptr);
	match_assert(THIS_FILE, 980, wcslen(nptr) < MAXIMUM_STRING_SIZE);

	return wcstoul(nptr, endptr, base);
}

double ustrtod(
	wchar_t const *nptr,
	wchar_t **endptr)
{
	match_assert(THIS_FILE, 990, nptr);
	match_assert(THIS_FILE, 991, wcslen(nptr) < MAXIMUM_STRING_SIZE);

	return wcstod(nptr, endptr);
}

int uatoi(
	wchar_t const *string)
{
	match_assert(THIS_FILE, 1002, string);
	match_assert(THIS_FILE, 1003, wcslen(string) < MAXIMUM_STRING_SIZE);

	return _wtoi(string);
}

wchar_t *uctime(
	time_t const *timer)
{
	match_assert(THIS_FILE, 1014, timer);

	return _wctime(timer);
}

wchar_t *uasctime(
	struct tm const *timeptr)
{
	match_assert(THIS_FILE, 1023, timeptr);

	return _wasctime(timeptr);
}

char *wide_to_ascii(
	wchar_t const *unicode,
	char *ascii,
	size_t size)
{
	size_t length;
	size_t index;

	match_assert(THIS_FILE, 1040, unicode && ascii);

	length = wcslen(unicode);
	match_assert(THIS_FILE, 1042, length < MAXIMUM_STRING_SIZE);

	if (length <= size - 1)
	{
		for (index = 0; index < length; index++)
		{
			if (unicode[index] & 0xff80)
			{
				return NULL;
			}
		}
		for (index = 0; index < length; index++)
		{
			ascii[index] = (char)unicode[index];
		}
		ascii[index] = 0;
		return ascii;
	}

	return NULL;
}

wchar_t *ascii_to_wide(
	char const *ascii,
	wchar_t *unicode,
	size_t size)
{
	size_t length;

	match_assert(THIS_FILE, 1087, ascii && unicode);

	length = csstrlen(ascii);
	match_assert(THIS_FILE, 1089, length < MAXIMUM_STRING_SIZE);

	if (size >= length * 2 + 2)
	{
		long index;

		unicode[length] = 0;
		for (index = length - 1; index >= 0; index--)
		{
			unicode[index] = ascii[index];
		}
		return unicode;
	}

	return NULL;
}

wchar_t *ustrerror(
	int error_number)
{
	static wchar_t string[256];

	string[0] = 0;
	usnprintf(string, NUMBEROF(string), L"%hs", strerror(error_number));

	return string;
}
