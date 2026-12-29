#ifndef __STACK_WALK_WINDOWS_H__
#define __STACK_WALK_WINDOWS_H__

/* ---------- headers */

#include "cseries/cseries.h"

#include <stdio.h>
#include <xtl.h>

/* ---------- types */

struct debug_symbol
{
	unsigned long address;
	unsigned long rva_base;
	unsigned long name_string_offset;
	unsigned long library_object_string_offset;
};

struct debug_symbol_table
{
	long number_of_symbols;
	char *string_storage;
	struct debug_symbol *symbols;
};

/* ---------- prototypes */

void stack_walk_initialize(void);
void stack_walk_dispose(void);
void stack_walk_disregard_symbol_names(boolean disregard);
unsigned long stack_walk_global_function_offset(void);
void stack_walk(short levels_to_ignore);
void stack_walk_with_context(FILE *stream, short levels_to_ignore, CONTEXT *context);
boolean load_symbol_table(char const *filename, struct debug_symbol_table *symbol_table, char const *timestamp);
void free_symbol_table(struct debug_symbol_table *symbol_table);
char const *symbol_name_from_address(unsigned long address, struct debug_symbol_table const *symbol_table);
unsigned long base_address_from_symbol_name(char const *name, struct debug_symbol_table const *symbol_table);

#endif
