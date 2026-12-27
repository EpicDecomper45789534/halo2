#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "life_cycle_manager.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/players.h"
#include "math/random_math.h"
#include "memory/static_arrays.h"
#include "networking/logic/life_cycle/life_cycle_handler_start_game.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_membership.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"

#undef memcpy

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\life_cycle\\life_cycle_handler_start_game.cpp"

/* ---------- public code */

void c_life_cycle_state_handler_start_game::initialize(
	c_life_cycle_state_manager *manager)
{
	bool requires_squad_session = true;
	c_life_cycle_state_handler::initialize(
		manager,
		_life_cycle_state_start_game,
		requires_squad_session);
}

void c_life_cycle_state_handler_start_game::dispose()
{
	c_life_cycle_state_handler::dispose();
}

bool c_life_cycle_state_handler_start_game::update()
{
	bool handled = false;
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();

	handled = c_life_cycle_state_handler::update();
	if (!handled && !manager->is_state_change_pending() && squad_session->established())
	{
		if (squad_session->session_mode() == _network_session_mode_in_game)
		{
			manager->request_state_change(_life_cycle_state_in_game, 0, NULL);
		}
		else if (squad_session->session_mode() == _network_session_mode_setup)
		{
			bool start_game = true;
			start_game = start_game && squad_session->is_host();
			start_game = start_game && setup_initial_participants(squad_session);
			start_game = start_game && check_host(squad_session, &m_require_random_delegation, &m_attempted_delegation);
			if (start_game)
			{
				squad_session->host_parameters_stop_countdown_timer();
				squad_session->session_mode_transition(_network_session_mode_in_game);
				handled = true;
			}
		}
		else
		{
			manager->request_state_change(_life_cycle_state_pre_game, 0, NULL);
		}
	}

	return handled;
}

void c_life_cycle_state_handler_start_game::enter(
	c_life_cycle_state_handler *from,
	long entry_data_size,
	void *entry_data)
{
	c_life_cycle_state_manager *manager = get_manager();
	c_network_session *squad_session = manager->get_active_squad_session();
	match_assert(THIS_FILE, 95, entry_data_size==0);
	match_assert(THIS_FILE, 96, entry_data==NULL);
	c_life_cycle_state_handler::enter(from, 0, NULL);
	set_unique_game_parameters(squad_session);
	m_attempted_delegation = false;
	m_require_random_delegation = false;
}

void c_life_cycle_state_handler_start_game::exit(
	c_life_cycle_state_handler *to)
{
	c_life_cycle_state_handler::exit(to);
}

void c_life_cycle_state_handler_start_game::set_unique_game_parameters(
	c_network_session *session)
{
	if (session->is_host() && session->session_mode() == _network_session_mode_setup)
	{
		dword random_seed = generate_random_seed();
		unsigned __int64 game_instance;
		transport_secure_random(sizeof(game_instance), (byte *)&game_instance);
		session->host_parameters_set_game_instance(game_instance);
		session->host_parameters_set_random_seed(random_seed);
		session->host_parameters_clear_end_game();
		session->host_parameters_clear_restart_game();
		session->host_parameters_clear_out_of_sync();
		session->host_parameters_set_initial_participants(NULL, NULL);
	}
}

void c_life_cycle_state_handler_start_game::build_player_options(
	s_network_session_player const *player,
	dword machine_valid_mask,
	s_machine_identifier const *machine_identifiers,
	s_game_variant const *game_variant,
	long player_index,
	game_player_options *player_options)
{
	match_assert(THIS_FILE, 351, player);
	match_assert(THIS_FILE, 352, player_options);
	match_assert(THIS_FILE, 353, player_index>=0 && player_index<k_maximum_players);
	match_assert(THIS_FILE, 355, player->peer_index>=0 && player->peer_index<k_network_maximum_machines_per_session);
	match_assert(THIS_FILE, 356, player->peer_user_index>=0 && player->peer_user_index<k_number_of_users);
	match_assert(THIS_FILE, 357, player->controller_index>=0 && player->controller_index<k_number_of_controllers);

	player_options->valid = true;
	player_options->player_left_game = false;

	match_assert(THIS_FILE, 363, TEST_BIT(machine_valid_mask, player->peer_index));
	player_options->machine_identifier = machine_identifiers[player->peer_index];
	player_options->user_index = (short)player->peer_user_index;
	player_options->controller_index = player->controller_index;
	memcpy(&player_options->player_identifier, &player->player_identifier, sizeof(player_options->player_identifier));
	memcpy(&player_options->configuration, &player->current_player_data, sizeof(player_options->configuration));

	if (game_variant == NULL)
	{
		return;
	}
	if (player_options->configuration.team_index == NONE)
	{
		return;
	}
	if (game_variant->game_engine_flags.test(_game_engine_teams_enabled_bit))
	{
		player_options->configuration.team_index = PIN(player_options->configuration.team_index, 0, k_multiplayer_team_count - 1);
	}
	else
	{
		player_options->configuration.team_index = (char)player_index;
	}
}
