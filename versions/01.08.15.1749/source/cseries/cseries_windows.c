/*
CSERIES_WINDOWS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/errors.h"
#include "cseries/stack_walk_windows.h"
#include "main/main.h"

#include <time.h>

#define THIS_FILE "c:\\halo\\SOURCE\\cseries\\cseries_windows.c"

/* ---------- code */

void display_debug_string(
	char const *string)
{
	OutputDebugStringA(string);

	return;
}

void system_exit(
	long code)
{
	halt_and_catch_fire();

	return;
}

void system_unique_identifier_get(
	system_unique_identifier *identifier)
{
	match_halt(THIS_FILE, 59);

	return;
}

boolean system_unique_identifiers_equal(
	system_unique_identifier const *a,
	system_unique_identifier const *b)
{
	system_unique_identifier null_identifier;

	csmemset(&null_identifier, 0, sizeof(null_identifier));

	return csmemcmp(a, &null_identifier, sizeof(null_identifier)) && !csmemcmp(a, b, sizeof(null_identifier));
}

unsigned long system_milliseconds(void)
{
	return GetTickCount();
}

unsigned long system_seconds(void)
{
	return time(NULL);
}

void system_get_user_name(
	char *name,
	short maximum_length)
{
	csstrncpy(name, "xbox", maximum_length);

	return;
}

void *system_calloc(
	unsigned long count,
	unsigned long size)
{
	return GlobalAlloc(GPTR, count * size);
}

void *system_malloc(
	unsigned long size)
{
	return GlobalAlloc(GMEM_FIXED, size);
}

void system_free(
	void *pointer)
{
	GlobalFree(pointer);

	return;
}

void *system_realloc(
	void *pointer,
	long size)
{
	void *result;

	match_assert(THIS_FILE, 150, size>=0);
	match_assert(THIS_FILE, 151, pointer||size);

	if (pointer)
	{
		if (size)
		{
			result = GlobalReAlloc(pointer, size, GMEM_MOVEABLE);
		}
		else
		{
			GlobalFree(pointer);
			result = NULL;
		}
	}
	else
	{
		result = GlobalAlloc(GMEM_FIXED, size);
	}

	return result;
}

unsigned long system_get_used_memory_size(
	void *pointer)
{
	return GlobalSize(pointer);
}

void system_memory_information_get(
	system_memory_information *information)
{
	MEMORYSTATUS status;

	csmemset(&status, 0, sizeof(status));
	status.dwLength = sizeof(status);
	GlobalMemoryStatus(&status);

	csmemset(information, 0, sizeof(*information));
	information->free_physical_memory = status.dwAvailPhys;
	information->total_physical_memory = status.dwTotalPhys;

	return;
}

void system_show_wait_cursor(void)
{
	return;
}

void system_alert(
	char const *message)
{
	return;
}

void system_kill_screen_saver(void)
{
	return;
}

static char const *exception_code_get_string(
	unsigned long code)
{
	char const *string = NULL;

	switch (code)
	{
	case EXCEPTION_ACCESS_VIOLATION: string = "EXCEPTION_ACCESS_VIOLATION"; break;
	case EXCEPTION_DATATYPE_MISALIGNMENT: string = "EXCEPTION_DATATYPE_MISALIGNMENT"; break;
	case EXCEPTION_BREAKPOINT: string = "EXCEPTION_BREAKPOINT"; break;
	case EXCEPTION_SINGLE_STEP: string = "EXCEPTION_SINGLE_STEP"; break;
	case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: string = "EXCEPTION_ARRAY_BOUNDS_EXCEEDED"; break;
	case EXCEPTION_FLT_DENORMAL_OPERAND: string = "EXCEPTION_FLT_DENORMAL_OPERAND"; break;
	case EXCEPTION_FLT_DIVIDE_BY_ZERO: string = "EXCEPTION_FLT_DIVIDE_BY_ZERO"; break;
	case EXCEPTION_FLT_INEXACT_RESULT: string = "EXCEPTION_FLT_INEXACT_RESULT"; break;
	case EXCEPTION_FLT_INVALID_OPERATION: string = "EXCEPTION_FLT_INVALID_OPERATION"; break;
	case EXCEPTION_FLT_OVERFLOW: string = "EXCEPTION_FLT_OVERFLOW"; break;
	case EXCEPTION_FLT_STACK_CHECK: string = "EXCEPTION_FLT_STACK_CHECK"; break;
	case EXCEPTION_FLT_UNDERFLOW: string = "EXCEPTION_FLT_UNDERFLOW"; break;
	case EXCEPTION_INT_DIVIDE_BY_ZERO: string = "EXCEPTION_INT_DIVIDE_BY_ZERO"; break;
	case EXCEPTION_INT_OVERFLOW: string = "EXCEPTION_INT_OVERFLOW"; break;
	case EXCEPTION_PRIV_INSTRUCTION: string = "EXCEPTION_PRIV_INSTRUCTION"; break;
	case EXCEPTION_NONCONTINUABLE_EXCEPTION: string = "EXCEPTION_NONCONTINUABLE_EXCEPTION"; break;
	}

	return string;
}

long generic_exception_filter(
	unsigned long code,
	EXCEPTION_POINTERS *information)
{
	char const *string;

	string = exception_code_get_string(code);
	stack_walk_with_context(NULL, 0, information->ContextRecord);

	if (string)
	{
		error(_error_silent, "%s", string);
	}
	else
	{
		error(_error_silent, "unknown exception %08lX", code);
	}

	return EXCEPTION_EXECUTE_HANDLER;
}
