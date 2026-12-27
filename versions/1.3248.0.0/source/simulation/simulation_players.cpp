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

bool simulation_player_update_apply_left_game(simulation_player_update const *player_update);
bool simulation_player_update_apply_swap(simulation_player_update const *player_update);
bool simulation_player_update_apply_remove(simulation_player_update const *player_update);
bool simulation_player_update_apply_added(simulation_player_update const *player_update);
bool simulation_player_update_apply_configuration(simulation_player_update const *player_update);

/* ---------- public code */

void c_simulation_player::destroy()
{
	match_assert(THIS_FILE, 142, exists());

	m_player_index = NONE;
	m_player_datum_index = NONE;
	m_player_type = NONE;
	m_world = NULL;
}

void c_simulation_player::handle_remote_synchronous_input(player_action const *action)
{
	match_assert(THIS_FILE, 246, action);
	match_assert(THIS_FILE, 247, exists());

	if (m_player_type == _simulation_player_type_remote_synchronous)
	{
		m_current_action = *action;
		m_current_action_time = game_time_get();
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("simulation:players: handle-synchronous-input: player %d is not remote synchronous", m_player_index));
	}
}

bool c_simulation_player::generate_action(player_action *action)
{
	bool action_valid = false;

	match_assert(THIS_FILE, 268, action);
	match_assert(THIS_FILE, 269, exists());

	switch (m_player_type)
	{
	case _simulation_player_type_local_authoritative:
	case _simulation_player_type_local_predicted:
	case _simulation_player_type_local_zombie:
		break;

	case _simulation_player_type_remote_synchronous:
		break;

	case _simulation_player_type_remote_predicted:
	case _simulation_player_type_remote_replicated:
		{
			c_simulation_view *view;

			if (m_world->is_authority())
			{
				view = m_world->get_client_view_by_machine_identifier(&m_player_machine_identifier);
			}
			else
			{
				view = m_world->get_authority_view();
			}

			if (view != NULL)
			{
				c_replication_control_view *control_view = view->get_control_view();
				if (control_view != NULL)
				{
					long control_index = get_control_index();
					s_player_motion player_motion;

					if (control_view->retrieve_motion(control_index, &player_motion))
					{
						player_action simulated_action;

						simulation_game_reconstruct_simulated_action(&player_motion, &simulated_action);
						match_assert(THIS_FILE, 314, player_action_valid(&simulated_action));

						m_current_action = simulated_action;
						m_current_action_time = game_time_get();
					}
				}
			}
		}
		break;

	default:
		match_unreachable(THIS_FILE, 326);
	}

	if (m_player_type == _simulation_player_type_local_zombie)
	{
	}
	else
	{
		real action_persist_time = g_network_configuration.simulation.shared.action_persist_time;

		if (m_current_action_time != NONE &&
			game_ticks_to_seconds((real)(game_time_get() - m_current_action_time)) < action_persist_time &&
			player_action_valid(&m_current_action))
		{
			*action = m_current_action;
			action_valid = true;
		}
	}

	return action_valid;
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

bool simulation_players_apply_update(simulation_player_update const *player_update)
{
	bool update_success = false;

	match_assert(THIS_FILE, 958, player_update);

	NETWORK_EVENT(_network_event_level_verbose, ("simulation:players: for-real applying type %d to player %d at time %d", player_update->update_type, player_update->player_index, game_time_get()));

	switch (player_update->update_type)
	{
	case _simulation_player_update_type_left_game:
		update_success = simulation_player_update_apply_left_game(player_update);
		break;

	case _simulation_player_update_type_swap:
		update_success = simulation_player_update_apply_swap(player_update);
		break;

	case _simulation_player_update_type_remove:
		update_success = simulation_player_update_apply_remove(player_update);
		break;

	case _simulation_player_update_type_added:
		update_success = simulation_player_update_apply_added(player_update);
		break;

	case _simulation_player_update_type_configuration:
		update_success = simulation_player_update_apply_configuration(player_update);
		break;
	}

	return update_success;
}

void c_simulation_player::set_pending_deletion(bool pending_deletion)
{
	match_assert(THIS_FILE, 127, exists());
	match_assert(THIS_FILE, 128, m_world && m_world->is_authority());
	match_assert(THIS_FILE, 129, !m_active);
	match_assert(THIS_FILE, 132, !(m_pending_deletion && !pending_deletion));

	m_pending_deletion = pending_deletion;
}

bool c_simulation_player::generate_prediction(s_player_prediction *prediction)
{
	bool prediction_valid = false;

	match_assert(THIS_FILE, 363, prediction);
	match_assert(THIS_FILE, 364, exists());

	if (m_player_type == _simulation_player_type_remote_predicted)
	{
		match_assert(THIS_FILE, 370, m_world->is_authority());

		c_simulation_view *view = m_world->get_client_view_by_machine_identifier(&m_player_machine_identifier);
		if (view != NULL)
		{
			c_replication_control_view *control_view = view->get_control_view();
			if (control_view != NULL)
			{
				long control_index = get_control_index();
				if (control_view->retrieve_prediction(control_index, prediction))
				{
					prediction_valid = player_prediction_valid(prediction);
				}
			}
		}
	}

	return prediction_valid;
}
