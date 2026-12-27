#include "mcc/vista.h"

/*
NETWORK_SESSION_INTERFACE.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "memory/crc.h" /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "cache/cache_files.h"
#include "cseries/sort.h"
#include "data_mining/data_mining.h"
#include "game/campaign.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/players.h"
#include "input/controllers.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_guide.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/loading.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/logic/network_bandwidth.h"
#include "networking/logic/network_life_cycle.h"
#include "networking/logic/network_logic.h"
#include "networking/logic/network_session_interface.h"
#include "networking/messages/network_messages.h"
#include "networking/network_configuration.h"
#include "networking/network_connectivity_model.h"
#include "networking/network_constants.h"
#include "networking/network_event.h"
#include "networking/network_game_definitions.h"
#include "networking/network_globals.h"
#include "networking/network_map_download.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/session/network_observer.h"
#include "networking/session/network_session.h"
#include "networking/session/network_session_manager.h"
#include "networking/session/network_session_membership.h"
#include "networking/session/network_session_parameters_ui.h"
#include "networking/session/network_session_virtual_couch.h"
#include "networking/session/network_session_vote_state.h"
#include "networking/transport/transport.h"
#include "networking/transport/transport_qos.h"
#include "networking/transport/transport_security.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\logic\\network_session_interface.cpp"

enum
{
	k_network_latency_minimum_msec = 50,
	k_network_latency_maximum_msec = 2000,
};

enum e_network_session_interface_user_state
{
	_network_session_interface_user_state_none = 0,
	_network_session_interface_user_state_waiting,
	_network_session_interface_user_state_needs_add,
	_network_session_interface_user_state_add_failed,
	_network_session_interface_user_state_needs_properties,
	_network_session_interface_user_state_properties_changed,
	_network_session_interface_user_state_ready,
	k_network_session_interface_user_state_count,
};

/* ---------- types */

struct s_player_status
{
	long player_index;
	long player_score;
	long team_score;
	s_player_identifier identifier;
	s_player_configuration configuration;
};

struct s_network_session_interface_user
{
	bool user_exists;
	s_player_identifier user_identifier;
	e_controller_index controller_index;
	s_player_configuration player_data;
	dword player_voice_settings;
	dword player_text_chat;
	dword user_add_timestamp[k_network_maximum_sessions];
	dword user_update_timestamp[k_network_maximum_sessions];
	dword user_remove_timestamp[k_network_maximum_sessions];
	bool user_add_failed[k_network_maximum_sessions];
};

struct s_network_session_interface_globals
{
	bool initialized;
	wchar_t machine_name[16];
	wchar_t session_name[32];
	bool live_service_qos_valid;
	s_transport_qos_result live_service_qos_result;
	e_online_nat_type live_nat_type;
	long live_estimated_bandwidth_bps;
	long live_max_machine_count;
	e_network_session_map_status current_map_status;
	long current_map_progress_percentage;
	s_network_session_interface_user users[k_number_of_users];
	long session_connection_identifier[k_network_maximum_sessions];
	dword peer_update_timestamp[k_network_maximum_sessions];
	long membership_update_number[k_network_maximum_sessions];
	s_game_variant variant[k_network_maximum_sessions];
	byte unknown5F0[0x44];
	c_network_session_manager *session_manager;
};

/* ---------- prototypes */

bool compare_player_status(void const *a, void const *b, void const *unused);

/* ---------- globals */

/* what the map of the session is, for the files that copy maps in advance; the names are ours */
static e_map_id g_current_map_id = _map_id_none;
static long g_available_team_count = NONE;
static bool g_current_map_failed_to_load;

static s_network_session_interface_globals session_interface_globals;

/* ---------- code */

long network_squad_session_get_maximum_player_count()
{
	long maximum_player_count = k_network_maximum_players_per_session;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		maximum_player_count = session->get_maximum_player_count();
	}

	return maximum_player_count;
}

bool network_squad_session_set_maximum_player_count(
	long maximum_player_count)
{
	bool success = false;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		success = session->host_parameters_set_maximum_player_count(maximum_player_count);
	}

	return success;
}

long network_squad_session_get_best_host_estimated_maximum_player_count()
{
	long maximum_player_count = 0;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		long host_peer_index;
		s_network_session_membership const *membership = session->get_session_membership(NULL, &host_peer_index);
		matchmaking_calculate_best_possible_host(host_peer_index, membership, NULL, NULL, NULL, &maximum_player_count);
	}

	return maximum_player_count;
}

bool network_squad_session_teams_enabled(
	c_network_session *session)
{
	match_assert(THIS_FILE, 639, session!=NULL);

	s_game_variant const *variant = session->get_game_variant();
	if (variant == NULL)
	{
		return false;
	}

	return variant->game_engine_flags.test(_game_engine_teams_enabled_bit);
}

bool network_squad_session_teams_enabled()
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return network_squad_session_teams_enabled(session);
	}

	return false;
}

/* overrides what the map and the variant allow */

word network_squad_session_get_available_teams(
	c_network_session *session)
{
	word available_teams = 0;

	match_assert(THIS_FILE, 604, session!=NULL);

	bool in_progress = game_in_progress();
	long team_count = g_available_team_count;

	if (in_progress || team_count != NONE)
	{
		if (team_count != NONE)
		{
			available_teams = 0;
			for (short team_index = 0; team_index < team_count; team_index++)
			{
				available_teams |= FLAG(team_index);
			}
		}
		else if (game_is_ui_shell())
		{
			team_count = k_multiplayer_team_count;
			s_game_variant const *variant = session->get_game_variant();

			if (variant != NULL)
			{
				match_assert(THIS_FILE, 628, IN_RANGE(variant->game_engine_index, k_first_usable_game_engine_type, k_last_usable_game_engine_type));

				if (session->map_is_custom())
				{
					s_map_id const *custom_map_id = NULL;
					s_multiplayer_map_level_definition level;

					if (session->get_custom_map_id(&custom_map_id) &&
						levels_get_multiplayer_level_from_map_id(custom_map_id, &level))
					{
						team_count = level.maximum_teams[variant->game_engine_index];
					}
				}
				else
				{
					e_campaign_id campaign_id;
					e_map_id map_id;
					wchar_t const *scenario_path;

					if (session->get_map(&campaign_id, &map_id, &scenario_path))
					{
						match_assert(THIS_FILE, 659, map_id!=_map_id_none);

						s_multiplayer_ui_level_definition const *level = levels_get_multiplayer_ui_level(map_id);
						if (level != NULL)
						{
							team_count = level->maximum_teams[variant->game_engine_index];
						}
						else
						{
							match_vassert(THIS_FILE, 668, false, "network_squad_session_get_available_teams could not retrieve level definition");
						}
					}
				}

				available_teams = 0;
				for (short team_index = 0; team_index < team_count; team_index++)
				{
					available_teams |= FLAG(team_index);
				}
			}
		}
		else if (game_is_multiplayer())
		{
			available_teams = game_engine_get_available_teams();
		}
		else
		{
			available_teams = MASK(k_multiplayer_team_count);
		}
	}

	return available_teams;
}

word network_squad_session_get_available_teams()
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return network_squad_session_get_available_teams(session);
	}

	return 0;
}

long network_squad_session_get_smallest_team(
	word available_team_mask)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->get_smallest_team(available_team_mask);
	}

	return 0;
}

bool network_squad_session_in_game()
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->session_mode() == _network_session_mode_in_game;
	}

	return false;
}

bool network_squad_session_set_xuids(
	long xuid_count,
	unsigned __int64 const *xuids)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->couch_host_request_set_xuids(xuid_count, xuids);
	}

	return false;
}

bool network_squad_session_get_xuids(
	long *xuid_count,
	unsigned __int64 const **xuids)
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->get_xuids(xuid_count, xuids);
	}

	return false;
}

wchar_t const *network_squad_session_get_server_name()
{
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session) && session != NULL)
	{
		return session->get_session_name();
	}

	return NULL;
}

bool network_squad_session_set_privacy_mode(
	long privacy_mode)
{
	c_network_session *session = NULL;
	bool success = false;

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		success = session->leader_request_parameters_set_privacy_mode(privacy_mode);
	}

	return success;
}

short network_life_cycle_get_campaign_difficulty()
{
	c_network_session *session = NULL;
	short campaign_difficulty = NONE;

	if (network_life_cycle_in_session(&session) && session->established())
	{
		campaign_difficulty = session->get_campaign_difficulty();
	}

	return campaign_difficulty;
}

s_transport_secure_identifier const *network_squad_session_get_gateway_session_id()
{
	s_transport_secure_identifier const *session_id = NULL;
	c_network_session *session = NULL;

	if (network_life_cycle_in_squad_session(&session))
	{
		session_id = session->get_gateway_session();
	}

	return session_id;
}

bool compare_player_status(
	void const *a,
	void const *b,
	void const *unused)
{
	s_player_status const *status_a = (s_player_status const *)a;
	s_player_status const *status_b = (s_player_status const *)b;

	if (status_a->team_score < status_b->team_score)
	{
		return true;
	}
	if (status_a->team_score > status_b->team_score)
	{
		return false;
	}
	if (status_a->player_score < status_b->player_score)
	{
		return true;
	}
	if (status_a->player_score > status_b->player_score)
	{
		return false;
	}
	if (status_a->player_index < status_b->player_index)
	{
		return false;
	}
	if (status_a->player_index > status_b->player_index)
	{
		return true;
	}
	return false;
}

e_network_session_map_status network_life_cycle_get_local_map_precache_status(
	long *progress_percentage)
{
	if (progress_percentage != NULL)
	{
		*progress_percentage = session_interface_globals.current_map_progress_percentage;
	}

	return session_interface_globals.current_map_status;
}

bool network_squad_session_get_membership(
	long *update_number,
	long *local_peer_index,
	long *host_peer_index,
	long *leader_peer_index,
	long *peer_count,
	s_network_session_peer const **peers,
	long *player_count,
	dword *player_valid_flags,
	s_network_session_player const **players)
{
	c_network_session *session = NULL;
	bool success = false;

	if (network_life_cycle_in_squad_session(&session))
	{
		success = network_session_get_membership(
			session,
			update_number,
			local_peer_index,
			host_peer_index,
			leader_peer_index,
			peer_count,
			peers,
			player_count,
			player_valid_flags,
			players);
	}

	return success;
}

bool network_squad_session_is_clan_based(
	s_clan_identifier *clan_identifier)
{
	bool clan_based = false;
	c_network_session *session = NULL;

	match_assert(THIS_FILE, 308, clan_identifier!=NULL);

	if (network_life_cycle_in_squad_session(&session) && session->established())
	{
		s_network_session_membership const *membership = session->get_session_membership(NULL, NULL);
		clan_based = matchmaking_is_squad_clan_based(membership, clan_identifier, NULL, NULL);
	}

	return clan_based;
}

bool network_life_cycle_get_membership(
	long *update_number,
	long *local_peer_index,
	long *host_peer_index,
	long *leader_peer_index,
	long *peer_count,
	s_network_session_peer const **peers,
	long *player_count,
	dword *player_valid_flags,
	s_network_session_player const **players)
{
	c_network_session *session = NULL;
	bool success = false;

	if (network_life_cycle_in_session(&session))
	{
		success = network_session_get_membership(
			session,
			update_number,
			local_peer_index,
			host_peer_index,
			leader_peer_index,
			peer_count,
			peers,
			player_count,
			player_valid_flags,
			players);
	}

	return success;
}

bool network_squad_session_set_campaign_difficulty(
	short campaign_difficulty)
{
	bool success = false;

	match_assert(THIS_FILE, 1015, campaign_difficulty==NONE || (campaign_difficulty>=0 && campaign_difficulty<k_campaign_difficulty_levels_count));

	if (network_squad_session_can_set_game_settings())
	{
		c_network_session *session = NULL;
		bool in_squad_session = network_life_cycle_in_squad_session(&session);
		match_assert(THIS_FILE, 1024, in_squad_session);

		success = session->leader_request_parameters_set_campaign_difficulty(campaign_difficulty);
		match_assert(THIS_FILE, 1027, success);

		success = success && session->leader_request_parameters_set_countdown_timer(false, 0, false, _network_game_countdown_delayed_reason_none, NULL);
		match_assert(THIS_FILE, 1031, success);
	}

	return success;
}

void network_session_interface_set_local_name(
	wchar_t const *machine_name,
	wchar_t const *session_name)
{
	match_assert(THIS_FILE, 1446, machine_name);
	match_assert(THIS_FILE, 1447, session_name);
	match_assert(THIS_FILE, 1448, session_interface_globals.initialized);

	ustrnzcpy(session_interface_globals.machine_name, machine_name, NUMBEROF(session_interface_globals.machine_name));
	ustrnzcpy(session_interface_globals.session_name, session_name, NUMBEROF(session_interface_globals.session_name));
}

s_game_variant const *network_life_cycle_get_game_variant()
{
	c_network_session *session = NULL;
	s_game_variant const *variant = NULL;

	if (network_life_cycle_in_session(&session) && session->established())
	{
		variant = session->get_game_variant();
	}

	return variant;
}

bool network_life_cycle_get_secure_identifier(
	s_transport_secure_identifier *id,
	s_transport_secure_key *key)
{
	c_network_session *session = NULL;
	bool success = false;

	if (network_life_cycle_in_session(&session))
	{
		match_assert(THIS_FILE, 1990, session);
		if (session->established())
		{
			success = session->get_secure_key(id, key, NULL, NULL);
		}
	}

	return success;
}

bool network_session_class_is_online(
	long session_class)
{
	return session_class == _network_session_class_xbox_live;
}
