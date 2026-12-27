#include "mcc/vista.h"

/* ---------- headers */

#include "achievements/achievement_manager.h"
#include "cseries/async.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/campaign.h"
#include "input/controllers.h"
#include "interface/screens/screen_campaign_options_dialog.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_loading_progress.h"
#include "interface/screens/screen_saved_game_dialog.h"
#include "interface/screens/virtual_keyboard.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/levels.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_state.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_campaign_options_dialog.cpp"

enum e_campaign_option
{
	_item_resume_solo_campaign = 0,
	_item_restart_solo_campaign,
	_item_restart_coop_campaign,
	_item_start_solo_campaign,
	_item_start_coop_campaign,
	NUMBER_OF_CAMPAIGN_OPTIONS = 3
};

/* ---------- types */

struct s_campaign_option_datum : s_datum_header
{
	short user_data;
};

/* ---------- prototypes */

bool confirmed_start_solo_campaign(e_controller_index controller_index);

/* ---------- globals */

long g_campaign_start_state;

/* ---------- public code */

c_campaign_options_list::c_campaign_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_campaign_options_list::item_selected),
	m_reading_persistent_storage_header(false),
	m_resume_state(0)
{
	g_campaign_start_state = _campaign_start_state_none;
	m_list_data = user_interface_data_new_tracked(
		"campaign options list",
		k_campaign_options_list_item_count,
		sizeof(s_campaign_option_datum),
		THIS_FILE,
		42);
	match_assert(THIS_FILE, 43, m_list_data!=NULL);
	data_make_valid(m_list_data);

	e_controller_index controller_index = user_interface_get_solo_campaign_player_controller_index();
	bool has_saved_game = controller_index != k_no_controller && user_interface_controller_get_saved_a_solo_level(controller_index);
	e_map_id map_id;
	e_campaign_difficulty_level highest_difficulty;
	user_interface_controller_get_highest_completed_solo_level(controller_index, &map_id, &highest_difficulty);
	bool has_beat_level = map_id != _map_id_none;

	if (has_saved_game)
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->user_data = _item_resume_solo_campaign;
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->user_data = _item_restart_solo_campaign;
	}
	else if (has_beat_level)
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->user_data = _item_restart_solo_campaign;
	}
	else
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_campaign_option_datum))->user_data = _item_start_solo_campaign;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
	m_io_completion.done = false;
}

long c_campaign_options_list::get_list_item_array_count()
{
	return m_list_data->actual_count;
}

void campaign_options_set_start_state(long state)
{
	g_campaign_start_state = state;
}

void c_campaign_options_list::dispose()
{
	c_list_widget::dispose();
	if (m_reading_persistent_storage_header)
	{
		m_io_completion.cancel = true;
		async_yield_until_done(&m_io_completion.done, true);
	}
}

void c_campaign_options_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	s_format_text_item_table table[NUMBER_OF_CAMPAIGN_OPTIONS] =
	{
		{ _item_resume_solo_campaign, _string_id_resume_solo_campaign },
		{ _item_restart_solo_campaign, _string_id_restart_solo_campaign },
		{ _item_start_solo_campaign, _string_id_solo }
	};
	format_text_item(item, skin, 0, table, NUMBER_OF_CAMPAIGN_OPTIONS);
}

short c_campaign_options_list::get_highlighted_item_option()
{
	long focused_index = get_focused_item_index();
	s_campaign_option_datum *datum = static_cast<s_campaign_option_datum *>(datum_try_and_get(m_list_data, focused_index));
	short option = datum != NULL ? datum->user_data : NONE;
	return option;
}
