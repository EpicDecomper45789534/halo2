#ifndef __HASHTABLE_H__
#define __HASHTABLE_H__

#include "cseries/cseries.h"
#include "memory/array.h"

/* ---------- types */

typedef short (*hashtable_hash_function)(void *user_data, void const *key);
typedef boolean (*hashtable_equate_function)(void *user_data, void const *element_key, void const *key);

struct hashtable
{
	short key_size;
	short element_size;
	short count;
	short capacity_bits;
	real load_factor;
	void *user_data;
	hashtable_hash_function hash;
	hashtable_equate_function equate;
	long *use_flags;
	struct dynamic_array entries;
};

/* ---------- prototypes */

void hashtable_new(struct hashtable *table, short key_size, short element_size, real load_factor, hashtable_hash_function hash, hashtable_equate_function equate);
void hashtable_set_user_data(struct hashtable *table, void *user_data);
void hashtable_delete(struct hashtable *table);
short default_hash_function(void const *key, unsigned long size);
void *hashtable_get(struct hashtable *table, void const *key);
void hashtable_remove(struct hashtable *table, void const *key);
boolean hashtable_grow(struct hashtable *table, short growth_bits);
void *hashtable_put(struct hashtable *table, void const *key);

#endif
