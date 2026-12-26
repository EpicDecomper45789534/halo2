/*
PRIME_NUMBERS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "bungie_net/common/prime_numbers.h"
#include "bungie_net/common/random_numbers.h"

#include <math.h>
#include <stdlib.h>

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\common\\prime_numbers.c"

/* ---------- prototypes */

static int __cdecl compare_ulongs_descending(void const *a, void const *b);
static unsigned long *primegen(unsigned long maximum_value, unsigned long *num_primes);

/* ---------- public code */

unsigned long randomprime(
	unsigned long maximum_value)
{
	unsigned long result = 0;
	unsigned long count;
	unsigned long *primes = primegen(maximum_value, &count);

	if (primes)
	{
		result = primes[randomrange(0, count - 1)];
		match_free(THIS_FILE, 137, primes);
	}

	return result;
}

void probable_prime64(
	union uint64 *result)
{
	union uint64 two;
	long i;

	match_assert(THIS_FILE, 150, result);

	result->qword = 1;
	two.qword = 2;

	for (i = 0; i < 4; i++)
	{
		union uint64 factor;

		factor.qword = randomprime(0xFFFF);
		multiply64(result, &factor, result);
	}

	add64(result, &two, result);
}

/* ---------- private code */

static int __cdecl compare_ulongs_descending(
	void const *a,
	void const *b)
{
	unsigned long value_a = *(unsigned long const *)a;
	unsigned long value_b = *(unsigned long const *)b;

	return value_b > value_a ? 1 : (value_b < value_a ? -1 : 0);
}

static unsigned long *primegen(
	unsigned long maximum_value,
	unsigned long *num_primes)
{
	unsigned long *primes = NULL;
	unsigned long half = maximum_value >> 1;
	unsigned long limit_index = 0;

	if (!(maximum_value & 1))
	{
		half--;
	}

	match_assert(THIS_FILE, 61, num_primes);

	if (maximum_value < 2)
	{
		*num_primes = 0;
	}
	else
	{
		unsigned long count = half + 1;

		*num_primes = count;
		primes = (unsigned long *)match_malloc(THIS_FILE, 71, count * sizeof(unsigned long));
		if (primes)
		{
			unsigned long value = 3;
			unsigned long root = (unsigned long)sqrt(maximum_value);
			unsigned long i;
			unsigned long j;

			for (i = 0; i < half; i++)
			{
				primes[i] = value;
				value += 2;
			}

			for (limit_index = 0; limit_index < half; limit_index++)
			{
				if (primes[limit_index] > root)
				{
					break;
				}
			}

			for (i = 0; i < limit_index; i++)
			{
				if (primes[i])
				{
					for (j = i + 1; j < half; j++)
					{
						if (primes[j] && !(primes[j] % primes[i]))
						{
							primes[j] = 0;
							(*num_primes)--;
						}
					}
				}
			}

			primes[half] = 2;
			qsort(primes, count, sizeof(unsigned long), compare_ulongs_descending);

			if (*num_primes < count)
			{
				primes = (unsigned long *)match_realloc(THIS_FILE, 117, primes, *num_primes * sizeof(unsigned long));
			}
		}
	}

	return primes;
}
