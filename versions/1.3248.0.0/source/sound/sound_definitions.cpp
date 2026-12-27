#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/sound_cache.h"
#include "cseries/cseries_errors.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_definitions.cpp"

enum
{
	_sound_definition_update_gain = 0,
	_sound_definition_update_override_location,
	_sound_definition_update_permutation_skip_fraction,
	_sound_definition_update_permutation_gain
};

/* ---------- prototypes */

real sound_permutation_get_play_time(sound_definition *sound, s_sound_pitch_range *range, s_sound_permutation *permutation);

/* ---------- globals */

long const sound_sample_rate_samples_per_second[NUMBER_OF_SOUND_SAMPLE_RATES] =
{
	22050,
	44100,
	32000
};

static real const sound_encoding_oo_channel_counts[NUMBER_OF_SOUND_ENCODINGS] =
{
	1.0f,
	1.0f / 2,
	1.0f
};

static real const sound_compression_samples_per_byte[NUMBER_OF_SOUND_COMPRESSION_TYPES] =
{
	1.0f / 2,
	64.0f / 36,
	1.0f / 2,
	1.0f / 2,
	1.0f
};

static long const sound_compression_block_sizes[NUMBER_OF_SOUND_COMPRESSION_TYPES] =
{
	2,
	36,
	2,
	2,
	1
};

static long const sound_encoding_channel_counts[NUMBER_OF_SOUND_ENCODINGS] =
{
	1,
	2,
	1
};

static real const oo_unsigned_char_max = 1.0f / UNSIGNED_CHAR_MAX;

/* ---------- code */

s_sound_encoded_dialogue_section *sound_definition_get_encoded_dialogue_section(long sound_definition_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_definition_extra_info const *extra_info = sound_definition_get_extra_info(sound);

	return TAG_BLOCK_GET_ELEMENT(&extra_info->encoded_dialogue_section, 0, s_sound_encoded_dialogue_section);
}

s_sound_permutation_dialogue_info const *sound_definition_get_permutation_dialogue_info(long sound_definition_index, long permutation_info_index)
{
	s_sound_encoded_dialogue_section const *dialogue_section = sound_definition_get_encoded_dialogue_section(sound_definition_index);

	return TAG_BLOCK_GET_ELEMENT(&dialogue_section->permutation_dialogue_info, permutation_info_index, s_sound_permutation_dialogue_info);
}

real tag_convert_to_pitch_from_cents(real cents)
{
	real pitch = power_2(cents / 1200.0f);

	return pitch;
}

real sound_definition_get_permutation_language_neutral_play_time(long sound_definition_index, long pitch_range_index, long permutation_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4042, sound);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

	return permutation->language_neutral_milliseconds;
}

real sound_definition_get_permutation_play_time(long sound_definition_index, long pitch_range_index, long permutation_index, real playback_pitch)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4057, sound);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, pitch_range_index);
	s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

	return sound_permutation_get_play_time(sound, range, permutation) * tag_convert_to_pitch_from_cents(playback_pitch - sound_pitch_range_get_natural_pitch(range));
}

real sound_permutation_get_real_mouth_aperture(long sound_definition_index, short range_index, short permutation_index, short estimated_tick_index)
{
	sound_definition *definition = sound_definition_get(sound_definition_index);
	match_assert(THIS_FILE, 4407, definition);
	s_sound_pitch_range *range = sound_definition_get_pitch_range(definition, range_index);

	if (_tmpl_IN_RANGE<int>(permutation_index, 0, sound_pitch_range_get_permutation_count(range) - 1))
	{
		s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
		s_sound_permutation_dialogue_info const *dialogue_info = sound_definition_get_permutation_dialogue_info(sound_definition_index, permutation->permutation_info_index);
		match_assert(THIS_FILE, 4415, dialogue_info);

		if (dialogue_info->mouth_data_size > 0)
		{
			estimated_tick_index = (short)PIN(estimated_tick_index, 0, dialogue_info->mouth_data_size - 1);

			return *sound_permutation_dialogue_info_get_mouth_aperture(sound_definition_index, dialogue_info, estimated_tick_index) * oo_unsigned_char_max;
		}
	}

	s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);

	error(_error_silent, "but how can you speak if you have no mouth data? (permutation %s)", string_id_get_string_const(sound_permutation_get_name(permutation)));

	return 0.0f;
}

byte const *sound_permutation_dialogue_info_get_mouth_aperture(long sound_definition_index, s_sound_permutation_dialogue_info const *dialogue_info, short tick_index)
{
	match_assert(THIS_FILE, 4436, dialogue_info);
	match_assert(THIS_FILE, 4437, IN_RANGE(tick_index, 0, dialogue_info->mouth_data_size-1));

	sound_definition *sound = sound_definition_get(sound_definition_index);
	s_sound_definition_extra_info const *extra_info = sound_definition_get_extra_info(sound);
	s_sound_encoded_dialogue_section const *dialogue_section = TAG_BLOCK_GET_ELEMENT(&extra_info->encoded_dialogue_section, 0, s_sound_encoded_dialogue_section);

	return TAG_DATA_GET_POINTER(&dialogue_section->encoded_data, tick_index + dialogue_info->mouth_data_offset, sizeof(byte), byte const);
}

byte *sound_permutation_get_mouth_aperture(s_sound_permutation_raw_info const *permutation_info, short tick_index)
{
	match_assert(THIS_FILE, 4450, tick_index>=0 && tick_index<permutation_info->mouth_data.size);

	return (byte *)tag_data_get_pointer(&permutation_info->mouth_data, tick_index, sizeof(byte));
}

short sound_definition_get_pitch_range_from_promotion_index(sound_definition *sound, long promotion_rule_index)
{
	short pitch_range_index = 0;

	match_assert(THIS_FILE, 4462, sound);

	s_sound_promotion_parameters const *promotion = sound_definition_try_and_get_promotion_parameters(sound);

	match_assert(THIS_FILE, 4465, promotion);

	if (promotion != NULL)
	{
		s_sound_promotion_rule const *rule = TAG_BLOCK_GET_ELEMENT(&promotion->rules, promotion_rule_index, s_sound_promotion_rule);
		match_assert(THIS_FILE, 4471, rule);

		if (rule->pitch_range_index != NONE)
		{
			pitch_range_index = rule->pitch_range_index;
		}
	}

	return pitch_range_index;
}

short sound_definition_find_pitch_range_by_pitch(sound_definition *sound, real pitch, short old_range_index)
{
	short best_range_index = NONE;
	long pitch_range_count = sound_definition_get_pitch_range_count(sound);

	if (old_range_index != NONE && old_range_index < pitch_range_count)
	{
		s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, old_range_index);
		s_sound_parameter_range_shorts const *runtime_bend = sound_pitch_range_get_runtime_bend_bounds(range);

		if (IN_RANGE(pitch, runtime_bend->lower_bound, runtime_bend->upper_bound) && sound_pitch_range_get_permutation_count(range) > 0)
		{
			best_range_index = old_range_index;
		}
	}

	if (best_range_index == NONE)
	{
		real best_range_error = k_real_max;
		short range_index;

		for (range_index = 0; range_index < pitch_range_count; range_index++)
		{
			s_sound_pitch_range *range = sound_definition_get_pitch_range(sound, range_index);

			if (sound_pitch_range_get_permutation_count(range) > 0)
			{
				s_sound_parameter_range_shorts const *runtime_bend = sound_pitch_range_get_runtime_bend_bounds(range);

				if (IN_RANGE(pitch, runtime_bend->lower_bound, runtime_bend->upper_bound))
				{
					best_range_index = range_index;
					break;
				}
				else
				{
					s_sound_parameter_range_shorts const *bend = sound_pitch_range_get_bend_bounds(range);
					real pitch_error;

					if (bend->upper_bound < pitch)
					{
						pitch_error = pitch - bend->upper_bound;
					}
					else
					{
						pitch_error = bend->lower_bound - pitch;
					}

					if (pitch_error < best_range_error)
					{
						best_range_index = range_index;
						best_range_error = pitch_error;
					}
				}
			}
		}
	}

	return best_range_index;
}

s_sound_override_playback_location const *sound_definition_try_and_get_override_location(sound_definition *sound)
{
	match_assert(THIS_FILE, 4578, sound);

	s_sound_override_playback_location const *override_location = NULL;
	s_sound_definition_playback_parameters const *playback = sound_definition_get_playback_parameters(sound);
	match_assert(THIS_FILE, 4582, playback);

	if (playback->override_location.override_flags.test_range(_sound_override_location_first_bit, _sound_override_location_last_bit))
	{
		override_location = &playback->override_location;
	}

	return override_location;
}

short sound_permutation_get_next_chunk_index(s_sound_permutation const *permutation, short current_chunk_index)
{
	return permutation != NULL && current_chunk_index < sound_permutation_get_chunk_count(permutation) - 1 ? current_chunk_index + 1 : NONE;
}

char const *sound_permutation_chunk_get_debug_name(s_sound_permutation_chunk *chunk)
{
	string_id name = _string_id_empty_string;
	long owner_tag_index = sound_cache_sound_get_owner_tag_index(chunk);

	if (owner_tag_index != NONE)
	{
		sound_definition *definition = sound_definition_get(owner_tag_index);

		for (long range_index = 0, range_count = sound_definition_get_pitch_range_count(definition); range_index < range_count; range_index++)
		{
			s_sound_pitch_range *range = sound_definition_get_pitch_range(definition, range_index);

			for (long permutation_index = 0, permutation_count = sound_pitch_range_get_permutation_count(range); permutation_index < permutation_count; permutation_index++)
			{
				s_sound_permutation *permutation = sound_pitch_range_get_permutation(range, permutation_index);
				long chunk_count = sound_permutation_get_chunk_count(permutation);

				if (_tmpl_IN_RANGE<s_sound_permutation_chunk *>(chunk, sound_permutation_get_chunk(permutation, k_sound_permutation_first_chunk_index), sound_permutation_get_chunk(permutation, chunk_count - 1)))
				{
					name = sound_permutation_get_name(permutation);
					goto found_permutation;
				}
			}
		}
	}

found_permutation:
	return string_id_get_string_const(name);
}
