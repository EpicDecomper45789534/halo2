#ifndef __PERIODIC_FUNCTIONS_H__
#define __PERIODIC_FUNCTIONS_H__

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	_transition_function_linear = 0,
	_transition_function_early,
	_transition_function_very_early,
	_transition_function_late,
	_transition_function_very_late,
	_transition_function_cosine,
	NUMBER_OF_TRANSITION_FUNCTIONS
};

enum
{
	_periodic_function_one = 0,
	_periodic_function_zero,
	_periodic_function_cosine,
	_periodic_function_cosine_with_random_period,
	_periodic_function_diagonal_wave,
	_periodic_function_diagonal_wave_with_random_period,
	_periodic_function_slide,
	_periodic_function_slide_with_random_period,
	_periodic_function_noise,
	_periodic_function_jitter,
	_periodic_function_wander,
	_periodic_function_spark,
	NUMBER_OF_PERIODIC_FUNCTIONS
};

/* ---------- prototypes */

void periodic_functions_initialize(void);
void periodic_functions_dispose(void);
real periodic_function_evaluate(short function_type, double time);
real transition_function_evaluate(short function_type, real value);

/* ---------- globals */

extern struct enum_definition global_periodic_functions_enum;
extern struct enum_definition global_transition_functions_enum;

#endif
