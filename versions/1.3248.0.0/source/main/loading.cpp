#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game_options.h"
#include "main/loading.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/progress.h"
#include "game/game.h"
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/main.h"
#include "main/main_render.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/unicode.h"

#include "cseries/system_headers.h"
#include "architect/h2alang/h2alang.h"

#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "input/input_xbox.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\loading.cpp"

enum
{
	k_milliseconds_per_second = 1000,
	k_loading_progress_render_interval_milliseconds = 250,
	k_tag_load_progress_render_interval_milliseconds = 250,
	k_tag_load_progress_text_length = 24576
};

/* ---------- types */

struct s_main_loading_action
{
	char const *map_name;
	e_cache_file_load_action action;
	bool start_only;
};

struct s_loading_globals
{
	wchar_t const *blocking_map_name;
	bool tag_load_in_progress;
	unsigned long tag_load_start_milliseconds;
	bool progress_valid;
	char progress_string[256];
	unsigned long progress_last_render_milliseconds;
};

/* ---------- prototypes */

/* in interface/user_interface_networking.cpp */
struct s_halo_guid;
bool user_interface_game_settings_get_map(s_halo_guid *campaign_id, s_halo_guid *map_id, s_map_id const **custom_map_id);
void main_loading_progress_new(char const *description, void *user_data);
void main_loading_progress_update(char const *description, char const *optional_description, long progress, void *user_data);
void main_loading_progress_done(char const *description, void *user_data);
static void main_loading_progress_render(void);

/* ---------- globals */

long main_loaded_tag_count; /* sapien's loading window reads it */
static s_loading_globals loading_globals;

bool disable_progress_screen;

/* ---------- code */

e_map_load_status main_load_map_status_secure(s_map_id const *map_id)
{
	e_map_load_status status = _map_load_status_none;

	switch (cache_files_get_secure_file_status(map_id))
	{
	case _cache_file_loaded:
		status = _map_load_status_loaded;
		break;
	case _cache_file_failed_to_load:
		status = _map_load_status_failed_to_load;
		break;
	default:
		match_unreachable(THIS_FILE, 356);
		break;
	}

	return status;
}

e_map_load_status main_load_map_status(wchar_t const *map_name)
{
	e_map_load_status status = _map_load_status_none;

	char utf8_map_name[MAX_PATH];

	if (!WideCharToMultiByte(CP_UTF8, 0, map_name, -1, utf8_map_name, sizeof(utf8_map_name), NULL, NULL))
	{
		match_assert(THIS_FILE, 377, false);
	}

	switch (cache_files_get_file_status(utf8_map_name))
	{
	case _cache_file_not_loaded:
		status = _map_load_status_none;
		break;
	case _cache_file_pending:
	case _cache_file_loading:
		status = _map_load_status_loading;
		break;
	case _cache_file_loaded:
		status = _map_load_status_loaded;
		break;
	case _cache_file_failed_to_load:
		status = _map_load_status_failed_to_load;
		break;
	default:
		match_unreachable(THIS_FILE, 399);
		break;
	}

	return status;
}

bool main_blocking_load_in_progress(real *progress)
{
	bool blocking_load_in_progress = false;

	if (progress)
	{
		*progress = 1.0f;
	}

	if (loading_globals.blocking_map_name)
	{
		char utf8_map_name[MAX_PATH];
		e_cache_file_status status;
		bool done;

		if (!WideCharToMultiByte(CP_UTF8, 0, loading_globals.blocking_map_name, -1, utf8_map_name, sizeof(utf8_map_name), NULL, NULL))
		{
			match_assert(THIS_FILE, 455, false);
		}

		status = cache_files_get_file_status(utf8_map_name);
		done = status == _cache_file_loaded || status == _cache_file_failed_to_load;

		if (!done)
		{
			if (progress)
			{
				*progress = cache_files_individual_map_progress(utf8_map_name);
			}

			blocking_load_in_progress = true;
		}
	}

	return blocking_load_in_progress;
}

void main_tag_load_begin(long game_mode, long structure_bsp_index, wchar_t const *map_or_bsp_name)
{
	match_assert(THIS_FILE, 480, map_or_bsp_name);
	match_assert(THIS_FILE, 481, !loading_globals.tag_load_in_progress);

	tag_load_missing_tags_reset();
	loading_globals.tag_load_in_progress = true;
	loading_globals.tag_load_start_milliseconds = system_milliseconds();

}

void main_tag_load_end(void)
{
	match_assert(THIS_FILE, 505, loading_globals.tag_load_in_progress);

	if (false)
	{
		long delta_in_milliseconds = system_milliseconds() - loading_globals.tag_load_start_milliseconds;

		match_assert(THIS_FILE, 658, 1000 == k_milliseconds_per_second);
		error(_error_delayed, c_string_resource(2273).c_str(), delta_in_milliseconds / 1000, delta_in_milliseconds / 100 % 10, delta_in_milliseconds / 10 % 10, delta_in_milliseconds % 10);
	}

	loading_globals.tag_load_in_progress = false;
}

void main_loading_progress_new(char const *description, void *user_data)
{
	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s...", description);
	loading_globals.progress_valid = true;
	main_loading_progress_render();
}

void main_loading_progress_update(char const *description, char const *optional_description, long progress, void *user_data)
{
	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s... %2d%%", description, progress);

	if (optional_description)
	{
		csnzappendf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "|n    %s", optional_description);
	}

	main_loading_progress_render();
}

void main_loading_progress_done(char const *description, void *user_data)
{
	match_assert(THIS_FILE, 635, loading_globals.progress_valid);

	csnzprintf(loading_globals.progress_string, sizeof(loading_globals.progress_string), "%s... done", description);
	main_loading_progress_render();
	loading_globals.progress_valid = false;
}

static void main_loading_progress_render(void)
{
	unsigned long now = system_milliseconds();

	if (game_in_progress() || disable_progress_screen)
	{
		/* the game renders itself */
	}
	else if (now >= loading_globals.progress_last_render_milliseconds + k_loading_progress_render_interval_milliseconds &&
		loading_globals.progress_valid &&
		!loading_globals.tag_load_in_progress)
	{
		main_loop_pregame(_main_pregame_frame_loading_debug, loading_globals.progress_string);
		loading_globals.progress_last_render_milliseconds = now;
	}
}
