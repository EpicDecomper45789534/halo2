/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "memory/byte_swapping.h"
#include "memory/static_arrays.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\byte_swapping.c"
#else
#define THIS_FILE "memory\\byte_swapping.c"
#endif

/* ---------- prototypes */

static void _byte_swap_data(struct byte_swap_definition *definition, void *data, byte_swap_code const *codes, long *total_size_in_bytes, long *total_size_in_codes);

/* ---------- globals */

static byte_swap_code byte_bs_codes[] = { _begin_bs_array, 1, sizeof(byte), _end_bs_array };
struct byte_swap_definition byte_bs_definition = { "byte", sizeof(byte), byte_bs_codes, THIS_FILE, 17, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code word_bs_codes[] = { _begin_bs_array, 1, sizeof(word), _end_bs_array };
struct byte_swap_definition word_bs_definition = { "word", sizeof(word), word_bs_codes, THIS_FILE, 18, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code long_bs_codes[] = { _begin_bs_array, 1, sizeof(long), _end_bs_array };
struct byte_swap_definition long_bs_definition = { "long", sizeof(long), long_bs_codes, THIS_FILE, 19, BYTE_SWAP_DEFINITION_SIGNATURE };

static byte_swap_code int64_bs_codes[] = { _begin_bs_array, 1, sizeof(__int64), _end_bs_array };
struct byte_swap_definition int64_bs_definition = { "int64", sizeof(__int64), int64_bs_codes, THIS_FILE, 20, BYTE_SWAP_DEFINITION_SIGNATURE };

/* ---------- code */

void byte_swap_data_explicit(
	char const *name,
	long size,
	byte_swap_code const *codes,
	long data_count,
	void *data)
{
	struct byte_swap_definition byte_swap_definition;

	match_assert(THIS_FILE, 71, codes);
	match_assert(THIS_FILE, 72, data_count>=0);
	match_assert(THIS_FILE, 73, size>=0);

	byte_swap_definition.name = name;
	byte_swap_definition.size = size;
	byte_swap_definition.codes = codes;
	byte_swap_definition.signature = BYTE_SWAP_DEFINITION_SIGNATURE;
	byte_swap_definition.verified = data ? TRUE : FALSE;
	byte_swap_definition.file = THIS_FILE;
	byte_swap_definition.line = 83;

	byte_swap_data(&byte_swap_definition, data, data_count);
}

long byte_swap_codes_size(
	char const *name,
	byte_swap_code const *codes)
{
	struct byte_swap_definition definition;
	long size_in_bytes;
	long size_in_codes;

	definition.name = name;
	definition.size = 0;
	definition.codes = codes;
	definition.signature = BYTE_SWAP_DEFINITION_SIGNATURE;
	definition.file = THIS_FILE;
	definition.line = 105;

	_byte_swap_data(&definition, NULL, codes, &size_in_bytes, &size_in_codes);

	return size_in_bytes;
}

void byte_swap_data(
	struct byte_swap_definition *definition,
	void *data,
	long data_count)
{
	match_assert(THIS_FILE, 117, definition);

#ifdef DEBUG
	if (!definition->verified && definition->size >= 0)
	{
		long size_in_bytes;
		long size_in_codes;

		_byte_swap_data(definition, NULL, definition->codes, &size_in_bytes, &size_in_codes);

		match_vassert(THIS_FILE, 128, size_in_bytes==definition->size, csprintf(temporary, "%s bs data @%p is #%d but should be #%d bytes", definition->name, definition, size_in_bytes, definition->size));

		if (size_in_bytes != definition->size)
		{
			display_debug_string(c_static_string<256>("%s(%d): %s bs data @%p is #%d but should be #%d bytes",
				definition->file ? definition->file : "<unknown>", definition->line, definition->name, definition, size_in_bytes, definition->size).get_string());
			__debugbreak();
		}

		definition->verified = TRUE;
	}
#endif

	if (data)
	{
		long data_index;

		for (data_index = 0; data_index < data_count; data_index++)
		{
			_byte_swap_data(definition, (byte *)data + data_index * definition->size, definition->codes, NULL, NULL);
		}
	}
}

void byte_swap_memory(
	void *memory,
	long count,
	byte_swap_code code)
{
	match_assert(THIS_FILE, 174, memory);
	match_assert(THIS_FILE, 175, count>=0);
	match_assert(THIS_FILE, 176, code==_1byte || code==_2byte || code==_4byte || code==_8byte);

	switch (code)
	{
	case _2byte:
		{
			unsigned short *data = (unsigned short *)memory;

			while (count-- > 0)
			{
				*data = SWAP2(*data);
				data++;
			}
		}
		break;
	case _4byte:
		{
			unsigned long *data = (unsigned long *)memory;

			while (count-- > 0)
			{
				*data = SWAP4(*data);
				data++;
			}
		}
		break;
	case _8byte:
		{
			unsigned __int64 *data = (unsigned __int64 *)memory;

			while (count-- > 0)
			{
				*data = SWAP8(*data);
				data++;
			}
		}
		break;
	}
}

static void _byte_swap_data(
	struct byte_swap_definition *definition,
	void *data,
	byte_swap_code const *codes,
	long *total_size_in_bytes,
	long *total_size_in_codes)
{
	long size_in_bytes = NONE;
	long codes_index = NONE;
	long array_size;
	long array_index;
	boolean done;

	match_vassert(THIS_FILE, 251, definition->signature==BYTE_SWAP_DEFINITION_SIGNATURE, c_static_string<256>("%s bs data has bad signature", definition->name).get_string());

	match_vassert(THIS_FILE, 256, codes[0]==_begin_bs_array, c_static_string<256>("%s bs data @%p.#0 has bad start #%d", definition->name, codes, definition->codes[0]).get_string());

	array_size = codes[1];

	match_vassert(THIS_FILE, 264, array_size>=0, c_static_string<256>("%s bs data @%p.#1 has invalid array size #%d", definition->name, codes, array_size).get_string());

	size_in_bytes = 0;

	for (array_index = 0; array_index < array_size; array_index++)
	{
		codes_index = 2;
		done = FALSE;

		while (!done)
		{
			byte_swap_code code = codes[codes_index];

			switch (code)
			{
			case _2byte:
				{
					if (data)
					{
						unsigned short *p = (unsigned short *)((byte *)data + size_in_bytes);
						unsigned short q = *p;

						q = SWAP2(q);
						*p = q;
					}

					codes_index += 1;
					size_in_bytes += sizeof(unsigned short);
				}
				break;
			case _4byte:
				{
					if (data)
					{
						unsigned long *p = (unsigned long *)((byte *)data + size_in_bytes);
						unsigned long q = *p;

						q = SWAP4(q);
						*p = q;
					}

					codes_index += 1;
					size_in_bytes += sizeof(unsigned long);
				}
				break;
			case _8byte:
				{
					if (data)
					{
						unsigned __int64 *p = (unsigned __int64 *)((byte *)data + size_in_bytes);
						unsigned __int64 q = *p;

						q = SWAP8(q);
						*p = q;
					}

					codes_index += 1;
					size_in_bytes += sizeof(unsigned __int64);
				}
				break;
			case _begin_bs_array:
				{
					long recursive_size_in_bytes;
					long recursive_size_in_codes;

					_byte_swap_data(definition, data ? (byte *)data + size_in_bytes : NULL, &codes[codes_index], &recursive_size_in_bytes, &recursive_size_in_codes);
					codes_index += recursive_size_in_codes;
					size_in_bytes += recursive_size_in_bytes;
				}
				break;
			case _end_bs_array:
				{
					codes_index += 1;
					done = TRUE;
				}
				break;
			case _extern_bs_definition:
				{
					struct byte_swap_definition *recursive_definition = (struct byte_swap_definition *)codes[codes_index + 1];
					long recursive_size_in_bytes;

					_byte_swap_data(recursive_definition, data ? (byte *)data + size_in_bytes : NULL, recursive_definition->codes, &recursive_size_in_bytes, NULL);
					codes_index += 2;
					size_in_bytes += recursive_size_in_bytes;
				}
				break;
			default:
				{
					if (code > 0)
					{
						codes_index += 1;
						size_in_bytes += code;
					}
					else
					{
						match_vhalt(THIS_FILE, 378, c_static_string<256>("%s bs @%p.#%d has invalid code #%d", definition->name, codes, codes_index, code).get_string());
					}
				}
				break;
			}
		}
	}

	if (total_size_in_bytes)
	{
		*total_size_in_bytes = size_in_bytes;
	}

	if (total_size_in_codes)
	{
		*total_size_in_codes = codes_index;
	}
}
