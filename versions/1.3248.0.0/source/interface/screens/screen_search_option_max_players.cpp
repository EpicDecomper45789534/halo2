#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_search_option_max_players.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_search_option_max_players.cpp"

/* ---------- public code */

c_search_option_max_players_edit_list::c_search_option_max_players_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_search_option_max_players_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("search option max players edit list", k_number_of_search_option_max_players_list_items, sizeof(s_list_item_datum), THIS_FILE, 21);
	match_assert(THIS_FILE, 22, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_search_option_max_players_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();

	match_assert(THIS_FILE, 86, 0<=absolute_index && absolute_index<k_number_of_search_option_max_players_list_items);

	profile->search.max_players = PIN(absolute_index + k_minimum_search_option_max_players, k_minimum_search_option_max_players, k_maximum_search_option_max_players);

	user_interface_save_edit_player_profile_nonblocking();

	user_interface_go_back(get_channel(), get_render_window());
	user_interface_go_back(get_channel(), get_render_window());
}
