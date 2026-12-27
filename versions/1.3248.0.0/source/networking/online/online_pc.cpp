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

/* ---------- code */

void online_get_title_name_string(
	dword title_id,
	wchar_t *string,
	long length)
{
	usnzprintf(string, length, L"%08lX", title_id);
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
