#pragma once

#include "cseries/cseries.h"
#include "networking/transport/transport_security.h"

enum
{
	k_network_maximum_players_per_session = 16,
	k_maximum_players = 16,
	k_network_maximum_machines_per_session = 17,
	k_network_session_player_name_length = 32,
	k_network_join_refuse_reason_count = 15
};

/* ---------- constants */

enum
{
	k_network_protocol_version = 2,

	k_network_message_scenario_path_length = 128,
	k_network_text_chat_maximum_length = 121
};

enum e_network_message_type
{
	_network_message_ping = 0,
	_network_message_pong,
	_network_message_broadcast_search,
	_network_message_directed_search,
	_network_message_broadcast_reply,
	_network_message_connect_request,
	_network_message_connect_refuse,
	_network_message_connect_establish,
	_network_message_connect_closed,
	_network_message_join_request,
	_network_message_join_abort,
	_network_message_join_refuse,
	_network_message_leave_session,
	_network_message_leave_acknowledge,
	_network_message_session_disband,
	_network_message_session_boot,
	_network_message_host_handoff,
	_network_message_peer_handoff,
	_network_message_host_transition,
	_network_message_host_reestablish,
	_network_message_host_decline,
	_network_message_peer_reestablish,
	_network_message_peer_establish,
	_network_message_election,
	_network_message_election_refuse,
	_network_message_time_synchronize,
	_network_message_membership_update,
	_network_message_peer_properties,
	_network_message_delegate_leadership,
	_network_message_boot_machine,
	_network_message_player_add,
	_network_message_player_refuse,
	_network_message_player_remove,
	_network_message_player_properties,
	_network_message_parameters_update,
	_network_message_parameters_request,
	_network_message_countdown_timer,
	_network_message_mode_acknowledge,
	_network_message_virtual_couch_update,
	_network_message_virtual_couch_request,
	_network_message_vote_update,
	_network_message_view_establishment,
	_network_message_player_acknowledge,
	_network_message_synchronous_update,
	_network_message_synchronous_actions,
	_network_message_distributed_game_results,
	_network_message_text_chat,
	_network_message_test,

	k_network_message_type_count
};

enum e_network_election_refuse_reason
{
	_network_election_refuse_reason_none = 0,
	_network_election_refuse_reason_no_session,
	_network_election_refuse_reason_not_established,
	_network_election_refuse_reason_leaving,
	_network_election_refuse_reason_still_connected,
	_network_election_refuse_reason_local_host,
	_network_election_refuse_reason_alternate_host,
	_network_election_refuse_reason_decision_corrupt,
	_network_election_refuse_reason_waiting_for_update,
	_network_election_refuse_reason_unknown_stranger,
	_network_election_refuse_reason_give_up,
	k_network_election_refuse_reason_count
};

enum e_network_time_synchronize_stage
{
	_network_time_synchronize_stage_initiate = 0,
	_network_time_synchronize_stage_reply,
	k_network_time_synchronize_stage_count
};

struct s_player_identifier
{
	byte identifier[8];
};

struct s_network_session_join_request
{
	long joining_player_count;
	s_player_identifier joining_player_ids[k_network_maximum_players_per_session];
	wchar_t joining_player_names[k_network_maximum_players_per_session][k_network_session_player_name_length];
	long joining_player_skill_levels[k_network_maximum_players_per_session];
	long joining_player_experiences[k_network_maximum_players_per_session];
	s_transport_secure_nonce party_nonce;
	bool unknown50C;
	bool create_player_reservations;
	long player_reservation_timeout_msec;
	s_transport_secure_nonce join_nonce;
	s_transport_secure_address joining_machine_address;
};

struct s_network_election_decision
{
	s_transport_secure_address previous_host_address;
	s_transport_secure_address host_address;
	long host_update_number;
	long host_peer;
	long host_upstream_bandwidth;
	long peer_count;
	s_transport_unique_identifier peer_identifiers[k_network_maximum_machines_per_session];
	dword connected_peer_mask;
	dword agreeing_peer_mask;
};

struct s_network_message_join_request
{
	word protocol_version;
	word pad;
	s_transport_secure_identifier session_id;
	s_network_session_join_request join_request;
};

struct s_network_message_join_abort
{
	s_transport_secure_identifier session_id;
	s_transport_secure_nonce join_nonce;
};

struct s_network_message_join_refuse
{
	s_transport_secure_identifier session_id;
	long join_refuse_reason;
};

struct s_network_message_leave_session
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_leave_acknowledge
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_session_disband
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_session_boot
{
	s_transport_secure_identifier session_id;
	byte boot_reason;
};

struct s_network_message_host_handoff
{
	s_transport_secure_identifier session_id;
	s_transport_secure_address new_host_address;
	short new_host_peer_index;
};

struct s_network_message_peer_handoff
{
	s_transport_secure_identifier session_id;
	s_transport_secure_address new_host_address;
	short new_host_peer_index;
};

struct s_network_message_host_transition
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_host_reestablish
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_host_decline
{
	s_transport_secure_identifier session_id;
	bool session_exists;
	bool peer_exists;
	bool host_exists;
	byte pad;
	s_transport_secure_address host_secure_address;
};

struct s_network_message_peer_reestablish
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_peer_establish
{
	s_transport_secure_identifier session_id;
};

struct s_network_message_election
{
	s_transport_secure_identifier session_id;
	s_network_election_decision decision;
};

struct s_network_message_election_refuse
{
	s_transport_secure_identifier session_id;
	e_network_election_refuse_reason refuse_reason;
	bool alternate_host_valid;
	s_transport_secure_address alternate_host_address;
};

struct s_network_message_time_synchronize
{
	s_transport_secure_identifier session_id;
	dword client_timestamps[2];
	dword authority_timestamps[2];
	word synchronization_stage;
};

enum e_network_channel_closure_reason
{
	_network_channel_reason_none = 0,
	_network_channel_reason_link_destroyed,
	_network_channel_reason_link_refused_listening,
	_network_channel_reason_channel_deleted,
	_network_channel_reason_connect_request_timeout,
	_network_channel_reason_connect_refuse,
	_network_channel_reason_connect_reinitiated,
	_network_channel_reason_establish_timeout,
	_network_channel_reason_address_change,
	_network_channel_reason_destination_unreachable,
	_network_channel_reason_remote_closure,
	_network_channel_reason_connection_overflowed,
	_network_channel_reason_message_queue_overflowed,
	_network_channel_reason_observer_security_lost,
	_network_channel_reason_observer_owners_released,
	_network_channel_reason_observer_fatal_refusal,
	_network_channel_reason_observer_timeout,
	_network_channel_reason_observer_reset,
	k_network_channel_reason_count
};

enum e_network_connect_refuse_reason
{
	_network_connect_refuse_reason_none = 0,
	_network_connect_refuse_reason_invalid_channel_flags,
	_network_connect_refuse_reason_old_identifier,
	_network_connect_refuse_reason_unknown_stranger,
	_network_connect_refuse_reason_security_failed,
	_network_connect_refuse_reason_too_many_channels,
	_network_connect_refuse_reason_session_failed_to_add,
	_network_connect_refuse_reason_invalid_topology,
	k_network_connect_refuse_reason_count
};

struct s_network_message_connect_request
{
	s_transport_secure_identifier session_id;
	dword channel_identifier;
	dword requested_channel_flags;
};

struct s_network_message_connect_refuse
{
	dword remote_channel_identifier;
	e_network_connect_refuse_reason connect_refuse_reason;
};

struct s_network_message_connect_establish
{
	dword remote_channel_identifier;
	dword channel_identifier;
};

struct s_network_message_connect_closed
{
	dword remote_channel_identifier;
	dword channel_identifier;
	e_network_channel_closure_reason closure_reason;
};

enum e_network_qos_response
{
	_network_qos_response_deny = 0,
	_network_qos_response_delay,
	_network_qos_response_accept,
	k_network_qos_response_count
};

enum e_simulation_view_establishment_mode
{
	_simulation_view_establishment_mode_none = 0,
	_simulation_view_establishment_mode_connected,
	_simulation_view_establishment_mode_established,
	_simulation_view_establishment_mode_ready,
	_simulation_view_establishment_mode_joining,
	_simulation_view_establishment_mode_active,
	k_simulation_view_establishment_mode_count,
	k_simulation_view_establishment_mode_bits = 3
};

struct s_network_message_view_establishment
{
	long establishment_mode;
	long establishment_identifier;
};

struct s_network_message_player_acknowledge
{
	dword player_valid_mask;
	dword player_in_game_mask;
	s_player_identifier player_identifiers[k_network_maximum_players_per_session];
};

/* Only storage size and alignment are needed by the message codecs. */
struct __declspec(align(8)) s_game_results_incremental_update
{
	byte data[0x5A40];
};

struct __declspec(align(8)) s_network_squad_status_data
{
	byte data[0x1690];
};

struct s_network_message_distributed_game_results
{
	long establishment_identifier;
	long update_number;
	s_game_results_incremental_update incremental_update;
};

/* assertions show header.session_id and payload.metadata; the names of the two types are ours */
struct s_network_text_chat_header
{
	s_transport_secure_identifier session_id;
	unsigned long routed_players;
};

struct s_network_text_chat_payload
{
	unsigned long metadata;
	bool source_is_server;
	s_player_identifier source_player;
	s_player_identifier destination_players[k_network_maximum_players_per_session];
	unsigned long destination_player_count;
	wchar_t text[k_network_text_chat_maximum_length];
};

struct s_network_message_text_chat
{
	s_network_text_chat_header header;
	s_network_text_chat_payload payload;
};

struct s_network_message_test
{
	bool in_sequence;
	long identifier;
};

struct s_network_message_ping
{
	word unique_identifier;
	dword origin_timestamp;
	bool request_qos;
};

struct s_network_message_pong
{
	word unique_identifier;
	dword origin_timestamp;
	e_network_qos_response qos_response;
};

struct s_network_message_broadcast_search
{
	word protocol_version;
	word pad;
	s_transport_secure_nonce search_nonce;
};

typedef s_network_message_broadcast_search s_network_message_directed_search;

struct s_network_message_broadcast_reply
{
	word protocol_version;
	word pad;
	s_transport_secure_nonce search_nonce;
	s_network_squad_status_data status_data;
};
