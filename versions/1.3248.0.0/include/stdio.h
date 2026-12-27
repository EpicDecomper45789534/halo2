#pragma once
#include <stddef.h>
#include <stdarg.h>
extern "C" {
int printf(const char *, ...);
int sscanf(const char *, const char *, ...);
int sprintf(char *, const char *, ...);
int _snprintf(char *, size_t, const char *, ...);
int _vsnprintf(char *, size_t, const char *, va_list);
}
typedef struct _iobuf FILE;
extern "C" int fprintf(FILE *, const char *, ...);
#define _TRUNCATE ((size_t)-1)
extern "C" int _snprintf_s(char *, size_t, size_t, const char *, ...);
extern "C" int fopen_s(FILE **, const char *, const char *);
extern "C" int fclose(FILE *);
extern "C" char *fgets(char *, int, FILE *);
