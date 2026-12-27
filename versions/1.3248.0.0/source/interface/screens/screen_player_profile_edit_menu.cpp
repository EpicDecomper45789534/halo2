#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_controller_settings_menu.h"
#include "interface/screens/screen_keyboard_settings_menu.h"
#include "interface/screens/screen_multiplayer_profile_settings_menu.h"
#include "interface/screens/screen_player_profile_edit_menu.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_player_profile_edit_menu.cpp"

/* ---------- public code */

c_player_profile_edit_list::c_player_profile_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_player_profile_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"player profile edit list",
		k_number_of_player_profile_edit_menu_items,
		sizeof(s_list_item_datum),
		THIS_FILE,
		38);
	match_assert(THIS_FILE, 39, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_player_profile_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	void *datum = datum_try_and_get(m_list_data, datum_index);
	if (datum != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		switch (index)
		{
		case _player_profile_edit_menu_item_multiplayer_settings:
			load_console_screen(FLAG(event->controller), c_screen_multiplayer_setting_menu::load);
			break;
		case _player_profile_edit_menu_item_controller_settings:
			load_console_screen(FLAG(event->controller), c_screen_controller_settings_menu::load);
			break;
		case _player_profile_edit_menu_item_keyboard_settings:
			load_console_screen(FLAG(event->controller), c_screen_main_keyboard_settings_menu::load);
			break;
		default:
			error(_error_silent, "c_player_profile_edit_list::setting_selected invalid item selected");
			break;
		}
	}
}

bool c_screen_player_profile_edit::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			{
				long profile_index = user_interface_get_edit_player_profile_index();
				if (m_sign_in_after_edit)
				{
					user_interface_controller_sign_in_profile(event->controller, profile_index, false);
				}
				user_interface_end_player_profile_editing_nonblocking();
				user_interface_go_back(get_channel(), get_render_window());
				handled = true;
			}
			break;
		}
	}
	if (!handled)
	{
		handled = c_screen_widget::handle_event(event);
	}
	return handled;
}
