#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"

#include "input/input_abstraction.h"
#include "input/input_xbox.h"
#include "interface/screens/screen_advanced_keyboard_settings.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_dialog_callbacks.h"
#include "interface/user_interface_utilities.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

#include <windows.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_advanced_keyboard_settings.cpp"

enum
{
	/* a button that is held longer than this while it is bound counts only when it is held */
	k_new_button_hold_milliseconds = 233,

	k_column_change_milliseconds = 120,
	k_no_new_device = 3,
	k_maximum_found_controls = 10,
	k_maximum_conflicting_controls = 8,

	/* the event value of the movement of the mouse; the buttons come before it */
	k_first_mouse_movement = 8,

	k_keyboard_preset_custom = 4,

	k_control_group_exclusive = 1,
	k_control_group_on_foot,
	k_control_group_other
};

/* ---------- prototypes */

long keyboard_settings_find_button(long column, char control, gamepad_input_preferences const *preferences, bool unknown);
void keyboard_settings_find_controls(long button, long device, gamepad_input_preferences const *preferences, long *controls, long maximum_control_count);
void keyboard_settings_get_button_string(char control, c_static_wchar_string<512> *string, wchar_t const *hold_format, char button_index, gamepad_input_preferences const *preferences);

/* ---------- globals */

bool g_waiting_for_key_to_bind;
gamepad_input_preferences *g_keyboard_settings_preferences;
e_window_index g_keyboard_settings_window_index;
e_user_interface_channel g_keyboard_settings_channel;

/* ---------- public code */

c_advanced_keyboard_settings_edit_list::c_advanced_keyboard_settings_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_advanced_keyboard_settings_edit_list::setting_selected),
	m_column(0),
	m_displayed_column(0),
	m_binding_state(_keyboard_binding_state_none),
	m_text_widget(controller_mask),
	m_modified(false),
	m_new_button_start_time(0)
{
	m_list_data = user_interface_data_new_tracked(
		"advanced keyboard settings edit list",
		k_number_of_advanced_keyboard_settings,
		sizeof(s_list_item_datum),
		THIS_FILE,
		50);
	match_assert(THIS_FILE, 52, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);

	g_keyboard_settings_channel = _user_interface_channel_gameshell_background;
	g_keyboard_settings_window_index = _window0;
	g_keyboard_settings_preferences = &m_preferences;
	stop_binding();
}

c_advanced_keyboard_settings_edit_list::~c_advanced_keyboard_settings_edit_list()
{
	g_keyboard_settings_preferences = NULL;
}

void c_advanced_keyboard_settings_edit_list::setting_selected(s_event_record *const &event, long const &datum_index)
{
	short index = (short)DATUM_INDEX_TO_ABSOLUTE_INDEX(datum_index);
	c_user_interface_widget *item = get_list_item_widget_from_item_data_index(datum_index);

	if (m_binding_state != _keyboard_binding_state_waiting)
	{
		if (setting_is_header(index))
		{
			long new_setting = index;

			if (event->type == _event_type_tab_up)
			{
				new_setting--;
			}
			else if (event->type == _event_type_tab_down)
			{
				new_setting++;
			}

			if (new_setting != index && VALID_INDEX(new_setting, k_number_of_advanced_keyboard_settings))
			{
				restore_focused_list_item_by_absolute_index((short)new_setting);
			}
		}
		else
		{
			match_assert(THIS_FILE, 465, item);

			if (event->type == _event_type_mouse_click && item->has_focus(_user_interface_focus_controller))
			{
				select_column_at_cursor(item, true);
			}

			if (event->type == _event_type_button_press && event->component == _controller_component_button_back)
			{
				m_binding_state = _keyboard_binding_state_waiting;
			}

			if (m_binding_state == _keyboard_binding_state_waiting)
			{
				show_indicators(item, m_column);
			}
		}
	}
}

__declspec(noinline) void c_advanced_keyboard_settings_edit_list::show_indicators(c_user_interface_widget *item, long column)
{
	long first_indicator = m_binding_state == _keyboard_binding_state_waiting ? 2 : 0;

	for (long i = 0; i < 2; i++)
	{
		c_bitmap_widget *indicator = get_indicator(item, first_indicator + i, column);
		match_assert(THIS_FILE, 500, indicator);
		indicator->set_visible(true);
	}
}

bool c_advanced_keyboard_settings_edit_list::setting_is_header(long setting)
{
	return setting == _advanced_keyboard_setting_movement_header ||
		setting == _advanced_keyboard_setting_combat_header ||
		setting == _advanced_keyboard_setting_actions_header ||
		setting == _advanced_keyboard_setting_vehicle_header;
}

c_text_widget *c_advanced_keyboard_settings_edit_list::get_button_text_widget(c_user_interface_widget *item, long column)
{
	match_assert(THIS_FILE, 515, item);
	return item->try_and_get_nth_text_widget(column + 1);
}

void c_advanced_keyboard_settings_edit_list::pre_initialize()
{
	/* c_list_widget::pre_initialize would step through the items with the size of their base class */
	long list_item_count = get_list_item_array_count();
	short controller_mask = get_controller_mask();

	for (long i = 0; i < list_item_count; i++)
	{
		m_list_items[i].set_driving_controllers_recursive(controller_mask);
		insert_item(&m_list_items[i]);
	}
}

void c_advanced_keyboard_settings_edit_list::update()
{
	if (m_binding_state == _keyboard_binding_state_none && m_displayed_column > m_column)
	{
		unsigned long current_time = user_interface_milliseconds();

		if (current_time - m_column_change_time > k_column_change_milliseconds)
		{
			m_displayed_column--;
			m_column_change_time = current_time;
		}
	}

	m_new_button_msec_held = user_interface_milliseconds() - m_new_button_start_time;

	if (m_binding_state == _keyboard_binding_state_waiting)
	{
		bool released = false;

		if (m_new_device == _input_device_keyboard)
		{
			released = input_key_frames_down((short)m_new_button) <= 0;
		}

		if (m_new_device == _input_device_mouse)
		{
			released = input_mouse_button_ticks_down((short)m_new_button) <= 0;
		}

		if (released)
		{
			bind_new_button();

			if (input_key_frames_down((short)m_new_button) <= 0)
			{
				m_modified = true;
				stop_binding();
			}
		}
	}

	c_list_widget::update();
}

void c_advanced_keyboard_settings_edit_list::stop_binding()
{
	m_binding_state = _keyboard_binding_state_none;
	m_new_button_start_time = 0;
	m_new_device = k_no_new_device;

	for (long i = 0; i < k_maximum_controls_per_setting; i++)
	{
		m_new_button_controls[i] = NONE;
	}
}

bool c_advanced_keyboard_settings_edit_list_item::is_header()
{
	return ((c_advanced_keyboard_settings_edit_list *)get_parent())->setting_is_header(DATUM_INDEX_TO_ABSOLUTE_INDEX(get_data_index()));
}

void c_advanced_keyboard_settings_edit_list_item::set_focus(bool focused)
{
	c_list_item_widget::set_focus(_user_interface_focus_controller, focused);
}

void c_advanced_keyboard_settings_edit_list_item::received_focus(e_user_interface_focus focus)
{
	c_list_item_widget::received_focus(focus);
}

bool c_advanced_keyboard_settings_edit_list_item::handle_event(s_event_record *event)
{
	if (is_header())
	{
		return true;
	}

	if (get_parent()->get_type() == _widget_type_list)
	{
		bool selected = event->type == _event_type_button_press &&
			(event->component == _controller_component_button_a || event->component == _controller_component_button_start);
		bool clicked = event->type == _event_type_mouse_click;

		if (selected || clicked && has_focus(_user_interface_focus_controller))
		{
			m_selected_signal.send(event);
			user_interface_play_sound(_user_interface_sound_effect_selection);
			get_parent()->handle_event(event);
			return true;
		}
		else if (clicked && !has_focus(_user_interface_focus_controller))
		{
			match_assert(THIS_FILE, 1268, get_parent_screen());

			if (get_parent_screen()->get_focused_child() != NULL)
			{
				c_user_interface_widget *focused_child = get_parent_screen()->get_focused_child();
				focused_child->set_focus(_user_interface_focus_controller, false);
			}

			m_clicked = true;
			get_parent()->handle_event(event);
			m_clicked = false;
			set_focus(true);
			return true;
		}
	}

	return c_user_interface_widget::handle_event(event);
}

void c_screen_advanced_keyboard_settings_menu::update()
{
	g_waiting_for_key_to_bind = m_list.get_binding_state() == _keyboard_binding_state_waiting;
	c_screen_with_menu::update();
}
