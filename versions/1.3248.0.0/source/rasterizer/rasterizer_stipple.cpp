#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_stipple.h"

/* ---------- constants */

enum
{
	k_stipple_repeat_pattern_size = 4,
	k_stipple_pattern_size = 32,
	k_stipple_pattern_count = SQR(k_stipple_repeat_pattern_size) + 1
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_stipple.cpp"

/* ---------- globals */

static point2d const stipple_bit_order[SQR(k_stipple_repeat_pattern_size)]=
{
	{ 0, 0 },
	{ 2, 2 },
	{ 0, 2 },
	{ 2, 0 },
	{ 1, 1 },
	{ 3, 3 },
	{ 3, 1 },
	{ 1, 3 },
	{ 0, 1 },
	{ 2, 3 },
	{ 3, 0 },
	{ 1, 2 },
	{ 1, 0 },
	{ 3, 2 },
	{ 0, 3 },
	{ 2, 1 }
};

static unsigned long stipple_patterns[k_stipple_pattern_count][k_stipple_pattern_size];

/* ---------- public code */

unsigned long const *rasterizer_get_stipple_pattern(
	real stipple_value)
{
	long pattern_index;

	match_assert(THIS_FILE, 89, stipple_value>= 0.f && stipple_value <= 1.f);
	real const scaled = stipple_value * SQR(k_stipple_repeat_pattern_size);
	pattern_index = scaled >= 0.0f ? (long)(scaled + 0.5f) : (long)(scaled - 0.5f);
	pattern_index= PIN(pattern_index, 0, SQR(k_stipple_repeat_pattern_size));

	return stipple_patterns[pattern_index];
}
