#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/aim_assist.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "input/controllers.h"
#include "math/real_math.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/network_configuration.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/replication/replication_control_view.h"
#include "networking/replication/replication_encoding.h"
#include "simulation/game_interface/simulation_game_interface.h"
#include "simulation/simulation_encoding.h"
#include "simulation/simulation_players.h"
#include "simulation/simulation_update.h"
#include "simulation/simulation_view.h"
#include "simulation/simulation_world.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_players.cpp"

/* ---------- prototypes */

void simulation_player_collection_apply_update(s_player_collection *collection, simulation_player_update const *player_update);

/* ---------- public code */

void c_simulation_player::destroy()
{
	match_assert(THIS_FILE, 142, exists());

	m_player_index = NONE;
	m_player_datum_index = NONE;
	m_player_type = NONE;
	m_world = NULL;
}

bool c_simulation_player::build_motion_data(player_action const *action, bool sending_to_authority, s_player_motion *motion) const
{
	player_datum *player = player_get(m_player_datum_index);
	bool motion_valid = false;

	simulation_game_build_motion_data_from_action(action, player->unit_index, motion);
	match_assert(THIS_FILE, 404, player_motion_valid(motion));

	if (sending_to_authority)
	{
		motion_valid = true;
	}
	else
	{
		motion_valid = player->unit_index != NONE;
	}

	return motion_valid;
}

unsigned long simulation_player_collection_get_in_game_mask(s_player_collection const *collection)
{
	unsigned long in_game_mask = 0;

	match_assert(THIS_FILE, 581, collection);

	for (long player_index = 0; player_index < k_maximum_players; player_index++)
	{
		if (TEST_BIT(collection->player_valid_mask, player_index))
		{
			SET_BIT(in_game_mask, player_index, !collection->players[player_index].left_game);
		}
	}

	return in_game_mask;
}

void simulation_player_update_generate_left_game(simulation_player_update *player_update, s_player_collection *players, long player_index, s_player_identifier const *player_identifier)
{
	match_assert(THIS_FILE, 772, player_update);
	match_assert(THIS_FILE, 773, players);
	match_assert(THIS_FILE, 774, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 775, player_identifier);

	player_update->update_type = _simulation_player_update_type_left_game;
	player_update->player_index = player_index;
	player_update->player_identifier = *player_identifier;

	simulation_player_collection_apply_update(players, player_update);
}

void simulation_player_update_generate_remove(simulation_player_update *player_update, s_player_collection *players, long player_index)
{
	s_player_collection_player const *collection_player = &players->players[player_index];

	match_assert(THIS_FILE, 848, player_update);
	match_assert(THIS_FILE, 849, players);
	match_assert(THIS_FILE, 850, player_index>=0 && player_index<k_maximum_players);

	player_update->update_type = _simulation_player_update_type_remove;

	match_assert(THIS_FILE, 855, TEST_BIT(players->player_valid_mask, player_index));
	match_assert(THIS_FILE, 856, collection_player->left_game);

	player_update->player_index = player_index;
	player_update->player_identifier = collection_player->identifier;

	simulation_player_collection_apply_update(players, player_update);
}
