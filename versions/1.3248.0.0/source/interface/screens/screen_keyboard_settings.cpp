#include "mcc/vista.h"

/*
SCREEN_KEYBOARD_SETTINGS.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "input/input_abstraction.h"
#include "interface/screens/screen_keyboard_settings.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text.h"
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_keyboard_settings.cpp"

/* ---------- globals */

/* where the text of a button that has to be held gets the name of the button */
static wchar_t const *g_hold_format_button = L"@";

long c_screen_keyboard_settings_menu::m_previous_keyboard_preset;
e_window_index c_screen_keyboard_settings_menu::m_advanced_window_index;
long c_screen_keyboard_settings_menu::m_keyboard_preset;

/* ---------- public code */

c_text_widget *c_screen_keyboard_settings_menu::get_text_widget_for_row(long row)
{
	if (row <= 12)
	{
		return try_and_get_nth_text_widget(row + 3);
	}
	else if (m_in_game && row >= 14)
	{
		return NULL;
	}
	else
	{
		return try_and_get_nth_text_widget(row + 7);
	}
}

bool control_is_primary_fire(long control)
{
	bool result = false;

	if (control == _button_fire || control == _button_dual_wield_secondary_fire)
	{
		result = true;
	}

	return result;
}
