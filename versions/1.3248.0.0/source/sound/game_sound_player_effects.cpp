#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/real_math.h"
#include "objects/damage_effect_definitions.h"
#include "saved_games/game_state.h"
#include "sound/game_sound.h"
#include "sound/game_sound_player_effects.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_effect_manager.h"
#include "sound/sound_manager.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\game_sound_player_effects.cpp"

enum e_game_sound_effect_type
{
	_game_sound_effect_impulse_damage = 0,
	_game_sound_effect_scripted,
	k_number_of_game_sound_effects
};

/* ---------- types */

struct s_game_sound_effect_datum
{
	bool valid;
	long sound_effect_index;
	real time_elapsed;
	union
	{
		struct
		{
			long damage_effect_definition_index;
			long response_index;
		} impulse;
		struct
		{
			string_id effect_id;
			real scale;
		} scripted;
	};
};

struct s_game_sound_player_effects_globals
{
	s_game_sound_effect_datum sound_effects[k_number_of_game_sound_effects];
};

/* ---------- prototypes */

static void game_sound_player_effects_continuous_set_scale(string_id effect_label, real scale);

/* ---------- globals */

s_game_sound_player_effects_globals *g_game_sound_player_effects_globals;

/* ---------- code */

void game_sound_player_effects_initialize(void)
{
	g_game_sound_player_effects_globals = (s_game_sound_player_effects_globals *)game_state_malloc("game sound player effects globals", NULL, sizeof(s_game_sound_player_effects_globals));
}

void scripted_game_sound_player_effects_set_global_effect_scale(string_id effect_name, real scale)
{
	game_sound_player_effects_continuous_set_scale(effect_name, scale);
}

static void game_sound_player_effects_continuous_set_scale(string_id effect_label, real scale)
{
	s_game_sound_effect_datum *scripted_effect_datum = &g_game_sound_player_effects_globals->sound_effects[_game_sound_effect_scripted];

	if (scripted_effect_datum->valid && scripted_effect_datum->scripted.effect_id == effect_label)
	{
		scripted_effect_datum->scripted.scale = scale;
	}
}
