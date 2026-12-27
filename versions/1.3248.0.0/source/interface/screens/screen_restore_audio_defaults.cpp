#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/audio_settings.h"
#include "interface/screens/screen_restore_audio_defaults.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "saved_games/player_profile.h"
#include "sound/sound_dsound_xbox.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_restore_audio_defaults.cpp"

enum
{
	_restore_audio_defaults_use_default = 0,
	_restore_audio_defaults_use_current,
	k_number_of_restore_audio_defaults_list_items
};

/* ---------- public code */

c_restore_audio_defaults_setting_edit_list::c_restore_audio_defaults_setting_edit_list(short controller_mask) :
	c_list_widget(controller_mask),
	m_list_items(),
	m_in_game(false),
	m_item_selected_slot(this, &c_restore_audio_defaults_setting_edit_list::setting_selected)
{
	m_list_data = user_interface_data_new_tracked("restore audio defaults list", k_number_of_restore_audio_defaults_list_items, sizeof(s_list_item_datum), THIS_FILE, 23);
	match_assert(THIS_FILE, 24, m_list_data!=NULL);
	data_make_valid(m_list_data);

	for (long index = 0; index < m_list_data->maximum_count; index++)
	{
		datum_new(m_list_data);
	}

	connect(&m_item_selected_signal, &m_item_selected_slot);
}
