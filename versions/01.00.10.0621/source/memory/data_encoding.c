/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/byte_swapping.h"
#include "memory/data_encoding.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\data_encoding.c"
#else
#define THIS_FILE "memory\\data_encoding.c"
#endif

/* ---------- code */

void data_encode_new(struct data_encoding_state *state, void *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 21, buffer);
	match_assert(THIS_FILE, 22, buffer_size>=0);

	csmemset(state, 0, sizeof(*state));
	state->buffer = buffer;
	state->buffer_size = buffer_size;
}

boolean data_encode_memory(struct data_encoding_state *state, void *buffer, short count, long code)
{
	long size;

	match_assert(THIS_FILE, 39, state && state->buffer && state->offset>=0 && state->offset<state->buffer_size);

	switch (code)
	{
	case _1byte:
		size = count;
		break;
	case _2byte:
		size = count * sizeof(word);
		break;
	case _4byte:
		size = count * sizeof(long);
		break;
	case _8byte:
		size = count * sizeof(unsigned __int64);
		break;
	default:
		match_halt(THIS_FILE, 47);
	}

	if (state->offset + size <= state->buffer_size && !state->overflow_flag)
	{
		void *destination_buffer = (byte *)state->buffer + state->offset;

		if (buffer)
		{
			csmemcpy(destination_buffer, buffer, size);
		}
		else
		{
			csmemset(destination_buffer, 0, size);
		}

		if (code != _1byte)
		{
			byte_swap_memory(destination_buffer, count, code);
		}

		state->offset += size;
	}
	else
	{
		state->overflow_flag = TRUE;
	}

	return !state->overflow_flag;
}

boolean data_encode_integer(struct data_encoding_state *state, long value, long maximum_value)
{
	match_assert(THIS_FILE, 80, maximum_value>0);

	if (maximum_value <= UNSIGNED_CHAR_MAX)
	{
		byte temp = (byte)value;

		data_encode_memory(state, &temp, 1, _1byte);
	}
	else if (maximum_value <= UNSIGNED_SHORT_MAX)
	{
		short temp = (short)value;

		data_encode_memory(state, &temp, 1, _2byte);
	}
	else
	{
		long temp = value;

		data_encode_memory(state, &temp, 1, _4byte);
	}

	return !state->overflow_flag;
}

boolean data_encode_structures(struct data_encoding_state *state, void *source_structures, short structure_count, struct byte_swap_definition *bs_definition)
{
	void *destination_structures;
	short structures_size;

	match_assert(THIS_FILE, 106, state && state->buffer && state->offset>=0 && state->offset<state->buffer_size);
	match_assert(THIS_FILE, 107, source_structures);
	match_assert(THIS_FILE, 108, bs_definition);

	structures_size = structure_count * bs_definition->size;

	if (structures_size > 0)
	{
		if (state->offset + structures_size <= state->buffer_size && !state->overflow_flag)
		{
			destination_structures = (byte *)state->buffer + state->offset;
			csmemcpy(destination_structures, source_structures, structures_size);
			byte_swap_data(bs_definition, destination_structures, structure_count);
			state->offset += structures_size;
		}
		else
		{
			state->overflow_flag = TRUE;
		}
	}

	return !state->overflow_flag;
}

boolean data_encode_array(struct data_encoding_state *state, long element_count_size, void *source_array, long element_count, struct byte_swap_definition *bs_definition)
{
	match_assert(THIS_FILE, 137, state && state->buffer && state->offset>=0 && state->offset<state->buffer_size);
	match_assert(THIS_FILE, 138, source_array);
	match_assert(THIS_FILE, 139, bs_definition);
	match_assert(THIS_FILE, 140, element_count>=0);

	switch (element_count_size)
	{
	case _1byte:
		{
			byte temp;

			match_assert(THIS_FILE, 146, element_count<=UNSIGNED_CHAR_MAX);
			temp = (byte)element_count;
			data_encode_memory(state, &temp, 1, _1byte);
		}
		break;
	case _2byte:
		{
			short temp;

			match_assert(THIS_FILE, 150, element_count<=UNSIGNED_SHORT_MAX);
			temp = (short)element_count;
			data_encode_memory(state, &temp, 1, _2byte);
		}
		break;
	case _4byte:
		{
			long temp = element_count;

			data_encode_memory(state, &temp, 1, _4byte);
		}
		break;
	case _8byte:
		{
			unsigned __int64 temp = element_count;

			data_encode_memory(state, &temp, 1, _8byte);
		}
		break;
	default:
		match_halt(THIS_FILE, 161);
	}

	data_encode_structures(state, source_array, (short)element_count, bs_definition);

	return !state->overflow_flag;
}

boolean data_encode_string(struct data_encoding_state *state, char *source_string, short maximum_string_length)
{
	short string_length = (short)strnlen(source_string, (long)maximum_string_length);
	char *destination_string = (char *)state->buffer + state->offset;

	match_assert(THIS_FILE, 178, state->offset+string_length+1<=state->buffer_size);

	if (state->offset + string_length + 1 <= state->buffer_size && !state->overflow_flag)
	{
		csstrncpy(destination_string, source_string, string_length);
		destination_string[string_length] = 0;
		state->offset += string_length + 1;
	}
	else
	{
		state->overflow_flag = TRUE;
	}

	return !state->overflow_flag;
}

void data_decode_new(struct data_encoding_state *state, void *buffer, long buffer_size)
{
	match_assert(THIS_FILE, 200, buffer);
	match_assert(THIS_FILE, 201, buffer_size>=0);

	csmemset(state, 0, sizeof(*state));
	state->buffer = buffer;
	state->buffer_size = buffer_size;
}

void *data_decode_structures(struct data_encoding_state *state, short structure_count, struct byte_swap_definition *bs_definition)
{
	short structures_size;
	void *result = NULL;

	match_assert(THIS_FILE, 218, state && state->buffer && state->offset>=0 && state->offset<=state->buffer_size);
	match_assert(THIS_FILE, 219, structure_count>=0);
	match_assert(THIS_FILE, 220, bs_definition);

	structures_size = structure_count * bs_definition->size;

	if (state->offset + structures_size <= state->buffer_size && !state->overflow_flag)
	{
		void *structures = (byte *)state->buffer + state->offset;

		if (structures_size)
		{
			byte_swap_data(bs_definition, structures, structure_count);
			state->offset += structures_size;
		}

		result = structures;
	}
	else
	{
		state->overflow_flag = TRUE;
	}

	return result;
}

void *data_decode_memory(struct data_encoding_state *state, short count, long code)
{
	void *result = NULL;
	long size;

	match_assert(THIS_FILE, 252, state && state->buffer && state->offset>=0 && state->offset<=state->buffer_size);
	match_assert(THIS_FILE, 253, count>=0);

	switch (code)
	{
	case _1byte:
		size = count;
		break;
	case _2byte:
		size = count * sizeof(word);
		break;
	case _4byte:
		size = count * sizeof(long);
		break;
	case _8byte:
		size = count * sizeof(unsigned __int64);
		break;
	default:
		match_halt(THIS_FILE, 261);
	}

	if (state->offset + size <= state->buffer_size && !state->overflow_flag)
	{
		result = (byte *)state->buffer + state->offset;

		if (code != _1byte)
		{
			byte_swap_memory(result, count, code);
		}

		state->offset += size;
	}
	else
	{
		state->overflow_flag = TRUE;
	}

	return result;
}

byte data_decode_byte(struct data_encoding_state *state)
{
	byte *byte_reference = (byte *)data_decode_memory(state, 1, _1byte);

	return byte_reference ? *byte_reference : 0;
}

short data_decode_short(struct data_encoding_state *state)
{
	short *short_reference = (short *)data_decode_memory(state, 1, _2byte);

	return short_reference ? *short_reference : 0;
}

long data_decode_long(struct data_encoding_state *state)
{
	long *long_reference = (long *)data_decode_memory(state, 1, _4byte);

	return long_reference ? *long_reference : 0;
}

unsigned __int64 data_decode_int64(struct data_encoding_state *state)
{
	unsigned __int64 *int64_reference = (unsigned __int64 *)data_decode_memory(state, 1, _8byte);

	return int64_reference ? *int64_reference : 0;
}

long data_decode_integer(struct data_encoding_state *state, long maximum_value)
{
	long result;

	match_assert(THIS_FILE, 317, maximum_value>0);

	if (maximum_value <= UNSIGNED_CHAR_MAX)
	{
		result = data_decode_byte(state);
	}
	else if (maximum_value <= UNSIGNED_SHORT_MAX)
	{
		result = data_decode_short(state);
	}
	else
	{
		result = data_decode_long(state);
	}

	return result;
}

void *data_decode_array(struct data_encoding_state *state, long element_count_size, long *element_count_reference, long maximum_element_count, struct byte_swap_definition *bs_definition)
{
	long element_count;
	void *result;

	match_assert(THIS_FILE, 344, state && state->buffer && state->offset>=0 && state->offset<state->buffer_size);
	match_assert(THIS_FILE, 345, element_count_reference);
	match_assert(THIS_FILE, 346, maximum_element_count>0);
	match_assert(THIS_FILE, 347, bs_definition);

	switch (element_count_size)
	{
	case _1byte:
		element_count = data_decode_byte(state);
		break;
	case _2byte:
		element_count = data_decode_short(state);
		break;
	case _4byte:
		element_count = data_decode_long(state);
		break;
	case _8byte:
		element_count = (long)data_decode_int64(state);
		break;
	default:
		match_halt(THIS_FILE, 366);
	}

	if (!state->overflow_flag && element_count >= 0 && element_count <= maximum_element_count)
	{
		*element_count_reference = element_count;
		result = data_decode_structures(state, (short)element_count, bs_definition);
	}
	else
	{
		result = NULL;
	}

	return result;
}

char *data_decode_string(struct data_encoding_state *state, short maximum_string_length)
{
	char *string = (char *)state->buffer + state->offset;
	short string_length;
	char *result = NULL;

	for (string_length = 0; TRUE; string_length++)
	{
		if (state->offset + string_length >= state->buffer_size)
		{
			state->overflow_flag = TRUE;
			break;
		}

		if (!string[string_length])
		{
			state->offset += string_length + 1;
			result = string;
			break;
		}
	}

	return result;
}
