#ifndef __CSERIES_WINDOWS_H__
#define __CSERIES_WINDOWS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

struct _EXCEPTION_POINTERS;

typedef struct system_memory_information
{
	unsigned long free_physical_memory;
	unsigned long total_physical_memory;
} system_memory_information;

typedef struct system_unique_identifier
{
	byte bytes[16];
} system_unique_identifier;

/* ---------- prototypes */

void display_debug_string(char const *string);
void system_unique_identifier_get(system_unique_identifier *identifier);
boolean system_unique_identifiers_equal(system_unique_identifier const *a, system_unique_identifier const *b);
unsigned long system_milliseconds(void);
unsigned long system_seconds(void);
void system_get_user_name(char *name, short maximum_length);
unsigned long system_get_used_memory_size(void *pointer);
void system_memory_information_get(system_memory_information *information);
void system_show_wait_cursor(void);
void system_alert(char const *message);
void system_kill_screen_saver(void);
long generic_exception_filter(unsigned long code, struct _EXCEPTION_POINTERS *information);

#endif
