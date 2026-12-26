/*
RANDOM_NUMBERS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bungie_net/common/random_numbers.h"

#include <stdlib.h>
#include <time.h>

#define THIS_FILE "c:\\halo\\SOURCE\\bungie_net\\common\\random_numbers.c"

/* ---------- globals */

static boolean random_numbers_seeded = FALSE;

/* ---------- public code */

unsigned long randomrange(
	unsigned long min,
	unsigned long max)
{
	long random;

	if (!random_numbers_seeded)
	{
		srand((unsigned int)time(NULL));
		random_numbers_seeded = TRUE;
	}

	random = rand();

	return min + (unsigned long)((double)random * max / ((double)min + RAND_MAX));
}

void randomrange64(
	union uint64 const *min,
	union uint64 const *max,
	union uint64 *result)
{
	union uint64 offset;

	match_assert(THIS_FILE, 46, min && max && result);

	if (!random_numbers_seeded)
	{
		srand((unsigned int)time(NULL));
		random_numbers_seeded = TRUE;
	}

	offset.qword = (unsigned __int64)((double)rand() * max->qword / ((double)min->qword + RAND_MAX));
	add64(min, &offset, result);

	match_assert(THIS_FILE, 58, result->qword >= min->qword);
	match_assert(THIS_FILE, 59, result->qword <= max->qword);
}
