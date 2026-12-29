#ifndef __RANDOM_NUMBERS_H__
#define __RANDOM_NUMBERS_H__

/* ---------- headers */

#include "bungie_net/common/64bit_math.h"

/* ---------- prototypes */

unsigned long randomrange(unsigned long min, unsigned long max);
void randomrange64(union uint64 const *min, union uint64 const *max, union uint64 *result);

#endif
