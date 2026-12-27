#pragma once

#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

extern "C" void *memset(void *destination, int value, unsigned __int64 size);
#define csmemset memset

#define NONE (-1)
#define LONG_BITS 32
#define LONG_BITS_BITS 5
#define BIT_VECTOR_SIZE_IN_LONGS(bit_count) (((bit_count) + (LONG_BITS - 1)) >> LONG_BITS_BITS)

void display_assert(char const *information, char const *file, long line, bool fatal);
bool is_debugger_present(void);
extern bool g_catch_exceptions;
void system_exit(int code);

#define match_display_assert(file, line, expression, string, fatal) \
	do \
	{ \
		if (!(expression)) \
		{ \
			display_assert(string, file, line, fatal); \
			if (is_debugger_present() || !g_catch_exceptions) \
			{ \
				__debugbreak(); \
			} \
			else if (fatal) \
			{ \
				system_exit(NONE); \
			} \
		} \
	} while (0)

#define match_assert(file, line, expression) match_display_assert(file, line, expression, #expression, true)

extern char temporary[256];
char *csnzprintf(char *buffer, unsigned __int64 size, char const *format, ...);
char *csnzprintf(char *buffer, unsigned __int64 size, unsigned __int64 count, char const *format, ...);

#define match_vwarn(file, line, expression, string) match_display_assert(file, line, expression, string, false)
