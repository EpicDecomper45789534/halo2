#ifndef __CSERIES_H__
#define __CSERIES_H__

/* ---------- headers */

#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* ---------- constants */

#define FALSE 0
#define TRUE 1

#define NONE (-1)

#define UNSIGNED_CHAR_MAX 255
#define SHORT_MAX 32767
#define SHORT_MIN (-32768)
#define UNSIGNED_SHORT_MAX 65535
#define UNSIGNED_LONG_MAX 0xFFFFFFFF
#define LONG_BITS 32
#define LONG_BITS_BITS 5

#define MAXIMUM_STRING_SIZE 0x2000

/* ---------- types */

typedef unsigned char boolean;
typedef unsigned char byte;
typedef unsigned short word;
typedef unsigned long dword;
typedef unsigned long tag;
typedef float real;

/* ---------- macros */

#define CHAR_BITS 8
#define SHORT_BITS 16
#define SIZEOF_BITS(value) (CHAR_BITS * sizeof(value))

#define MEG (1024 * 1024)

#define NUMBEROF(array) (sizeof(array) / sizeof((array)[0]))

#define SQR(x) ((x) * (x))
#define MIN(a, b) ((a) > (b) ? (b) : (a))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define FLOOR(n, floor) ((n) < (floor) ? (floor) : (n))
#define CEILING(n, ceiling) ((n) > (ceiling) ? (ceiling) : (n))
#define PIN(n, floor, ceiling) ((n) < (floor) ? (floor) : CEILING(n, ceiling))
#define ABS(x) ((x) >= 0 ? (x) : -(x))
#define SGN(x) ((x) != 0 ? ((x) < 0 ? -1 : 1) : 0)
#define VALID_INDEX(index, count) ((index) >= 0 && (index) < (count))

#define FLAG(bit) (1 << (bit))
#define MASK(count) (FLAG(count) - 1)
#define TEST_FLAG(flags, bit) (((flags) & FLAG(bit)) != 0)
#define SET_FLAG(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define VALID_FLAGS(flags, count) (!((count) < SIZEOF_BITS(flags) && ((flags) >> (count)) != 0))

#define BIT_VECTOR_SIZE_IN_LONGS(bit_count) (((bit_count) + (LONG_BITS - 1)) >> LONG_BITS_BITS)
#define BIT_VECTOR_SIZE_IN_BYTES(bit_count) (BIT_VECTOR_SIZE_IN_LONGS(bit_count) * sizeof(long))
#define BIT_VECTOR_TEST_FLAG(vector, bit) (((vector)[(bit) >> LONG_BITS_BITS] & FLAG((bit) & (LONG_BITS - 1))) != 0)
#define BIT_VECTOR_SET_FLAG(vector, bit, value) \
	((value) ? ((vector)[(bit) >> LONG_BITS_BITS] |= FLAG((bit) & (LONG_BITS - 1))) \
		: ((vector)[(bit) >> LONG_BITS_BITS] &= ~FLAG((bit) & (LONG_BITS - 1))))

/* ---------- prototypes */

void cseries_initialize(void);
void cseries_dispose(void);

tag string_to_tag(char const *string);
char *tag_to_string(tag value, char *string);
long strnlen(char const *string, long maximum_length);
char *strnupr(char *string, long maximum_length);
char *strnlwr(char *string, long maximum_length);
char *stristr(char const *string, char const *substring);
unsigned long string_hash(char const *string);
int csstrcasecmp(char const *a, char const *b);

char *csprintf(char *buffer, char const *format, ...);
long cvsnzprintf(char *buffer, unsigned long size, char const *format, va_list arguments);
void display_assert(char const *information, char const *file, long line, boolean fatal);
void system_exit(long code);

/* Writes to network.log. In errors.c; our name. */
void write_to_network_log(char const *format, ...);

void *debug_malloc(unsigned long size, boolean clear, char const *file, long line);
void *debug_realloc(void *pointer, unsigned long size, char const *file, long line);
void debug_free(void *pointer, char const *file, long line);

void *system_malloc(unsigned long size);
void *system_calloc(unsigned long count, unsigned long size);
void *system_realloc(void *pointer, long size);
void system_free(void *pointer);

/* Copies inside a buffer, whose address and size it gets as well. Our name. */
void *memmove_in_buffer(void *destination, void const *source, unsigned long size, void *buffer, unsigned long buffer_size);

#ifdef DEBUG
void *csmemset(void *destination, int value, unsigned long size);
void *csmemcpy(void *destination, void const *source, unsigned long size);
void *csmemmove(void *destination, void const *source, unsigned long size);
int csmemcmp(void const *a, void const *b, unsigned long size);
unsigned long csstrlen(char const *string);
char *csstrcpy(char *destination, char const *source);
char *csstrcat(char *destination, char const *source);
int csstrcmp(char const *a, char const *b);
char *csstrncat(char *destination, char const *source, unsigned long size);
int csstrncmp(char const *a, char const *b, unsigned long size);
char *csstrncpy(char *destination, char const *source, unsigned long size);
char *csstrnzcpy(char *destination, char const *source, unsigned long size);
char *csstrtok(char *string, char const *delimiters);
#else
#define csmemset memset
#define csmemcpy memcpy
#define csmemmove memmove
#define csmemcmp memcmp
#define csstrlen strlen
#define csstrcpy strcpy
#define csstrcat strcat
#define csstrcmp strcmp
#define csstrncat strncat
#define csstrncmp strncmp
#define csstrncpy strncpy
#define csstrtok strtok
#endif

/* ---------- inline code */

/* The names of the first two are ours. */
__inline unsigned long address_from_pointer(void const *pointer)
{
	return (unsigned long)pointer;
}

__inline void *pointer_from_address(unsigned long address)
{
	return (void *)address;
}

__inline void *offset_pointer(void const *pointer, long offset)
{
	return pointer_from_address(address_from_pointer(pointer) + offset);
}

/* ---------- globals */

#ifdef __cplusplus
extern
#endif
char temporary[256];

/* ---------- assertions */

/* The v variants take a message, usually csprintf(temporary, "...", ...). A message of NULL reads as "<no reason given>". */
#ifdef DEBUG

/* A failed assert stops in the debugger before it leaves the program, unlike in the Xbox builds. */
#define match_vassert(file, line, expression, string) \
	if (!(expression)) \
	{ \
		display_assert(string, file, line, TRUE); \
		__debugbreak(); \
		system_exit(NONE); \
	} \
	else ((void)0)

#define match_vwarn(file, line, expression, string) \
	if (!(expression)) \
	{ \
		display_assert(string, file, line, FALSE); \
		__debugbreak(); \
	} \
	else ((void)0)

#define match_vwarn_always(file, line, string) \
	{ \
		display_assert(string, file, line, FALSE); \
		__debugbreak(); \
	}

#define match_assert(file, line, expression) match_vassert(file, line, expression, #expression)
#define match_unreachable(file, line) \
	do \
	{ \
		match_assert(file, line, !"unreachable"); \
	} \
	while (FALSE)
#define match_vhalt(file, line, string) \
	{ \
		display_assert(string, file, line, TRUE); \
		__debugbreak(); \
		system_exit(NONE); \
	}
#define match_halt(file, line) match_vhalt(file, line, NULL)
#define match_warn(file, line, expression) match_vwarn(file, line, expression, #expression)

#else

#define match_assert(file, line, expression) ((void)0)
#define match_vassert(file, line, expression, string) ((void)0)
#define match_unreachable(file, line) __assume(0)
#define match_vhalt(file, line, string) ((void)0)
#define match_halt(file, line) ((void)0)
#define match_warn(file, line, expression) ((void)0)
#define match_vwarn(file, line, expression, string) ((void)0)
#define match_vwarn_always(file, line, string) ((void)0)

#endif

/* For the third-party code of memory/zlib and bitmaps/libtiff only, which takes __FILE__ and __LINE__. Game code uses the match_ macros. */
#ifdef DEBUG

#define assert_message(expression, message) \
	if (!(expression)) { display_assert(message, __FILE__, __LINE__, TRUE); system_exit(NONE); } else

#define cs_malloc(size) debug_malloc(size, FALSE, __FILE__, __LINE__)
#define cs_calloc(count, size) debug_malloc((count) * (size), TRUE, __FILE__, __LINE__)
#define cs_realloc(pointer, size) debug_realloc(pointer, size, __FILE__, __LINE__)
#define cs_free(pointer) debug_free(pointer, __FILE__, __LINE__)

#else

#define assert_message(expression, message)

#define cs_malloc(size) system_malloc(size)
#define cs_calloc(count, size) system_calloc(count, size)
#define cs_realloc(pointer, size) system_realloc(pointer, size)
#define cs_free(pointer) system_free(pointer)

#endif

#define assert(expression) assert_message(expression, #expression)

#endif
