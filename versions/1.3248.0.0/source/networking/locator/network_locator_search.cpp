#include "mcc/vista.h"

/* Finds servers with the locator service of Games for Windows - LIVE. */

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/system_headers.h"
#include "cseries/debug_memory.h"
#include "networking/locator/network_locator_properties.h"
#include "networking/locator/network_locator_search.h"
#include "networking/logic/network_logic.h"
#include "networking/messages/network_messages.h"
#include "networking/network_event.h"
#include "networking/network_external.h"
#include "networking/network_time.h"
#include "networking/network_utilities.h"
#include "networking/panorama/panorama.h"
#include "networking/panorama/panorama_user_profile.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\locator\\network_locator_search.cpp"

static unsigned long const k_required_property_ids[] =
{
	_locator_property_id_couch_session_id,
	_locator_property_id_session_description,
	_locator_property_id_game_1_map_id,
	_locator_property_id_game_1_custom_map_name,
	_locator_property_id_game_1_custom_map_hash,
	_locator_property_id_game_1_teams_enabled,
	_locator_property_id_game_1_engine_type,
	_locator_property_id_game_1_variant_name,
	_locator_property_id_game_2_map_id,
	_locator_property_id_game_2_custom_map_name,
	_locator_property_id_game_2_custom_map_hash,
	_locator_property_id_game_2_teams_enabled,
	_locator_property_id_game_2_engine_type,
	_locator_property_id_game_2_variant_name,
	_locator_property_id_executable_type,
	_locator_property_id_executable_version,
	_locator_property_id_compatible_version,
	_locator_property_id_privacy_mode,
	_locator_property_id_life_cycle_state,
	_locator_property_id_session_language,
	_locator_property_id_strings_checked,
	_locator_property_id_session_name,
	_locator_property_id_host_xuid,
	_locator_property_id_region
};

/* ---------- code */

c_network_locator_search::c_network_locator_search()
	: m_result_buffer_size(0), m_result_buffer(NULL)
{
}

bool c_network_locator_search::search_active() const
{
	return m_search_active;
}

bool c_network_locator_search::session_accessible(
	s_available_session const *session) const
{
	if (session->status_data.session_privacy_mode == _network_game_privacy_open
		|| session->status_data.session_privacy_mode == _network_game_privacy_gold_only
		|| (session->status_data.session_privacy_mode == _network_game_privacy_invitation_only
			&& (session->status_data.server_hosted || m_allow_private_sessions)))
	{
		return true;
	}

	error(_error_silent, "private session received from locator service and discarded.");

	return false;
}

void c_network_locator_search::add_host_xuids(
	unsigned __int64 const *xuids,
	unsigned long xuid_count)
{
	add_u64s(xuids, xuid_count, _locator_property_id_host_xuid);
}

void c_network_locator_search::add_own_region()
{
	long region = panorama_user_profile_get()->get_region();
	if (region == 0)
	{
		NETWORK_EVENT(_network_event_level_error, ("live search: failed to get region for my region query."));
	}
	else
	{
		match_assert(THIS_FILE, 1037, m_filter_count<k_max_filters);
		m_filters[m_filter_count].property.id = _locator_property_id_region;
		m_filters[m_filter_count].property.value.type = XUSER_DATA_TYPE_INT32;
		m_filters[m_filter_count].property.value.integer = region;
		m_filters[m_filter_count].comparison_operator = _xlocator_operator_equal;
		m_filter_count++;

		match_assert(THIS_FILE, 1045, m_filter_group_count<k_max_filter_groups);
		m_filter_groups[m_filter_group_count].filter_count = 1;
		m_filter_groups[m_filter_group_count].filters = &m_filters[m_filter_count - 1];
		m_filter_group_count++;
	}
}
