#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "debug/menu/debug_menu.h"
#include "debug/menu/debug_menu_item.h"
#include "debug/menu/debug_menu_main.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "rasterizer/rasterizer_text.h"
#include "text/draw_string.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\debug\\menu\\debug_menu_item.cpp"

/* ---------- public code */

c_debug_menu_item::c_debug_menu_item(c_debug_menu *menu, char const *name, c_debug_menu *child, bool active) :
	m_menu(menu),
	m_child(child)
{
	set_name(name ? name : "Item???");
	set_active(active);
	set_data(NONE);
}

c_debug_menu_item::~c_debug_menu_item()
{
	delete m_child;
	m_child = NULL;
}

real_argb_color const *c_debug_menu_item::get_enabled_color()
{
	return get_child() ? debug_real_argb_tv_green : debug_real_argb_grey;
}

void c_debug_menu_item::set_name(char const *name)
{
	match_assert(THIS_FILE, 86, name);

	csstrnzcpy(m_name, name, sizeof(m_name));
}

void c_debug_menu_item::notify_selected()
{
	if (get_child())
	{
		debug_menu_set_active_menu(get_child(), false);
	}
}
