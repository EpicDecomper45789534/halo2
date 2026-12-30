/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/data.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\data.c"
#else
#define THIS_FILE "memory\\data.c"
#endif

#define DATA_ARRAY_SIGNATURE 'd@t@'
#define DATA_ITERATOR_SIGNATURE 'iter'
#define FIRST_DATUM_IDENTIFIER ((short)0x8000)

/* ---------- prototypes */

static void datum_initialize(struct data_array *data, struct datum_header *header);

/* ---------- code */

long data_allocation_size(
	short maximum_count,
	short size)
{
	return maximum_count * size + sizeof(struct data_array);
}

struct data_array *data_new(
	char const *name,
	short maximum_count,
	short size)
{
	struct data_array *data;

	data = (struct data_array *)match_malloc(THIS_FILE, 54, data_allocation_size(maximum_count, size));
	if (data)
	{
		data_initialize(data, name, maximum_count, size);
	}

	return data;
}

void data_initialize(
	struct data_array *data,
	char const *name,
	short maximum_count,
	short size)
{
	match_assert(THIS_FILE, 90, maximum_count>0);
	match_assert(THIS_FILE, 91, size>0);
	match_assert(THIS_FILE, 92, name);
	match_assert(THIS_FILE, 93, data);

	csmemset(data, 0, sizeof(struct data_array));
	csstrncpy(data->name, name, sizeof(data->name) - 1);
	data->maximum_count = maximum_count;
	data->size = size;
	data->signature = DATA_ARRAY_SIGNATURE;
	data->data = data + 1;
	data->valid = FALSE;
}

void data_dispose(
	struct data_array *data)
{
	data_verify(data);
	match_free(THIS_FILE, 126, data);
}

void data_make_invalid(
	struct data_array *data)
{
	data_verify(data);
	data->valid = FALSE;
}

long datum_new_at_index(
	struct data_array *data,
	long index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
	short identifier = DATUM_INDEX_TO_IDENTIFIER(index);

	data_verify(data);
	match_assert(THIS_FILE, 169, data->valid);

	if (absolute_index >= 0 && absolute_index < data->maximum_count && identifier)
	{
		struct datum_header *header = (struct datum_header *)((char *)data->data + absolute_index * data->size);

		if (!header->identifier)
		{
			data->actual_count += 1;
			if (absolute_index >= data->count) data->count = absolute_index + 1;
			datum_initialize(data, header);
			if (identifier)
			{
				header->identifier = identifier;
			}
			index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
		}
		else
		{
			index = NONE;
		}
	}
	else
	{
		index = NONE;
	}

	return index;
}

long datum_new(
	struct data_array *data)
{
	struct datum_header *header;
	short absolute_index;
	long index = NONE;

	data_verify(data);
	match_assert(THIS_FILE, 249, data->valid);

	for (absolute_index = data->first_free_absolute_index, header = (struct datum_header *)((char *)data->data + absolute_index * data->size);
		absolute_index < data->maximum_count;
		absolute_index++, header = (struct datum_header *)offset_pointer(header, data->size))
	{
		if (!header->identifier)
		{
			datum_initialize(data, header);
			data->actual_count += 1;
			data->first_free_absolute_index = absolute_index + 1;
			if (data->count <= absolute_index) data->count = absolute_index + 1;
			index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
			break;
		}
	}

	return index;
}

void datum_delete(
	struct data_array *data,
	long index)
{
	struct datum_header *header = (struct datum_header *)datum_get(data, index);
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);

	header->identifier = 0;
	if (absolute_index < data->first_free_absolute_index) data->first_free_absolute_index = absolute_index;
	if (absolute_index + 1 == data->count)
	{
		do
		{
			header = (struct datum_header *)offset_pointer(header, -data->size);
			data->count -= 1;
		}
		while (data->count > 0 && !header->identifier);
	}
	data->actual_count -= 1;
}

void data_delete_all(
	struct data_array *data)
{
	short absolute_index;

	data_verify(data);
	match_assert(THIS_FILE, 317, data->valid);

	data->count = 0;
	data->actual_count = 0;
	data->first_free_absolute_index = 0;
	csstrncpy((char *)&data->next_identifier, data->name, sizeof(data->next_identifier));
	data->next_identifier |= FIRST_DATUM_IDENTIFIER;

	for (absolute_index = 0; absolute_index < data->maximum_count; absolute_index++)
	{
		struct datum_header *header = (struct datum_header *)((char *)data->data + absolute_index * data->size);

		header->identifier = 0;
	}
}

void data_iterator_new(
	struct data_iterator *iterator,
	struct data_array *data)
{
	data_verify(data);
	match_assert(THIS_FILE, 340, data->valid);

	iterator->data = data;
	iterator->absolute_index = 0;
	iterator->index = NONE;
	iterator->signature = (unsigned long)data ^ DATA_ITERATOR_SIGNATURE;
}

void *data_iterator_next(
	struct data_iterator *iterator)
{
	short absolute_index;
	struct datum_header *header;
	void *result = NULL;

	match_vassert(THIS_FILE, 361, iterator->signature == ((unsigned long)iterator->data ^ DATA_ITERATOR_SIGNATURE), "uninitialized iterator passed to iterator_next()");
	data_verify(iterator->data);

	match_assert(THIS_FILE, 364, iterator->data->valid);

	absolute_index = iterator->absolute_index;
	header = (struct datum_header *)((char *)iterator->data->data + iterator->data->size * absolute_index);
	while (absolute_index < iterator->data->count)
	{
		long index = BUILD_DATUM_INDEX(header->identifier, absolute_index);

		absolute_index += 1;
		if (header->identifier)
		{
			iterator->index = index;
			result = header;
			break;
		}
		header = (struct datum_header *)offset_pointer(header, iterator->data->size);
	}
	iterator->absolute_index = absolute_index;

	return result;
}

long data_next_index(
	struct data_array *data,
	long index)
{
	long result = NONE;
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index) + 1;

	data_verify(data);
	match_assert(THIS_FILE, 396, data->valid);

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		struct datum_header *header = (struct datum_header *)((char *)data->data + absolute_index * data->size);

		do
		{
			if (header->identifier)
			{
				result = BUILD_DATUM_INDEX(header->identifier, absolute_index);
				break;
			}
			absolute_index += 1;
			header = (struct datum_header *)offset_pointer(header, data->size);
		}
		while (absolute_index < data->count);
	}

	return result;
}

long data_prev_index(
	struct data_array *data,
	long index)
{
	long result = NONE;
	short absolute_index;

	data_verify(data);
	match_assert(THIS_FILE, 451, data->valid);

	absolute_index = index == NONE ? data->count - 1 : DATUM_INDEX_TO_ABSOLUTE_INDEX(index) - 1;

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		struct datum_header *header = (struct datum_header *)((data->data ? (char *)data->data : NULL) + absolute_index * data->size);

		do
		{
			if (header->identifier)
			{
				result = BUILD_DATUM_INDEX(header->identifier, absolute_index);
				break;
			}
			header = (struct datum_header *)offset_pointer(header, -data->size);
		}
		while (absolute_index-- >= 0);
	}

	return result;
}

void *datum_try_and_get(
	struct data_array *data,
	long index)
{
	void *result = NULL;

	if (index != NONE)
	{
		short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		short identifier = DATUM_INDEX_TO_IDENTIFIER(index);

		match_assert(THIS_FILE, 491, data->valid);
		match_assert(THIS_FILE, 492, identifier || !data->identifier_zero_invalid);

		if (absolute_index >= 0 && absolute_index < data->maximum_count)
		{
			struct datum_header *header = (struct datum_header *)((char *)data->data + absolute_index * data->size);

			if (header->identifier && (!identifier || header->identifier == identifier))
			{
				result = header;
			}
		}
	}

	return result;
}

void *datum_get(
	struct data_array *data,
	long index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
	short identifier = DATUM_INDEX_TO_IDENTIFIER(index);

	match_assert(THIS_FILE, 516, data->valid);
	match_assert(THIS_FILE, 517, identifier || !data->identifier_zero_invalid);

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		struct datum_header *header = (struct datum_header *)((char *)data->data + absolute_index * data->size);

		if (header->identifier && (!identifier || identifier == header->identifier))
		{
			return header;
		}
	}

	match_vhalt(THIS_FILE, 532, csprintf(temporary, "%s index #%d (0x%x) is unused or changed", data->name, DATUM_INDEX_TO_ABSOLUTE_INDEX(index), index));

	return NULL;
}

void data_compact(
	struct data_array *data)
{
	void *temporary_data = match_malloc(THIS_FILE, 541, data->size * data->maximum_count);

	data_verify(data);
	match_assert(THIS_FILE, 544, data->valid);

	if (temporary_data)
	{
		short absolute_index;
		struct datum_header *header;
		short count;
		for (count = 0, absolute_index = 0, header = (struct datum_header *)data->data; absolute_index < data->count; absolute_index++, header = (struct datum_header *)offset_pointer(header, data->size))
		{
			if (header->identifier)
			{
				csmemcpy((char *)temporary_data + count * data->size, header, data->size);
				count += 1;
			}
		}

		csmemcpy(data->data, temporary_data, count * data->size);
		csmemset((char *)data->data + count * data->size, 0, (data->maximum_count - count) * data->size);
		data->actual_count = count;
		data->count = count;
		data->first_free_absolute_index = count;

		match_free(THIS_FILE, 567, temporary_data);
	}
}

void data_verify(
	struct data_array const *data)
{
	match_assert(THIS_FILE, 581, data);

	if (data->data &&
		data->signature == DATA_ARRAY_SIGNATURE &&
		data->maximum_count >= 0 &&
		data->count >= 0 &&
		data->count <= data->maximum_count &&
		data->first_free_absolute_index >= 0 &&
		data->first_free_absolute_index <= data->maximum_count &&
		data->actual_count >= 0 &&
		data->actual_count <= data->count)
	{
	}
	else
	{
		match_vhalt(THIS_FILE, 594, csprintf(temporary, "%s data array @%p is bad or not allocated", data->name, data));
	}
}

void data_make_valid(
	struct data_array *data)
{
	data_verify(data);
	data->valid = TRUE;
	data_delete_all(data);
}

static void datum_initialize(
	struct data_array *data,
	struct datum_header *header)
{
	csmemset(header, 0, data->size);
	header->identifier = data->next_identifier;
	data->next_identifier++;
	if (data->next_identifier == 0)
	{
		data->next_identifier = FIRST_DATUM_IDENTIFIER;
	}
}
