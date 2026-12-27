#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_choose_player_color.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_choose_player_color.cpp"

/* ---------- public code */

c_choose_color_list::c_choose_color_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_choose_color_list::setting_selected),
	m_target_color(_object_change_color_primary)
{
	m_list_data = user_interface_data_new_tracked("choose player color list", k_player_color_index_count, sizeof(s_list_item_datum), THIS_FILE, 29);
	match_assert(THIS_FILE, 30, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_choose_color_list::format_item(c_list_item_widget *item, e_list_item_skin skin)
{
	match_assert(THIS_FILE, 48, item!=NULL);

	long datum_index = item->get_data_index();
	short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_text_widget *text = (c_text_widget *)item->try_and_get_nth_widget_of_type(_widget_type_text, 0, false);
	if (text != NULL)
	{
		c_player_color_index color_index;
		color_index = (e_player_color_index)index;
		match_assert(THIS_FILE, 60, color_index.in_range());
		string_id string = color_index_to_string_id(color_index);
		text->set_string_from_string_id(string);
	}
}

void c_choose_color_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	s_player_profile *profile = user_interface_get_edit_player_profile();
	e_player_color_index color_index = _player_color_first;
	if (absolute_index >= _player_color_none && absolute_index < k_player_color_index_count)
	{
		color_index = (e_player_color_index)absolute_index;
	}

	profile->appearance.change_color_index[m_target_color] = color_index;
	user_interface_go_back(get_channel(), get_render_window());
}
