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
