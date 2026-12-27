#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_aim_assist_setting.h"
#include "interface/screens/screen_invert_dual_wield_setting.h"
#include "interface/screens/screen_invert_look_setting.h"
#include "interface/screens/screen_keyboard_settings.h"
#include "interface/screens/screen_look_sensitivity.h"
#include "interface/screens/screen_multiplayer_keyboard_settings_menu.h"
#include "interface/screens/screen_restore_controller_defaults.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_multiplayer_keyboard_settings_menu.cpp"

/* ---------- types */

struct s_multiplayer_keyboard_settings_datum : s_datum_header
{
	short setting;
};

/* ---------- public code */

c_multiplayer_keyboard_settings_list::c_multiplayer_keyboard_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_multiplayer_keyboard_settings_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"mp keyboard settings game list",
		k_number_of_multiplayer_keyboard_settings,
		sizeof(s_multiplayer_keyboard_settings_datum),
		THIS_FILE,
		25);
	match_assert(THIS_FILE, 26, m_list_data!=NULL);
	data_make_valid(m_list_data);

	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_keyboard_settings_datum)->setting = _multiplayer_keyboard_setting_keyboard;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_keyboard_settings_datum)->setting = _multiplayer_keyboard_setting_look_sensitivity;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_keyboard_settings_datum)->setting = _multiplayer_keyboard_setting_invert_look;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_keyboard_settings_datum)->setting = _multiplayer_keyboard_setting_auto_level;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_keyboard_settings_datum)->setting = _multiplayer_keyboard_setting_invert_dual_wield;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_multiplayer_keyboard_settings_datum)->setting = _multiplayer_keyboard_setting_restore_defaults;

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

bool c_screen_multiplayer_keyboard_settings::handle_event(s_event_record *event)
{
	if (event->type == _event_type_button_press)
	{
		switch (event->component)
		{
		case _controller_component_button_b:
		case _controller_component_button_back:
			if (user_interface_get_edit_player_profile_index() != NONE)
			{
				user_interface_end_player_profile_editing_nonblocking();
			}
			break;
		}
	}

	return c_screen_with_menu::handle_event(event);
}
