#ifndef __SCREEN_GAMMA_SETTING_H__
#define __SCREEN_GAMMA_SETTING_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/user_interface.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "interface/user_interface_widget_window.h"

/* ---------- constants */

#define SCREEN_GAMMA_SETTING_H "e:\\h2v\\main\\source\\interface\\screens\\screen_gamma_setting.h"

enum
{
	k_number_of_gamma_settings = 11,
	k_number_of_gamma_setting_list_data = 6,      /* no more of them can be reached */
	k_number_of_gamma_setting_list_items = 4
};

/* ---------- prototypes */

string_id gamma_setting_get_string_id(long gamma);

/* ---------- classes */

class c_gamma_edit_list : public c_list_widget
{
public:
	c_gamma_edit_list(short controller_mask);
	virtual void initialize();
	virtual c_list_item_widget *get_list_item_array()
	{
		return m_list_items;
	}

	virtual long get_list_item_array_count()
	{
		return k_number_of_gamma_setting_list_items;
	}

	virtual void format_item(c_list_item_widget *item, e_list_item_skin skin);

	void setting_selected(s_event_record * const &event, long const &data_index);

	void set_immediate_save(bool immediate_save)
	{
		m_immediate_save = immediate_save;
	}

protected:
	c_list_item_widget m_list_items[k_number_of_gamma_setting_list_items];
	bool m_immediate_save;
	c_slot2<c_gamma_edit_list, s_event_record *, long> m_item_selected_slot;
};


class c_screen_gamma_menu : public c_screen_with_menu
{
public:
	c_screen_gamma_menu(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
		c_screen_with_menu(_screen_gamma_menu, channel, window_index, controller_mask, &m_edit_list),
		m_edit_list(controller_mask)
	{
	}

	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *)
	{
		return load;
	}

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_gamma_menu *screen = UI_NEW(SCREEN_GAMMA_SETTING_H, 53) c_screen_gamma_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_GAMMA_SETTING_H, 54, screen != NULL);

		screen->set_allocated(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

	static c_screen_widget *load_for_in_game(c_screen_widget_setup_parameters *parameters)
	{
		c_screen_gamma_menu *screen = UI_NEW(SCREEN_GAMMA_SETTING_H, 63) c_screen_gamma_menu(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
		match_assert(SCREEN_GAMMA_SETTING_H, 64, screen != NULL);

		screen->set_allocated(true);
		screen->set_immediate_save(true);
		user_interface_advance_to_screen(screen, parameters);

		return screen;
	}

protected:
	void set_immediate_save(bool immediate_save)
	{
		m_edit_list.set_immediate_save(immediate_save);
	}

	c_gamma_edit_list m_edit_list;
};

#endif // __SCREEN_GAMMA_SETTING_H__
