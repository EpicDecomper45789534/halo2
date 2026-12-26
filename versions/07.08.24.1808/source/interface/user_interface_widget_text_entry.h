#ifndef __USER_INTERFACE_WIDGET_TEXT_ENTRY_H__
#define __USER_INTERFACE_WIDGET_TEXT_ENTRY_H__
#pragma once

/* The names of the two classes and their bases come from the type information, all others are ours. */

/* ---------- headers */

#include "interface/user_interface_text.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_button.h"

/* ---------- forward declarations */

struct s_hud_text_widget_definition;
struct s_new_hud_temporary_user_state;

/* ---------- classes */

class c_text_entry_widget : public c_button_widget
{
public:
	c_text_entry_widget(short button_index, short controller_mask);
	virtual ~c_text_entry_widget();
	virtual void render(rectangle2d const *window_bounds);
	virtual bool handle_event(s_event_record *event);

	virtual c_user_interface_text *get_text()
	{
		return &m_entry_text;
	}

	virtual void unknown23();
	void set_text(wchar_t const *new_string);

protected:
	c_normal_user_interface_text m_entry_text;
	long m_unknown544;
};

/* the line of the text chat, which the hud draws */
class c_text_entry_widget_in_game : public c_text_entry_widget
{
public:
	c_text_entry_widget_in_game(short button_index, short controller_mask) :
		c_text_entry_widget(button_index, controller_mask),
		m_input_definition(NULL),
		m_display_definition(NULL),
		m_user_state(NULL),
		m_user_index(0),
		m_prompt(controller_mask),
		m_team_only(false),
		m_team_only_valid(false)
	{
		m_entry_text.set_font((e_font_id)11);
		m_prompt.set_font((e_font_id)11);
		m_prompt.get_text()->set_justification(_text_justification_left);
		set_without_unit(false);
		set_to_everyone(false);
	}

	virtual ~c_text_entry_widget_in_game()
	{
	}

	virtual void render(rectangle2d const *window_bounds);
	virtual bool handle_event(s_event_record *event);

	virtual bool unknown24()
	{
		return true;
	}

	virtual bool unknown25()
	{
		return true;
	}

	virtual void *unknown26()
	{
		return NULL;
	}

	virtual void unknown27(s_hud_text_widget_definition const *definition, wchar_t const *text, rectangle2d *bounds, long unknown);

	void set_definitions(s_hud_text_widget_definition *input_definition, s_hud_text_widget_definition *display_definition);
	void set_user_state(s_new_hud_temporary_user_state *user_state, long user_index);
	void set_prompt_size(long width, long height);
	void set_team_only(bool team_only);

	static void set_to_everyone(bool to_everyone)
	{
		m_to_everyone = to_everyone;
	}

	static void set_without_unit(bool without_unit)
	{
		m_without_unit = without_unit;
	}

private:
	static bool m_to_everyone;
	static bool m_without_unit;

	s_hud_text_widget_definition *m_input_definition;
	s_hud_text_widget_definition *m_display_definition;
	s_new_hud_temporary_user_state *m_user_state;
	long m_user_index;
	c_normal_text_widget m_prompt;
	bool m_team_only;
	bool m_team_only_valid;
};

#endif // __USER_INTERFACE_WIDGET_TEXT_ENTRY_H__
