#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/convex_hulls.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/object_lights.h"
#include "main/main.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer_decals.h"
#include "rasterizer/rasterizer_globals.h"
#include "render/render_debug.h"
#include "render/render_primitive.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "shell/shell.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "structures/structures.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\decals.cpp"

enum
{
	k_maximum_decal_recent_instances = 24,
	MAXIMUM_DECAL_SURFACE_QUEUE_SIZE = 1024,
	MAXIMUM_VERTICES_PER_DECAL = 1024
};

/* Where the last decal was made, and why. */
enum e_decal_source
{
	_decal_source_structure = 0,
	_decal_source_instance,
	_decal_source_nearby_instance,
	_decal_source_nearby_structure
};

enum
{
	VERTICES_PER_DECAL_QUAD = 4,
	MAXIMUM_POINTS_PER_DECAL_SURFACE = 12,
	k_vertices_per_triangle_count = 3,
	k_vertices_per_decal_quad = 2 * k_vertices_per_triangle_count
};

#define DECAL_LOCAL_RANDOM_SEED_SALT 0xDEADC0DE

enum
{
	k_decal_collision_test_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_media_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_try_to_keep_location_valid_bit),
	k_decal_instance_collision_test_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit)
};

/* Percentages. */
#define DECAL_LOCK_PROBABILITY 10
#define DECAL_UNLOCK_PROBABILITY 41

enum
{
	DECAL_LOCK_LOWER_LIMIT = 128,
	DECAL_LOCK_UPPER_LIMIT = 256,
	MAXIMUM_DECAL_UNLOCK_PASSES = 100
};

/* ---------- macros */

#define DECAL_COLOR_SET_ALPHA(color, alpha) ((color) = PIXEL32_RGB_BITS(color) | (((alpha) & 0xff) << 24))

/* ---------- types */

struct decal_wrap_parameters
{
	real minimum_wrap_angle;
	real minimum_skip_angle;
	real radius_exclusion_multiplier;
	bool wrap;
};

struct decal_vertex_internal
{
	real_point3d position;
	real_point2d texcoord;
	bool clipped;
};

struct decal_geometry
{
	decal_vertex_internal decal_vertices[MAXIMUM_VERTICES_PER_DECAL];
	short decal_vertex_count;
	short decal_surface_vertex_counts[MAXIMUM_VERTICES_PER_DECAL];
	short decal_surface_count;
	long decal_surface_indices[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
};

struct decal_projection
{
	real_matrix4x3 basis;
	real_rectangle2d extent;
	real_plane3d plane;
	short axis;
	bool sign;
	real_point2d decal_points2d[4];
	real_vector2d texture_u_axis;
	real_vector2d texture_v_axis;
	real texture_scale;
};

/* A decal under construction. */
struct decal_new_setup
{
	decal_projection projection;
	real_rectangle3d projection_bounds;
	real radius;
	real_matrix4x3 basis;
	real_rectangle2d extent;
	real_rectangle2d sprite_bounds;
	short sequence_index;
	short sprite_index;
	short bitmap_index;
	bitmap_group const *bitmap_group;
	bitmap_group_sequence const *sequence;
	bitmap_group_sprite const *sprite;
};

/* The random numbers the decals of a chain share. */
struct s_decal_inherited_geometry
{
	bool valid;
	real radius_fraction;
	real color_fraction;
	real lifetime_fraction;
	real decay_time_fraction;
	real angle;
	long sequence_index;
};

struct s_decal_recent_instance
{
	long definition_index;
	real_point3d position;
	real radius;
	real_point3d origin;
	long source;
	real expiration_time;
	unsigned long frame_index;
};

struct s_decal_globals
{
	long first_decal_indices[k_decal_layer_count][MAXIMUM_CLUSTERS_PER_STRUCTURE];
	long first_disconnected_decal_index;
	long locked_count;
	long permanent_count;
	s_decal_recent_instance recent_instances[k_maximum_decal_recent_instances];
};

/* ---------- prototypes */

void decal_set_first_decal_index(short cluster_index, short layer, long decal_index);

/* ---------- globals */

s_data_array *global_decal_data;
bool debug_decals;
bool decals_enabled = true;

static s_decal_globals *decal_globals;
static decal_geometry global_decal_geometry;
static long global_decal_source = NONE;
static real_point3d global_decal_origin;

static struct decal_wrap_parameters const decal_wrap_parameters[NUMBER_OF_DECAL_TYPES] =
{
	{ 40.0f, 110.0f, 1.5f, true },
	{ 40.0f, 110.0f, 1.5f, true },
	{ 40.0f, 110.0f, 1.5f, true },
	{ 10.0f, 10.0f, 1.5f, false }
};

/* ---------- code */

void decals_update_indices(long game_state_proc_flags)
{
	match_assert(THIS_FILE, 738, global_decal_data);

	if (global_decal_data->valid)
	{
		c_data_iterator<decal_datum> decal_iterator;

		match_assert(THIS_FILE, 742, decal_globals);

		decal_iterator.begin(global_decal_data);
		while (decal_iterator.next())
		{
			long decal_index = decal_iterator.get_index();

			rasterizer_decal_update_index(decal_index);
		}
	}
}

void decals_dispose(void)
{
	global_decal_data = NULL;
	rasterizer_decals_dispose();
}

void decals_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 813, global_decal_data);
	match_assert(THIS_FILE, 814, decal_globals);

	rasterizer_decals_dispose_from_old_map();
	data_make_invalid(global_decal_data);
}

void decal_set_first_decal_index(short cluster_index, short layer, long decal_index)
{
	match_assert(THIS_FILE, 295, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 296, layer>=0 && layer<k_decal_layer_count);

	decal_globals->first_decal_indices[layer][cluster_index] = decal_index;
}

void decals_change_pvs(unsigned long const *old_pvs, unsigned long const *new_pvs, long cluster_count)
{
	if (is_dedicated_server())
	{
		return;
	}

	structure_decals_change_pvs(old_pvs, new_pvs, cluster_count);
}

void decals_unlock(bool permanent)
{
	static bool locked_count_warning_issued = false;
	static bool permanent_count_warning_issued = false;

	match_assert(THIS_FILE, 1044, global_decal_data);

	if (global_decal_data->valid)
	{
		c_data_iterator<decal_datum> decal_iterator;

		match_assert(THIS_FILE, 1048, decal_globals);

		decal_iterator.begin(global_decal_data);
		while (decal_iterator.next())
		{
			decal_datum *decal = decal_iterator.get_datum();

			if (TEST_BIT(decal->flags, _decal_locked_bit))
			{
				SET_BIT(decal->flags, _decal_locked_bit, false);
				decal_globals->locked_count--;
			}

			if (permanent && TEST_BIT(decal->flags, _decal_permanent_bit))
			{
				SET_BIT(decal->flags, _decal_permanent_bit, false);
				decal_globals->permanent_count--;
			}
		}

#ifdef DEBUG
		if (decal_globals->locked_count != 0)
		{
			if (!locked_count_warning_issued)
			{
				error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
				locked_count_warning_issued = true;
			}

			decal_globals->locked_count = 0;
		}

		if (permanent && decal_globals->permanent_count != 0)
		{
			if (!permanent_count_warning_issued)
			{
				error(_error_silent, "### ERROR decals: permanent count is invalid (#%d) -- tell Bernie!!", decal_globals->permanent_count);
				permanent_count_warning_issued = true;
			}

			decal_globals->permanent_count = 0;
		}
#endif
	}

	global_decal_geometry.decal_vertex_count = 0;
	global_decal_geometry.decal_surface_count = 0;
}

long decal_get_first_decal_index(short cluster_index, short layer)
{
	match_assert(THIS_FILE, 1294, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 1295, layer>=0 && layer<k_decal_layer_count);

	return decal_globals->first_decal_indices[layer][cluster_index];
}

void render_debug_decal_recent_instances(void)
{
	if (debug_decals && decal_globals)
	{
		for (long i = 0; i < k_maximum_decal_recent_instances; i++)
		{
			s_decal_recent_instance const *instance = &decal_globals->recent_instances[i];

			if (instance->definition_index != 0 && instance->definition_index != NONE && instance->radius > 0.0f)
			{
				char s[512];

				csnzprintf(s, sizeof(s), "(%d) %s", instance->source, tag_name_strip_path(tag_get_name(instance->definition_index)));
				render_debug_string_at_point(&instance->position, s, global_real_argb_yellow);
				render_debug_sphere(true, &instance->position, instance->radius, global_real_argb_red);

				if (instance->source == _decal_source_nearby_instance || instance->source == _decal_source_nearby_structure)
				{
					render_debug_line(true, &instance->position, &instance->origin, global_real_argb_orange);
				}
			}
		}
	}
}
