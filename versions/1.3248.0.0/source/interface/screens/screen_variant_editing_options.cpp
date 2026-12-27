#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_variant_editing_options.h"
#include "interface/screens/screen_variant_settings_new.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/game_variant.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_variant_editing_options.cpp"

/* ---------- public code */

c_variant_editing_options_list::c_variant_editing_options_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_item_selected_slot(this, &c_variant_editing_options_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked(
		"variant editing options list",
		NUMBER_OF_VARIANT_EDITING_OPTIONS,
		sizeof(s_list_item_datum),
		THIS_FILE,
		29);
	match_assert(THIS_FILE, 30, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		(DATUM_GET(m_list_data, datum_new(m_list_data), s_list_item_datum))->value = (short)index;
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}
