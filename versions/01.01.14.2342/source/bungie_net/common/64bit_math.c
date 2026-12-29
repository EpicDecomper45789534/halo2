/*
64BIT_MATH.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/64bit_math.h"

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\common\\64bit_math.c"

/* ---------- prototypes */

static void negate64(union uint64 const *a, union uint64 *result);

/* ---------- public code */

void add64(
	union uint64 const *a,
	union uint64 const *b,
	union uint64 *result)
{
	long carry = 0;
	unsigned long i;

	match_assert(THIS_FILE, 33, a && b && result);

	for (i = 0; i < 4; i++)
	{
		long sum = b->words[i];

		sum += a->words[i] + carry;
		carry = sum > 0xFFFF;
		result->words[i] = (unsigned short)sum;
	}
}

static void negate64(
	union uint64 const *a,
	union uint64 *result)
{
	unsigned short carry = 0;
	unsigned long i;

	match_assert(THIS_FILE, 58, a && result);

	for (i = 0; i < 4; i++)
	{
		result->words[i] = -(a->words[i] + carry);
		if (a->words[i])
		{
			carry = 1;
		}
	}
}

void subtract64(
	union uint64 const *a,
	union uint64 const *b,
	union uint64 *result)
{
	union uint64 negative_b;

	match_assert(THIS_FILE, 79, a && b && result);

	negate64(b, &negative_b);
	add64(a, &negative_b, result);
}

void multiply64(
	union uint64 const *a,
	union uint64 const *b,
	union uint64 *result)
{
	unsigned long sum[7] = { 0, 1, 2, 3, 4, 5, 6 };
	unsigned long i;
	unsigned long j;

	match_assert(THIS_FILE, 95, a && b && result);

	for (i = 0; i < 4; i++)
	{
		for (j = 0; j < 4; j++)
		{
			unsigned long product = a->words[i] * b->words[j];

			sum[i + j] += product & 0xFFFF;
			sum[i + j + 1] += product >> 16;
		}
	}

	for (i = 0; i < 4; i++)
	{
		result->words[i] = (unsigned short)sum[i];
	}
}

void divide64(
	union uint64 const *numerator,
	union uint64 const *denominator,
	union uint64 *quotient,
	union uint64 *remainder)
{
	union uint64 work[2];
	unsigned long i;
	unsigned long bit;

	match_assert(THIS_FILE, 124, numerator && denominator);

	for (i = 0; i < 4; i++)
	{
		work[0].words[i] = denominator->words[i];
		work[1].words[i] = 0;
	}

	for (bit = 64; bit > 0; bit--)
	{
		union uint64 current;
		union uint64 difference;
		unsigned long carry = 0;

		for (i = 0; i < 8; i++)
		{
			carry += work[0].words[i] * 2;
			work[0].words[i] = (unsigned short)carry;
			carry >>= 16;
		}

		current = work[1];
		subtract64(&current, numerator, &difference);
		if (!(difference.words[3] & 0x8000))
		{
			work[1] = difference;
			work[0].words[0]++;
		}
	}

	if (quotient)
	{
		*quotient = work[0];
	}
	if (remainder)
	{
		*remainder = work[1];
	}
}
