#include "mcc/vista.h"

/*
NETWORK_UTILITIES.CPP
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "memory/bitstream.h"
#include "memory/static_arrays.h"
#include "networking/network_event.h"
#include "networking/network_globals.h"
#include "networking/network_statistics.h"
#include "networking/network_utilities.h"
#include "networking/tools/network_debug_dump.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_text.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "shell/shell_xbox.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

#include <stdlib.h>

/* ---------- constants */

enum
{
	k_bandwidth_profiler_period_msec = 2000,
#if defined(TAG_BUILD)
	k_network_local_executable_type = _network_executable_type_tags,
#elif defined(DEBUG)
	k_network_local_executable_type = _network_executable_type_debug,
#else
	k_network_local_executable_type = _network_executable_type_profile,
#endif
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\networking\\network_utilities.cpp"

/* ---------- types */

struct s_bandwidth_profiler_globals
{
	c_network_time_statistics bandwidth[k_bandwidth_usage_type_count];
	e_bandwidth_usage_type current_type;
	long current_bits;
	bool pop_expected;
};

struct s_bandwidth_profiler_element
{
	e_bandwidth_usage_type usage_type;
	real bandwidth_kbps;
};

/* ---------- prototypes */

#ifdef _XBOX
extern "C" int __stdcall XSetNicknameW(wchar_t const *lpwszNickname, int bPreserveCase);
#endif

int __cdecl bandwidth_qsort_compare(void const *p1, void const *p2);

/* ---------- globals */

static char const *k_bandwidth_usage_type_names[k_bandwidth_usage_type_count] =
{
	"control:motion",
	"control:prediction",
	"message",
	"sim:event",
	"sim:entity:creation",
	"sim:entity:update",
	"sim:entity:break_surf",
	"sim:entity:statborg",
	"sim:entity:game_engine",
	"sim:entity:player",
	"sim:entity:objects",
	"sim:entity:obj:unit",
	"sim:entity:obj:item",
	"sim:entity:obj:generic",
	"sim:entity:obj:vehicle",
	"sim:entity:obj:projectile",
	"sim:entity:obj:weapon",
	"sim:entity:obj:turret",
	"sim:entity:obj:device",
};

char const *k_network_executable_type_strings[k_network_executable_type_count] =
{
	"tags",
	"symbols",
	"debug",
	"profile",
	"release",
};

bool g_bandwidth_profiler = false;
bool g_bandwidth_profiler_initialized = false;
s_bandwidth_profiler_globals g_bandwidth_profiler_globals;

/* ---------- public code */

bool network_get_machine_name(
	wchar_t *name,
	long name_length)
{
	bool success = false;
	char system_identifier[256];

	if (shell_get_system_identifier(system_identifier, sizeof(system_identifier)) && system_identifier[0] != '\0')
	{
		ascii_string_to_wchar_string(system_identifier, name, name_length);
		success = true;
	}

	return success;
}

/* new in 2007, the name is ours */

char const *network_describe_executable_type(
	long executable_type)
{
	char const *description = "<unknown>";

	if (executable_type >= 0 && executable_type < k_network_executable_type_count)
	{
		description = k_network_executable_type_strings[executable_type];
	}

	return description;
}

/* ---------- private code */

int __cdecl bandwidth_qsort_compare(
	void const *p1,
	void const *p2)
{
	int result = 0;
	s_bandwidth_profiler_element const *tp1 = (s_bandwidth_profiler_element const *)p1;
	s_bandwidth_profiler_element const *tp2 = (s_bandwidth_profiler_element const *)p2;

	if (tp1->bandwidth_kbps >= tp2->bandwidth_kbps)
	{
		result = -1;
	}
	else
	{
		result = 1;
	}

	return result;
}
