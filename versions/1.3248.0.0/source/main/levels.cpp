#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "game/game_globals.h"
#ifndef TAG_BUILD
#include "interface/user_interface_guide.h"
#endif
#include "main/level_definitions.h"
#include "main/levels.h"
#include "main/mcc_levels.h"
#include "main/map_manager.h"
#include "memory/crc.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "scenario/scenario.h"
#include "tag_files/files.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <stddef.h>
#include <stdlib.h>
#include <windows.h>

#undef memcpy
#undef memset
#undef strlen

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\main\\levels.cpp"

enum
{
	k_maximum_campaign_levels = 20,
	k_maximum_multiplayer_levels = 50,
	k_maximum_level_patches = 64
};

/* ---------- types */

/* nothing in the tools fills these; the names are guesses */
struct s_level_patch
{
	e_map_id map_id;
	unsigned long checksum;
};

/* ---------- prototypes */

s_ui_levels_definition *ui_get_level_definitions(void);
s_runtime_levels_definition const *runtime_get_level_definitions(void);
s_campaign_runtime_level_definition *runtime_global_get_campaign_level(long level_index);
void *shell_get_game_engine(void);
// Inferred name for the shell flag that enables the built-in map list.
bool shell_flag_14(void);

void build_campaign_map_handles(s_data_array *map_handles, e_campaign_id campaign_id);
void build_multiplayer_map_handles(s_data_array *map_handles);

/* ---------- globals */

s_data_array *g_multiplayer_map_handles = NULL;
s_data_array *g_single_player_map_handles = NULL;

static s_level_patch g_level_patches[k_maximum_level_patches];

/* ---------- code */

void levels_initialize_for_new_map(void)
{
	data_make_valid(g_single_player_map_handles);
	data_make_valid(g_multiplayer_map_handles);

	build_campaign_map_handles(g_single_player_map_handles, _campaign_id_default);
	build_multiplayer_map_handles(g_multiplayer_map_handles);
}

void levels_dispose_from_old_map(void)
{
	data_make_invalid(g_single_player_map_handles);
	data_make_invalid(g_multiplayer_map_handles);
}

s_data_array *levels_get_campaign_map_handles(e_campaign_id campaign_id)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_data_array *result = NULL;

	if (ui_level_definitions != NULL)
	{
		result = g_single_player_map_handles;
	}

	return result;
}

s_data_array *levels_get_multiplayer_map_handles(void)
{
	s_ui_levels_definition *ui_level_definitions = ui_get_level_definitions();
	s_data_array *result = NULL;

	if (ui_level_definitions != NULL)
	{
		result = g_multiplayer_map_handles;
	}

	return result;
}

bool levels_use_hardcoded_maps(void)
{
	return shell_get_game_engine() != NULL && (scenario_try_and_get_game_globals() == NULL || shell_flag_14());
}

s_campaign_runtime_level_definition const *levels_get_runtime_level_from_path(wchar_t const *path)
{
	s_runtime_levels_definition const *runtime_level_definitions = runtime_get_level_definitions();
	s_campaign_runtime_level_definition const *result = NULL;

	if (runtime_level_definitions != NULL)
	{
		for (long i = 0; i < runtime_level_definitions->campaign_levels.count; i++)
		{
			s_campaign_runtime_level_definition const *level = runtime_global_get_campaign_level(i);

			wchar_t level_path[k_level_path_length];

			if (!MultiByteToWideChar(CP_UTF8, 0, level->scenario_file, -1, level_path, NUMBEROF(level_path)))
			{
				match_assert(THIS_FILE, 827, false);

				return NULL;
			}

			if (wcscmp(tag_name_strip_path(level_path), tag_name_strip_path(path)) == 0)
			{
				result = level;
				break;
			}
		}
	}

	return result;
}

bool levels_get_multiplayer_level_from_map_id(s_map_id const *map_id, s_multiplayer_map_level_definition *out_level_definition)
{
	map_descriptor *map_details;

	match_assert(THIS_FILE, 1093, out_level_definition!=NULL);

	memset(out_level_definition, 0, sizeof(*out_level_definition));
	map_details = NULL;

	if (!g_map_manager.get_map_details(map_id, &map_details))
	{
		return false;
	}

	memcpy(out_level_definition->name, map_details->name, sizeof(map_details->name));
	memcpy(out_level_definition->description, map_details->description, sizeof(map_details->description));
	memcpy(out_level_definition->scenario_file, map_details->file_path, sizeof(out_level_definition->scenario_file));
	memcpy(out_level_definition->maximum_teams, map_details->maximum_teams, sizeof(out_level_definition->maximum_teams));
	out_level_definition->bitmap = map_details->uncompressed_thumbnail;

	return true;
}

template<typename t_char>
struct s_level_path_view
{
	t_char const *path;
	size_t length;
};

// The two external views each hold the six-character prefix "ugc://".
extern s_level_path_view<char> const k_ugc_prefix;
extern s_level_path_view<wchar_t> const k_ugc_prefix_wide;

char starts_with_no_case(s_level_path_view<char> path, s_level_path_view<char> prefix);
char starts_with_no_case(s_level_path_view<wchar_t> path, s_level_path_view<wchar_t> prefix);

bool levels_path_is_ugc(char const *name)
{
	return starts_with_no_case({ name, strlen(name) }, k_ugc_prefix) != 0;
}

bool levels_path_is_ugc(wchar_t const *name)
{
	return starts_with_no_case({ name, wcslen(name) }, k_ugc_prefix_wide) != 0;
}

// Names and partial layouts inferred from the allocation sites and iteration.
struct s_mcc_campaign
{
	unsigned short identifier;
	byte unknown02;
	byte map_count;
	s_halo_guid campaign_id;
	s_halo_guid map_ids[64];
};

struct CRITICAL_SECTION;
extern "C" __declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *);
extern "C" __declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *);

struct s_level_globals
{
	s_data_array *campaigns;
	s_data_array *campaign_levels;
	s_data_array *campaign_insertions;
	s_data_array *multiplayer_levels;
	byte unknown020[0x518];
};

static_assert(sizeof(s_mcc_campaign) == 0x414);
static_assert(sizeof(s_level_globals) == 0x538);

extern s_level_globals g_level_globals;
extern CRITICAL_SECTION *g_level_critical_section;

class c_level_lock
{
public:
	c_level_lock() : m_lock(g_level_critical_section)
	{
		EnterCriticalSection(m_lock);
	}

	~c_level_lock()
	{
		LeaveCriticalSection(m_lock);
	}

private:
	CRITICAL_SECTION *m_lock;
};

bool operator==(s_halo_guid const &a, s_halo_guid const &b);

bool levels_get_level(s_data_array *levels, s_halo_guid const &map, s_mcc_level *level);

bool levels_get_campaign_from_map(s_halo_guid const &map, s_halo_guid *campaign)
{
	*campaign = k_empty_campaign_id;
	c_level_lock lock;
	c_data_iterator<s_mcc_campaign> iterator;
	iterator.begin(g_level_globals.campaigns);
	while (iterator.next())
	{
		s_mcc_campaign *current = iterator.get_datum();
		for (long i = 0, map_count = current->map_count; i < map_count; i++)
		{
			if (current->map_ids[i] == map)
			{
				*campaign = current->campaign_id;
				return campaign->IsNotNull();
			}
		}
	}

	return campaign->IsNotNull();
}

bool levels_get_campaign_level(s_halo_guid const &map, s_mcc_level *level)
{
	match_assert(THIS_FILE, 525, level!=NULL);

	return levels_get_level(g_level_globals.campaign_levels, map, level);
}

bool levels_get_multiplayer_level(s_halo_guid const &map, s_mcc_level *level)
{
	match_assert(THIS_FILE, 567, level!=NULL);

	return levels_get_level(g_level_globals.multiplayer_levels, map, level);
}
