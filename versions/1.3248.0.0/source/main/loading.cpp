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

#ifndef TAG_BUILD
#include "bink/bink_playback.h"
#include "cache/cache_files_windows.h"
#include "input/input_xbox.h"
#include "interface/user_interface_controller.h"
#include "interface/user_interface_networking.h"
#endif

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

#ifndef TAG_BUILD
struct s_main_loading_action
{
	char const *map_name;
	e_cache_file_load_action action;
	bool start_only;
};

#endif
struct s_loading_globals
{
	wchar_t const *blocking_map_name;
	bool tag_load_in_progress;
	unsigned long tag_load_start_milliseconds;
#ifdef TAG_BUILD
	long tag_load_structure_bsp_index;
	wchar_t tag_load_name[256];
	unsigned long tag_load_progress_start_milliseconds;
	unsigned long tag_load_progress_last_render_milliseconds;
#endif
	bool progress_valid;
#ifdef TAG_BUILD
	wchar_t progress_string[256];
#else
	char progress_string[256];
#endif
	unsigned long progress_last_render_milliseconds;
};

/* ---------- prototypes */

#ifdef TAG_BUILD
#else

/* in interface/user_interface_networking.cpp */
bool user_interface_game_settings_get_map(e_campaign_id *campaign_id, e_map_id *map_id, s_map_id const **custom_map_id);
#endif
#ifdef TAG_BUILD
void main_loading_progress_new(wchar_t const *description, void *user_data);
void main_loading_progress_update(wchar_t const *description, wchar_t const *optional_description, real progress, void *user_data);
#else
void main_loading_progress_new(char const *description, void *user_data);
void main_loading_progress_update(char const *description, char const *optional_description, long progress, void *user_data);
#endif
static void main_loading_progress_render(void);

/* ---------- globals */

long main_loaded_tag_count; /* sapien's loading window reads it */
static s_loading_globals loading_globals;

bool disable_progress_screen;

#ifdef TAG_BUILD
static tag_load_progress_callback previous_tag_load_progress_callback;
#endif

/* ---------- code */

#ifdef TAG_BUILD
/* the tools do not copy maps */
#endif

#ifdef TAG_BUILD

void main_loading_progress_new(wchar_t const *description, void *user_data)
{
	csnzprintf(loading_globals.progress_string, NUMBEROF(loading_globals.progress_string), L"%s...", description);
	loading_globals.progress_valid = true;
	main_loading_progress_render();
}

void main_loading_progress_update(wchar_t const *description, wchar_t const *optional_description, real progress, void *user_data)
{
	csnzprintf(loading_globals.progress_string, NUMBEROF(loading_globals.progress_string), L"%s... %.3f%%", description, progress);

	if (optional_description)
	{
		csnzappendf(loading_globals.progress_string, NUMBEROF(loading_globals.progress_string), L"|n    %s", optional_description);
	}

	main_loading_progress_render();
}

#else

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

#endif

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
#ifdef TAG_BUILD
		char utf8_progress_string[256];

		wchar_string_to_utf8_string(loading_globals.progress_string, (utf8 *)utf8_progress_string, sizeof(utf8_progress_string));
		main_loop_pregame(_main_pregame_frame_loading_debug, utf8_progress_string);
#else
		main_loop_pregame(_main_pregame_frame_loading_debug, loading_globals.progress_string);
#endif
		loading_globals.progress_last_render_milliseconds = now;
	}
}
