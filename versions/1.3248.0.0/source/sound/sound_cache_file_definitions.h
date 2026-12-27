#pragma once

#include "cseries/cseries.h"
#include "tag_files/tag_types.h"

typedef float real;
struct real_decibel { real value; };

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
	byte unknown0C[0x14];
	real_decibel gain_lower_bound_db;
	real_decibel gain_upper_bound_db;
	byte unknown28[0x48];
	tag_block duckers;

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

struct s_sound_globals_definition
{
	tag_reference original_sound_classes_reference;
	tag_reference sound_classes_reference;
	byte unknown10[0x18];
	long runtime_gestalt_sound_definition_index;
};

struct s_game_globals
{
	byte unknown00[0xC0];
	tag_block sound_globals;
};

s_game_globals *scenario_get_game_globals(void);
void *tag_get(unsigned long group_tag, long index);
void *tag_block_get_element_with_size(tag_block const *block, long index, long element_size);

inline s_sound_globals_definition *game_globals_get_sound_globals(void)
{
	s_game_globals *gg = scenario_get_game_globals();
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_globals.h", 676, gg);
	return gg->sound_globals.count ? (s_sound_globals_definition *)tag_block_get_element_with_size(&gg->sound_globals, 0, sizeof(s_sound_globals_definition)) : NULL;
}
