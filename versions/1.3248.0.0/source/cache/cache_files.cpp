#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/main_time.h" /* only for the number of its declarations: it decides the registers in some functions */

/* first: the winsock2.h in it does not like a windows.h before it */
#include "cseries/system_headers.h"

#include "architect/architect_directories.h"
#include "architect/h2alang/h2alang.h"
#include "cache/cache_file_dynamic.h"
#include "cache/cache_file_verification.h"
#include "cache/cache_files.h"
#include "cache/cache_files_windows.h"
#include "cache/geometry_cache.h"
#include "cache/physical_memory_map.h"
#include "cseries/async_helpers.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "decorators/decorators.h"
#include "game/game_globals.h"
#include "hs/hs.h"
#include "main/game_preferences.h"
#include "math/real_math.h"
#include "networking/network_event.h"
#include "networking/online/online_cheater.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "sound/sound_cache_file_definitions.h"
#include "tag_files/files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\cache\\cache_files.cpp"

enum
{
	k_cache_file_structure_bsp_header_signature = 'sbsp',

	k_cache_file_shared_type_first_bit = 30,
	k_cache_file_shared_type_mask = 0xC0000000,

	k_estimated_dvd_megabytes_per_second = 4,
	k_milliseconds_per_second = 1000
};

static bool const k_tracked_build = true;

/* ---------- macros */

/* __fallthrough of sal.h: an empty loop in 2007, nothing in the header of Visual C++ 2005 */
#define fall_through do {} while (0)

/* ---------- types */

struct s_cache_file_structure_bsp_header
{
	long total_size;
	void *structure_bsp;
	void *structure_lightmap;
	unsigned long signature;
};

/* ---------- prototypes */

bool cache_file_load_tags(char const *name);

/* ---------- globals */

char const *k_multiplayer_shared_scenario_tag = "scenarios\\shared\\shared\\shared";
char const *k_single_player_shared_scenario_tag = "scenarios\\shared\\shared\\single_player_shared";
char const *k_main_menu_scenario_tag = "scenarios\\ui\\mainmenu\\mainmenu";
char const *k_introduction_scenario_tag = "scenarios\\solo\\00a_introduction\\00a_introduction";
wchar_t const *k_cache_file_extension = L".map";

void *global_tag_cache_base_address;                 /* nothing reads it; the name is a guess */
cache_file_tag_instance *global_tag_instances;
s_cache_file_memory_globals g_cache_file_memory_globals;

/* ---------- code */

/* No tool calls this one: the name is a guess. */

/* path is the s_map_id of the map here. */
bool scenario_tags_load_custom(wchar_t const *path, long attempt, bool *done)
{
	bool success;
	char name[] = "Custom Map";

	g_cache_file_memory_globals.custom_map = true;

	success = cache_file_open_secure((s_map_id const *)path, &g_cache_file_memory_globals.header, attempt, done);

	if (success && *done)
	{
		success = cache_file_load_tags(name);
	}

	return success;
}

/* the structure bsps are tags like all others now */

void const *cache_file_globals_get_tag_cache_base_address(void)
{
	return g_cache_file_memory_globals.tags_loaded ? g_cache_file_memory_globals.tag_cache_base_address : NULL;
}

long cache_file_map_progress_estimated_miliseconds_remaining(e_scenario_type scenario_type, char const *map_name)
{
	return (long)cache_file_map_progress_helper(scenario_type, map_name, _cache_file_megabytes_remaining) / k_estimated_dvd_megabytes_per_second * k_milliseconds_per_second;
}

real cache_file_map_progress_helper(e_scenario_type scenario_type, char const *map_name, e_cache_file_progress_type progress_type)
{
	real individual_scale = 100.0f;
	real progress = 0.0f;
	e_cache_file_status individual_status = cache_files_get_file_status(map_name);
	real individual_progress = cache_files_individual_map_progress(map_name);
	real main_menu_progress = cache_files_individual_map_progress(k_main_menu_scenario_tag);
	real shared_progress = cache_files_individual_map_progress(k_multiplayer_shared_scenario_tag);
	real single_player_shared_progress = cache_files_individual_map_progress(k_single_player_shared_scenario_tag);

	if (strcmp(map_name, k_introduction_scenario_tag) == 0)
	{
		individual_scale = 90.0f;
	}
	else if (scenario_type == _scenario_type_solo)
	{
		individual_scale = 280.0f;
	}
	else if (scenario_type == _scenario_type_multiplayer)
	{
		individual_scale = 100.0f;
	}

	{
		e_cache_file_status main_menu_status = cache_files_get_file_status(k_main_menu_scenario_tag);
		e_cache_file_status shared_status = cache_files_get_file_status(k_multiplayer_shared_scenario_tag);
		e_cache_file_status single_player_shared_status = cache_files_get_file_status(k_single_player_shared_scenario_tag);

		if (main_menu_status == _cache_file_failed_to_load)
		{
			main_menu_progress = 1.0f;
		}

		if (shared_status == _cache_file_failed_to_load)
		{
			shared_progress = 1.0f;
		}

		if (single_player_shared_status == _cache_file_failed_to_load)
		{
			single_player_shared_progress = 1.0f;
		}
	}

	/* The introduction does not use the shared map. */
	if (strcmp(map_name, k_introduction_scenario_tag) == 0)
	{
		single_player_shared_progress = 1.0f;
	}

	{
		real total = 0.0f;

		switch (scenario_type)
		{
		case _scenario_type_solo:
			progress += single_player_shared_progress * 500.0f;
			total += 500.0f;
			fall_through;
		case _scenario_type_multiplayer:
			fall_through;
		case _scenario_type_single_player_shared:
			progress += shared_progress * 200.0f;
			total += 200.0f;
			fall_through;
		case _scenario_type_multiplayer_shared:
			progress += main_menu_progress * 80.0f;
			total += 80.0f;
			fall_through;
		case _scenario_type_main_menu:
			progress += individual_progress * individual_scale;
			total += individual_scale;
			break;
		}

		if (total >= 0.0f)
		{
			switch (progress_type)
			{
			case _cache_file_progress_completed:
				progress = progress / total;
				break;
			case _cache_file_megabytes_remaining:
				progress = total - progress;
				break;
			default:
				match_unreachable(THIS_FILE, 1427);
				break;
			}
		}
		else
		{
			progress = 1.0f;
		}
	}

	if (progress_type == _cache_file_progress_completed)
	{
		progress = PIN(progress, 0.0f, 1.0f);
	}

	if (individual_status == _cache_file_failed_to_load)
	{
		progress = 0.0f;
	}

	return progress;
}

unsigned long compute_realtime_checksum(char *buffer, int len);
