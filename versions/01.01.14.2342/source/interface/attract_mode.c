/*
ATTRACT_MODE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "cseries/errors.h"
#include "cseries/cseries_windows.h"
#include "interface/attract_mode.h"
#include "interface/event_manager.h"
#include "interface/ui_widget.h"
#include "math/random_math.h"
#include "networking/network_game_globals.h"
#include "sound/sound_manager.h"
#include "tag_files/files.h"

#include <stdio.h>
#include <xtl.h>

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\interface\\attract_mode.c"

enum
{
	_movie_language_german = 0,
	_movie_language_french,
	_movie_language_spanish,
	_movie_language_italian,
	_movie_language_english,
	_movie_language_japanese,
	_movie_language_other,
	NUMBER_OF_MOVIE_LANGUAGES,
	MAXIMUM_MOVIE_PATH_LENGTH = 128,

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
	bink_playback_start(attract_mode_get_localized_movie_path(_bink_movie_credits), k_attract_mode_playback_flags);
}

void attract_mode_reset_timer(void)
{
	attract_mode_timer = system_milliseconds();
}

void attract_mode_start(void)
{
	short movie;

	do
	{
		movie = local_random_range(0, NUMBER_OF_ATTRACT_MODE_MOVIES);
		movie = PIN(movie, 0, NUMBER_OF_ATTRACT_MODE_MOVIES - 1);
	} while (movie == last_attract_mode_movie);

	last_attract_mode_movie = movie;

	ui_stop_main_menu_music();
	bink_playback_start(attract_mode_get_localized_movie_path(movie), k_attract_mode_playback_flags);

	if (!bink_playback_active())
	{
		attract_mode_reset_timer();
	}
}

char const *attract_mode_get_localized_movie_path(short movie)
{
	static char path[MAXIMUM_MOVIE_PATH_LENGTH];
	char const *language_suffixes[NUMBER_OF_MOVIE_LANGUAGES] = { "_de", "_fr", "_es", "_it", "", "", "" };
	struct file_reference file;
	short tried_languages = 0;
	short language;

	match_assert(THIS_FILE, 163, movie>=0 && movie<NUMBER_OF_BINK_MOVIES);

	switch (XGetLanguage())
	{
	case XC_LANGUAGE_GERMAN:
		language = _movie_language_german;
		break;
	case XC_LANGUAGE_FRENCH:
		language = _movie_language_french;
		break;
	case XC_LANGUAGE_SPANISH:
		language = _movie_language_spanish;
		break;
	case XC_LANGUAGE_ITALIAN:
		language = _movie_language_italian;
		break;
	case XC_LANGUAGE_ENGLISH:
		language = _movie_language_english;
		break;
	case XC_LANGUAGE_JAPANESE:
		language = _movie_language_japanese;
		break;
	default:
		language = _movie_language_other;
		break;
	}

	do
	{
		switch (movie)
		{
		case _bink_movie_intro:
			_snprintf(path, MAXIMUM_MOVIE_PATH_LENGTH, "d:\\bink\\intro%s.bik", language_suffixes[language]);
			break;
		case _bink_movie_credits:
			_snprintf(path, MAXIMUM_MOVIE_PATH_LENGTH, "d:\\bink\\credits%s.bik", language_suffixes[language]);
			break;
		case _bink_movie_attract1:
			_snprintf(path, MAXIMUM_MOVIE_PATH_LENGTH, "d:\\bink\\attract1%s.bik", language_suffixes[language]);
			break;
		case _bink_movie_attract2:
			_snprintf(path, MAXIMUM_MOVIE_PATH_LENGTH, "d:\\bink\\attract2%s.bik", language_suffixes[language]);
			break;
		case _bink_movie_attract3:
			_snprintf(path, MAXIMUM_MOVIE_PATH_LENGTH, "d:\\bink\\attract3%s.bik", language_suffixes[language]);
			break;
		default:
			match_unreachable(THIS_FILE, 198);
			break;
		}

		if (file_exists(file_reference_create_from_path(&file, path, FALSE)))
		{
			return path;
		}

		SET_FLAG(tried_languages, language, TRUE);
		for (language = 0; language < NUMBER_OF_MOVIE_LANGUAGES && TEST_FLAG(tried_languages, language); language++)
		{
		}
	} while (language != NUMBER_OF_MOVIE_LANGUAGES);

	error(_error_silent, "unable to locate any movie for movie #%d (checked for all possible language variations)", movie);
	path[0] = 0;

	return path;
}
