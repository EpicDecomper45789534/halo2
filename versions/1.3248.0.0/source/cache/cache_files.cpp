#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "main/main_time.h" /* only for the number of its declarations: it decides the registers in some functions */
#endif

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

#ifndef TAG_BUILD
bool cache_file_load_tags(char const *name);
#endif

/* ---------- globals */

char const *k_multiplayer_shared_scenario_tag = "scenarios\\shared\\shared\\shared";
char const *k_single_player_shared_scenario_tag = "scenarios\\shared\\shared\\single_player_shared";
char const *k_main_menu_scenario_tag = "scenarios\\ui\\mainmenu\\mainmenu";
char const *k_introduction_scenario_tag = "scenarios\\solo\\00a_introduction\\00a_introduction";
wchar_t const *k_cache_file_extension = L".map";

#ifndef TAG_BUILD
void *global_tag_cache_base_address;                 /* nothing reads it; the name is a guess */
cache_file_tag_instance *global_tag_instances;
s_cache_file_memory_globals g_cache_file_memory_globals;
#endif

/* ---------- code */

/* No tool calls this one: the name is a guess. */

#ifndef TAG_BUILD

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

#else

#endif

long cache_file_map_progress_estimated_miliseconds_remaining(e_scenario_type scenario_type, char const *map_name)
{
	return (long)cache_file_map_progress_helper(scenario_type, map_name, _cache_file_megabytes_remaining) / k_estimated_dvd_megabytes_per_second * k_milliseconds_per_second;
}

real cache_file_map_progress_helper(e_scenario_type scenario_type, char const *map_name, e_cache_file_progress_type progress_type);

unsigned long compute_realtime_checksum(char *buffer, int len);
