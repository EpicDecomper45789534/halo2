#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/controllers.h"
#include "interface/screens/screen_choose_emblem.h"
#include "interface/screens/screen_choose_player_color.h"
#include "interface/screens/screen_choose_player_model.h"
#include "interface/screens/screen_multiplayer_profile_settings_menu.h"
#include "interface/screens/screen_multiplayer_settings_menu.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_player_widget.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_multiplayer_settings_menu.cpp"

/* the program loads this number from a variable of this file; the name is ours */
static real const k_disabled_button_key_alpha = 0.2f;

/* ---------- public code */

c_multiplayer_setting_edit_list::c_multiplayer_setting_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_multiplayer_setting_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("multiplayer settings edit list", k_number_of_multiplayer_settings, sizeof(s_list_item_datum), THIS_FILE, 32);
	match_assert(THIS_FILE, 33, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_multiplayer_setting_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	void *datum = datum_try_and_get(m_list_data, datum_index);

	if (datum != NULL)
	{
		short index = DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);

		switch (index)
		{
		case _multiplayer_setting_model:
			load_console_dialog(FLAG(event->controller), c_screen_choose_model::load);
			break;
		case _multiplayer_setting_primary_color:
			load_console_dialog(FLAG(event->controller), c_screen_choose_color::load_primary);
			break;
		case _multiplayer_setting_secondary_color:
			load_console_dialog(FLAG(event->controller), c_screen_choose_color::load_secondary);
			break;
		case _multiplayer_setting_tertiary_color:
			load_console_dialog(FLAG(event->controller), c_screen_choose_color::load_tertiary);
			break;
		case _multiplayer_setting_quaternary_color:
			load_console_dialog(FLAG(event->controller), c_screen_choose_color::load_quaternary);
			break;
		case _multiplayer_setting_foreground_emblem:
			load_console_dialog(FLAG(event->controller), c_screen_choose_emblem::load_function_from_emblem_component_type(_emblem_component_foreground));
			break;
		case _multiplayer_setting_background_emblem:
			load_console_dialog(FLAG(event->controller), c_screen_choose_emblem::load_function_from_emblem_component_type(_emblem_component_background));
			break;
		default:
			match_unreachable(THIS_FILE, 148);
			break;
		}
	}
}
