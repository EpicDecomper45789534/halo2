#pragma once

#include "cseries/cseries.h"

struct s_cache_file_sound_definition
{
	word flags;
	char class_index;
	char codec_index;
	short remastered_sound_reference_index;
	short playback_index;
	short first_pitch_range_index;
	char pitch_range_count;
	char scale_index;
	char promotion_index;
	char custom_playback_index;
	short extra_info_index;
	long maximum_play_milliseconds;
	byte unknown14[4];
	short first_reflection_parameters_index;
	char reflection_parameters_count;
	char low_pass_cut_off_parameters_index;
};

typedef s_cache_file_sound_definition sound_definition;

enum
{
	_sound_class_multilingual_bit = 7,
	_sound_class_deterministic_bit = 5,
	_sound_class_allow_cache_file_editing_bit = 12
};

/* Partial layout shared by the map and sound accessors. */
struct sound_class_definition
{
	short maximum_number_per_definition;
	short maximum_number_per_object;
	long preemption_time;
	word internal_flags;
	word external_flags;

	bool is_multilingual() const
	{
		return (internal_flags & FLAG(_sound_class_multilingual_bit)) != 0;
	}

	bool is_deterministic() const
	{
		return (external_flags & FLAG(_sound_class_deterministic_bit)) != 0;
	}

	bool allow_cache_file_editing() const
	{
		return (external_flags & FLAG(_sound_class_allow_cache_file_editing_bit)) != 0;
	}
};

sound_class_definition const *sound_class_get(sound_definition const *sound);
