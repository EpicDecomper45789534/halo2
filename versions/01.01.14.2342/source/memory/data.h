#ifndef __DATA_H__
#define __DATA_H__

#include "cseries/cseries.h"

/* ---------- constants */

#define DATUM_INDEX_TO_ABSOLUTE_INDEX(index) ((index) & 0xFFFF)
#define DATUM_INDEX_TO_IDENTIFIER(index) ((index) >> 16)
#define BUILD_DATUM_INDEX(identifier, absolute_index) (((identifier) << 16) | (absolute_index))
#define DATUM_IS_FREE(header) ((header)->identifier == 0)

#ifdef DEBUG
#define DATUM_GET(data, index, type) ((type *)datum_get(data, index))
#else
#define DATUM_GET(array, index, type) (&((type *)(array)->data)[DATUM_INDEX_TO_ABSOLUTE_INDEX(index)])
#endif

/* ---------- types */

struct datum_header
{
	short identifier;
};

struct data_array
{
	char name[32];
	short maximum_count;
	short size;
	boolean valid;
	boolean identifier_zero_invalid;
	unsigned long signature;
	short first_free_absolute_index;
	short count;
	short actual_count;
	short next_identifier;
	void *data;
};

struct data_iterator
{
	struct data_array *data;
	short absolute_index;
	long index;
	unsigned long signature;
};

/* ---------- prototypes */

long data_allocation_size(short maximum_count, short size);
void data_initialize(struct data_array *data, char const *name, short maximum_count, short size);
void *datum_try_and_get(struct data_array *data, long index);
void *datum_get(struct data_array *data, long index);
void data_verify(struct data_array const *data);
struct data_array *data_new(char const *name, short maximum_count, short size);
void data_dispose(struct data_array *data);
void data_make_invalid(struct data_array *data);
long datum_new_at_index(struct data_array *data, long index);
long datum_new(struct data_array *data);
void datum_delete(struct data_array *data, long index);
void data_delete_all(struct data_array *data);
void data_iterator_new(struct data_iterator *iterator, struct data_array *data);
void *data_iterator_next(struct data_iterator *iterator);
long data_next_index(struct data_array *data, long index);
long data_prev_index(struct data_array *data, long index);
void data_compact(struct data_array *data);
void data_make_valid(struct data_array *data);

#endif
