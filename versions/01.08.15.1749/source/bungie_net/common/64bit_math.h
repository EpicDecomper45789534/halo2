#ifndef __64BIT_MATH_H__
#define __64BIT_MATH_H__

/* ---------- types */

union uint64
{
	unsigned short words[4];
	unsigned __int64 qword;
};

/* ---------- prototypes */

void add64(union uint64 const *a, union uint64 const *b, union uint64 *result);
void subtract64(union uint64 const *a, union uint64 const *b, union uint64 *result);
void multiply64(union uint64 const *a, union uint64 const *b, union uint64 *result);
void divide64(union uint64 const *numerator, union uint64 const *denominator, union uint64 *quotient, union uint64 *remainder);

#endif
