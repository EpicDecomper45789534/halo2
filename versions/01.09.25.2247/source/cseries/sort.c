/*
SORT.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h"

/* ---------- constants */

/* both from the CRT's qsort.c */
#define SORT_CUTOFF 8
#define SORT_STACK_SIZE 30

/* ---------- prototypes */

static void shortsort_2byte(char *lo, char *hi, sort_2byte_compare_function compare);
static void shortsort_4byte(char *lo, char *hi, sort_compare_function compare);

/* ---------- code */

void qsort_2byte(
	void *base,
	unsigned long num,
	sort_2byte_compare_function compare)
{
	char *lo, *hi;
	char *mid;
	char *loguy, *higuy;
	unsigned long size;
	unsigned short swap_space;
	char *lostk[SORT_STACK_SIZE], *histk[SORT_STACK_SIZE];
	long stkptr;

	if (num < 2)
	{
		return;
	}

	stkptr = 0;

	lo = (char *)base;
	hi = (char *)base + 2 * (num - 1);

recurse:

	size = ((unsigned short *)hi - (unsigned short *)lo) + 1;

	if (size <= SORT_CUTOFF)
	{
		shortsort_2byte(lo, hi, compare);
	}
	else
	{
		mid = lo + (size / 2) * 2;
		swap_space = *(unsigned short *)mid;
		*(unsigned short *)mid = *(unsigned short *)lo;
		*(unsigned short *)lo = swap_space;

		loguy = lo;
		higuy = hi + 2;

		for (;;)
		{
			do
			{
				loguy += 2;
			}
			while (loguy <= hi && !compare(*(unsigned short *)loguy, *(unsigned short *)lo));

			do
			{
				higuy -= 2;
			}
			while (higuy > lo && compare(*(unsigned short *)higuy, *(unsigned short *)lo));

			if (higuy < loguy)
			{
				break;
			}

			swap_space = *(unsigned short *)loguy;
			*(unsigned short *)loguy = *(unsigned short *)higuy;
			*(unsigned short *)higuy = swap_space;
		}

		swap_space = *(unsigned short *)lo;
		*(unsigned short *)lo = *(unsigned short *)higuy;
		*(unsigned short *)higuy = swap_space;

		if (higuy - 1 - lo >= hi - loguy)
		{
			if (lo + 2 < higuy)
			{
				lostk[stkptr] = lo;
				histk[stkptr] = higuy - 2;
				++stkptr;
			}

			if (loguy < hi)
			{
				lo = loguy;
				goto recurse;
			}
		}
		else
		{
			if (loguy < hi)
			{
				lostk[stkptr] = loguy;
				histk[stkptr] = hi;
				++stkptr;
			}

			if (lo + 2 < higuy)
			{
				hi = higuy - 2;
				goto recurse;
			}
		}
	}

	--stkptr;
	if (stkptr >= 0)
	{
		lo = lostk[stkptr];
		hi = histk[stkptr];
		goto recurse;
	}

	return;
}

void qsort_4byte(
	void *base,
	unsigned long num,
	sort_compare_function compare)
{
	char *lo, *hi;
	char *mid;
	char *loguy, *higuy;
	unsigned long size;
	long swap_space;
	char *lostk[SORT_STACK_SIZE], *histk[SORT_STACK_SIZE];
	long stkptr;

	if (num < 2)
	{
		return;
	}

	stkptr = 0;

	lo = (char *)base;
	hi = (char *)base + 4 * (num - 1);

recurse:

	size = ((long *)hi - (long *)lo) + 1;

	if (size <= SORT_CUTOFF)
	{
		shortsort_4byte(lo, hi, compare);
	}
	else
	{
		mid = lo + (size / 2) * 4;
		swap_space = *(long *)mid;
		*(long *)mid = *(long *)lo;
		*(long *)lo = swap_space;

		loguy = lo;
		higuy = hi + 4;

		for (;;)
		{
			do
			{
				loguy += 4;
			}
			while (loguy <= hi && !compare(*(long *)loguy, *(long *)lo));

			do
			{
				higuy -= 4;
			}
			while (higuy > lo && compare(*(long *)higuy, *(long *)lo));

			if (higuy < loguy)
			{
				break;
			}

			swap_space = *(long *)loguy;
			*(long *)loguy = *(long *)higuy;
			*(long *)higuy = swap_space;
		}

		swap_space = *(long *)lo;
		*(long *)lo = *(long *)higuy;
		*(long *)higuy = swap_space;

		if (higuy - 1 - lo >= hi - loguy)
		{
			if (lo + 4 < higuy)
			{
				lostk[stkptr] = lo;
				histk[stkptr] = higuy - 4;
				++stkptr;
			}

			if (loguy < hi)
			{
				lo = loguy;
				goto recurse;
			}
		}
		else
		{
			if (loguy < hi)
			{
				lostk[stkptr] = loguy;
				histk[stkptr] = hi;
				++stkptr;
			}

			if (lo + 4 < higuy)
			{
				hi = higuy - 4;
				goto recurse;
			}
		}
	}

	--stkptr;
	if (stkptr >= 0)
	{
		lo = lostk[stkptr];
		hi = histk[stkptr];
		goto recurse;
	}

	return;
}

static void shortsort_2byte(
	char *lo,
	char *hi,
	sort_2byte_compare_function compare)
{
	char *p, *max;
	unsigned short swap_space;

	while (hi > lo)
	{
		max = lo;
		for (p = lo + 2; p <= hi; p += 2)
		{
			if (compare(*(unsigned short *)p, *(unsigned short *)max))
			{
				max = p;
			}
		}

		swap_space = *(unsigned short *)max;
		*(unsigned short *)max = *(unsigned short *)hi;
		*(unsigned short *)hi = swap_space;
		hi -= 2;
	}

	return;
}

static void shortsort_4byte(
	char *lo,
	char *hi,
	sort_compare_function compare)
{
	char *p, *max;
	long swap_space;

	while (hi > lo)
	{
		max = lo;
		for (p = lo + 4; p <= hi; p += 4)
		{
			if (compare(*(long *)p, *(long *)max))
			{
				max = p;
			}
		}

		swap_space = *(long *)max;
		*(long *)max = *(long *)hi;
		*(long *)hi = swap_space;
		hi -= 4;
	}

	return;
}
