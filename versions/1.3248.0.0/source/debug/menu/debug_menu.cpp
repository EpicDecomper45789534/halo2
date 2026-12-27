#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu.h"
#include "debug/menu/debug_menu_item.h"
#include "debug/menu/debug_menu_main.h"
#include "input/input.h"
#include "input/input_xbox.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\debug\\menu\\debug_menu.cpp"

enum
{
	k_title_height = 20,
	k_item_height = 20,
	k_item_width = 400,
	k_item_indent_x = 10,
	k_item_indent_y = 2,
	k_item_margin = 10,
	k_value_margin = 60,
	k_screen_height = 480
};

/* ---------- public code */

c_debug_menu::c_debug_menu(c_debug_menu *parent_ref, char const *name_ptr) :
	m_parent_ref(parent_ref)
{
	set_name(name_ptr ? name_ptr : "Menu???");
	set_caption("");
	set_num_items(0);
	set_selection(0);
	set_enabled(true);
}

c_debug_menu::~c_debug_menu()
{
	clear();
}

void c_debug_menu::close(bool selected)
{
	debug_menu_set_active_menu(get_parent(), false);

	notify_closed();

	if (get_parent())
	{
		selected ? get_parent()->notify_selection_closed() : get_parent()->notify_selection_exited();
	}
}

short c_debug_menu::get_menu_rate()
{
	return 5;
}

void c_debug_menu::notify_up()
{
	if (is_active_menu())
	{
		if (debug_menu_get_time() - m_last_up >= get_menu_rate())
		{
			if (get_num_items())
			{
				short old_selection = get_selection();

				m_last_up = debug_menu_get_time();

				do
				{
					if (get_selection() > 0)
					{
						set_selection(get_selection() - 1);
					}
					else
					{
						set_selection(get_num_items() - 1);
					}
				}
				while (!get_item(get_selection())->get_active());

				if (!get_item(get_selection())->get_active())
				{
					set_selection(old_selection);
				}
			}
		}
	}
}

void c_debug_menu::notify_down()
{
	if (is_active_menu())
	{
		if (debug_menu_get_time() - m_last_down >= get_menu_rate())
		{
			if (get_num_items())
			{
				short old_selection = get_selection();

				m_last_down = debug_menu_get_time();

				do
				{
					if (get_selection() < get_num_items() - 1)
					{
						set_selection(get_selection() + 1);
					}
					else
					{
						set_selection(0);
					}
				}
				while (!get_item(get_selection())->get_active());

				if (!get_item(get_selection())->get_active())
				{
					set_selection(old_selection);
				}
			}
		}
	}
}

short c_debug_menu::get_max_active_captions()
{
	short max = 0;

	if (get_caption()[0])
	{
		max = 1;
	}

	for (short caption = 0; caption < DEBUG_MENU_NUM_GLOBAL_CAPTIONS; caption++)
	{
		if (debug_menu_get_caption(caption)[0])
		{
			max = caption + 2;
		}
	}

	return max;
}

void c_debug_menu::set_name(char const *name_ptr)
{
	match_assert(THIS_FILE, 441, name_ptr != NULL);

	csstrnzcpy(m_name, name_ptr, sizeof(m_name));
}

short c_debug_menu::get_num_items()
{
	match_assert(THIS_FILE, 455, m_num_items >= 0 && m_num_items <= k_max_items);

	return m_num_items;
}

void c_debug_menu::set_num_items(short num_items)
{
	match_assert(THIS_FILE, 463, num_items >= 0 && num_items <= k_max_items);

	m_num_items = num_items;
}

short c_debug_menu::get_selection()
{
	return m_selection;
}

void c_debug_menu::set_selection(short selection)
{
	match_assert(THIS_FILE, 496, selection >= 0 && (get_num_items() == 0 || selection < get_num_items()));

	m_selection = selection;
}

void c_debug_menu::set_caption(char const *caption_ptr)
{
	csstrnzcpy(m_caption, caption_ptr, sizeof(m_caption));
}

char const *c_debug_menu::get_caption()
{
	return m_caption;
}

void c_debug_menu::clear()
{
	for (short item_index = 0; item_index < get_num_items(); item_index++)
	{
		delete m_items[item_index];
		m_items[item_index] = NULL;
	}

	set_num_items(0);
}
