/* ---------- headers */

#include <stdio.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\effects\\decals.c"

enum
{
	MAXIMUM_DECALS_PER_MAP = 2048,
	MAXIMUM_TOTAL_VERTICES_PER_DECAL = 1024,
	MAXIMUM_DECAL_SURFACE_QUEUE_SIZE = 1024
};

#define DECAL_LOCAL_RANDOM_SEED_SALT 0xDEADC0DE

enum
{
	_decal_definition_water_effect_bit = 4
};

/* ---------- macros */

#define decal_get(index) DATUM_GET(global_decal_data, index, struct decal_datum)
#define decal_definition_get(index) ((struct decal_definition *)tag_get(DECAL_DEFINITION_TAG, index))

/* ---------- types */

struct decal_globals
{
	long first_decal_indices[NUMBER_OF_DECAL_LAYERS][MAXIMUM_CLUSTERS_PER_STRUCTURE];
	long first_disconnected_decal_index;
	long locked_count;
	long permanent_count;
};

struct decal_vertex_internal
{
	real_point3d position;
	real_point2d texcoord;
	boolean clipped;
};

struct decal_geometry
{
	struct decal_vertex_internal decal_vertices[MAXIMUM_TOTAL_VERTICES_PER_DECAL];
	short decal_vertex_count;
	short decal_surface_vertex_counts[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
	short decal_surface_count;
	long decal_surface_indices[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
};

/* ---------- prototypes */

static void decal_check(long decal_index, boolean layer_check);
static void decal_reinsert(long decal_index, short cluster_index, short layer);
static void decal_set_first_decal_index(short cluster_index, short layer, long decal_index);
static void decal_update(long decal_index);

/* ---------- globals */

struct data_array *global_decal_data;
boolean debug_decals;
boolean decals_enabled = TRUE;

static struct decal_globals *decal_globals;
static struct decal_geometry decal_geometry;

static real const seconds_per_tick = 1.0f / TICKS_PER_SECOND;

/* ---------- code */

#ifdef DEBUG
static void decal_check(long decal_index, boolean layer_check)
{
	struct decal_datum const *decal = decal_get(decal_index);

	if (decal->prev_decal_index != NONE)
	{
		short cluster_index = decal_get(decal->prev_decal_index)->cluster_index;
		short layer = decal_get(decal->prev_decal_index)->layer;

		match_assert(THIS_FILE, 194, cluster_index==decal->cluster_index);
		match_assert(THIS_FILE, 195, !layer_check || layer==decal->layer);
	}

	if (decal->next_decal_index != NONE)
	{
		short cluster_index = decal_get(decal->next_decal_index)->cluster_index;
		short layer = decal_get(decal->next_decal_index)->layer;

		match_assert(THIS_FILE, 203, cluster_index==decal->cluster_index);
		match_assert(THIS_FILE, 204, !layer_check || layer==decal->layer);
	}
}
#endif

static void decal_set_first_decal_index(short cluster_index, short layer, long decal_index)
{
	match_assert(THIS_FILE, 216, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 217, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	decal_globals->first_decal_indices[layer][cluster_index] = decal_index;
}

void decals_initialize(void)
{
	global_decal_data = game_state_data_new("decals", MAXIMUM_DECALS_PER_MAP, sizeof(struct decal_datum));
	match_assert(THIS_FILE, 593, global_decal_data);
	global_decal_data->identifier_zero_invalid = TRUE;
	decal_globals = (struct decal_globals *)game_state_malloc("decal globals", NULL, sizeof(struct decal_globals));
	match_assert(THIS_FILE, 596, decal_globals);
	rasterizer_decals_initialize();
#ifdef DEBUG
	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;
#endif
}

void decals_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 610, global_decal_data);
	match_assert(THIS_FILE, 611, decal_globals);

	csmemset(decal_globals, NONE, sizeof(decal_globals->first_decal_indices));
	decal_globals->first_disconnected_decal_index = NONE;
	decal_globals->locked_count = 0;
	decal_globals->permanent_count = 0;
	data_make_valid(global_decal_data);
	rasterizer_decals_initialize_for_new_map();
#ifdef DEBUG
	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;
#endif
}

void decals_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 777, global_decal_data);
	match_assert(THIS_FILE, 778, decal_globals);

	rasterizer_decals_dispose_from_old_map();
	data_make_invalid(global_decal_data);
}

void decals_dispose(void)
{
	global_decal_data = NULL;
	rasterizer_decals_dispose();
}

void decals_unlock(boolean permanent)
{
	static boolean locked_count_warning_issued = FALSE;
	static boolean permanent_count_warning_issued = FALSE;

	match_assert(THIS_FILE, 801, global_decal_data);

	if (global_decal_data->valid)
	{
		struct data_iterator iterator;
		struct decal_datum *decal;

		match_assert(THIS_FILE, 808, decal_globals);

		data_iterator_new(&iterator, global_decal_data);

		for (decal = (struct decal_datum *)data_iterator_next(&iterator); decal; decal = (struct decal_datum *)data_iterator_next(&iterator))
		{
			if (TEST_FLAG(decal->flags, _decal_locked_bit))
			{
				SET_FLAG(decal->flags, _decal_locked_bit, FALSE);
				decal_globals->locked_count--;
			}

			if (permanent && TEST_FLAG(decal->flags, _decal_permanent_bit))
			{
				SET_FLAG(decal->flags, _decal_permanent_bit, FALSE);
				decal_globals->permanent_count--;
			}
		}

#ifdef DEBUG
		if (decal_globals->locked_count)
		{
			if (!locked_count_warning_issued)
			{
				error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
				locked_count_warning_issued = TRUE;
			}

			decal_globals->locked_count = 0;
		}

		if (permanent && decal_globals->permanent_count)
		{
			if (!permanent_count_warning_issued)
			{
				error(_error_silent, "### ERROR decals: permanent count is invalid (#%d) -- tell Bernie!!", decal_globals->permanent_count);
				permanent_count_warning_issued = TRUE;
			}

			decal_globals->permanent_count = 0;
		}
#endif
	}

#ifdef DEBUG
	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;
#endif
}

long decal_get_first_decal_index(short cluster_index, short layer)
{
	match_assert(THIS_FILE, 1006, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 1007, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	return decal_globals->first_decal_indices[layer][cluster_index];
}

void decal_new_from_media_collision(void)
{
}

void render_debug_decals(void)
{
#ifdef DEBUG
	if (debug_decals)
	{
		short vertex_base = 0;
		short surface_index;
		short cluster_index;

		for (surface_index = 0; surface_index < decal_geometry.decal_surface_count; surface_index++)
		{
			short vertex_count = decal_geometry.decal_surface_vertex_counts[surface_index];
			struct decal_vertex_internal *previous_vertex = &decal_geometry.decal_vertices[vertex_base + vertex_count - 1];
			short vertex_index;
			short other_index;

			for (vertex_index = 0; vertex_index < decal_geometry.decal_surface_vertex_counts[surface_index]; vertex_index++)
			{
				struct decal_vertex_internal *vertex = &decal_geometry.decal_vertices[vertex_base + vertex_index];

				render_debug_line(TRUE, &previous_vertex->position, &vertex->position, global_real_argb_yellow);
				render_debug_point(TRUE, &vertex->position, 0.0625f, vertex->clipped ? global_real_argb_red : global_real_argb_white);
				previous_vertex = vertex;
			}

			for (other_index = 0; other_index < decal_geometry.decal_surface_count; other_index++)
			{
				if (other_index != surface_index && decal_geometry.decal_surface_indices[surface_index] == decal_geometry.decal_surface_indices[other_index])
				{
					error(_error_silent, "### ERROR decals: duplicate surface indices in queue -- tell Bernie!!");
				}
			}

			vertex_base += vertex_count;
		}

		for (cluster_index = 0; cluster_index < render.rendered_cluster_count; cluster_index++)
		{
			word rendered_cluster_index = rendered_cluster_get(cluster_index)->cluster_index;
			short layer;

			for (layer = 0; layer < NUMBER_OF_DECAL_LAYERS; layer++)
			{
				long decal_index = decal_get_first_decal_index(rendered_cluster_index, layer);

				while (decal_index != NONE)
				{
					struct decal_datum *decal = decal_get(decal_index);
					char string[64];

					sprintf(string, "%d", decal->quad_count * 4);
					render_debug_string_at_point(FALSE, &decal->position, string, global_real_argb_red);
					decal_index = decal->next_decal_index;
				}
			}
		}
	}
#endif
}

static void decal_update(long decal_index)
{
	static boolean locked_count_warning_issued = FALSE;
	struct decal_datum *decal = decal_get(decal_index);
	real elapsed_time = (real)(game_time_get() - decal->creation_time) * seconds_per_tick;
	struct decal_definition *definition;

	match_assert(THIS_FILE, 307, decal->definition_index!=NONE);
	definition = decal_definition_get(decal->definition_index);
	decal->intensity = UNSIGNED_CHAR_MAX;

	if (!TEST_FLAG(decal->flags, _decal_permanent_bit))
	{
		if (decal->lifetime == 0.0f || elapsed_time < decal->lifetime)
		{
			if (decal->lifetime > 0.0f && decal->decay_time > 0.0f && decal->lifetime - elapsed_time < decal->decay_time)
			{
				real f = (decal->lifetime - elapsed_time) / decal->decay_time;

				match_assert(THIS_FILE, 322, f>=0.0f && f<=1.0f);
				decal->intensity = (byte)fast_ftol(f * UNSIGNED_CHAR_MAX);
			}
		}
		else
		{
			if (TEST_FLAG(decal->flags, _decal_locked_bit))
			{
				SET_FLAG(decal->flags, _decal_locked_bit, FALSE);

#ifdef DEBUG
				if (--decal_globals->locked_count < 0 && !locked_count_warning_issued)
				{
					error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
					locked_count_warning_issued = TRUE;
				}
#else
				decal_globals->locked_count--;
#endif
			}

			rasterizer_decal_vertices_delete(decal_index);
		}
	}
}

static void decal_reinsert(long decal_index, short cluster_index, short layer)
{
	long first_decal_index = decal_get_first_decal_index(cluster_index, layer);
	struct decal_datum *decal = decal_get(decal_index);

	decal->prev_decal_index = NONE;
	decal->next_decal_index = first_decal_index;
	decal->cluster_index = cluster_index;
	decal->layer = layer;

	if (first_decal_index != NONE)
	{
		decal_get(first_decal_index)->prev_decal_index = decal_index;
	}

	decal_set_first_decal_index(cluster_index, layer, decal_index);
}

void decals_reconnect_to_structure_bsp(void)
{
	match_assert(THIS_FILE, 633, global_decal_data);

	if (global_decal_data->valid)
	{
		long decal_index;
		long loop_count = 0;

		match_assert(THIS_FILE, 641, decal_globals);

		for (decal_index = decal_globals->first_disconnected_decal_index; decal_index != NONE; )
		{
			struct location location;
			struct decal_datum *decal = decal_get(decal_index);
			long next_decal_index = decal->next_decal_index;

#ifdef DEBUG
			if (loop_count++ > MAXIMUM_DECALS_PER_MAP)
			{
				error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
				break;
			}

#endif
			match_assert(THIS_FILE, 660, decal->cluster_index==NONE);
			match_assert(THIS_FILE, 661, decal->layer>=0 && decal->layer<NUMBER_OF_DECAL_LAYERS);

#ifdef DEBUG
			decal_check(decal_index, FALSE);
#endif
			scenario_location_from_point(&location, &decal->position);

			if (location.cluster_index != NONE)
			{
				if (decal->next_decal_index != NONE)
				{
					decal_get(decal->next_decal_index)->prev_decal_index = decal->prev_decal_index;
				}

				if (decal->prev_decal_index != NONE)
				{
					decal_get(decal->prev_decal_index)->next_decal_index = decal->next_decal_index;
				}
				else
				{
					match_assert(THIS_FILE, 682, decal_globals->first_disconnected_decal_index==decal_index);
					decal_globals->first_disconnected_decal_index = decal->next_decal_index;
				}

				decal_reinsert(decal_index, location.cluster_index, decal->layer);
			}

#ifdef DEBUG
			decal_check(decal_index, FALSE);
#endif
			decal_index = next_decal_index;
		}
	}
}

void decals_disconnect_from_structure_bsp(void)
{
	match_assert(THIS_FILE, 713, global_decal_data);

	if (global_decal_data->valid)
	{
		short cluster_index;

		match_assert(THIS_FILE, 719, decal_globals);

		for (cluster_index = 0; cluster_index < MAXIMUM_CLUSTERS_PER_STRUCTURE; cluster_index++)
		{
			short layer;

			for (layer = 0; layer < NUMBER_OF_DECAL_LAYERS; layer++)
			{
				long first_decal_index = decal_get_first_decal_index(cluster_index, layer);
				long decal_index = first_decal_index;
				long loop_count = 0;

				while (decal_index != NONE)
				{
					struct decal_datum *decal = decal_get(decal_index);
					long next_decal_index = decal->next_decal_index;

#ifdef DEBUG
					if (loop_count++ > MAXIMUM_DECALS_PER_MAP)
					{
						error(_error_silent, "### ERROR decals: infinite loop -- tell Bernie!!");
						break;
					}

#endif
					match_assert(THIS_FILE, 746, decal->cluster_index==cluster_index);
					decal->cluster_index = NONE;

					if (decal->next_decal_index == NONE)
					{
						decal->next_decal_index = decal_globals->first_disconnected_decal_index;

						if (decal_globals->first_disconnected_decal_index != NONE)
						{
							decal_get(decal_globals->first_disconnected_decal_index)->prev_decal_index = decal_index;
						}

						decal_globals->first_disconnected_decal_index = first_decal_index;
						decal_set_first_decal_index(cluster_index, layer, NONE);
					}

					decal_index = next_decal_index;
				}
			}
		}
	}
}

void decals_update(void)
{
	if (global_decal_data->valid)
	{
		struct data_iterator iterator;

		data_iterator_new(&iterator, global_decal_data);

		while (data_iterator_next(&iterator))
		{
			decal_update(iterator.index);
		}
	}
}

void decals_delete_permanent_from_cluster(short cluster_index)
{
	match_assert(THIS_FILE, 887, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (global_decal_data->valid)
	{
		short layer;

		match_assert(THIS_FILE, 893, decal_globals);

		for (layer = 0; layer < NUMBER_OF_DECAL_LAYERS; layer++)
		{
			long decal_index;

			if (cluster_index == NONE)
			{
				if (!layer)
				{
					decal_index = decal_globals->first_disconnected_decal_index;
				}
				else
				{
					decal_index = NONE;
				}
			}
			else
			{
				decal_index = decal_get_first_decal_index(cluster_index, layer);
			}

			while (decal_index != NONE)
			{
				struct decal_datum *decal = decal_get(decal_index);
				long next_decal_index = decal->next_decal_index;

				match_assert(THIS_FILE, 920, decal->cluster_index==cluster_index);

				if (TEST_FLAG(decal->flags, _decal_permanent_bit))
				{
					SET_FLAG(decal->flags, _decal_permanent_bit, FALSE);
					decal_globals->permanent_count--;
				}

				match_assert(THIS_FILE, 927, !TEST_FLAG(decal->flags, _decal_locked_bit));
				rasterizer_decal_vertices_delete(decal_index);
				decal_index = next_decal_index;
			}
		}

		match_assert(THIS_FILE, 936, decal_globals->permanent_count>=0);
	}
}

void decal_delete(long decal_index)
{
	static boolean locked_warning_issued = FALSE;
	static boolean permanent_warning_issued = FALSE;
	struct decal_datum *decal = decal_get(decal_index);

	match_assert(THIS_FILE, 947, decal);

#ifdef DEBUG
	if (TEST_FLAG(decal->flags, _decal_locked_bit) && !locked_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting locked decal (#%d) -- tell Bernie!!", decal_index);
		locked_warning_issued = TRUE;
	}

	if (TEST_FLAG(decal->flags, _decal_permanent_bit) && !permanent_warning_issued)
	{
		error(_error_silent, "### ERROR decals: deleting permanent decal (#%d) -- tell Bernie!!", decal_index);
		permanent_warning_issued = TRUE;
	}
#endif

	if (decal->next_decal_index != NONE)
	{
		decal_get(decal->next_decal_index)->prev_decal_index = decal->prev_decal_index;
	}

	if (decal->prev_decal_index != NONE)
	{
		decal_get(decal->prev_decal_index)->next_decal_index = decal->next_decal_index;
	}
	else if (decal->cluster_index == NONE)
	{
		match_assert(THIS_FILE, 987, decal_globals->first_disconnected_decal_index==decal_index);
		decal_globals->first_disconnected_decal_index = decal->next_decal_index;
	}
	else
	{
		match_assert(THIS_FILE, 992, decal_get_first_decal_index(decal->cluster_index, decal->layer)==decal_index);
		decal_set_first_decal_index(decal->cluster_index, decal->layer, decal->next_decal_index);
	}

	datum_delete(global_decal_data, decal_index);
}

void decal_new(long definition_index, real_point3d const *origin, real_vector3d const *velocity, real radius_modifier, boolean permanent, short forced_sequence_index, struct decal_editor_geometry *editor_geometry)
{
	if (decals_enabled)
	{
		struct collision_result collision;
		unsigned long *local_random_seed_address = get_global_local_random_seed_address();
		unsigned long local_random_seed = 0;

		if (permanent)
		{
			match_assert(THIS_FILE, 1533, local_random_seed_address);
			match_assert(THIS_FILE, 1534, origin);

			local_random_seed = *local_random_seed_address;
			*local_random_seed_address = *(unsigned long *)&origin->x ^ *(unsigned long *)&origin->y ^ *(unsigned long *)&origin->z ^ DECAL_LOCAL_RANDOM_SEED_SALT;
		}

		collision_log_begin_user(THIS_FILE, 1550, _collision_user_decals);

		if (collision_test_vector(0x100061, origin, velocity, NONE, &collision))
		{
			if (collision.type == _collision_result_media)
			{
			}
			else if (collision.type == _collision_result_structure && !TEST_FLAG(decal_definition_get(definition_index)->flags, _decal_definition_water_effect_bit))
			{
				decal_new_from_collision(definition_index, &collision, velocity, radius_modifier, permanent, forced_sequence_index, editor_geometry);
			}
		}

		collision_log_end_user(THIS_FILE, 1586);

		if (permanent)
		{
			match_assert(THIS_FILE, 1590, local_random_seed_address);
			*local_random_seed_address = local_random_seed;
		}
	}
}
