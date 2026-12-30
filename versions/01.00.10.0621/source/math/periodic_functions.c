/*
PERIODIC_FUNCTIONS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/debug_memory.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\math\\periodic_functions.c"
#else
#define THIS_FILE "math\\periodic_functions.c"
#endif

enum
{
	FUNCTION_TABLE_SIZE = 1024,
	PERIODIC_FUNCTION_PERIODS_PER_TABLE = 28,
	PERIODIC_FUNCTION_PERIODS_PER_TABLE_EVALUATED = 40,
	WRAPPING_FUNCTION_FLAGS = FLAG(_periodic_function_slide) | FLAG(_periodic_function_slide_with_random_period)
};

/* ---------- prototypes */

static void periodic_function_build_variable_period_x_table(real *x_table);
static void transition_function_build_table(short function_type, unsigned char *table);
static void periodic_function_build_table(short function_type, unsigned char *table);

/* ---------- globals */

static char *global_periodic_functions_enum_strings[NUMBER_OF_PERIODIC_FUNCTIONS] =
{
	"one",
	"zero",
	"cosine",
	"cosine (variable period)",
	"diagonal wave",
	"diagonal wave (variable period)",
	"slide",
	"slide (variable period)",
	"noise",
	"jitter",
	"wander",
	"spark"
};

struct enum_definition global_periodic_functions_enum = { NUMBER_OF_PERIODIC_FUNCTIONS, global_periodic_functions_enum_strings };

static char *global_transition_functions_enum_strings[NUMBER_OF_TRANSITION_FUNCTIONS] =
{
	"linear",
	"early",
	"very early",
	"late",
	"very late",
	"cosine"
};

struct enum_definition global_transition_functions_enum = { NUMBER_OF_TRANSITION_FUNCTIONS, global_transition_functions_enum_strings };

static boolean function_tables_initialized;
static unsigned char *transition_function_tables[NUMBER_OF_TRANSITION_FUNCTIONS];
static unsigned char *periodic_function_tables[NUMBER_OF_PERIODIC_FUNCTIONS];

/* ---------- public code */

void periodic_functions_dispose(void)
{
	if (function_tables_initialized)
	{
		short function_type;
		short transition_type;

		for (function_type = 0; function_type < NUMBER_OF_PERIODIC_FUNCTIONS; function_type++)
		{
			match_free(THIS_FILE, 124, periodic_function_tables[function_type]);
		}
		for (transition_type = 0; transition_type < NUMBER_OF_TRANSITION_FUNCTIONS; transition_type++)
		{
			match_free(THIS_FILE, 134, transition_function_tables[transition_type]);
		}

		function_tables_initialized = FALSE;
	}
}

real periodic_function_evaluate(short function_type, double time)
{
	real result;

	if (function_type == _periodic_function_one)
	{
		result = 1.0f;
	}
	else
	{
		match_assert(THIS_FILE, 159, function_type>=0 && function_type<NUMBER_OF_PERIODIC_FUNCTIONS);

		if (function_tables_initialized)
		{
			long integer_time;
			real fractional_time;

			real const table_scale = (real)FUNCTION_TABLE_SIZE / PERIODIC_FUNCTION_PERIODS_PER_TABLE_EVALUATED;

			time *= table_scale;
			fractional_time = fmod(time, 1.0f);
			integer_time = fast_ftol((real)(time - fractional_time)) & (FUNCTION_TABLE_SIZE - 1);
			{
				real const one_over_255 = 1.0f / UNSIGNED_CHAR_MAX;
				unsigned char const *table = periodic_function_tables[function_type];
				real result0 = table[integer_time] * one_over_255;
				real result1 = table[(integer_time + 1) & (FUNCTION_TABLE_SIZE - 1)] * one_over_255;

				if (TEST_FLAG(WRAPPING_FUNCTION_FLAGS, function_type))
				{
					if (result0 > 0.75f && result1 < 0.25f)
					{
						result1 += 1.0f;
					}
					result = (1.0f - fractional_time) * result0 + result1 * fractional_time;
					if (result > 1.0f)
					{
						result -= 1.0f;
					}
				}
				else
				{
					result = (1.0f - fractional_time) * result0 + result1 * fractional_time;
				}
			}
		}
		else
		{
			result = 0.0f;
		}
	}

	return result;
}

real transition_function_evaluate(short function_type, real value)
{
	real result;

	if (value < 0.0f)
	{
		value = 0.0f;
	}
	else if (value > 1.0f)
	{
		value = 1.0f;
	}

	if (function_type == _transition_function_linear)
	{
		result = value;
	}
	else
	{
		match_assert(THIS_FILE, 218, function_type>=0 && function_type<NUMBER_OF_TRANSITION_FUNCTIONS);

		if (function_tables_initialized)
		{
			real const one_over_255 = 1.0f / UNSIGNED_CHAR_MAX;
			unsigned char const *table = transition_function_tables[function_type];
			real index = (FUNCTION_TABLE_SIZE - 1) * value;
			real fractional_index = fmod(index, 1.0f);
			short integer_index = (short)fast_ftol(index - 0.5f);

			if (integer_index == FUNCTION_TABLE_SIZE - 1)
			{
				result = table[integer_index] * one_over_255;
			}
			else
			{
				real result0 = table[integer_index] * one_over_255;
				real result1 = table[integer_index + 1] * one_over_255;

				result = (1.0f - fractional_index) * result0 + result1 * fractional_index;
			}
		}
		else
		{
			result = 0.0f;
		}
	}

	return result;
}

/* ---------- private code */

static void periodic_function_build_variable_period_x_table(real *x_table)
{
	real x = 0.0f;
	short i;

	for (i = 0; i < FUNCTION_TABLE_SIZE; i++)
	{
		x_table[i] = x;
		x += real_random() * 0.25f + 0.25f
			+ (cosine(i * (4.1f * (2.0f * _pi)) / FUNCTION_TABLE_SIZE) + 1.0f) * real_random()
			+ (cosine(i * (5.1f * (2.0f * _pi)) / FUNCTION_TABLE_SIZE) + 1.0f) * real_random()
			+ (cosine(i * (7.3f * (2.0f * _pi)) / FUNCTION_TABLE_SIZE) + 1.0f) * real_random();
	}

	for (i = 0; i < FUNCTION_TABLE_SIZE; i++)
	{
		x_table[i] /= x;
	}
}

static void transition_function_build_table(short function_type, unsigned char *table)
{
	short i;

	for (i = 0; i < FUNCTION_TABLE_SIZE; i++)
	{
		real x = i / (real)(FUNCTION_TABLE_SIZE - 1);
		real v;
		long byte_value;

		switch (function_type)
		{
		case _transition_function_linear:
			v = x;
			break;
		case _transition_function_early:
			v = pow(x, 0.5f);
			break;
		case _transition_function_very_early:
			v = pow(x, 0.25f);
			break;
		case _transition_function_late:
			v = pow(x, 2.0f);
			break;
		case _transition_function_very_late:
			v = pow(x, 4.0f);
			break;
		case _transition_function_cosine:
			v = (sine(_pi * x - 0.5f * _pi) + 1.0f) * 0.5f;
			break;
		default:
			match_halt(THIS_FILE, 413);
		}

		byte_value = (long)(UNSIGNED_CHAR_MAX * v);
		if (byte_value < 0)
		{
			byte_value = 0;
		}
		if (byte_value > UNSIGNED_CHAR_MAX)
		{
			byte_value = UNSIGNED_CHAR_MAX;
		}
		table[i] = (unsigned char)byte_value;
	}
}

static void periodic_function_build_table(short function_type, unsigned char *table)
{
	real x_table[FUNCTION_TABLE_SIZE];
	real real_table[FUNCTION_TABLE_SIZE];
	real minimum = REAL_MAX;
	real maximum = REAL_MIN;
	short i;

	periodic_function_build_variable_period_x_table(x_table);

	for (i = 0; i < FUNCTION_TABLE_SIZE; i++)
	{
		real t = i / ((real)FUNCTION_TABLE_SIZE / PERIODIC_FUNCTION_PERIODS_PER_TABLE);
		real u = x_table[i] * PERIODIC_FUNCTION_PERIODS_PER_TABLE;
		real value;

		switch (function_type)
		{
		case _periodic_function_one:
			value = 1.0f;
			break;
		case _periodic_function_zero:
			value = 0.0f;
			break;
		case _periodic_function_cosine:
			value = cosine(2.0f * _pi * t);
			break;
		case _periodic_function_cosine_with_random_period:
			value = cosine(2.0f * _pi * u);
			break;
		case _periodic_function_slide:
			value = fmod(t, 1.0f);
			break;
		case _periodic_function_slide_with_random_period:
			value = fmod(u, 1.0f);
			break;
		case _periodic_function_diagonal_wave:
			value = fmod(t, 1.0f);
			value = value < 0.5f ? 2.0f * value : 1.0f - (value - 0.5f) * 2.0f;
			break;
		case _periodic_function_diagonal_wave_with_random_period:
			value = fmod(u, 1.0f);
			value = value < 0.5f ? 2.0f * value : 1.0f - (value - 0.5f) * 2.0f;
			break;
		case _periodic_function_noise:
			value = real_random();
			break;
		case _periodic_function_jitter:
			value = cosine(2.0f * _pi * t / 4.0f) * sine(2.0f * _pi * t / 2.0f)
				+ cosine(2.0f * _pi * t / 7.0f) * cosine(8.0f * _pi * t)
				+ sine(2.0f * _pi * t / 4.0f) * cosine(14.0f * _pi * t);
			// the original has no break here
		case _periodic_function_wander:
			value = cosine(2.0f * _pi * t) * sine(2.0f * _pi * t / 2.0f)
				+ cosine(2.0f * _pi * t / 7.0f) * 0.5f * cosine(8.0f * _pi * t)
				+ sine(2.0f * _pi * t / 4.0f) * 0.5f * cosine(14.0f * _pi * t);
			break;
		case _periodic_function_spark:
			value = fmod(u, 1.0f);
			value *= value;
			break;
		default:
			match_halt(THIS_FILE, 501);
			break;
		}

		if (value > maximum)
		{
			maximum = value;
		}
		if (value < minimum)
		{
			minimum = value;
		}
		real_table[i] = value;
	}

	real range = TEST_FLAG(WRAPPING_FUNCTION_FLAGS, function_type) ? 0.0f : maximum - minimum;

	for (i = 0; i < FUNCTION_TABLE_SIZE; i++)
	{
		real value = range == 0.0f ? real_table[i] : (real_table[i] - minimum) / range;
		long byte_value = (long)(UNSIGNED_CHAR_MAX * value);

		if (byte_value < 0)
		{
			byte_value = 0;
		}
		if (byte_value > UNSIGNED_CHAR_MAX)
		{
			byte_value = UNSIGNED_CHAR_MAX;
		}
		table[i] = (unsigned char)byte_value;
	}
}

void periodic_functions_initialize(void)
{
	short function_type;
	short transition_function_type;

	match_assert(THIS_FILE, 69, !function_tables_initialized);
	function_tables_initialized = TRUE;

	set_random_seed(0x20f3f660);

	for (function_type = 0; function_type < NUMBER_OF_PERIODIC_FUNCTIONS; function_type++)
	{
		periodic_function_tables[function_type] = (unsigned char *)match_malloc(THIS_FILE, 80, FUNCTION_TABLE_SIZE);
		if (periodic_function_tables[function_type])
		{
			periodic_function_build_table(function_type, periodic_function_tables[function_type]);
		}
		else
		{
			function_tables_initialized = FALSE;
		}
	}
	for (transition_function_type = 0; transition_function_type < NUMBER_OF_TRANSITION_FUNCTIONS; transition_function_type++)
	{
		transition_function_tables[transition_function_type] = (unsigned char *)match_malloc(THIS_FILE, 98, FUNCTION_TABLE_SIZE);
		if (transition_function_tables[transition_function_type])
		{
			transition_function_build_table(transition_function_type, transition_function_tables[transition_function_type]);
		}
		else
		{
			function_tables_initialized = FALSE;
		}
	}
}
