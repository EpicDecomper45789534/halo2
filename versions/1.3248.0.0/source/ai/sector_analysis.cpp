#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_firing_position.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_reference_frame.h"
#include "ai/cl_engine.h"
#include "ai/firing_positions.h"
#include "ai/path_flying.h"
#include "ai/sector.h"
#include "ai/sector_analysis.h"
#include "ai/sector_environment_objects.h"
#include "ai/sector_geometry.h"
#include "ai/zone.h"
#include "cseries/cseries_errors.h"
#include "cseries/debug_memory.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\sector_analysis.cpp"

static real const k_forward_cornering_firing_position_offset = 0.15f;
static real const k_sideways_cornering_firing_position_offset = 0.25f;

#ifdef TAG_BUILD
enum
{
	MAXIMUM_SECTORS_PER_BSP = UNSIGNED_SHORT_MAX - 1,
	MAXIMUM_WALL_BASES_PER_VERTEX = 2,
	k_firing_position_test_direction_count = 20,
	k_maximum_wall_height_iterations = 100
};

static real const k_minimum_leanable_wall_height = 0.35f;

/* ---------- types */

/* the links at the bases of walls that meet at a vertex */
struct wall_base_vertex
{
	short count;
	long link_indices[MAXIMUM_WALL_BASES_PER_VERTEX];
};
#endif

/* ---------- prototypes */

static bool runtime_leanable_wall_alignment(pathfinding_data *pf_data, long link_index, real_vector3d *alignment_out);
#ifdef TAG_BUILD
bool test_point_set_attachment(cs_point_set *point_set, short structure_bsp_index, structure_bsp *structure_bsp);
static long link_get_wall_sector(long link_index);
static bool wall_high_enough(long sector_index, real_point3d const *point);
static void mark_wall_base(long link_index);
static bool wall_leanable(long link_index, long wall_sector_index, bool *start_corner, bool *end_corner);
static void mark_leanable_walls(void);
static void mark_step_sectors(pathfinding_data *pf_data);
static void mark_threshold_links(pathfinding_data *pf_data);
static void create_breakable_surface_hints(pathfinding_data *pf_data);
static bool wall_base_vertex_add_link(wall_base_vertex *vertices, long vertex_count, long vertex_index, long link_index);
static bool wall_base_get_normal(pathfinding_data *pf_data, long link_index, real_vector3d *normal);
static void verify_leanable_corners(pathfinding_data *pf_data);
static void firing_position_classify(pathfinding_data *pf_data, firing_position_definition *firing_position, collision_result const *result);
bool pathfinding_attach_firing_position(pathfinding_data *pf_data, short zone_index, short firing_position_index);
#endif

/* ---------- code */

#ifdef TAG_BUILD
/* Marks the bases of walls, and the edges that actors could fall from. */

/* Goes up from the base of a wall, from one sector of the wall to the next. */

/* Low sectors between walkable ones are steps, and walkable. */

/* A sector that actors do not walk on but can stand on. */

/* Takes the sectors from the firing positions and the points of scripts, before new ones are made. */

#endif

bool firing_position_get_normal(firing_position_ref firing_position_index, real_vector3d *normal)
{
	bool result = false;
	firing_position_definition *firing_position = firing_position_ref_get_definition(firing_position_index);
	real_vector3d local_normal;

	if (TEST_BIT(match_assert_return(THIS_FILE, 1096, firing_position)->flags, _firing_position_dynamic_cover_bit))
	{
		*normal = *global_up3d;
		result = true;
	}
	else
	{
		vector3d_from_euler_angles2d(&local_normal, &firing_position->normal);
		result = ai_reference_frame_transform_vector(firing_position->position.reference_frame, &local_normal, normal);
	}
	return result;
}

#ifdef TAG_BUILD

/* Actors stand on a floor beside a wall: whether the wall rises from the link or falls from it. */

/* Tests points along the base of a wall, from both of its ends. */

/* Whether actors can walk over a link. */

/* A link is a threshold when on one of its sides no way leads around its ends. */

/* The other link at a vertex, when just two walls meet there. */

/* The direction from the walkable side of a link to the wall. */

/* The end of a leanable wall is a corner only where the next wall turns away from it. */

#endif

#ifdef TAG_BUILD

/* What a firing position is good for: whether it is open, at a wall, at a corner. */

/* Finds the sector below a firing position, and the reference frame when the sector moves. */

/* Gives firing positions, flight hints and the points of scripts their sectors. */
#endif
