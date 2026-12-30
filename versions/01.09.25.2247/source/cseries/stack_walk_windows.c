/*
STACK_WALK_WINDOWS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "cseries/errors.h"
#include "cseries/stack_walk_windows.h"

#include <ctype.h>
#include <stdlib.h>

#define THIS_FILE "c:\\halo\\SOURCE\\cseries\\stack_walk_windows.c"

/* ---------- constants */

#define MAXIMUM_SYMBOL_NAME_LENGTH 256
#define MAXIMUM_NUMBER_OF_STACK_FRAMES 64
#define MAXIMUM_LINE_LENGTH 16384
#define MAXIMUM_SYMBOL_DESCRIPTION_LENGTH 16384
#define SYMBOL_ALLOCATION_BLOCK_SIZE 4096
#define SYMBOL_STRING_BLOCK_SIZE 16384
/* an address this far behind the last symbol still belongs to it */
#define MAXIMUM_SYMBOL_SIZE 0xFFFF

/* ---------- prototypes */

static int __cdecl symbol_sort_proc(void const *a, void const *b);
static boolean is_valid_ebp(void);
static unsigned long walk_up(void);
static void initialize_stack_walk(CONTEXT const *context);
static void walk_stack_context(unsigned long *routine_addresses, unsigned long number_of_levels, unsigned long ignore_levels, unsigned long *levels_dumped);
static void walk_stack(unsigned long *routine_addresses, unsigned long number_of_levels, unsigned long ignore_levels, unsigned long *levels_dumped);

/* ---------- globals */

static unsigned long *current_ebp;
static unsigned long *old_ebp;
static long global_function_offset = NONE;
static boolean disregard_symbol_names;
static struct debug_symbol_table global_symbol_table;

/* ---------- code */

unsigned long stack_walk_global_function_offset(void)
{
	return global_function_offset == NONE ? 0 : global_function_offset;
}

void stack_walk_disregard_symbol_names(
	boolean disregard)
{
	disregard_symbol_names = disregard;

	return;
}

static int __cdecl symbol_sort_proc(
	void const *a,
	void const *b)
{
	struct debug_symbol const *symbol_a = (struct debug_symbol const *)a;
	struct debug_symbol const *symbol_b = (struct debug_symbol const *)b;

	if (!symbol_a->rva_base || symbol_a->rva_base > symbol_b->rva_base)
	{
		return 1;
	}
	else if (!symbol_b->rva_base || symbol_a->rva_base < symbol_b->rva_base)
	{
		return -1;
	}

	return 0;
}

void free_symbol_table(
	struct debug_symbol_table *symbol_table)
{
	match_assert(THIS_FILE, 549, symbol_table);

	if (symbol_table->string_storage)
	{
		match_free(THIS_FILE, 551, symbol_table->string_storage);
	}
	if (symbol_table->symbols)
	{
		match_free(THIS_FILE, 552, symbol_table->symbols);
	}

	symbol_table->number_of_symbols = 0;
	symbol_table->string_storage = NULL;
	symbol_table->symbols = NULL;

	return;
}

char const *symbol_name_from_address(
	unsigned long address,
	struct debug_symbol_table const *symbol_table)
{
	static char symbol_description[MAXIMUM_SYMBOL_DESCRIPTION_LENGTH];
	unsigned long rva = global_function_offset + address;
	long i;

	csstrcpy(symbol_description, "<unknown>");

	if (symbol_table->number_of_symbols > 0 &&
		rva >= symbol_table->symbols[0].rva_base &&
		rva < symbol_table->symbols[symbol_table->number_of_symbols - 1].rva_base + MAXIMUM_SYMBOL_SIZE)
	{
		for (i = 1; i < symbol_table->number_of_symbols; i++)
		{
			if (symbol_table->symbols[i - 1].rva_base <= rva && rva < symbol_table->symbols[i].rva_base)
			{
				_snprintf(symbol_description, MAXIMUM_SYMBOL_DESCRIPTION_LENGTH - 1, "%s + %04lX : %s",
					symbol_table->string_storage + symbol_table->symbols[i - 1].name_string_offset,
					rva - symbol_table->symbols[i - 1].rva_base,
					symbol_table->string_storage + symbol_table->symbols[i - 1].library_object_string_offset);
				break;
			}
		}
	}

	return symbol_description;
}

unsigned long base_address_from_symbol_name(
	char const *name,
	struct debug_symbol_table const *symbol_table)
{
	unsigned long result = NONE;
	long i;

	for (i = 1; i < symbol_table->number_of_symbols; i++)
	{
		char const *symbol_name = symbol_table->string_storage + symbol_table->symbols[i].name_string_offset;

		if (!csstrcmp(name, symbol_name))
		{
			result = symbol_table->symbols[i].rva_base;
		}
	}

	return result;
}

static boolean is_valid_ebp(void)
{
	return 0 == ((unsigned long)current_ebp & 3) && current_ebp >= old_ebp;
}

static unsigned long walk_up(void)
{
	unsigned long return_address = 0;

	if (current_ebp)
	{
		return_address = current_ebp[1];
		current_ebp = (unsigned long *)current_ebp[0];

		if (!is_valid_ebp())
		{
			current_ebp = NULL;
		}
		old_ebp = current_ebp;
	}

	return return_address;
}

static void initialize_stack_walk(
	CONTEXT const *context)
{
	old_ebp = (unsigned long *)context->Esp;
	current_ebp = (unsigned long *)context->Ebp;

	return;
}

static void walk_stack_context(
	unsigned long *routine_addresses,
	unsigned long number_of_levels,
	unsigned long ignore_levels,
	unsigned long *levels_dumped)
{
	unsigned long level;

	if (!is_valid_ebp())
	{
		current_ebp = NULL;
	}

	if (ignore_levels)
	{
		while (--ignore_levels)
		{
			walk_up();
		}
	}

	for (level = 0; level < number_of_levels; level++)
	{
		routine_addresses[level] = walk_up();
		if (!routine_addresses[level])
		{
			break;
		}
	}

	*levels_dumped = level;

	return;
}

static void walk_stack(
	unsigned long *routine_addresses,
	unsigned long number_of_levels,
	unsigned long ignore_levels,
	unsigned long *levels_dumped)
{
	unsigned long level;

	__asm
	{
		mov current_ebp, ebp
		mov old_ebp, esp
	}

	if (!is_valid_ebp())
	{
		current_ebp = NULL;
	}

	if (ignore_levels)
	{
		while (--ignore_levels)
		{
			walk_up();
		}
	}

	for (level = 0; level < number_of_levels; level++)
	{
		routine_addresses[level] = walk_up();
		if (!routine_addresses[level])
		{
			break;
		}
	}

	*levels_dumped = level;

	return;
}

void stack_walk_dispose(void)
{
	global_function_offset = NONE;
	disregard_symbol_names = FALSE;
	free_symbol_table(&global_symbol_table);

	return;
}

void stack_walk_with_context(
	FILE *stream,
	short levels_to_ignore,
	CONTEXT *context)
{
	unsigned long routine_addresses[MAXIMUM_NUMBER_OF_STACK_FRAMES] = { 0 };
	unsigned long levels_dumped;
	long i;

	if (context)
	{
		initialize_stack_walk(context);
		walk_stack_context(routine_addresses, MAXIMUM_NUMBER_OF_STACK_FRAMES, levels_to_ignore, &levels_dumped);
	}
	else
	{
		walk_stack(routine_addresses, MAXIMUM_NUMBER_OF_STACK_FRAMES, levels_to_ignore, &levels_dumped);
	}

	if (!stream)
	{
		error(_error_silent, "Printing stuff for Mat's edification");

		for (i = levels_dumped - 1; i >= levels_to_ignore; i--)
		{
			unsigned long address = routine_addresses[i] + *(unsigned long *)(routine_addresses[i] - 4);

			error(_error_silent, "%08lX %s", address,
				global_symbol_table.number_of_symbols && !disregard_symbol_names ? symbol_name_from_address(address, &global_symbol_table) : "?????");
		}
	}

	if (context)
	{
		unsigned long instruction = *(unsigned long *)context->Eip;
		unsigned long byte0 = instruction & 0xFF;
		unsigned long byte1 = (instruction >> 8) & 0xFF;
		unsigned long byte2 = (instruction >> 16) & 0xFF;
		unsigned long byte3 = instruction >> 24;

		error(_error_silent, "EAX: 0x%08lX", context->Eax);
		error(_error_silent, "EBX: 0x%08lX", context->Ebx);
		error(_error_silent, "ECX: 0x%08lX", context->Ecx);
		error(_error_silent, "EDX: 0x%08lX", context->Edx);
		error(_error_silent, "EDI: 0x%08lX", context->Edi);
		error(_error_silent, "ESI: 0x%08lX", context->Esi);
		error(_error_silent, "EBP: 0x%08lX", context->Ebp);
		error(_error_silent, "ESP: 0x%08lX", context->Esp);
		error(_error_silent, "EIP: 0x%08lX, %02lX %02lX %02lX %02lX %s", context->Eip,
			byte0, byte1, byte2, byte3,
			global_symbol_table.number_of_symbols && !disregard_symbol_names ? symbol_name_from_address(context->Eip, &global_symbol_table) : "?????");
	}

	for (i = levels_dumped - 1; i >= levels_to_ignore; i--)
	{
		if (!stream)
		{
			error(_error_silent, "%08lX %s", routine_addresses[i],
				global_symbol_table.number_of_symbols && !disregard_symbol_names ? symbol_name_from_address(routine_addresses[i], &global_symbol_table) : "?????");
		}
		else
		{
			fprintf(stream, "%08lX %s\n", routine_addresses[i],
				global_symbol_table.number_of_symbols && !disregard_symbol_names ? symbol_name_from_address(routine_addresses[i], &global_symbol_table) : "?????");
		}
	}

	return;
}

boolean load_symbol_table(
	char const *filename,
	struct debug_symbol_table *symbol_table,
	char const *timestamp)
{
	FILE *file;

	match_assert(THIS_FILE, 256, symbol_table);

	csmemset(symbol_table, 0, sizeof(*symbol_table));

	file = fopen(filename, "r");
	if (!file)
	{
		error(_error_silent, "Couldn't read map file '%s'", filename);
	}
	else
	{
		char line[MAXIMUM_LINE_LENGTH] = "";
		boolean success = TRUE;

		if (fgets(line, MAXIMUM_LINE_LENGTH, file))
		{
			while (success)
			{
				if (fgets(line, MAXIMUM_LINE_LENGTH, file))
				{
					if (strstr(line, "Lib:Object"))
					{
						break;
					}
					if (strstr(line, "Timestamp"))
					{
						strstr(line, timestamp);
					}
				}
				else
				{
					success = FALSE;
				}
			}

			if (!success)
			{
				error(_error_silent, "map file appears corrupt");
			}
			else
			{
				unsigned long string_storage_size = 0;
				unsigned long string_storage_used = 0;
				unsigned long symbol_storage_size = 0;
				boolean map_file_corrupt = FALSE;
				boolean out_of_memory = FALSE;
				char last_object_file_name[MAXIMUM_SYMBOL_NAME_LENGTH];
				unsigned long last_object_file_string_offset;

				csstrcpy(last_object_file_name, "nothing");
				last_object_file_string_offset = NONE;

				while (fgets(line, MAXIMUM_LINE_LENGTH, file))
				{
					char const *delimiters = " \t\n\r";
					char *end_string = NULL;
					char *token;
					unsigned long symbol_address;
					unsigned long symbol_rva_base;
					char symbol_name[MAXIMUM_SYMBOL_NAME_LENGTH];
					char library_object_file_name[MAXIMUM_SYMBOL_NAME_LENGTH];
					struct debug_symbol *symbol;

					token = csstrtok(line, ":");
					if (!token || *token != ' ')
					{
						continue;
					}

					token = csstrtok(NULL, delimiters);
					if (!token)
					{
						map_file_corrupt = TRUE;
						break;
					}
					symbol_address = strtoul(token, &end_string, 16);

					token = csstrtok(NULL, delimiters);
					if (token)
					{
						csstrncpy(symbol_name, token, MAXIMUM_SYMBOL_NAME_LENGTH - 1);
						symbol_name[MAXIMUM_SYMBOL_NAME_LENGTH - 1] = 0;
					}
					else
					{
						/* the static symbols come after the entry point */
						if (!strstr(line, "entry point at"))
						{
							map_file_corrupt = TRUE;
							break;
						}
						fgets(line, MAXIMUM_LINE_LENGTH, file);
						if (!isspace(line[0]))
						{
							map_file_corrupt = TRUE;
							break;
						}
						fgets(line, MAXIMUM_LINE_LENGTH, file);
						if (!strstr(line, "Static symbols"))
						{
							map_file_corrupt = TRUE;
							break;
						}
						fgets(line, MAXIMUM_LINE_LENGTH, file);
						if (!isspace(line[0]))
						{
							map_file_corrupt = TRUE;
							break;
						}
						fgets(line, MAXIMUM_LINE_LENGTH, file);
						token = csstrtok(line, ":");
						if (!token || *token != ' ')
						{
							map_file_corrupt = TRUE;
							break;
						}
						token = csstrtok(NULL, delimiters);
						if (!token)
						{
							map_file_corrupt = TRUE;
							break;
						}
						symbol_address = strtoul(token, &end_string, 16);
						token = csstrtok(NULL, delimiters);
						if (token)
						{
							csstrncpy(symbol_name, token, MAXIMUM_SYMBOL_NAME_LENGTH - 1);
							symbol_name[MAXIMUM_SYMBOL_NAME_LENGTH - 1] = 0;
						}
					}

					token = csstrtok(NULL, delimiters);
					if (!token)
					{
						map_file_corrupt = TRUE;
						break;
					}
					symbol_rva_base = strtoul(token, &end_string, 16);

					if (!csstrcmp(symbol_name, "_load_symbol_table"))
					{
						global_function_offset = symbol_rva_base - (unsigned long)load_symbol_table;
					}

					if (!end_string)
					{
						map_file_corrupt = TRUE;
						break;
					}
					end_string += 5;
					token = csstrtok(end_string, delimiters);
					if (!token)
					{
						map_file_corrupt = TRUE;
						break;
					}
					csstrncpy(library_object_file_name, token, MAXIMUM_SYMBOL_NAME_LENGTH - 1);
					library_object_file_name[MAXIMUM_SYMBOL_NAME_LENGTH - 1] = 0;

					if ((unsigned long)symbol_table->number_of_symbols >= symbol_storage_size)
					{
						struct debug_symbol *symbols;

						symbol_storage_size += SYMBOL_ALLOCATION_BLOCK_SIZE;
						symbols = (struct debug_symbol *)match_realloc(THIS_FILE, 454, symbol_table->symbols, symbol_storage_size * sizeof(struct debug_symbol));
						if (!symbols)
						{
							out_of_memory = TRUE;
							break;
						}
						symbol_table->symbols = symbols;
					}

					if (string_storage_used + csstrlen(symbol_name) + 1 + csstrlen(library_object_file_name) + 1 >= string_storage_size)
					{
						char *string_storage;

						string_storage_size += SYMBOL_STRING_BLOCK_SIZE;
						string_storage = (char *)match_realloc(THIS_FILE, 471, symbol_table->string_storage, string_storage_size);
						if (!string_storage)
						{
							out_of_memory = TRUE;
							break;
						}
						symbol_table->string_storage = string_storage;
						match_vassert(THIS_FILE, 482, string_storage_used + csstrlen(symbol_name) + 1 + csstrlen(library_object_file_name) + 1 < string_storage_size, "string_storage_used + strlen(symbol_name) + 1 + strlen(library_object_file_name) + 1 < string_storage_size");
					}

					symbol = &symbol_table->symbols[symbol_table->number_of_symbols++];
					symbol->address = symbol_address;
					symbol->rva_base = symbol_rva_base;

					match_vassert(THIS_FILE, 489, string_storage_used + csstrlen(symbol_name) + 1 < string_storage_size, "string_storage_used + strlen(symbol_name) + 1 < string_storage_size");
					csstrcpy(symbol_table->string_storage + string_storage_used, symbol_name);
					symbol->name_string_offset = string_storage_used;
					string_storage_used += csstrlen(symbol_name) + 1;

					if (!csstrcmp(last_object_file_name, library_object_file_name))
					{
						symbol->library_object_string_offset = last_object_file_string_offset;
					}
					else
					{
						match_vassert(THIS_FILE, 501, string_storage_used + csstrlen(library_object_file_name) + 1 < string_storage_size, "string_storage_used + strlen(library_object_file_name) + 1 < string_storage_size");
						csstrcpy(symbol_table->string_storage + string_storage_used, library_object_file_name);
						symbol->library_object_string_offset = string_storage_used;
						string_storage_used += csstrlen(library_object_file_name) + 1;
						last_object_file_string_offset = symbol->library_object_string_offset;
						csstrcpy(last_object_file_name, library_object_file_name);
					}
				}

				if (out_of_memory)
				{
					error(_error_silent, "could not allocate enough memory for map file");
					free_symbol_table(symbol_table);
				}
				else if (map_file_corrupt)
				{
					error(_error_silent, "map file appears corrupt");
					free_symbol_table(symbol_table);
				}
			}
		}

		fclose(file);
	}

	if (symbol_table->number_of_symbols > 0)
	{
		qsort(symbol_table->symbols, symbol_table->number_of_symbols, sizeof(struct debug_symbol), symbol_sort_proc);

		while (!symbol_table->symbols[symbol_table->number_of_symbols - 1].rva_base)
		{
			symbol_table->number_of_symbols--;
		}
	}

	return symbol_table->number_of_symbols > 0;
}

void stack_walk_initialize(void)
{
#ifdef DEBUG
	load_symbol_table("d:\\cachebeta.map", &global_symbol_table, "Thu Aug 23 16:11:48 2001");
	if (global_function_offset == NONE)
	{
		global_function_offset = 0;
	}

#endif

	return;
}

void stack_walk(
	short levels_to_ignore)
{
	stack_walk_with_context(NULL, levels_to_ignore + 1, NULL);

	return;
}
