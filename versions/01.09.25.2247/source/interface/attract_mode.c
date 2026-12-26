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
#include "math/random_math.h"
#include "networking/network_game_globals.h"
#include "sound/sound_manager.h"

/* ---------- constants */

enum
{
	ATTRACT_MODE_COUNTDOWN = 75000,
	ATTRACT_MODE_MUSIC_FADE_TIME = 1500,
	NUMBER_OF_ATTRACT_MODE_MOVIES = 3,

	k_attract_mode_playback_flags =
		FLAG(_bink_playback_button_click_stops_movie_bit) |
		FLAG(_bink_playback_prevent_events_to_ui_bit) |
		FLAG(_bink_playback_dont_render_ui_bit) |
		FLAG(_bink_playback_return_to_main_menu_when_finished_bit)
};

/* ---------- globals */

static unsigned long attract_mode_timer = 0;
static short last_attract_mode_movie = NONE;

/* ---------- public code */

boolean attract_mode_should_start(void)
{
	boolean should_start = FALSE;
	real progress;

	if (cache_files_precache_in_progress() && cache_files_precache_map_status(&progress) == 1)
	{
		cache_files_precache_map_end();
	}

	if (main_menu_screen_is_active() &&
		!cache_files_precache_in_progress() &&
		!network_game_is_active() &&
		!bink_playback_active())
	{
		unsigned long current_time = system_milliseconds();
		unsigned long time_of_last_event = event_manager_time_of_last_event();
		unsigned long time_elapsed = current_time - MAX(attract_mode_timer, time_of_last_event);
		boolean music_active = ui_main_menu_music_active();

		if (time_elapsed >= ATTRACT_MODE_COUNTDOWN - ATTRACT_MODE_MUSIC_FADE_TIME)
		{
			if (music_active)
			{
				ui_stop_main_menu_music();
			}
		}
		else if (!music_active)
		{
			ui_start_main_menu_music();
		}

		if (time_elapsed >= ATTRACT_MODE_COUNTDOWN)
		{
			should_start = TRUE;
		}
	}

	return should_start;
}

void game_end_credits_start(void)
{
	ui_stop_main_menu_music();
	sound_stop_all();
	bink_playback_start("d:\\bink\\credits.bik", k_attract_mode_playback_flags);
}

void attract_mode_reset_timer(void)
{
	attract_mode_timer = system_milliseconds();
}

void attract_mode_start(void)
{
	char const *movie_paths[NUMBER_OF_ATTRACT_MODE_MOVIES] =
	{
		"d:\\bink\\attract1.bik",
		"d:\\bink\\attract2.bik",
		"d:\\bink\\attract3.bik"
	};
	short movie;

	do
	{
		movie = local_random_range(0, NUMBER_OF_ATTRACT_MODE_MOVIES);
		movie = PIN(movie, 0, NUMBER_OF_ATTRACT_MODE_MOVIES - 1);
	} while (movie == last_attract_mode_movie);

	last_attract_mode_movie = movie;

	ui_stop_main_menu_music();
	bink_playback_start(movie_paths[movie], k_attract_mode_playback_flags);

	if (!bink_playback_active())
	{
		attract_mode_reset_timer();
	}
}
