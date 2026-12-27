#pragma once
#include <stddef.h>
extern "C" {
size_t wcslen(const wchar_t *);
int wcscmp(const wchar_t *, const wchar_t *);
int wcsncmp(const wchar_t *, const wchar_t *, size_t);
int _wcsicmp(const wchar_t *, const wchar_t *);
int wcscpy_s(wchar_t *, size_t, const wchar_t *);
int wcscat_s(wchar_t *, size_t, const wchar_t *);
int wcsncpy_s(wchar_t *, size_t, const wchar_t *, size_t);
wchar_t *wcschr(const wchar_t *, wchar_t);
wchar_t *wcsstr(const wchar_t *, const wchar_t *);
int swprintf_s(wchar_t *, size_t, const wchar_t *, ...);
}
