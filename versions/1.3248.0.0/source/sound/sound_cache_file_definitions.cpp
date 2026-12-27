#include "mcc/vista.h"

/* ---------- headers */

#define LIMITS_ARE_ENUMERATORS
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "game/game_globals.h"
#include "scenario/scenario.h"
#include "sound/game_sound_definitions.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "math/integer_math.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_cache_file_definitions.cpp"

/* ---------- macros */

/* A block of the only gestalt is used where it lies. */
#define SOUND_GESTALT_REFERENCE_BLOCK(gestalt, block, type) \
	g_sound_gestalt.block##_count = (gestalt)->block.count; \
	g_sound_gestalt.block = g_sound_gestalt.block##_count > 0 ? TAG_BLOCK_GET_ELEMENT(&(gestalt)->block, 0, type) : NULL

/* What the custom gestalt has in common with the shared one is mapped to the shared elements, the rest behind them. */
#define SOUND_GESTALT_BUILD_MAP(block, type, map, unique_count, equal) \
	if (custom_gestalt->block.count > 0) \
	{ \
		map = new long[custom_gestalt->block.count]; \
		\
		if (!map) \
		{ \
			goto done; \
		} \
		\
		for (long i = 0; i < custom_gestalt->block.count; i++) \
		{ \
			bool found = false; \
			\
			for (long j = 0; j < shared_gestalt->block.count; j++) \
			{ \
				if (equal(TAG_BLOCK_GET_ELEMENT(&shared_gestalt->block, j, type), TAG_BLOCK_GET_ELEMENT(&custom_gestalt->block, i, type))) \
				{ \
					map[i] = j; \
					found = true; \
					break; \
				} \
			} \
			\
			if (!found) \
			{ \
				map[i] = shared_gestalt->block.count + unique_count; \
				unique_count++; \
			} \
		} \
	}

#define SOUND_GESTALT_ELEMENTS_EQUAL(a, b) (csmemcmp(a, b, sizeof(*(a))) == 0)
#define SOUND_GESTALT_VALUES_EQUAL(a, b) (*(a) == *(b))

#define SOUND_GESTALT_MERGE_MAPPED_BLOCK(line, block, type, map) \
	g_sound_gestalt.block = (type *)buffer_position; \
	for (long i = 0; i < shared_gestalt->block.count; i++) \
	{ \
		match_assert(THIS_FILE, line, i<g_sound_gestalt.block##_count); \
		g_sound_gestalt.block[i] = *TAG_BLOCK_GET_ELEMENT(&shared_gestalt->block, i, type); \
	} \
	for (long i = 0; i < custom_gestalt->block.count; i++) \
	{ \
		long mapped_index = map[i]; \
		if (mapped_index >= shared_gestalt->block.count) \
		{ \
			match_assert(THIS_FILE, line, mapped_index<g_sound_gestalt.block##_count); \
			type const *element = TAG_BLOCK_GET_ELEMENT(&custom_gestalt->block, i, type); \
			g_sound_gestalt.block[mapped_index] = *element; \
		} \
	} \
	buffer_position += g_sound_gestalt.block##_count * sizeof(type)

#define SOUND_GESTALT_MERGE_BLOCK(line, block, type) \
	g_sound_gestalt.block = (type *)buffer_position; \
	for (long i = 0; i < shared_gestalt->block.count; i++) \
	{ \
		match_assert(THIS_FILE, line, i<g_sound_gestalt.block##_count); \
		type const *element = TAG_BLOCK_GET_ELEMENT(&shared_gestalt->block, i, type); \
		g_sound_gestalt.block[i] = *element; \
	} \
	for (long i = 0; i < custom_gestalt->block.count; i++) \
	{ \
		match_assert(THIS_FILE, line, i+shared_gestalt->block.count<g_sound_gestalt.block##_count); \
		type const *element = TAG_BLOCK_GET_ELEMENT(&custom_gestalt->block, i, type); \
		g_sound_gestalt.block[i + shared_gestalt->block.count] = *element; \
	} \
	buffer_position += g_sound_gestalt.block##_count * sizeof(type)

/* ---------- types */

/* The gestalt of the shared map, or of that and the one of a custom map merged into a buffer. */
struct s_sound_runtime_gestalt
{
	bool initialized;
	s_sound_definition_playback_parameters *playback_parameters;
	long playback_parameters_count;
	s_sound_definition_scale_modifiers *scale_parameters;
	long scale_parameters_count;
	string_id *import_names;
	long import_names_count;
	s_cache_file_sound_pitch_range_parameters *pitch_range_parameters;
	long pitch_range_parameters_count;
	s_cache_file_sound_pitch_range *pitch_ranges;
	long pitch_ranges_count;
	s_cache_file_sound_permutation *permutations;
	long permutations_count;
	s_platform_sound_playback_definition *custom_playbacks;
	long custom_playbacks_count;
	byte *encoded_pitch_range_permutation_flags;
	long encoded_pitch_range_permutation_flags_count;
	s_sound_permutation_chunk *chunks;
	long chunks_count;
	s_sound_promotion_parameters *promotions;
	long promotions_count;
	s_cache_file_sound_definition_extra_info *extra_infos;
	long extra_infos_count;
	byte *buffer;
};

/* ---------- constants */

enum
{
	/* as in game_sound_deterministic.cpp */
	k_maximum_deterministic_sound_flags = 50176,
	k_sound_delay_timer_bits = 5
};

/* ---------- globals */

static s_sound_runtime_gestalt g_sound_gestalt;

/* ---------- private code */

/* Except for g_sound_gestalt and its members, the names of what builds the gestalt at run time are guesses. */

/* A custom map has sounds of its own and uses those of the shared map: both work on one gestalt. */

/* ---------- public code */

long sound_definition_get_pitch_range_count(sound_definition const *sound)
{
	match_assert(THIS_FILE, 2285, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2286, sound);

	return sound->pitch_range_count;
}

long sound_pitch_range_get_permutation_count(s_sound_pitch_range const *range)
{
	match_assert(THIS_FILE, 2293, g_sound_gestalt.initialized);
	match_assert(THIS_FILE, 2294, range);

	return range->permutation_count;
}

/* nobody calls it: the name is a guess */
