#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/user_interface_guide.h"
#include "networking/network_event.h"
#include "networking/online/online.h"
#include "networking/online/online_account_xbox.h"
#include "networking/online/online_clan_xbox.h"
#include "networking/online/online_friends_list_xbox.h"
#include "networking/online/online_messaging_xbox.h"
#include "networking/online/online_nat.h"
#include "networking/online/online_presence_xbox.h"
#include "networking/online/online_session_xbox.h"
#include "networking/online/online_statistics_xbox.h"
#include "networking/online/online_task.h"
#include "networking/online/online_task_xbox.h"
#include "networking/online/online_xbox.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

#undef memset

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\online\\online_pc.cpp"

enum
{
	E_FAIL = 0x80004005
};

enum e_country_code
{
	_country_code_none = 0
};

/* ---------- types */

#define ONLINE_HOST_SLOT(index) virtual void unknown##index(void) = 0;
#define ONLINE_HOST_SLOTS(tens) \
	ONLINE_HOST_SLOT(tens##0) ONLINE_HOST_SLOT(tens##1) ONLINE_HOST_SLOT(tens##2) ONLINE_HOST_SLOT(tens##3) ONLINE_HOST_SLOT(tens##4) \
	ONLINE_HOST_SLOT(tens##5) ONLINE_HOST_SLOT(tens##6) ONLINE_HOST_SLOT(tens##7) ONLINE_HOST_SLOT(tens##8) ONLINE_HOST_SLOT(tens##9)

/* part of the interface of the program that has loaded the game; the names are ours */
struct s_online_host
{
	ONLINE_HOST_SLOT(0)
	ONLINE_HOST_SLOT(1)
	ONLINE_HOST_SLOT(2)
	ONLINE_HOST_SLOT(3)
	ONLINE_HOST_SLOT(4)
	ONLINE_HOST_SLOT(5)
	ONLINE_HOST_SLOT(6)
	ONLINE_HOST_SLOT(7)
	ONLINE_HOST_SLOT(8)
	ONLINE_HOST_SLOT(9)
	ONLINE_HOST_SLOTS(1)
	ONLINE_HOST_SLOTS(2)
	ONLINE_HOST_SLOTS(3)
	ONLINE_HOST_SLOTS(4)
	ONLINE_HOST_SLOTS(5)
	ONLINE_HOST_SLOTS(6)
	ONLINE_HOST_SLOTS(7)
	ONLINE_HOST_SLOT(80)
	ONLINE_HOST_SLOT(81)
	ONLINE_HOST_SLOT(82)
	ONLINE_HOST_SLOT(83)
	ONLINE_HOST_SLOT(84)
	ONLINE_HOST_SLOT(85)
	ONLINE_HOST_SLOT(86)
	ONLINE_HOST_SLOT(87)
	virtual bool get_controller_xuid(unsigned __int64 *xuid, wchar_t *name, long name_size, long controller_index) = 0;
};

#undef ONLINE_HOST_SLOTS
#undef ONLINE_HOST_SLOT

/* ---------- globals */

extern s_online_host *g_online_host;

/* ---------- code */

void online_initialize(void)
{
}

void online_dispose(void)
{
}

bool online_connection_established(void)
{
	return true;
}

void online_update(void)
{
}

void online_begin_title_update(void)
{
	match_vassert(THIS_FILE, 123, false, "content update not available on the pc");
}

void online_get_title_name_string(
	dword title_id,
	wchar_t *string,
	long length)
{
	usnzprintf(string, length, L"%08lX", title_id);
}

void online_task_dispose(long task_index)
{
}

void online_task_display_active_tasks(void)
{
	NETWORK_EVENT(_network_event_level_verbose, ("online:task: task display not implemented on pc"));
}

long online_enumerate_accounts(
	e_controller_index controller_index,
	_XONLINE_USER accounts[XONLINE_MAX_STORED_ONLINE_USERS])
{
	return 0;
}

void online_logout(void)
{
}

bool online_xuid_is_guest_account(s_xuid const *xuid)
{
	return false;
}

long online_session_dispose(
	s_advertised_game_session const *session,
	bool *out_disposed_session)
{
	match_assert(THIS_FILE, 402, out_disposed_session);
	*out_disposed_session = true;

	return NONE;
}

bool online_friend_is_playing_mgs_title(
	_XONLINE_FRIEND const *online_friend,
	s_halo_state_data *out_friend_state_data)
{
	match_assert(THIS_FILE, 576, out_friend_state_data!=NULL);
	memset(&out_friend_state_data, 0, sizeof(out_friend_state_data));

	return false;
}

void online_clan_enumerate_for_user(
	long task_index,
	long *count,
	s_xuid *const clan_xuids)
{
	match_assert(THIS_FILE, 596, *count!=NULL);
	*count = 0;
}

void online_clan_members_enumerate(
	long task_index,
	long *count,
	s_xuid *const member_list)
{
	match_assert(THIS_FILE, 667, count!=NULL);
	*count = 0;
}

void online_leaderboard_query_get_results(
	long query_task_index,
	word maximum_player_count,
	_XONLINE_STAT_USER *const players,
	word stat_count,
	s_online_stat *const player_stats,
	word *number_of_returned_players,
	dword *total_players_in_leaderboard)
{
	*number_of_returned_players = 0;
	*total_players_in_leaderboard = 0;
}

e_online_task_type online_task_get_type(long task_index)
{
	return (e_online_task_type)NONE;
}

s_online_task *online_task_try_and_get(long task_index)
{
	return NULL;
}

string_id online_task_get_primary_string_id(long task_index)
{
	return _string_id_empty_string;
}

string_id online_task_get_secondary_string_id(long task_index)
{
	return _string_id_empty_string;
}

dword online_get_latest_hresult(s_online_task *task)
{
	return E_FAIL;
}

bool online_received_message_retrieve_property(
	long details_task,
	e_online_message_property_type property,
	void *buffer,
	dword buffer_size,
	bool *requires_download,
	dword *download_size)
{
	*requires_download = false;
	*download_size = 0;

	return false;
}

bool online_get_controller_xuid(
	e_controller_index controller_index,
	unsigned __int64 *xuid)
{
	if (g_online_host != NULL)
	{
		return g_online_host->get_controller_xuid(xuid, NULL, 0, controller_index);
	}

	return XUserGetXUID(controller_index, xuid) == 0;
}
