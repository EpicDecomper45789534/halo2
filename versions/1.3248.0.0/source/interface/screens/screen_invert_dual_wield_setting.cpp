#include "mcc/vista.h"

/*
SCREEN_INVERT_DUAL_WIELD_SETTING.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_invert_dual_wield_setting.h"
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
#include "memory/static_arrays.h"
#include "saved_games/player_profile.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_invert_dual_wield_setting.cpp"

/* ---------- public code */

c_invert_dual_wield_setting_edit_list::c_invert_dual_wield_setting_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_immediate_save(false),
	m_item_selected_slot(this, &c_invert_dual_wield_setting_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"invert dual_wield settings edit list",
		k_number_of_invert_dual_wield_settings,
		sizeof(s_list_item_datum),
		THIS_FILE,
		21);
	match_assert(THIS_FILE, 22, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}
