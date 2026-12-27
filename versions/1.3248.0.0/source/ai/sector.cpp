#include "mcc/vista.h"

/* ---------- headers */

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
#include "cache/cache_files.h"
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

/* ---------- code */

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

void sector_render_debug(long sector_index, pathfinding_data const *pf_data)
{
	sector_render_debug(sector_index, pf_data, NULL);
}

void sector_render_debug(long sector_index, pathfinding_data const *pf_data, real_argb_color const *color)
{
	sector *sect = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3548, pf_data)->sectors, sector_index, sector);
	long link_index = match_assert_return(THIS_FILE, 3550, sect)->first_link_index;
	short reference_frame = NONE;
	sector_link *link;

	reference_frame = sector_find_reference_frame(sector_index);
	while (link_index != (word)NONE)
	{
		link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3562, pf_data)->sector_links, link_index, sector_link);
		bool rev = match_assert_return(THIS_FILE, 3563, link)->sectors[1] == sector_index;
		real_point3d pt1;
		real_point3d v1;

		match_assert(THIS_FILE, 3567, link->index != static_cast<unsigned short>(NONE));
		pt1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3569, pf_data)->sector_vertices, link->index, sector_vertex)->point;
		v1 = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3570, pf_data)->sector_vertices, link->index2, sector_vertex)->point;
		if (reference_frame != NONE)
		{
			ai_reference_frame_transform_point(reference_frame, &pt1, &pt1);
			ai_reference_frame_transform_point(reference_frame, &v1, &v1);
		}
		if (color == NULL)
		{
			if (TEST_BIT(link->flags, _sector_link_bsp2d_creation_error))
			{
				render_debug_line(true, &pt1, &v1, global_real_argb_red);
			}
			else
			{
				render_debug_line(true, &pt1, &v1, global_real_argb_blue);
			}
		}
		else
		{
			render_debug_line(true, &pt1, &v1, color);
		}
		link_index = link->links[rev];
		if (link_index == match_assert_return(THIS_FILE, 3550, sect)->first_link_index)
		{
			link_index = (word)NONE;
		}
	}
}

// path.h's sector_index_null compares against untyped NONE; matching the original
// unsigned short codegen requires casting NONE to t_type (static_cast<t_type>(NONE))
