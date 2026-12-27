#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/players.h"
#include "interface/new_hud_waypoints.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/game_variant.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_player.h"
#include "simulation/simulation.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\game\\game_engine_default.cpp"

enum
{
	k_maximum_rounds = 32
};

/* ---------- public code */

bool c_game_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (trait == _game_trait_extra_damage)
	{
		result = current_game_variant()->game_engine_flags.test(_game_engine_players_extra_damage_bit);
	}
	if (trait == _game_trait_damage_resistant)
	{
		result = current_game_variant()->game_engine_flags.test(_game_engine_players_damage_resistant_bit);
	}
	if (trait == _game_trait_invisible)
	{
		result = current_game_variant()->game_engine_flags.test(_game_engine_invisibility_bit);
	}

	return result;
}

void c_game_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	match_assert(THIS_FILE, 515, update_mask);

	*update_mask = 0;
}
