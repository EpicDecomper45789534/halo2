/*
PROBABILITY.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/probability.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\math\\probability.c"
#else
#define THIS_FILE "math\\probability.c"
#endif

/* ---------- public code */

long factorial(short n)
{
	long result = 0;

	if (n >= 0)
	{
		short i;

		result = 1;
		for (i = n; i > 1; i--)
		{
			result *= i;
		}
	}

	return result;
}

long permutations(short n, short r)
{
	long result = 0;

	if (n >= r && r >= 0)
	{
		result = 1;
		while (r--)
		{
			result *= n--;
		}
	}

	return result;
}

long combinations(short n, short r)
{
	long result = 0;

	if (n >= r && r >= 0)
	{
		if (r > n - r)
		{
			r = n - r;
		}

		result = permutations(n, r);
		while (r > 1)
		{
			result /= r;
			r--;
		}
	}

	return result;
}

boolean permute(short base, short count, short *indices)
{
	short i;

	match_assert(THIS_FILE, 77, base>0);
	match_assert(THIS_FILE, 78, count>0);
	match_assert(THIS_FILE, 79, indices);

	for (i = 0; i < count; i++)
	{
		if (indices[i] < 0 || indices[i] >= base)
		{
			for (i = 0; i < count; i++)
			{
				indices[i] = 0;
			}

			return TRUE;
		}
	}

	for (i = count - 1; i >= 0; i--)
	{
		if (indices[i] < base - 1)
		{
			indices[i] = indices[i] + 1;
			while (++i < count)
			{
				indices[i] = 0;
			}

			return TRUE;
		}
	}

	return FALSE;
}

boolean combine(short base, short count, short *indices)
{
	short i;

	match_assert(THIS_FILE, 119, base>=count);
	match_assert(THIS_FILE, 120, count>0);
	match_assert(THIS_FILE, 121, indices);

	for (i = 0; i < count; i++)
	{
		if (indices[i] < 0 || indices[i] >= base || (i > 0 && indices[i] <= indices[i - 1]))
		{
			for (i = 0; i < count; i++)
			{
				indices[i] = i;
			}

			return TRUE;
		}
	}

	for (i = count - 1; i >= 0; i--)
	{
		if (indices[i] < base - (count - i))
		{
			indices[i] = indices[i] + 1;
			while (++i < count)
			{
				indices[i] = indices[i - 1] + 1;
			}

			return TRUE;
		}
	}

	return FALSE;
}
