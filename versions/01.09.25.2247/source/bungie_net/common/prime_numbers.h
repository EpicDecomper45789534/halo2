#ifndef __PRIME_NUMBERS_H__
#define __PRIME_NUMBERS_H__

/* ---------- headers */

#include "bungie_net/common/64bit_math.h"

/* ---------- prototypes */

unsigned long randomprime(unsigned long maximum_value);
void probable_prime64(union uint64 *result);

#endif
