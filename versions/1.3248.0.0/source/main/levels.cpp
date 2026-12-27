#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/sort.h"
#include "cseries/async.h"
#include "shell/shell.h"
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
	k_maximum_campaign_levels = 64,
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
	long enumeration_task;
	s_find_file_data enumeration_data;
	bool volatile enumeration_done;
	bool enumeration_requested;
	bool initialized;
	byte unknown4ff[0x29];
	char const *campaign_extension;
	char const *mapinfo_extension;

	bool enumeration_in_progress() const
	{
		return enumeration_task != NONE && !enumeration_done;
	}
};

static_assert(sizeof(s_mcc_campaign) == 0x414);
static_assert(sizeof(s_find_file_data) == 0x4d8);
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

struct s_mcc_insertion
{
	unsigned short identifier;
	byte unknown02[2];
	s_halo_guid map_id;
	byte unknown14[12];
};

struct s_mcc_level_handle
{
	unsigned short identifier;
	bool requires_unlock;
	byte unknown03;
	s_halo_guid map_id;
};

static_assert(sizeof(s_mcc_insertion) == 0x20);
static_assert(sizeof(s_mcc_level_handle) == 0x14);

extern "C" __declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *);
extern "C" __declspec(dllimport) void __stdcall DeleteCriticalSection(CRITICAL_SECTION *);

// The two extension lookups return "halo2_campaign" and "halo2_mapinfo" for this game.
long levels_get_mcc_game_id();
char const *mcc_campaign_extension(long game_id);
char const *mcc_mapinfo_extension(long game_id);
bool levels_enumeration_enabled();
bool levels_enumeration_blocked();
e_async_completion levels_enumerate_callback(s_async_task *task);
long async_task_add(e_async_priority priority, s_async_task *task, e_async_category category, e_async_completion (*callback)(s_async_task *), char const *name, bool volatile *done);

struct s_level_enumeration_task
{
	long state;
	s_find_file_data *data;
	byte unknown10[0x50];
};

bool levels_begin_dvd_enumeration()
{
	match_assert(THIS_FILE, 1120, !g_level_globals.enumeration_in_progress());

	if (!levels_enumeration_blocked())
	{
		// The MCC async queue takes a 96-byte payload. The state and pointer are the active fields.
		static_assert(sizeof(s_level_enumeration_task) == 96);
		s_level_enumeration_task task;
		task.state = 0;
		task.data = &g_level_globals.enumeration_data;
		g_level_globals.enumeration_task = async_task_add(_async_priority_important_non_blocking, (s_async_task *)&task,
			(e_async_category)7, levels_enumerate_callback, "levels_begin_dvd_enumeration", &g_level_globals.enumeration_done);
		if (g_level_globals.enumeration_task != NONE)
		{
			g_level_globals.enumeration_requested = false;
			return true;
		}
	}

	return false;
}

void levels_update()
{
	if (shell_application_type() == _shell_application_game && g_level_globals.enumeration_requested &&
		levels_enumeration_enabled() && !g_level_globals.enumeration_in_progress())
	{
		levels_begin_dvd_enumeration();
	}

	if (g_level_globals.enumeration_task != NONE && g_level_globals.enumeration_done == true)
	{
		g_level_globals.enumeration_task = NONE;
	}
}

void levels_initialize()
{
	memset(&g_level_globals, 0, sizeof(g_level_globals));
	g_level_globals.enumeration_task = NONE;
	InitializeCriticalSection(g_level_critical_section);

	g_level_globals.campaigns = data_new("campaigns", 2, sizeof(s_mcc_campaign), 0, THIS_FILE, 182, g_normal_allocation);
	match_assert(THIS_FILE, 183, g_level_globals.campaigns!=NULL);

	g_level_globals.campaign_levels = data_new("campaign levels", k_maximum_campaign_levels, sizeof(s_mcc_level), 0, THIS_FILE, 185, g_normal_allocation);
	match_assert(THIS_FILE, 186, g_level_globals.campaign_levels!=NULL);

	g_level_globals.campaign_insertions = data_new("campaign insertions", k_maximum_campaign_levels, sizeof(s_mcc_insertion), 0, THIS_FILE, 188, g_normal_allocation);
	match_assert(THIS_FILE, 189, g_level_globals.campaign_insertions!=NULL);

	g_level_globals.multiplayer_levels = data_new("multiplayer levels", k_maximum_multiplayer_levels, sizeof(s_mcc_level), 0, THIS_FILE, 191, g_normal_allocation);
	match_assert(THIS_FILE, 192, g_level_globals.multiplayer_levels!=NULL);

	data_make_valid(g_level_globals.campaigns);
	data_make_valid(g_level_globals.campaign_levels);
	data_make_valid(g_level_globals.campaign_insertions);
	data_make_valid(g_level_globals.multiplayer_levels);

	g_level_globals.campaign_extension = mcc_campaign_extension(levels_get_mcc_game_id());
	g_level_globals.mapinfo_extension = mcc_mapinfo_extension(levels_get_mcc_game_id());

	if (!g_level_globals.campaign_extension || !g_level_globals.mapinfo_extension)
	{
		match_vassert(THIS_FILE, 209, false, "mcc file extensions returned nullptr");
		g_level_globals.campaign_extension = g_level_globals.mapinfo_extension = "";
	}

	g_level_globals.initialized = true;
	g_level_globals.enumeration_requested = true;
	if (is_dedicated_server() || shell_get_game_engine())
	{
		levels_begin_dvd_enumeration();
		while (g_level_globals.enumeration_in_progress())
		{
			levels_update();
		}
	}

	match_assert(THIS_FILE, 246, g_single_player_map_handles==NULL);
	g_single_player_map_handles = data_new("level handles", k_maximum_campaign_levels, sizeof(s_mcc_level_handle), 0, THIS_FILE, 247, g_normal_allocation);
	match_assert(THIS_FILE, 248, g_single_player_map_handles!=NULL);

	match_assert(THIS_FILE, 250, g_multiplayer_map_handles==NULL);
	g_multiplayer_map_handles = data_new("multiplayer level handles", k_maximum_multiplayer_levels, sizeof(s_mcc_level_handle), 0, THIS_FILE, 251, g_normal_allocation);
	match_assert(THIS_FILE, 252, g_multiplayer_map_handles!=NULL);
}

void levels_dispose()
{
	if (g_level_globals.enumeration_in_progress() && g_level_globals.enumeration_task != NONE)
	{
		async_yield_until_done(&g_level_globals.enumeration_done, false);
	}

	g_level_globals.initialized = false;
	data_make_invalid(g_level_globals.campaigns);
	data_make_invalid(g_level_globals.campaign_levels);
	data_make_invalid(g_level_globals.campaign_insertions);
	data_make_invalid(g_level_globals.multiplayer_levels);

	if (g_level_globals.campaigns)
	{
		data_dispose(g_level_globals.campaigns, THIS_FILE, 275);
	}
	if (g_level_globals.campaign_levels)
	{
		data_dispose(g_level_globals.campaign_levels, THIS_FILE, 279);
	}
	if (g_level_globals.campaign_insertions)
	{
		data_dispose(g_level_globals.campaign_insertions, THIS_FILE, 283);
	}
	if (g_level_globals.multiplayer_levels)
	{
		data_dispose(g_level_globals.multiplayer_levels, THIS_FILE, 287);
	}

	DeleteCriticalSection(g_level_critical_section);

	if (g_multiplayer_map_handles)
	{
		data_dispose(g_multiplayer_map_handles, THIS_FILE, 295);
		g_multiplayer_map_handles = NULL;
	}

	if (g_single_player_map_handles)
	{
		data_dispose(g_single_player_map_handles, THIS_FILE, 301);
		g_single_player_map_handles = NULL;
	}
}

bool levels_enumeration_complete()
{
	return !g_level_globals.enumeration_requested && !g_level_globals.enumeration_in_progress();
}

bool levels_enumeration_in_progress()
{
	return g_level_globals.enumeration_in_progress();
}

char const *levels_find_level_path(s_data_array *levels, s_halo_guid const &map)
{
	c_data_iterator<s_mcc_level> iterator;
	iterator.begin(levels);
	while (iterator.next())
	{
		s_mcc_level *level = iterator.get_datum();
		if (level->map_id == map)
		{
			return level->scenario_path;
		}
	}

	return NULL;
}

// Inferred names for the two file types and their loaders.
struct s_campaign_file;
struct s_mapinfo_file;
char const *levels_get_maps_directory();
void levels_read_campaign(s_file_reference *file, void *buffer, long size, s_campaign_file **result, bool *must_byte_swap);
void levels_read_mapinfo(s_file_reference *file, void *buffer, long size, s_mapinfo_file **result, bool *must_byte_swap);
void levels_add_campaign(s_campaign_file *data, char const *directory, bool custom);
void levels_add_mapinfo(s_mapinfo_file *data, char const *directory, bool custom);

e_async_completion levels_enumerate_callback(s_async_task *task)
{
	s_level_enumeration_task *enumeration = (s_level_enumeration_task *)task;

	switch (enumeration->state)
	{
	case 0:
	{
		char directory[256];
		s_file_reference reference;
		csnzprintf(directory, sizeof(directory), "%sinfo", levels_get_maps_directory());
		find_files_start(enumeration->data, 0, file_reference_create_from_path(&reference, directory, true));
		enumeration->state++;
		break;
	}

	case 1:
	{
		s_file_reference file;
		s_file_last_modification_date date;
		if (find_files_next(enumeration->data, &file, &date))
		{
			char directory[256];
			char name[256] = {};
			char extension[256];
			error(_error_delayed, "levels: processing level file '%s'", file_reference_get_name(&file, FLAG(_name_filename_bit) | FLAG(_name_extension_bit), name));
			file_reference_get_name(&file, FLAG(_name_directory_bit), directory);
			file_reference_get_name(&file, FLAG(_name_extension_bit), extension);

			if (!csstricmp(extension, "campaign") || !csstricmp(extension, g_level_globals.campaign_extension))
			{
				byte buffer[0xde1];
				s_campaign_file *data = NULL;
				bool must_byte_swap = false;
				levels_read_campaign(&file, buffer, sizeof(buffer), &data, &must_byte_swap);
				if (data)
				{
					match_assert(THIS_FILE, 1292, !must_byte_swap);
					if (!must_byte_swap)
					{
						levels_add_campaign(data, directory, false);
					}
				}
			}
			else if (!csstricmp(extension, "mapinfo") || !csstricmp(extension, g_level_globals.mapinfo_extension))
			{
				byte buffer[0x911];
				s_mapinfo_file *data = NULL;
				bool must_byte_swap = false;
				levels_read_mapinfo(&file, buffer, sizeof(buffer), &data, &must_byte_swap);
				if (data)
				{
					match_assert(THIS_FILE, 1264, !must_byte_swap);
					if (!must_byte_swap)
					{
						levels_add_mapinfo(data, directory, false);
					}
				}
			}
		}
		else
		{
			find_files_end(enumeration->data);
			enumeration->state++;
		}
		break;
	}
	}

	return enumeration->state == 2 ? _async_completion_done : _async_completion_retry;
}
