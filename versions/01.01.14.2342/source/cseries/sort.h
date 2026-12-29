#ifndef __SORT_H__
#define __SORT_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- types */

typedef boolean (*sort_compare_function)(long a, long b);
typedef boolean (*sort_2byte_compare_function)(unsigned short a, unsigned short b);

/* ---------- prototypes */

void qsort_2byte(void *base, unsigned long num, sort_2byte_compare_function compare);
void qsort_4byte(void *base, unsigned long num, sort_compare_function compare);

#endif
