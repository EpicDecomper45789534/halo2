#ifndef __PROBABILITY_H__
#define __PROBABILITY_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- prototypes */

long factorial(short n);
long permutations(short n, short r);
long combinations(short n, short r);

boolean permute(short base, short count, short *indices);
boolean combine(short base, short count, short *indices);

#endif
