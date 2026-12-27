#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/allocation.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/sort.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/hashtable.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry_old.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_groups.h"

#include <stdio.h>

/* ---------- constants */

enum
{
	RASTERIZER_MAXIMUM_TRANSPARENT_NODES = 1024
};

/* ---------- macros */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\rasterizer\\rasterizer_transparent_geometry.cpp"

/* ---------- types */

struct s_rasterizer_transparent_globals
{
	long node_count;
	long marker_node_count;
	s_rasterizer_transparent_node *nodes;
	word *sorted_node_indices;
	bool scene_in_progress;
	bool report_overflow;
};

/* ---------- prototypes */

void rasterizer_transparent_geometry_draw_unsorted(bool skip);

static bool compare_transparent_nodes(short node_index_a, short node_index_b, void const *data);
unsigned long transparent_plane_hash_table_hash_function(void const *key);
bool transparent_plane_hash_table_compare_function(void const *key_a, void const *key_b);

/* ---------- globals */

static s_rasterizer_transparent_globals rasterizer_transparent_globals;
static c_hash_table<real_plane3d, s_transparent_plane> transparent_plane_hash_table;

/* ---------- code */

void rasterizer_transparent_geometry_dispose_from_old_structure_bsp(void)
{
	if (transparent_plane_hash_table.created())
	{
		transparent_plane_hash_table.reset();
	}
}

real_plane3d const *rasterizer_transparent_geometry_lookup_sort_plane(short section_index, short part_index, bool instanced_geometry)
{
	s_transparent_plane key;
	s_transparent_plane const *transparent_plane;

	key.section_index = section_index;
	key.part_index = part_index;
	key.instanced_geometry = instanced_geometry;
	transparent_plane = transparent_plane_hash_table.find(&key, NULL);

	if (transparent_plane)
	{
		return &transparent_plane->plane;
	}

	return NULL;
}

void rasterizer_transparent_geometry_reset(void)
{
	rasterizer_transparent_globals.node_count = 0;
	rasterizer_transparent_globals.marker_node_count = 0;
	rasterizer_transparent_globals.scene_in_progress = false;
}

unsigned long transparent_plane_hash_table_hash_function(void const *key)
{
	static byte const primes[] = { 17, 43, 53, 59 };
	s_transparent_plane const *transparent_plane_key = (s_transparent_plane const *)key;
	char const *key_bytes = (char const *)transparent_plane_key;
	unsigned long hash = primes[0] * key_bytes[0];

	hash += primes[1] * key_bytes[1];
	hash += primes[2] * key_bytes[2];
	hash += primes[3] * key_bytes[3];

	return hash;
}

bool transparent_plane_hash_table_compare_function(void const *key_a, void const *key_b)
{
	s_transparent_plane const *transparent_plane_key_a = (s_transparent_plane const *)key_a;
	s_transparent_plane const *transparent_plane_key_b = (s_transparent_plane const *)key_b;

	return transparent_plane_key_a->instanced_geometry == transparent_plane_key_b->instanced_geometry && transparent_plane_key_a->section_index == transparent_plane_key_b->section_index && transparent_plane_key_a->part_index == transparent_plane_key_b->part_index;
}

void rasterizer_transparent_geometry_nodes_clear(void)
{
	rasterizer_transparent_globals.node_count = 0;
	rasterizer_transparent_globals.marker_node_count = 0;
}

void rasterizer_transparent_geometry_begin(void)
{
	match_assert(THIS_FILE, 135, !rasterizer_transparent_globals.scene_in_progress);

	rasterizer_transparent_globals.node_count = 0;
	rasterizer_transparent_globals.marker_node_count = 0;
	rasterizer_transparent_globals.scene_in_progress = true;
	rasterizer_transparent_globals.report_overflow = true;
	global_rasterizer_state.transparent_node_names_enabled = rasterizer_debug_options.karma_events_detailed;
}

void rasterizer_transparent_geometry_end(void)
{
	match_assert(THIS_FILE, 185, rasterizer_transparent_globals.scene_in_progress);

	rasterizer_transparent_globals.scene_in_progress = false;
}

void rasterizer_transparent_geometry_clear_marker(void)
{
	rasterizer_transparent_globals.node_count = rasterizer_transparent_globals.marker_node_count;
}
