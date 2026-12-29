/*
METERS.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/meters.h"
#include "math/random_math.h"
#include "math/real_math.h"

/* ---------- constants */

enum
{
	_interpolation_linear = 0,
	_interpolation_eighth_root,
	_interpolation_eighth_power,
	_interpolation_noise,
	NUMBER_OF_INTERPOLATION_TYPES,

	NUMBER_OF_INTERPOLATION_VALUES = 256,
	NOISE_VARIATION = 16
};

/* ---------- globals */

static byte interpolation_table[NUMBER_OF_INTERPOLATION_TYPES][NUMBER_OF_INTERPOLATION_VALUES];

/* ---------- public code */

void meters_initialize(
	void)
{
	short value;

	for (value = 0; value <= NUMBER_OF_INTERPOLATION_VALUES - 1; value++)
	{
		real fraction = value * (1.0f / 255.0f);

		interpolation_table[_interpolation_linear][value] = (byte)value;
		interpolation_table[_interpolation_eighth_root][value] = (byte)(power(fraction, 0.125f) * 255.0f);
		interpolation_table[_interpolation_eighth_power][value] = (byte)(power(fraction, 8.0f) * 255.0f);
		interpolation_table[_interpolation_noise][value] = (byte)seed_random_range(get_global_local_random_seed_address(),
			(short)PIN(value - NOISE_VARIATION, 0, 255), (short)PIN(value + NOISE_VARIATION, 0, 255));
	}

	return;
}
