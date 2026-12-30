/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "memory/hashtable.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\memory\\hashtable.c"
#else
#define THIS_FILE "memory\\hashtable.c"
#endif

#define DEFAULT_HASH_POLYNOMIAL_SIZE 15

/* ---------- macros */

#define hashtable_valid(table) ((table) && (table)->key_size>0 && (table)->element_size>0 && \
	(table)->load_factor>0 && (table)->load_factor<=1 && \
	((table)->capacity_bits==NONE || FLAG((table)->capacity_bits)==(table)->entries.count))

/* ---------- prototypes */

static boolean hashtable_search(struct hashtable *table, void const *key, short *index_reference);
static void *hashtable_capacious_put(struct hashtable *table, void const *key);

/* ---------- globals */

short default_hash_polynomial[DEFAULT_HASH_POLYNOMIAL_SIZE] = { 3, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59 };

/* ---------- code */

void hashtable_new(
	struct hashtable *table,
	short key_size,
	short element_size,
	real load_factor,
	hashtable_hash_function hash,
	hashtable_equate_function equate)
{
	match_assert(THIS_FILE, 41, table);
	match_assert(THIS_FILE, 42, key_size>0);
	match_assert(THIS_FILE, 43, element_size>0);
	match_assert(THIS_FILE, 44, load_factor>0 && load_factor<=1);

	table->key_size = key_size;
	table->element_size = element_size;
	table->load_factor = load_factor;
	table->hash = hash;
	table->equate = equate;
	table->count = 0;
	table->capacity_bits = NONE;
	dynamic_array_new(&table->entries, key_size + element_size);
	table->use_flags = NULL;
}

void hashtable_set_user_data(
	struct hashtable *table,
	void *user_data)
{
	table->user_data = user_data;
}

void hashtable_delete(
	struct hashtable *table)
{
	match_assert(THIS_FILE, 110, hashtable_valid(table));

	dynamic_array_delete(&table->entries);
	if (table->use_flags)
	{
		match_free(THIS_FILE, 116, table->use_flags);
	}
}

short default_hash_function(
	void const *key,
	unsigned long size)
{
	short hash = 0;
	short index;

	for (index = 0; index < size; index++, key = (byte const *)key + 1)
	{
		if (index == DEFAULT_HASH_POLYNOMIAL_SIZE)
		{
			index = 0;
			size -= DEFAULT_HASH_POLYNOMIAL_SIZE;
		}
		hash += default_hash_polynomial[index] * *(byte const *)key;
	}

	return hash;
}

void *hashtable_get(
	struct hashtable *table,
	void const *key)
{
	void *result = NULL;
	short index;

	match_assert(THIS_FILE, 77, hashtable_valid(table));

	if (table->count && hashtable_search(table, key, &index))
	{
		result = (char *)dynamic_array_get_element(&table->entries, index, table->element_size) + table->key_size;
	}

	return result;
}

void hashtable_remove(
	struct hashtable *table,
	void const *key)
{
	short index;

	match_assert(THIS_FILE, 195, hashtable_valid(table));
	match_assert(THIS_FILE, 196, key);

	if (hashtable_search(table, key, &index))
	{
		short next_index = (index + 1) & ((unsigned short)table->entries.count - 1);

		while (BIT_VECTOR_TEST_FLAG(table->use_flags, next_index))
		{
			void *element = dynamic_array_get_element(&table->entries, next_index, table->element_size);
			long hash = table->hash ? table->hash(table->user_data, element) : default_hash_function(element, table->key_size);
			short ideal_index = hash & ((unsigned short)table->entries.count - 1);

			if ((ideal_index < next_index && index >= ideal_index && index < next_index) ||
				(ideal_index > next_index && (index >= ideal_index || index < next_index)))
			{
				csmemcpy(dynamic_array_get_element(&table->entries, index, table->element_size),
					dynamic_array_get_element(&table->entries, next_index, table->element_size),
					table->entries.element_size);
				index = next_index;
			}

			next_index = (next_index + 1) & ((unsigned short)table->entries.count - 1);
		}

		BIT_VECTOR_SET_FLAG(table->use_flags, index, FALSE);
	}
	else
	{
		match_vassert(THIS_FILE, 225, FALSE, "removing key not in hashtable");
	}
}

boolean hashtable_grow(
	struct hashtable *table,
	short growth_bits)
{
	boolean success = FALSE;
	short old_count = table->count;
	short old_capacity_bits = table->capacity_bits;
	long *old_use_flags = table->use_flags;
	struct dynamic_array old_entries = table->entries;
	short capacity;

	match_assert(THIS_FILE, 134, hashtable_valid(table));
	match_assert(THIS_FILE, 135, growth_bits>0);
	match_assert(THIS_FILE, 136, table->capacity_bits+growth_bits<SHORT_BITS);

	table->capacity_bits += growth_bits;
	capacity = FLAG(table->capacity_bits);
	table->count = 0;
	table->use_flags = (long *)match_malloc(THIS_FILE, 143, BIT_VECTOR_SIZE_IN_BYTES(capacity));

	if (table->use_flags)
	{
		dynamic_array_new(&table->entries, table->entries.element_size);
		if (dynamic_array_resize(&table->entries, capacity))
		{
			short index;

			csmemset(table->use_flags, 0, BIT_VECTOR_SIZE_IN_BYTES(capacity));
			for (index = 0; index < old_entries.count; index++)
			{
				if (BIT_VECTOR_TEST_FLAG(old_use_flags, index))
				{
					char *element = (char *)dynamic_array_get_element(&old_entries, index, old_entries.element_size);

					csmemcpy(hashtable_capacious_put(table, element), element + table->key_size, table->element_size);
				}
			}

			if (old_use_flags)
			{
				match_free(THIS_FILE, 168, old_use_flags);
			}
			dynamic_array_delete(&old_entries);
			success = TRUE;
		}
		else
		{
			match_free(THIS_FILE, 176, table->use_flags);
		}
	}

	if (!success)
	{
		table->capacity_bits = old_capacity_bits;
		table->count = old_count;
		table->use_flags = old_use_flags;
		table->entries = old_entries;
	}

	return success;
}

void *hashtable_put(
	struct hashtable *table,
	void const *key)
{
	match_assert(THIS_FILE, 93, hashtable_valid(table));

	if (table->capacity_bits == NONE || table->count >= table->entries.count * table->load_factor)
	{
		if (!hashtable_grow(table, (table->capacity_bits == NONE) + 1))
		{
			return NULL;
		}
	}

	return hashtable_capacious_put(table, key);
}


static boolean hashtable_search(
	struct hashtable *table,
	void const *key,
	short *index_reference)
{
	boolean found = FALSE;
	long probe_count = 0;
	long hash = table->hash ? table->hash(table->user_data, key) : default_hash_function(key, table->key_size);
	short index = ((unsigned short)table->entries.count - 1) & hash;

	while (BIT_VECTOR_TEST_FLAG(table->use_flags, index))
	{
		if ((short)probe_count >= table->count)
		{
			break;
		}

		if (table->equate ?
			table->equate(table->user_data, dynamic_array_get_element(&table->entries, index, table->element_size), key) :
			!csmemcmp(dynamic_array_get_element(&table->entries, index, table->element_size), key, table->key_size))
		{
			found = TRUE;
			break;
		}

		index = (index + 1) & ((unsigned short)table->entries.count - 1);
		probe_count++;
	}

	*index_reference = index;

	return found;
}

static void *hashtable_capacious_put(
	struct hashtable *table,
	void const *key)
{
	void *result = NULL;
	short index;

	if (hashtable_search(table, key, &index))
	{
		match_vassert(THIS_FILE, 241, FALSE, "putting key already in hashtable");
	}
	else
	{
		char *element = (char *)dynamic_array_get_element(&table->entries, index, table->element_size);

		csmemcpy(element, key, table->key_size);
		BIT_VECTOR_SET_FLAG(table->use_flags, index, TRUE);
		result = table->key_size + element;
		table->count++;
	}

	return result;
}
