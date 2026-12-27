#include "memory/data.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\data.cpp"

#define NULL 0
#define LONG_MAX 0x7fffffffL
#define FLAG(bit) (1 << (bit))
#define TEST_BIT(flags, bit) (((flags) & FLAG(bit)) != 0)
#define SET_BIT(flags, bit, value) ((value) ? ((flags) |= FLAG(bit)) : ((flags) &= ~FLAG(bit)))
#define BIT_VECTOR_TEST_FLAG(vector, bit) ((((unsigned long const *)(vector))[(bit) >> LONG_BITS_BITS] & FLAG((bit) & (LONG_BITS - 1))) != 0)
#define match_vassert(file, line, expression, string) match_display_assert(file, line, expression, string, true)

#define DATA_ARRAY_GET_DATA(data) ((data)->data_ofs ? (void*)((byte*)(data) + (data)->data_ofs) : 0)
#define DATA_ARRAY_GET_BIT_VECTOR(data) ((data)->in_use_bit_vector_ofs ? (void*)((byte*)(data) + (data)->in_use_bit_vector_ofs) : 0)
#define match_data_get_header(line, array, index) ((s_datum_header *)((byte *)DATA_ARRAY_GET_DATA(match_assert_return(THIS_FILE, line, array)) + index*match_assert_return(THIS_FILE, line, array)->size))
#define match_datum_set_free(line, header) (match_assert_return(THIS_FILE, line, header)->identifier = 0)

typedef unsigned char byte;
long const k_unsigned_short_max = 0xFFFF;

class c_allocation_base
{
public:
	virtual void *allocate(size_t size, char const *file, long line, char const *type, char const *subtype, char const *name) = 0;
	virtual void deallocate(void *pointer, char const *file, long line) = 0;
};

extern c_allocation_base *g_no_allocation;
extern char *csstrnzcpy(char *destination, char const *source, size_t size);
extern "C" void *memcpy(void *destination, void const *source, size_t size);
#define csmemcpy memcpy

inline size_t align_address(size_t address, long alignment_bits)
{
	size_t mask = (long)((1ULL << alignment_bits) - 1);

	return (address + mask) & ~mask;
}

inline void *align_pointer(void *pointer, long alignment_bits)
{
	return (void *)align_address((size_t)pointer, alignment_bits);
}

inline void *offset_pointer(void *pointer, long offset)
{
	return (byte *)pointer + offset;
}

template<typename t_type>
__forceinline t_type *_assert_return(t_type *pointer, char const *string, char const *file, long line)
{
	match_vassert(file, line, pointer, string);
	return pointer;
}

#define match_assert_return(file, line, pointer) _assert_return( pointer, #pointer, file, line )

enum
{
	DATA_ARRAY_SIGNATURE = 'd@t@',
	DATA_ITERATOR_SIGNATURE = 'iter',
	DATA_PERSIST_DATUM_SIGNATURE = '!@#$',
	DATA_PERSIST_FOOTER_SIGNATURE = 'd@ft',

	UNUSED_DATUM_PATTERN = 0xBA,
	FIRST_DATUM_IDENTIFIER = 0x8000
};

struct s_data_array_persist_header
{
	char name[32];
	long size;
	long count;
	long actual_count;
	long next_identifier;
	unsigned long signature;
};

static void data_initialize_disconnected(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation, unsigned long *in_use_bit_vector);
static long data_next_absolute_index(s_data_array const *data, long absolute_index);
void data_set_protection(s_data_array const *data, long unproteced_element_count);

static void data_unprotect_all(s_data_array const *data)
{
	data_set_protection(data, data->maximum_count);
}

static void data_update_protection(s_data_array const *data)
{
	data_set_protection(data, data->count);
}

static bool data_should_verify_data_pattern(s_data_array const *data)
{
	bool result = TEST_BIT(data->flags, _data_array_verify_data_pattern_bit);

	return result;
}

static void data_seed_next_identifier(short *next_identifier, char const *name)
{
	byte *bytes = (byte *)next_identifier;

	for (long index = 0; index < sizeof(*next_identifier); index++)
	{
		bytes[index] = name[index];
	}
}

s_data_array *data_new(char const *name, long maximum_count, long size, long alignment_bits, char const *source_file, long source_line, c_allocation_base *allocation)
{
	long allocation_size = data_allocation_size(maximum_count, size, alignment_bits);
	s_data_array *data = (s_data_array *)allocation->allocate(allocation_size, source_file, source_line, "data", NULL, name);

	if (data)
	{
		data_initialize(data, name, maximum_count, size, alignment_bits, allocation);
		SET_BIT(data->flags, _data_array_protection_bit, true);
	}

	return data;
}

s_data_array *data_new_disconnected(char const *name, long maximum_count, long size, long alignment_bits, char const *source_file, long source_line, c_allocation_base *allocation)
{
	match_assert(THIS_FILE, 126, BIT_VECTOR_SIZE_IN_LONGS(maximum_count) <= (LONG_MAX/(sizeof(long))-sizeof(s_data_array)));

	long allocation_size = sizeof(s_data_array) + BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long);
	s_data_array *data = (s_data_array *)allocation->allocate(allocation_size, source_file, source_line, "data", NULL, name);

	if (data)
	{
		unsigned long *in_use_bit_vector = (unsigned long *)offset_pointer(data, sizeof(s_data_array));

		data_initialize_disconnected(data, name, maximum_count, size, alignment_bits, allocation, in_use_bit_vector);
	}

	return data;
}

void data_dispose(s_data_array *data, char const *source_file, long source_line)
{
	c_allocation_base *allocation = data->allocation;

	data_verify(data);
	data_unprotect_all(data);
	csmemset(data, 0, sizeof(*data));

	if (allocation)
	{
		allocation->deallocate(data, source_file, source_line);
	}
}

long data_allocation_size(long maximum_count, long size, long alignment_bits)
{
	match_assert(THIS_FILE, 179, maximum_count>0 && maximum_count<=k_unsigned_short_max);
	match_assert(THIS_FILE, 180, size>0);
	match_assert(THIS_FILE, 181, alignment_bits>=0);
	match_assert(THIS_FILE, 182, (size_t)size==align_address(size, alignment_bits));

	return sizeof(s_data_array) + maximum_count * size + (1ULL << alignment_bits) + BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long) - 1;
}

void data_initialize(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation)
{
	void *datums = align_pointer(data + 1, alignment_bits);
	unsigned long *in_use_bit_vector = (unsigned long *)offset_pointer(datums, maximum_count * size);

	data_initialize_disconnected(data, name, maximum_count, size, alignment_bits, allocation, in_use_bit_vector);

	data->data_ofs = (byte *)datums - (byte *)data;
	SET_BIT(data->flags, _data_array_disconnected_bit, false);
	SET_BIT(data->flags, _data_array_can_disconnect_bit, false);
	csmemset(DATA_ARRAY_GET_BIT_VECTOR(data), 0, BIT_VECTOR_SIZE_IN_LONGS(maximum_count) * sizeof(unsigned long));

	data_update_protection(data);
}

static void data_initialize_disconnected(s_data_array *data, char const *name, long maximum_count, long size, long alignment_bits, c_allocation_base *allocation, unsigned long *in_use_bit_vector)
{
	match_assert(THIS_FILE, 219, data);
	match_assert(THIS_FILE, 220, name);
	match_assert(THIS_FILE, 221, maximum_count>0 && maximum_count<=k_unsigned_short_max);
	match_assert(THIS_FILE, 222, size>0);
	match_assert(THIS_FILE, 223, alignment_bits>=0);
	match_assert(THIS_FILE, 224, (size_t)size==align_address(size, alignment_bits));
	match_assert(THIS_FILE, 225, allocation);
	match_assert(THIS_FILE, 226, in_use_bit_vector);

	csmemset(data, 0, sizeof(*data));
	csstrnzcpy(data->name, name, sizeof(data->name));
	data->maximum_count = maximum_count;
	data->size = size;
	data->alignment_bits = (byte)alignment_bits;
	data->signature = DATA_ARRAY_SIGNATURE;
	data->data_ofs = 0;
	data->valid = false;
	data->in_use_bit_vector_ofs = (byte *)in_use_bit_vector - (byte *)data;
	if (allocation != g_no_allocation)
	{
		data->allocation = allocation;
	}
	SET_BIT(data->flags, _data_array_disconnected_bit, true);
	SET_BIT(data->flags, _data_array_can_disconnect_bit, true);
	SET_BIT(data->flags, _data_array_verify_data_pattern_bit, true);
}

void data_disconnect(s_data_array *data)
{
	match_assert(THIS_FILE, 322, !TEST_BIT(data->flags, _data_array_disconnected_bit));
	match_assert(THIS_FILE, 323, SET_BIT(data->flags, _data_array_can_disconnect_bit, true));

	data_unprotect_all(data);
	SET_BIT(data->flags, _data_array_disconnected_bit, true);
	data->data_ofs = 0;
	data->valid = false;
}

void data_make_valid(s_data_array *data)
{
	match_assert(THIS_FILE, 337, data);

	data->valid = true;
	data_delete_all(data);
	data_verify(data);
}

void data_make_invalid(s_data_array *data)
{
	data_verify(data);
	data->valid = false;
}

void data_copy(s_data_array const *src, s_data_array *dst)
{
	long size = src->size;
	long index;

	match_assert(THIS_FILE, 365, src->size == dst->size);
	match_assert(THIS_FILE, 366, src->maximum_count == dst->maximum_count);

	/* an original bug: for NONE this reads far outside of the bit vector and always finds NONE, so nothing is copied */
	for (index = data_next_absolute_index(src, NONE);
		index != NONE;
		index = data_next_absolute_index(src, index))
	{
		s_datum_header *src_datum = match_data_get_header(370, src, index);
		s_datum_header *dst_datum = match_data_get_header(371, dst, index);

		if (!DATUM_IS_FREE(dst_datum))
		{
			datum_delete(dst, BUILD_DATUM_INDEX(dst_datum->identifier, index));
		}

		if (!DATUM_IS_FREE(src_datum))
		{
			datum_new_at_index(dst, BUILD_DATUM_INDEX(src_datum->identifier, index));
			match_assert(THIS_FILE, 383, dst_datum->identifier == src_datum->identifier);
			csmemcpy(dst_datum, src_datum, size);
		}
	}
}

long data_persist_compact_size(s_data_array const *data)
{
	return sizeof(s_data_array_persist_header) + data->actual_count * (sizeof(long) + data->size + sizeof(unsigned long)) + sizeof(unsigned long);
}

void data_delete_all(s_data_array *data)
{
	match_assert(THIS_FILE, 595, data);
	match_assert(THIS_FILE, 596, data->valid);
	match_assert(THIS_FILE, 597, DATA_ARRAY_GET_BIT_VECTOR(data));

	data_unprotect_all(data);

	data->count = 0;
	data->actual_count = 0;
	data->first_possibly_free_absolute_index = 0;

	data_seed_next_identifier(&data->next_identifier, data->name);
	data->next_identifier |= FIRST_DATUM_IDENTIFIER;
	data->isolated_next_identifier = ~data->next_identifier | FIRST_DATUM_IDENTIFIER;

	if (data_should_verify_data_pattern(data))
	{
		csmemset(DATA_ARRAY_GET_DATA(data), UNUSED_DATUM_PATTERN, data->maximum_count * data->size);
	}

	for (long index = 0; index < data->maximum_count; index++)
	{
		match_datum_set_free(618, match_data_get_header(618, data, index));
	}

	csmemset(DATA_ARRAY_GET_BIT_VECTOR(data), 0, BIT_VECTOR_SIZE_IN_LONGS(data->maximum_count) * sizeof(unsigned long));

	data_verify(data);
	data_update_protection(data);
}

void *datum_get(s_data_array *data, long index)
{
	long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
	s_datum_header *header = match_data_get_header(981, data, absolute_index);

	match_assert(THIS_FILE, 983, data);
	match_assert(THIS_FILE, 984, data->valid);
	match_vassert(THIS_FILE, 986, index != NONE,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s index NONE", data->name));
	match_vassert(THIS_FILE, 987, DATUM_INDEX_TO_IDENTIFIER(index) != 0,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_get() with an absolute index #%d", data->name, index));

	if (absolute_index < 0 || absolute_index >= data->count)
	{
		match_vassert(THIS_FILE, 992, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is out of range (%d)", data->name, absolute_index, index, data->count));
	}

	if (DATUM_IS_FREE(header))
	{
		match_vassert(THIS_FILE, 997, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is unused", data->name, absolute_index, index));
	}

	if (header->identifier != DATUM_INDEX_TO_IDENTIFIER(index))
	{
		match_vassert(THIS_FILE, 1002, false,
			csnzprintf(temporary, sizeof(temporary), "%s index #%d (0x%x) is changed, should be 0x%x", data->name, absolute_index, index, BUILD_DATUM_INDEX(header->identifier, absolute_index)));
	}

	match_assert(THIS_FILE, 1005, header==align_pointer(header, data->alignment_bits));

	return header;
}

void *datum_get_absolute(s_data_array *data, long absolute_index)
{
	s_datum_header *header = match_data_get_header(1017, data, absolute_index);

	match_assert(THIS_FILE, 1019, data);
	match_assert(THIS_FILE, 1020, data->valid);
	match_vassert(THIS_FILE, 1022, absolute_index != NONE,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s index NONE", data->name));
	match_vassert(THIS_FILE, 1023, DATUM_INDEX_TO_IDENTIFIER(absolute_index) == 0,
		csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_get_absolute() with a non absolute index #%d", data->name, absolute_index));

	if (absolute_index < 0 || absolute_index >= data->count)
	{
		match_vassert(THIS_FILE, 1028, false,
			csnzprintf(temporary, sizeof(temporary), "%s absolute index #%d is out of range (%d)", data->name, absolute_index, data->count));
	}

	if (DATUM_IS_FREE(header))
	{
		match_vassert(THIS_FILE, 1033, false,
			csnzprintf(temporary, sizeof(temporary), "%s absolute index #%d is unused", data->name, absolute_index));
	}

	match_assert(THIS_FILE, 1036, header==align_pointer(header, data->alignment_bits));

	return header;
}

void *datum_try_and_get(s_data_array const *data, long index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 1049, data);
	match_assert(THIS_FILE, 1050, data->valid);

	if (index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

		match_vassert(THIS_FILE, 1057, identifier != 0,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get() with an absolute index #%d", data->name, index));
		match_vassert(THIS_FILE, 1058, absolute_index >= 0 && absolute_index < data->maximum_count,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get() with an index 0x%08X outside maximum range [0, %d)", data->name, index, data->maximum_count));

		if (absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(1062, data, absolute_index);

			if (!DATUM_IS_FREE(header) && header->identifier == identifier)
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 1072, result==align_pointer(result, data->alignment_bits));

	return result;
}

void *datum_try_and_get_absolute(s_data_array const *data, long absolute_index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 1119, data);
	match_assert(THIS_FILE, 1120, data->valid);

	if (absolute_index != NONE)
	{
		match_vassert(THIS_FILE, 1124, DATUM_INDEX_TO_IDENTIFIER(absolute_index) == 0,
			csnzprintf(temporary, sizeof(temporary), "tried to access %s using datum_try_and_get_absolute() with a non absolute index #%d (0x%x)", data->name, DATUM_INDEX_TO_ABSOLUTE_INDEX(absolute_index), absolute_index));

		if (absolute_index >= 0 && absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(1129, data, absolute_index);

			if (!DATUM_IS_FREE(header))
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 1138, result==align_pointer(result, data->alignment_bits));

	return result;
}

void *datum_try_and_get_unsafe(s_data_array const *data, long index)
{
	void *result = NULL;

	match_assert(THIS_FILE, 1087, data);
	match_assert(THIS_FILE, 1088, data->valid);

	if (index != NONE)
	{
		long absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(index);
		long identifier = DATUM_INDEX_TO_IDENTIFIER(index);

		if (absolute_index >= 0 && absolute_index < data->count)
		{
			s_datum_header *header = match_data_get_header(1098, data, absolute_index);

			if (!DATUM_IS_FREE(header) && header->identifier == identifier)
			{
				result = header;
			}
		}
	}

	match_assert(THIS_FILE, 1108, result==align_pointer(result, data->alignment_bits));

	return result;
}

long datum_absolute_index_to_index(s_data_array *data, long absolute_index)
{
	long index = NONE;

	if (absolute_index != NONE)
	{
		s_datum_header *header = (s_datum_header *)datum_get_absolute(data, absolute_index);

		index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
	}

	return index;
}

void data_iterator_begin(s_data_iterator *iterator, s_data_array *data)
{
	data_verify(data);
	match_assert(THIS_FILE, 1164, data->valid);

	iterator->data = data;
	iterator->absolute_index = NONE;
	iterator->index = NONE;
	iterator->signature = (unsigned long)(size_t)data ^ DATA_ITERATOR_SIGNATURE;
}

void *data_iterator_next(s_data_iterator *iterator)
{
	long next_absolute_index;
	void *result;
	s_data_array *data = iterator->data;

	match_vassert(THIS_FILE, 1186, iterator->signature == ((unsigned long)(size_t)iterator->data ^ DATA_ITERATOR_SIGNATURE), "uninitialized iterator passed to iterator_next()");

	data_verify(data);
	match_assert(THIS_FILE, 1190, data->valid);

	next_absolute_index = data_next_absolute_index(data, iterator->absolute_index + 1);

	if (next_absolute_index != NONE)
	{
		s_datum_header *header = match_data_get_header(1196, data, next_absolute_index);

		iterator->absolute_index = next_absolute_index;
		iterator->index = BUILD_DATUM_INDEX(header->identifier, next_absolute_index);
		result = header;

		match_assert(THIS_FILE, 1202, iterator->index != NONE);
	}
	else
	{
		iterator->absolute_index = iterator->data->maximum_count;
		iterator->index = NONE;
		result = NULL;
	}

	match_assert(THIS_FILE, 1211, ((result == NULL) && (iterator->index == NONE)) || ((result != NULL) && (iterator->index != NONE)));

	return result;
}

long data_next_index(s_data_array *data, long index)
{
	long absolute_index = index == NONE ? 0 : DATUM_INDEX_TO_ABSOLUTE_INDEX(index) + 1;
	long next_absolute_index = data_next_absolute_index(data, absolute_index);

	return datum_absolute_index_to_index(data, next_absolute_index);
}

static long data_next_absolute_index(s_data_array const *data, long absolute_index)
{
	data_verify(data);
	match_assert(THIS_FILE, 1234, data->valid);

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		void *bit_vector = DATA_ARRAY_GET_BIT_VECTOR(data);
		for (; absolute_index < data->count; absolute_index++)
		{
			if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 1243, bit_vector), absolute_index))
			{
				return absolute_index;
			}
		}
	}

	return NONE;
}

long data_last_index(s_data_array *data)
{
	long index = NONE;
	long test;

	match_assert(THIS_FILE, 1314, data->valid);

	while ((test = data_next_index(data, index)) != NONE)
	{
		index = test;
	}

	return index;
}

long data_previous_index(s_data_array *data, long index)
{
	long prev_index = NONE;

	data_verify(data);
	match_assert(THIS_FILE, 1332, data->valid);

	long absolute_index = index == NONE ? data->count - 1 : DATUM_INDEX_TO_ABSOLUTE_INDEX(index) - 1;

	if (absolute_index >= 0 && absolute_index < data->count)
	{
		s_datum_header *header = match_data_get_header(1338, data, absolute_index);

		do
		{
			if (!DATUM_IS_FREE(header))
			{
				prev_index = BUILD_DATUM_INDEX(header->identifier, absolute_index);
				break;
			}

			header = (s_datum_header *)offset_pointer(header, -data->size);
		}
		while (absolute_index-- >= 0);
	}

	return prev_index;
}

void data_verify(s_data_array const *data)
{
	match_assert(THIS_FILE, 1405, data);

	if (data->signature == DATA_ARRAY_SIGNATURE &&
		data->maximum_count >= 0 &&
		data->count >= 0 &&
		data->count <= data->maximum_count &&
		data->first_possibly_free_absolute_index >= 0 &&
		data->first_possibly_free_absolute_index <= data->maximum_count &&
		data->actual_count >= 0 &&
		data->actual_count <= data->count &&
		(TEST_BIT(data->flags, _data_array_disconnected_bit) || DATA_ARRAY_GET_DATA(data)) &&
		DATA_ARRAY_GET_BIT_VECTOR(data))
	{
	}
	else
	{
		match_vassert(THIS_FILE, 1422, false,
			csnzprintf(temporary, sizeof(temporary), "%s data array @%p is bad or not allocated", data->name, data));
	}
}
