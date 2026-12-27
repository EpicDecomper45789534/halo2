#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "achievements/achievement_events.h"
#include "achievements/achievement_manager.h"
#include "game/game_time.h"
#include "input/controllers.h"
#include "interface/screens/screen_error_dialog.h"
#include "interface/screens/screen_pause_game.h"
#include "interface/screens/screen_pause_settings.h"
#include "interface/user_interface_bitmap_block.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_objectives.h"
#include "main/main.h"
#include "math/integer_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "networking/online/online_account_xbox.h"
#include "scenario/scenario.h"
#include "sound/sound_manager.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\interface\\screens\\screen_pause_game.cpp"

enum
{
	k_max_number_of_objectives = 5,
	k_ballot_box_character = 0x2610,
	k_ballot_box_with_check_character = 0x2611
};

/* ---------- prototypes */

bool confirm_save_and_exit_campaign_callback(e_controller_index controller_index);
bool confirm_restart_level_callback(e_controller_index controller_index);

/* ---------- public code */

c_screen_pause_game::c_screen_pause_game(e_user_interface_channel channel, e_window_index window_index, short controller_mask) :
	c_screen_with_menu(_screen_single_player_pause_game, channel, window_index, controller_mask, &m_list),
	m_list(controller_mask),
	m_objectives_string()
{
	if (!game_time_get_paused())
	{
		game_time_set_paused(true);
		sound_pause(_sound_pause_state_pausing);
	}
}

c_screen_widget *c_screen_pause_game::load(c_screen_widget_setup_parameters *parameters)
{
	c_screen_pause_game *screen = UI_NEW(THIS_FILE, 200) c_screen_pause_game(parameters->m_channel, parameters->m_window_index, parameters->m_controller_mask);
	match_assert(THIS_FILE, 201, screen != NULL);
	screen->set_allocated(true);
	user_interface_advance_to_screen(screen, parameters);
	return screen;
}

void c_screen_pause_game::update()
{
	c_bitmap_widget *notification_bitmap = try_and_get_nth_bitmap_widget(4);
	if (notification_bitmap != NULL)
	{
		e_controller_index controller = get_first_responding_controller();
		if (controller != k_no_controller)
		{
			notification_bitmap->set_visible(false);
		}
	}

	c_user_interface_widget::update();
	set_objectives();
}

void c_screen_pause_game::restart_level(s_event_record *const &event)
{
	display_confirmation_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(event->controller),
		confirm_restart_level_callback,
		_ui_error_confirm_restart_level);
	transition_out();
}

void c_screen_pause_game::save_and_quit(s_event_record *const &event)
{
	e_ui_error error = _ui_error_confirm_save_and_exit_campaign;

	if (user_interface_controller_get_signed_in_controller_count() > 1)
	{
		error = _ui_error_confirm_exit_campaign;
	}

	display_confirmation_dialog(
		_user_interface_channel_gameshell_dialog,
		_console_window,
		FLAG(event->controller),
		confirm_save_and_exit_campaign_callback,
		error);
	transition_out();
}
