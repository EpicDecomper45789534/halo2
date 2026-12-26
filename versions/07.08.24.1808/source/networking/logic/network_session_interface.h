#ifndef __NETWORK_SESSION_INTERFACE_H__
#define __NETWORK_SESSION_INTERFACE_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/multiplayer_game_hopper.h"
#include "input/controllers.h"
#include "main/levels.h"
#include "networking/network_game_definitions.h"
#include "networking/online/online_nat.h"
#include "networking/session/network_session_membership.h"

/* ---------- constants */

enum e_network_squad_can_play_in_hopper_result
{
	_network_squad_can_play_in_hopper_result_success = 0,
	_network_squad_can_play_in_hopper_result_not_in_squad,
	_network_squad_can_play_in_hopper_result_invalid_hopper,
	_network_squad_can_play_in_hopper_result_levels_not_found,
	_network_squad_can_play_in_hopper_result_experience_not_found,
	_network_squad_can_play_in_hopper_result_level_spread_exceeded,
	_network_squad_can_play_in_hopper_result_squad_too_small,
	_network_squad_can_play_in_hopper_result_squad_too_large,
	_network_squad_can_play_in_hopper_result_players_without_clan,
	_network_squad_can_play_in_hopper_result_players_of_different_clan,
	_network_squad_can_play_in_hopper_result_host_bandwidth_low,
	_network_squad_can_play_in_hopper_result_missing_content,
	_network_squad_can_play_in_hopper_result_guest_not_allowed,
	_network_squad_can_play_in_hopper_result_fakes_not_allowed,
	_network_squad_can_play_in_hopper_result_player_is_joining,
	_network_squad_can_play_in_hopper_result_bn_user_restriction,
	k_network_squad_can_play_in_hopper_result_count
};

/* ---------- forward declarations */

enum e_ballot_type;
enum e_campaign_id;
enum e_map_id;
class c_network_session;
class c_network_session_manager;
struct s_game_variant;
struct s_map_id;
struct s_network_game_description;
struct s_network_message_text_chat;
struct s_network_ui_state;
struct s_transport_qos_result;
struct s_xsession_info;

/* ---------- prototypes */

bool network_squad_session_set_coop_game_options(e_campaign_id campaign_id, e_map_id map_id, wchar_t const *scenario_path);
long network_session_interface_add_local_user(s_player_identifier const *user_identifier);
bool network_session_interface_get_local_user_identifier(long user_index, s_player_identifier *user_identifier);
bool network_session_interface_get_local_user_properties(long user_index, e_controller_index *controller_index, s_player_configuration *player_data, dword *player_voice_settings, dword *player_text_chat);
void network_session_interface_remove_local_user(long user_index);
void network_session_interface_set_local_user_identifier(long user_index, s_player_identifier const *user_identifier);
void network_session_interface_set_local_user_properties(long user_index, e_controller_index controller_index, s_player_configuration const *player_data, dword player_voice_settings, dword player_text_chat);
short network_life_cycle_get_campaign_difficulty();
s_game_variant const *network_life_cycle_get_game_variant();
bool network_life_cycle_get_map(e_campaign_id *campaign_id, e_map_id *map_id, wchar_t const **scenario_path, s_map_id const **custom_map_id);
bool network_life_cycle_get_secure_identifier(s_transport_secure_identifier *id, s_transport_secure_key *key);
bool network_life_cycle_is_player_in_session(s_player_identifier const *identifier);
bool network_session_interface_get_live_connection_info(s_transport_qos_result *qos_result, e_online_nat_type *nat_type, long *estimated_bandwidth_bps, long *max_machine_count);
void network_session_interface_set_live_service_qos(s_transport_qos_result const *qos_result, e_online_nat_type nat_type);
void network_session_interface_set_local_name(wchar_t const *machine_name, wchar_t const *session_name);
bool network_squad_session_boot_player(long player_index);
bool network_squad_session_boot_player_by_name(wchar_t const *player_name);
bool network_squad_session_can_set_game_settings();
bool network_squad_session_delegate_leadership(long player_index);
bool network_squad_session_end_game();
long network_squad_session_get_best_host_estimated_maximum_player_count();
long network_squad_session_get_countdown_delayed_culprit();
long network_squad_session_get_countdown_timer();
s_transport_secure_identifier const *network_squad_session_get_gateway_session_id();
long network_squad_session_get_maximum_player_count();
bool network_squad_session_get_membership(long *update_number, long *local_peer_index, long *host_peer_index, long *leader_peer_index, long *peer_count, s_network_session_peer const **peers, long *player_count, dword *player_valid_flags, s_network_session_player const **players);
long network_squad_session_get_privacy_mode();
long network_squad_session_get_session_class();
wchar_t const *network_squad_session_get_session_name();
s_network_ui_state const *network_squad_session_get_ui_state();
bool network_squad_session_is_clan_based(s_clan_identifier *clan_identifier);
bool network_squad_session_is_joinable();
bool network_squad_session_set_campaign_difficulty(short campaign_difficulty);
bool network_squad_session_set_game_variant(s_game_variant const *variant);
bool network_squad_session_set_custom_map(s_map_id const *map_id);
bool network_squad_session_set_map(e_campaign_id campaign_id, e_map_id map_id, wchar_t const *scenario_path);
bool network_squad_session_set_next_games(char const *scenario_path, s_network_game_description const *next_games, long next_game_count);
bool network_squad_session_set_maximum_player_count(long maximum_player_count);
bool network_squad_session_set_privacy_mode(long privacy_mode);
bool network_squad_session_set_ui_state(s_network_ui_state const *ui_state);
bool network_squad_session_build_status(s_network_squad_status_data *game_status);
bool network_session_interface_initialize(c_network_session_manager *session_manager);
void network_session_interface_dispose();
void network_session_interface_update();
long network_session_interface_get_local_user_state(c_network_session *session, long user_index);
void network_session_interface_reset(long session_index);
bool network_session_get_membership(c_network_session const *session, long *update_number, long *local_peer_index, long *host_peer_index, long *leader_peer_index, long *peer_count, s_network_session_peer const **peers, long *player_count, dword *player_valid_flags, s_network_session_player const **players);
void network_session_update_properties(c_network_session *session);
bool network_life_cycle_get_membership(long *update_number, long *local_peer_index, long *host_peer_index, long *leader_peer_index, long *peer_count, s_network_session_peer const **peers, long *player_count, dword *player_valid_flags, s_network_session_player const **players);
long network_life_cycle_get_player_index(s_player_identifier const *identifier);
e_network_session_map_status network_life_cycle_get_local_map_precache_status(long *progress_percentage);
e_network_session_map_status network_life_cycle_get_global_map_precache_status(e_network_session_map_status *local_status, long *out_progress_percentage);
e_network_game_start_mode network_squad_session_get_start_mode();
bool network_squad_session_set_start_mode(e_network_game_start_mode start_mode);
bool network_squad_session_set_countdown_timer(bool timer_running, long countdown_timer, bool countdown_locked, e_network_game_countdown_delayed_reason delayed_reason, long user_index);
e_network_game_countdown_delayed_reason network_squad_session_get_countdown_delayed_reason();
long network_squad_session_get_voice_repeater_peer_index();
void network_squad_session_set_available_team_count(long available_team_count);
word network_squad_session_get_available_teams(c_network_session *session);
word network_squad_session_get_available_teams();
long network_squad_session_get_smallest_team(word available_team_mask);
bool network_squad_session_teams_enabled(c_network_session *session);
bool network_squad_session_teams_enabled();
bool network_squad_session_in_game();
bool network_squad_session_set_xsession_info(s_xsession_info const *xsession_info);
bool network_squad_session_set_xuids(long xuid_count, unsigned __int64 const *xuids);
bool network_squad_session_get_xsession_info(s_xsession_info const **xsession_info);
bool network_squad_session_get_xuids(long *xuid_count, unsigned __int64 const **xuids);
wchar_t const *network_squad_session_get_advertised_name();
bool network_squad_session_get_vote_state(e_ballot_type *ballot_type, long *kicked_player_index, wchar_t const **match_variant, wchar_t const **match_map, long *decision, long *sponsor_player_index, short *votes_for, short *votes_against, short *votes_pending, long *time_remaining);
bool network_session_class_is_online(long session_class);
bool network_squad_session_is_dedicated();
bool network_squad_session_get_server_xuid(unsigned __int64 *server_xuid);
bool network_squad_session_send_text_chat(s_network_message_text_chat const *message);
bool network_squad_session_receive_text_chat(s_network_message_text_chat *message);
e_map_id network_session_interface_get_current_map_id();

/* the forms of 2004, for callers that have not been brought to 2007 yet */
bool network_session_interface_get_local_user_properties(long user_index, e_controller_index *controller_index, s_player_configuration *player_data, dword *player_voice_settings);
void network_session_interface_set_local_user_properties(long user_index, e_controller_index controller_index, s_player_configuration const *player_data, dword player_voice_settings);
bool network_squad_session_set_map(e_campaign_id campaign_id, e_map_id map_id, char const *scenario_path);
bool network_squad_session_set_countdown_timer(bool timer_running, long countdown_timer, e_network_game_countdown_delayed_reason delayed_reason, long user_index);
bool network_life_cycle_get_map(e_campaign_id *campaign_id, e_map_id *map_id, char const **scenario_path);
bool network_group_session_get_membership(long *update_number, long *local_peer_index, long *host_peer_index, long *leader_peer_index, long *peer_count, s_network_session_peer const **peers, long *player_count, dword *player_valid_flags, s_network_session_player const **players);
e_network_squad_can_play_in_hopper_result network_squad_session_can_play_in_hopper(e_network_game_hopper hopper);
e_network_squad_can_play_in_hopper_result network_squad_can_play_in_hopper(c_network_session *session, e_network_game_hopper hopper);
char const *network_squad_can_play_in_hopper_string(e_network_squad_can_play_in_hopper_result hopper_result);
e_network_game_hopper network_squad_session_get_hopper();
e_network_session_map_status network_life_cycle_get_global_map_precache_status(long *out_progress_percentage);
wchar_t const *network_squad_session_get_playlist_name();
bool network_squad_session_set_hopper(e_network_game_hopper hopper_identifier);
bool network_squad_session_set_playlist_name(wchar_t const *playlist_name);

#endif // __NETWORK_SESSION_INTERFACE_H__
