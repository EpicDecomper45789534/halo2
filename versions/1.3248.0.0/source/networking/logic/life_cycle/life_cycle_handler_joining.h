#ifndef __LIFE_CYCLE_HANDLER_JOINING_H__
#define __LIFE_CYCLE_HANDLER_JOINING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/players.h"
#include "networking/locator/network_locator_search.h"
#include "networking/logic/life_cycle/life_cycle_manager.h"
#include "networking/logic/network_logic.h"
#include "networking/session/network_session_parameters_session.h"

/* ---------- forward declarations */

struct s_network_squad_status_data;

/* ---------- types */

class c_life_cycle_state_handler_joining :
	public c_life_cycle_state_handler
{
public:
	void initialize(c_life_cycle_state_manager *manager);
	void dispose();
	void join_game(
		s_network_squad_status_data const *remote_squad_status,
		long local_player_count,
		s_player_identifier const *local_players,
		wchar_t const *const *local_player_names);
	/* the names of the first and the last parameter are ours; of an invited session only the identifier of its virtual couch is known */
	void join_session(
		bool invited,
		s_transport_secure_identifier const *session_id,
		s_transport_secure_key const *session_key,
		s_transport_secure_address const *host_address,
		s_network_squad_status_data const *remote_squad_status,
		long local_player_count,
		s_player_identifier const *local_players,
		wchar_t const *const *local_player_names,
		bool from_message);
	void join_abort();

	virtual char const *get_state_string() { return "joining"; }

private:
	byte m_storage[0x1438 - sizeof(c_life_cycle_state_handler)];
};

#endif // __LIFE_CYCLE_HANDLER_JOINING_H__
