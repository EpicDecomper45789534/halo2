#include "mcc/vista.h"

/* ---------- headers */

#ifdef TAG_BUILD
#include <stdio.h>
#endif

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/path.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/sector_optimization.h"
#include "ai/sector_surface_bsp.h"
#ifndef TAG_BUILD
#include "cache/cache_files.h"
#endif
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "cseries/progress.h"
#include "devices/device_machines.h"
#include "editor/editor_stubs.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "physics/breakable_surfaces.h"
#include "physics/bsp2d.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_model_definitions.h"
#include "physics/collisions.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\sector.cpp"

enum
{
	k_maximum_runtime_link_iterations = 2000,
	k_maximum_environment_objects_per_scenario = 2000,
	MAXIMUM_STRUCTURE_BSPS_PER_SCENARIO = 16
};

/* ---------- types */

#ifndef TAG_BUILD
struct bsp2d_ref
{
	long bsp2d_node_index;
};

struct sector_bsp2d_node
{
	real_plane2d plane;
	long front_child;
	long back_child;
};
#endif

#ifdef TAG_BUILD

struct sector_link_v1
{
	long index;
	long index2;
	short flags;
	short hint_index;
	long links[2];
	long sectors[2];
};

struct sector_link_v2
{
	word index;
	word index2;
	short flags;
	short hint_index;
	word links[2];
	word sectors[2];
};

struct sector_link_v3
{
	word index;
	word index2;
	short flags;
	short hint_index;
	long links[2];
	word sectors[2];
};

struct sector_v1
{
	short flags;
	short hint_index;
	long source_object_index;
	long first_link_index;
};

struct sector_v2
{
	short flags;
	short hint_index;
	word first_link_index;
	word pad;
};

struct long_surface_flags
{
	unsigned long flags;
};

struct environment_object_bsp_reference_v1
{
	dword bsp_reference;
	long first_sector_index;
	long last_sector_index;
	short node_index;
	short pad;
	byte unused[0x2C];
	tag_block bsp2d_refs;                          /* bsp2d_ref */
};

struct environment_object_node_reference_v1
{
	byte unused[0xC];
	short reference_frame_index;
	short pad;
};

struct environment_object_reference_v1
{
	short flags;
	short pad;
	long first_sector_index;
	long last_sector_index;
	byte unused0[0x30];
	tag_block bsps;                                /* environment_object_bsp_reference_v1 */
	tag_block nodes;                               /* environment_object_node_reference_v1 */
	byte unused1[0x30];
};

#endif // TAG_BUILD

/* ---------- prototypes */

#ifdef TAG_BUILD
bool translate_links_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_links_v3_v4(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_sectors_v1_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_sectors_v2_v3(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_environment_object_bsp_refs_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_environment_object_nodes_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
bool translate_environment_object_refs_v1_v2(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
void ai_scenario_attach_structure_bsp(scenario *scenario, short structure_bsp_index, structure_bsp *structure_bsp);
bool scenario_block_writeable(long scenario_index, tag_block_definition const *definition, bool *block_in_resource);
void test_link(pathfinding_data *pf_data, long link_index);
static bool create_pathfinding_data(scenario *scenario, short structure_bsp_index, bool verbose);
static bool initialize_sector_constructor_from_surface(sector_constructor *sect, collision_bsp *bsp, long index, bool *out_open_edge_detected);
static bool initialize_link_constructor_from_edge(link_constructor *link, collision_bsp *bsp, long index);
static bool initialize_vertex_constructor_from_vertex(sector_vertex *vertex, collision_bsp *bsp, long index);
void set_ccw_vertex(long link_index, sector_constructor *sector, long vertex_index);
#endif

#ifndef TAG_BUILD
bsp2d_ref const *pathfinding_find_bsp2d_ref(pathfinding_data const *pf_data, long surface_index, long object_index, dword bsp_reference);
#endif
static long recursive_traverse_sector_bsp2d_node(long ref, pathfinding_data const *pf_data, real_point2d const *point);

#ifdef TAG_BUILD

/* ---------- globals */

extern bool g_suppress_pathfinding_generation;

long global_num_sectors;
long global_num_links;
long global_num_vertices;
long global_num_hints;
dynamic_array g_sector_array;
dynamic_array g_link_array;
dynamic_array g_vertex_array;
dynamic_array g_hint_array;
pathfinding_data *global_pathfinding_data;
collision_bsp *global_sector_bsp;

/* steps of the generation of pathfinding data that a programmer can turn off */
static bool pathfinding_generation_optimize_result = true;
static bool pathfinding_generation_optimize = true;
static bool pathfinding_generation_reject_opposite_sectors = true;

/* ---------- tag definitions */

extern tag_block_definition scenario_scenery_block;
extern tag_block_definition scenario_machine_block;
extern tag_block_definition zone_block;
extern tag_block_definition pathfinding_hints_block;
extern tag_block_definition user_hint_block;

#endif // TAG_BUILD

/* ---------- code */

#ifdef TAG_BUILD

#endif // TAG_BUILD

inline void get_sector_flags_normal(long flags, real_vector3d *normal)
{
	if (TEST_BIT(flags, _sector_floor))
	{
		set_real_vector3d(normal, 0.0f, 0.0f, 1.0f);
	}
	else if (TEST_BIT(flags, _sector_ceiling))
	{
		set_real_vector3d(normal, 0.0f, 0.0f, -1.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_north))
	{
		set_real_vector3d(normal, 0.0f, 1.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_south))
	{
		set_real_vector3d(normal, 0.0f, -1.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_east))
	{
		set_real_vector3d(normal, 1.0f, 0.0f, 0.0f);
	}
	else if (TEST_BIT(flags, _sector_wall_west))
	{
		set_real_vector3d(normal, -1.0f, 0.0f, 0.0f);
	}
	else
	{
		match_assert(THIS_FILE, 3211, false);
	}
}

void get_sector_normal(struct sector *sect, real_vector3d *normal)
{
	get_sector_flags_normal(match_assert_return(THIS_FILE, 3219, sect)->flags, normal);
}

#ifdef TAG_BUILD
void get_sector_normal(sector_constructor *sector, real_vector3d *normal)
{
	get_sector_flags_normal(sector->flags, normal);
}
#endif

// path.h's sector_index_null compares against untyped NONE; matching the original
// unsigned short codegen requires casting NONE to t_type (static_cast<t_type>(NONE))
