#ifndef __CSERIES_H__
#define __CSERIES_H__

#include <stddef.h>
#include <string.h>

typedef unsigned char boolean;

#define FALSE 0
#define TRUE 1

#define NONE (-1)

#ifdef DEBUG

extern char temporary[];

char *csprintf(char *string, char const *format, ...);
void display_assert(char const *information, char const *file, long line, boolean fatal);
void system_exit(long code);

void *debug_malloc(unsigned long size, boolean clear, char const *file, long line);
void *debug_realloc(void *pointer, unsigned long size, char const *file, long line);
void debug_free(void *pointer, char const *file, long line);

void *csmemset(void *destination, int value, unsigned long size);
void *csmemcpy(void *destination, void const *source, unsigned long size);
int csmemcmp(void const *a, void const *b, unsigned long size);
unsigned long csstrlen(char const *string);
char *csstrcpy(char *destination, char const *source);

#define assert_message(expression, message) \
	if (!(expression)) { display_assert(message, __FILE__, __LINE__, TRUE); system_exit(NONE); } else

#define cs_malloc(size) debug_malloc(size, FALSE, __FILE__, __LINE__)
#define cs_calloc(count, size) debug_malloc((count) * (size), TRUE, __FILE__, __LINE__)
#define cs_realloc(pointer, size) debug_realloc(pointer, size, __FILE__, __LINE__)
#define cs_free(pointer) debug_free(pointer, __FILE__, __LINE__)

#else

void *system_malloc(unsigned long size);
void *system_calloc(unsigned long count, unsigned long size);
void *system_realloc(void *pointer, unsigned long size);
void system_free(void *pointer);

#define csmemset memset
#define csmemcpy memcpy
#define csmemcmp memcmp
#define csstrlen strlen
#define csstrcpy strcpy

#define assert_message(expression, message)

#define cs_malloc(size) system_malloc(size)
#define cs_calloc(count, size) system_calloc(count, size)
#define cs_realloc(pointer, size) system_realloc(pointer, size)
#define cs_free(pointer) system_free(pointer)

#endif

#define assert(expression) assert_message(expression, #expression)

#endif
