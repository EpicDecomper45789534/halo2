#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_dialogue_queue.h"
#include "ai/event_handling.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "data_mining/data_mining.h"
#include "game/game.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/damage_effect_definitions.h"
#include "objects/objects.h"
#include "sound/game_sound.h"
#include "sound/game_sound_deterministic.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "tag_files/tag_group_tags.h"
#include "units/dialogue_definitions.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\unit_dialogue.cpp"

enum
{
	k_maximum_damage_minor_sounds = 3
};

static real const k_chance_of_playing_pain_medium_on_major_damage = 0.6667f;

/* ---------- globals */

static profile_section profile_section_unit_speak = { "unit_speak", NONE, true };

/* ---------- public code */

short unit_dialogue_get_speech_duration(short priority, long sound_definition_index, s_game_sound_deterministic_permutation const *deterministic_permutation)
{
	short result;

	match_assert(THIS_FILE, 291, deterministic_permutation);

	if (sound_definition_index != NONE)
	{
		result = (short)game_seconds_to_ticks_round(game_sound_deterministic_get_permutation_playing_time(sound_definition_index, deterministic_permutation));
	}
	else if (priority == _dialogue_priority_involuntary)
	{
		result = (short)game_seconds_to_ticks_round(0.5f);
	}
	else
	{
		result = (short)game_seconds_to_ticks_round(1.5f);
	}

	return result;
}
