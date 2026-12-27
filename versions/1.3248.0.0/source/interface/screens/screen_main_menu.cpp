#include "mcc/vista.h"

/*
SCREEN_MAIN_MENU.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_manager.h"
#include "cache/cache_files_windows.h"
#include "cache/tnp_cache_engine.h"
#include "cseries/cseries_errors.h"
#include "input/controllers.h"
#include "interface/screens/screen_bungie_news.h"
#include "interface/screens/screen_campaign_options_dialog.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_main_menu.h"
#include "interface/screens/screen_network_squad_browser.h"
#include "interface/screens/screen_settings.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_guide.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_networking.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"
#include "main/console.h"
#include "main/game_preferences.h"
#include "main/levels.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "networking/panorama/panorama_friends.h"
#include "networking/panorama/panorama_presence.h"
#include "networking/transport/transport.h"
#include "shell/shell.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_main_menu.cpp"

/* ---------- globals */

bool g_main_menu_join_pending;
bool g_main_menu_join_via_invite;
s_xsession_info g_main_menu_join_session_info;
e_controller_index g_main_menu_join_controller_index;

static bool install_message_shown;

/* ---------- public code */

c_main_menu_list::c_main_menu_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_item_selected_slot(this, &c_main_menu_list::item_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"main menu list",
		k_number_of_main_menu_items,
		sizeof(s_datum_header) + sizeof(short),
		THIS_FILE,
		65);
	match_assert(THIS_FILE, 66, m_list_data!=NULL);

	data_make_valid(m_list_data);
	for (long i = 0; i < m_list_data->maximum_count; i++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

c_screen_widget *c_screen_main_menu::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_main_menu *screen = UI_NEW(THIS_FILE, 349) c_screen_main_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 350, screen != NULL);

	screen->set_allocated(true);
	panorama_presence_set(0);
	user_interface_advance_to_screen(screen, parameters);

	if (g_main_menu_join_pending)
	{
		user_interface_join_online_friend_squad(&g_main_menu_join_session_info, g_main_menu_join_controller_index, g_main_menu_join_via_invite);
		g_main_menu_join_pending = false;
		g_main_menu_join_via_invite = false;
	}

	install_message_shown = false;
	cache_file_map_clear_all_failures();
	main_debug_flag_set(0, false);

	return screen;
}
