/*
ATTRACT_MODE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_windows.h"
#include "interface/attract_mode.h"
#include "interface/event_manager.h"
#include "interface/ui_widget.h"
#include "networking/network_game_globals.h"

/* ---------- constants */

enum
{
	ATTRACT_MODE_COUNTDOWN = 75000,

	k_attract_mode_playback_flags =
		FLAG(_bink_playback_button_click_stops_movie_bit) |
		FLAG(_bink_playback_prevent_events_to_ui_bit) |
		FLAG(_bink_playback_dont_render_ui_bit),

	k_end_credits_playback_flags =
		k_attract_mode_playback_flags |
		FLAG(_bink_playback_return_to_main_menu_when_finished_bit)
};

/* ---------- globals */

static unsigned long attract_mode_timer = 0;

/* ---------- public code */

boolean attract_mode_should_start(void)
{
	boolean should_start = FALSE;

	if (main_menu_screen_is_active() &&
		!cache_files_precache_in_progress() &&
		!network_game_is_active() &&
		!bink_playback_active())
	{
		unsigned long current_time = system_milliseconds();
		unsigned long time_of_last_event = event_manager_time_of_last_event();

		should_start = current_time - MAX(attract_mode_timer, time_of_last_event) >= ATTRACT_MODE_COUNTDOWN;
	}

	return should_start;
}

void game_end_credits_start(void)
{
	bink_playback_start("d:\\bink\\intro.bik", k_end_credits_playback_flags);
}

void attract_mode_reset_timer(void)
{
	attract_mode_timer = system_milliseconds();
}

void attract_mode_start(void)
{
	bink_playback_start("d:\\bink\\intro.bik", k_attract_mode_playback_flags);

	if (!bink_playback_active())
	{
		attract_mode_reset_timer();
	}
}
