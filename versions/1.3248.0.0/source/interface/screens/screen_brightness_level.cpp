#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_brightness_level.h"
#include "interface/signal_slot.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_list.h"
#include "interface/user_interface_widget_list_item.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "rasterizer/rasterizer_settings.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_brightness_level.cpp"

enum
{
	k_number_of_brightness_levels = 10
};

/* ---------- public code */

c_brightness_level_edit_list::c_brightness_level_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_in_game(false),
	m_item_selected_slot(this, &c_brightness_level_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"brightness level settings edit list",
		k_number_of_brightness_levels,
		sizeof(s_list_item_datum),
		THIS_FILE,
		24);
	match_assert(THIS_FILE, 25, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}

void c_brightness_level_edit_list::initialize()
{
	reset_list_item_indices();

	long brightness = rasterizer_settings_get_brightness();

	transfer_focus_to_child(m_children);
	send_highlighted_signal_for_item(m_children);

	for (long index = 0; index < brightness; index++)
	{
		advance_list(1);
	}
}
