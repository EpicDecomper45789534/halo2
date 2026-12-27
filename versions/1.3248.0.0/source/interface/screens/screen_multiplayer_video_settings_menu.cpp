#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "input/input.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_anti_aliasing.h"
#include "interface/screens/screen_brightness_level.h"
#include "interface/screens/screen_display_mode.h"
#include "interface/screens/screen_gamma_setting.h"
#include "interface/screens/screen_multiplayer_video_settings_menu.h"
#include "interface/screens/screen_resolution.h"
#include "interface/screens/screen_restore_video_defaults.h"
#include "interface/screens/screen_safe_area_setting.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_settings.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_multiplayer_video_settings_menu.cpp"

/* ---------- public code */

c_multiplayer_video_settings_list::c_multiplayer_video_settings_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_multiplayer_video_settings_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked("mp video settings game list", k_number_of_multiplayer_video_settings_menu_items, sizeof(s_list_item_datum), THIS_FILE, 31);
	match_assert(THIS_FILE, 32, m_list_data!=NULL);
	data_make_valid(m_list_data);

	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _multiplayer_video_settings_menu_item_display_mode;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _multiplayer_video_settings_menu_item_resolution;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _multiplayer_video_settings_menu_item_brightness_level;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _multiplayer_video_settings_menu_item_gamma;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _multiplayer_video_settings_menu_item_anti_aliasing;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _multiplayer_video_settings_menu_item_safe_area;
	DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum)->value = _multiplayer_video_settings_menu_item_restore_defaults;

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

c_multiplayer_video_settings_list::~c_multiplayer_video_settings_list()
{
	rasterizer_settings_save();
}

bool c_screen_multiplayer_video_settings::handle_event(s_event_record *event)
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
