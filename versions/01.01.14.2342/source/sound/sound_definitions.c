/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "math/random_math.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"
#include <float.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\sound\\sound_definitions.c"

/* ---------- prototypes */

void try_to_reset_permutations(struct sound_pitch_range *range);

/* ---------- globals */

long const sound_sample_rate_samples_per_second[NUMBER_OF_SOUND_SAMPLE_RATES] = { 22050, 44100 };
real const oo_unsigned_char_max = 1.0f / UNSIGNED_CHAR_MAX;

/* ---------- public code */

real sound_definition_get_maximum_distance(long definition_index)
{
	struct sound_definition *sound = tag_get(SOUND_DEFINITION_TAG, definition_index);
	real maximum_distance = sound->maximum_distance;

	if (maximum_distance == 0.0f)
	{
		maximum_distance = sound_class_get(sound->class_index)->maximum_distance;
	}

	return maximum_distance;
}

real sound_definition_get_minimum_distance(long definition_index)
{
	struct sound_definition *sound = tag_get(SOUND_DEFINITION_TAG, definition_index);
	real minimum_distance = sound->minimum_distance;

	if (minimum_distance == 0.0f)
	{
		minimum_distance = sound_class_get(sound->class_index)->minimum_distance;
	}

	return minimum_distance;
}

byte *sound_permutation_get_mouth_aperture(struct sound_permutation const *permutation, short tick_index)
{
	match_assert(THIS_FILE, 800, tick_index>=0 && tick_index<permutation->mouth_data.size);

	return (byte *)permutation->mouth_data.address + tick_index;
}

short sound_definition_find_pitch_range_by_pitch(struct sound_definition *definition, real pitch, short pitch_range_index)
{
	short range_index = NONE;

	if (pitch_range_index != NONE && pitch_range_index < definition->pitch_ranges.count)
	{
		struct sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, pitch_range_index, struct sound_pitch_range);

		if (range->bend_lower_bound <= pitch && pitch <= range->bend_upper_bound && range->permutations.count)
		{
			return pitch_range_index;
		}
	}

	if (range_index == NONE)
	{
		short index;
		real best_range_error = FLT_MAX;

		for (index = 0; index < definition->pitch_ranges.count; index++)
		{
			struct sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, index, struct sound_pitch_range);

			if (range->permutations.count)
			{
				if (range->bend_lower_bound <= pitch && pitch <= range->bend_upper_bound)
				{
					return index;
				}
				else
				{
					real ratio;

					if (range->bend_upper_bound < pitch)
					{
						ratio = pitch / range->bend_upper_bound;
					}
					else
					{
						ratio = range->bend_lower_bound / pitch;
					}

					if (ratio < best_range_error)
					{
						range_index = index;
						best_range_error = ratio;
					}
				}
			}
		}
	}

	return range_index;
}

void try_to_reset_permutations(struct sound_pitch_range *range)
{
	if (!(~range->runtime_permutation_flags & MASK(range->actual_permutation_count)))
	{
		range->runtime_permutation_flags = 0;

		if (range->actual_permutation_count > 1)
		{
			SET_FLAG(range->runtime_permutation_flags, range->runtime_last_permutation_index, TRUE);
		}
	}
}

real sound_permutation_get_real_mouth_aperture(struct sound_permutation const *permutation, short tick_index)
{
	if (permutation->mouth_data.size)
	{
		tick_index = PIN(tick_index, 0, permutation->mouth_data.size - 1);

		return *sound_permutation_get_mouth_aperture(permutation, tick_index) * oo_unsigned_char_max;
	}
	else
	{
		error(_error_silent, "but how can you speak if you have no mouth data? (permutation %s)", permutation->name);

		return 0.0f;
	}
}

short sound_definition_next_permutation(struct sound_definition *definition, short pitch_range_index, short permutation_index)
{
	struct sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&definition->pitch_ranges, pitch_range_index, struct sound_pitch_range);
	short result;
	short attempts = 0;

	match_assert(THIS_FILE, 892, range->permutations.count);

	if (range->runtime_discarded_permutation_index != NONE)
	{
		result = range->runtime_discarded_permutation_index;
		range->runtime_discarded_permutation_index = NONE;
		range->runtime_last_permutation_index = result;
	}
	else if (TEST_FLAG(definition->flags, _sound_definition_linked_permutations_bit) && permutation_index != NONE)
	{
		result = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, struct sound_permutation)->next_permutation_index;
	}
	else
	{
		result = local_random_range(0, range->actual_permutation_count);

		while (TRUE)
		{
			try_to_reset_permutations(range);

			if (!TEST_FLAG(range->runtime_permutation_flags, result))
			{
				SET_FLAG(range->runtime_permutation_flags, result, TRUE);

				if (attempts++ == 16
					|| real_local_random() >= TAG_BLOCK_GET_ELEMENT(&range->permutations, result, struct sound_permutation)->skip_fraction)
				{
					break;
				}
			}

			result++;

			if (result == range->actual_permutation_count)
			{
				result = 0;
			}
		}

		range->runtime_last_permutation_index = result;
	}

	return result;
}
