#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "interface/screens/screen_saved_game_dialog.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_memory.h"
#include "interface/user_interface_text_block.h"
#include "interface/user_interface_widget_window.h"
#include "math/integer_math.h"
#include "saved_games/saved_game_files.h"
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_saved_game_dialog.cpp"

/* ---------- types */

class c_screen_saved_game_dialog : public c_screen_widget
{
private:
	unsigned long m_context;
	real m_progress;
	bool m_done;
	t_saved_game_dialog_update_callback m_update_callback;
	t_saved_game_dialog_done_callback m_done_callback;
	string_id m_title;
	string_id m_status;

public:
	c_screen_saved_game_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask);
	virtual ~c_screen_saved_game_dialog();

	virtual void update();
	virtual bool handle_event(s_event_record *event);
	virtual void initialize(c_screen_widget_setup_parameters *parameters);
	virtual c_screen_widget *(*get_load_function())(c_screen_widget_setup_parameters *);

	void setup_dialog(string_id title, t_saved_game_dialog_update_callback update_callback, t_saved_game_dialog_done_callback done_callback, unsigned long context_data);

	static c_screen_widget *load(c_screen_widget_setup_parameters *parameters);
};

/* ---------- public code */

c_screen_saved_game_dialog::c_screen_saved_game_dialog(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_widget(_screen_saved_game_dialog, channel, window_index, controller_mask),
	m_progress(-1.0f),
	m_done(false),
	m_update_callback(NULL),
	m_done_callback(NULL),
	m_title(_string_id_empty_string),
	m_status(_string_id_empty_string)
{
}

inline c_screen_widget *(*c_screen_saved_game_dialog::get_load_function())(c_screen_widget_setup_parameters *)
{
	return &c_screen_saved_game_dialog::load;
}

bool c_screen_saved_game_dialog::handle_event(s_event_record *event)
{
	bool handled = false;
	if (event->type == _event_type_button_press)
	{
		handled = true;
	}
	return handled;
}

c_screen_saved_game_dialog::~c_screen_saved_game_dialog()
{
	if (!m_done && m_done_callback != NULL)
	{
		m_done_callback(m_context);
	}
}
