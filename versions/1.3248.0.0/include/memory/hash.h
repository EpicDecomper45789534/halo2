#ifndef __HASH_H__
#define __HASH_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- macros */

#define HASH_ROTATE(x, bits) (((x) >> (32 - (bits))) ^ ((x) << (bits)))
#define HASH_ADD_MASKED(sum, index) mask_word = mask_words[index]; sum += (value_words[index] & mask_word) | (words[index] & ~mask_word)

/* ---------- prototypes */

unsigned long checksum_buffer(unsigned long initial_checksum, void const *data, long size);

/* ---------- inline code */

/* Bob Jenkins' hash (lookup3) of data whose size is known to the compiler. */
template<size_t k_size>
__forceinline unsigned long hash_constant_size(unsigned long initial_value, void const *data)
{
	unsigned long const *words = (unsigned long const *)data;
	unsigned long a, b, c;

	static_assert(k_size % sizeof(unsigned long) == 0, "only whole words");

	a = b = c = 0xdeadbeef + k_size + initial_value;

	for (long block_index = 0; block_index < k_size / 12; block_index++)
	{
		a += words[0];
		b += words[1];
		c += words[2];

		a -= c; a ^= HASH_ROTATE(c, 4); c += b;
		b -= a; b ^= HASH_ROTATE(a, 6); a += c;
		c -= b; c ^= HASH_ROTATE(b, 8); b += a;
		a -= c; a ^= HASH_ROTATE(c, 16); c += b;
		b -= a; b ^= HASH_ROTATE(a, 19); a += c;
		c -= b; c ^= HASH_ROTATE(b, 4); b += a;

		words += 3;
	}

	switch (k_size % 12)
	{
		case 8:
			b += words[1];
			a += words[0];
			break;

		case 4:
			a += words[0];
			break;

		case 0:
			return c;
	}

	c ^= b; c -= HASH_ROTATE(b, 14);
	a ^= c; a -= HASH_ROTATE(c, 11);
	b ^= a; b -= HASH_ROTATE(a, 25);
	c ^= b; c -= HASH_ROTATE(b, 16);
	a ^= c; a -= HASH_ROTATE(c, 4);
	b ^= a; b -= HASH_ROTATE(a, 14);
	c ^= b; c -= HASH_ROTATE(b, 24);

	return c;
}

/* The same of data in which the bits of `mask` are replaced by those of `values`. */
template<size_t k_size>
unsigned long hash_constant_size_masked(unsigned long initial_value, void const *data, void const *mask, void const *values)
{
	unsigned long const *words = (unsigned long const *)data;
	unsigned long const *mask_words = (unsigned long const *)mask;
	unsigned long const *value_words = (unsigned long const *)values;
	unsigned long mask_word;
	unsigned long a, b, c;

	static_assert(k_size % sizeof(unsigned long) == 0, "only whole words");

	a = b = c = 0xdeadbeef + k_size + initial_value;

	for (long block_index = 0; block_index < k_size / 12; block_index++)
	{
		HASH_ADD_MASKED(b, 1);
		HASH_ADD_MASKED(c, 2);
		HASH_ADD_MASKED(a, 0);

		a -= c; a ^= HASH_ROTATE(c, 4); c += b;
		b -= a; b ^= HASH_ROTATE(a, 6); a += c;
		c -= b; c ^= HASH_ROTATE(b, 8); b += a;
		a -= c; a ^= HASH_ROTATE(c, 16); c += b;
		b -= a; b ^= HASH_ROTATE(a, 19); a += c;
		c -= b; c ^= HASH_ROTATE(b, 4); b += a;

		words += 3;
		mask_words += 3;
		value_words += 3;
	}

	switch (k_size % 12)
	{
		case 8:
			HASH_ADD_MASKED(a, 0);
			HASH_ADD_MASKED(b, 1);
			break;

		case 4:
			HASH_ADD_MASKED(a, 0);
			break;

		case 0:
			return c;
	}

	c ^= b; c -= HASH_ROTATE(b, 14);
	a ^= c; a -= HASH_ROTATE(c, 11);
	b ^= a; b -= HASH_ROTATE(a, 25);
	c ^= b; c -= HASH_ROTATE(b, 16);
	a ^= c; a -= HASH_ROTATE(c, 4);
	b ^= a; b -= HASH_ROTATE(a, 14);
	c ^= b; c -= HASH_ROTATE(b, 24);

	return c;
}

#endif // __HASH_H__
