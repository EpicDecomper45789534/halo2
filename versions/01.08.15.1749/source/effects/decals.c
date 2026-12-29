/* ---------- headers */

#include <math.h>
#include <stdio.h>
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_utilities.h"
#include "bitmaps/bitmaps_inlines.h"
#include "cache/xbox_texture_cache.h"
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "effects/decal_definitions.h"
#include "effects/decals.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/geometry.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "physics/bsp3d.h"
#include "physics/collision_bsp_definitions.h"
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
	MAXIMUM_DECAL_SURFACE_QUEUE_SIZE = 1024,
	MAXIMUM_DECAL_CLIP_VERTICES = 12,
	NUMBER_OF_VERTICES_PER_TRIANGLE = 3
};

enum
{
	NUMBER_OF_DECAL_TYPES = 4
};

enum
{
	_decal_definition_geometry_inherited_by_next_bit = 0,
	_decal_definition_interpolate_color_in_hsv_bit,
	_decal_definition_interpolate_color_hue_more_bit,
	_decal_definition_no_random_rotation_bit,
	_decal_definition_axis_aligned_bit = 5,
	_decal_definition_animation_loops_bit = 7,
	_decal_definition_preserve_aspect_bit = 8
};

#define DECAL_LOCAL_RANDOM_SEED_SALT 0xDEADC0DE

enum
{
	_decal_definition_water_effect_bit = 4
};

/* ---------- macros */

#define DEGREES_TO_RADIANS(degrees) ((degrees) * 0.017453292f)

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

struct decal_wrap_parameters
{
	real wrap_angle;
	real deviant_angle;
	real radius_scale;
	boolean wrap_deviant_surfaces;
};

struct decal_projection
{
	real_matrix4x3 basis;
	real_rectangle2d bounds;
	real_plane3d plane;
	short projection;
	boolean projection_sign;
	real_point2d points[4];
	real_vector2d axis0;
	real_vector2d axis1;
	real inverse_determinant;
};

struct decal_render_vertex
{
	real_point3d position;
	short texcoord_u;
	short texcoord_v;
};

/* ---------- prototypes */

static void decal_check(long decal_index, boolean layer_check);
static void decal_reinsert(long decal_index, short cluster_index, short layer);
static void decal_sprite_get_origin(struct decal_definition const *definition, real_point2d *origin, short sequence_index, short sprite_index);
static void decal_set_first_decal_index(short cluster_index, short layer, long decal_index);
static void decal_sprite_get_bounds(struct decal_definition const *definition, real_rectangle2d *sprite_bounds, short sequence_index, short sprite_index, real radius, real_rectangle2d *extent);
static long decal_insert(long vertices_index, short cluster_index, short layer, long next_decal_index, boolean permanent);
static void decal_projection_create(real_matrix4x3 const *basis, real_rectangle2d const *bounds, struct decal_projection *projection);
static void decal_clip_to_surface(struct decal_geometry *geometry, struct decal_projection const *projection, long surface_index, boolean wrap, real radius, short type, long *surface_queue, short *surface_queue_write_index, long *deviant_surface_list, short *deviant_surface_count);
void decal_update(long decal_index);

/* ---------- globals */

struct data_array *global_decal_data;
boolean debug_decals;
boolean decals_enabled = TRUE;

struct decal_wrap_parameters decal_wrap_parameters[NUMBER_OF_DECAL_TYPES] =
{
	{ 40.0f, 110.0f, 1.5f, TRUE },
	{ 40.0f, 110.0f, 1.5f, TRUE },
	{ 40.0f, 110.0f, 1.5f, TRUE },
	{ 10.0f, 10.0f, 1.5f, FALSE }
};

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

		match_assert(THIS_FILE, 189, cluster_index==decal->cluster_index);
		match_assert(THIS_FILE, 190, !layer_check || layer==decal->layer);
	}

	if (decal->next_decal_index != NONE)
	{
		short cluster_index = decal_get(decal->next_decal_index)->cluster_index;
		short layer = decal_get(decal->next_decal_index)->layer;

		match_assert(THIS_FILE, 198, cluster_index==decal->cluster_index);
		match_assert(THIS_FILE, 199, !layer_check || layer==decal->layer);
	}
}
#endif

static void decal_set_first_decal_index(short cluster_index, short layer, long decal_index)
{
	match_assert(THIS_FILE, 211, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 212, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	decal_globals->first_decal_indices[layer][cluster_index] = decal_index;
}

static void decal_sprite_get_origin(struct decal_definition const *definition, real_point2d *origin, short sequence_index, short sprite_index)
{
	struct bitmap_group *bitmap_group;
	struct bitmap_group_sequence *sequence;
	struct bitmap_group_sprite *sprite;

	match_assert(THIS_FILE, 230, definition);
	match_assert(THIS_FILE, 231, origin);

	bitmap_group = bitmap_group_get(*(long *)&definition->shader[0xE4 - 0x94]);
	sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, struct bitmap_group_sequence);
	sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, struct bitmap_group_sprite);

	origin->x = sprite->bounds.x0;
	origin->y = sprite->bounds.y0;
}

static void decal_sprite_get_bounds(struct decal_definition const *definition, real_rectangle2d *sprite_bounds, short sequence_index, short sprite_index, real radius, real_rectangle2d *extent)
{
	struct bitmap_group *bitmap_group;
	struct bitmap_group_sequence *sequence;
	struct bitmap_group_sprite *sprite;
	struct bitmap_data *bitmap;
	real scale;
	real width;
	real height;

	match_assert(THIS_FILE, 257, definition);
	match_assert(THIS_FILE, 258, sprite_bounds);
	match_assert(THIS_FILE, 259, extent);

	bitmap_group = bitmap_group_get(*(long *)&definition->shader[0xE4 - 0x94]);
	sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, struct bitmap_group_sequence);
	sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, struct bitmap_group_sprite);
	bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, struct bitmap_data);

	*sprite_bounds = sprite->bounds;

	scale = radius / definition->runtime_maximum_sprite_extent;
	width = bitmap->width * scale;
	height = bitmap->height * scale;

	extent->x0 = -sprite->registration_point.x * width;
	extent->x1 = (sprite->bounds.x1 - sprite->registration_point.x - sprite->bounds.x0) * width;
	extent->y0 = -sprite->registration_point.y * height;
	extent->y1 = (sprite->bounds.y1 - sprite->registration_point.y - sprite->bounds.y0) * height;
}

void decals_initialize(void)
{
	global_decal_data = game_state_data_new("decals", MAXIMUM_DECALS_PER_MAP, sizeof(struct decal_datum));
	match_assert(THIS_FILE, 579, global_decal_data);
	global_decal_data->identifier_zero_invalid = TRUE;
	decal_globals = (struct decal_globals *)game_state_malloc("decal globals", NULL, sizeof(struct decal_globals));
	match_assert(THIS_FILE, 582, decal_globals);
	rasterizer_decals_initialize();
#ifdef DEBUG
	decal_geometry.decal_vertex_count = 0;
	decal_geometry.decal_surface_count = 0;
#endif
}

void decals_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 596, global_decal_data);
	match_assert(THIS_FILE, 597, decal_globals);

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
	match_assert(THIS_FILE, 763, global_decal_data);
	match_assert(THIS_FILE, 764, decal_globals);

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

	match_assert(THIS_FILE, 787, global_decal_data);

	if (global_decal_data->valid)
	{
		struct data_iterator iterator;
		struct decal_datum *decal;

		match_assert(THIS_FILE, 794, decal_globals);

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
	match_assert(THIS_FILE, 992, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 993, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	return decal_globals->first_decal_indices[layer][cluster_index];
}


void render_debug_decals(void)
{
#ifdef DEBUG
	if (debug_decals)
	{
		short vertex_base = 0;
		short surface_index;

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
	}
#endif
}

void decal_update(long decal_index)
{
	static boolean locked_count_warning_issued = FALSE;
	struct decal_datum *decal = decal_get(decal_index);
	real elapsed_time = (real)(game_time_get() - decal->creation_time) * seconds_per_tick;
	struct decal_definition *definition;

	match_assert(THIS_FILE, 294, decal->definition_index!=NONE);
	definition = decal_definition_get(decal->definition_index);
	decal->intensity = UNSIGNED_CHAR_MAX;

	if (!TEST_FLAG(decal->flags, _decal_permanent_bit))
	{
		if (decal->lifetime == 0.0f || elapsed_time < decal->lifetime)
		{
			if (decal->lifetime > 0.0f && decal->decay_time > 0.0f && decal->lifetime - elapsed_time < decal->decay_time)
			{
				real f = (decal->lifetime - elapsed_time) / decal->decay_time;

				match_assert(THIS_FILE, 309, f>=0.0f && f<=1.0f);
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
			return;
		}
	}

	if (!decal->frames_remaining)
	{
		struct bitmap_group *bitmap_group = bitmap_group_get(*(long *)&definition->shader[0xE4 - 0x94]);

		if (bitmap_group->type == _bitmap_group_type_sprites)
		{
			struct bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, decal->sequence_index, struct bitmap_group_sequence);

			if (decal->sprite_index == sequence->sprites.count - 1)
			{
				if (TEST_FLAG(definition->flags, _decal_definition_animation_loops_bit))
				{
					decal->frames_remaining = (char)definition->animation_speed;
					decal->sprite_index = (char)definition->animation_loop_frame_index;
				}
				else
				{
					decal->frames_remaining = NONE;
				}
			}
			else
			{
				struct bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, decal->sprite_index + 1, struct bitmap_group_sprite);
				struct decal_render_vertex *vertices;
				real_point2d origin;
				real_point2d next_origin;
				short vertex_count;
				short vertex_index;
				long du;
				long dv;

				match_assert(THIS_FILE, 341, decal->sprite_index<sequence->sprites.count);
				decal_sprite_get_origin(definition, &origin, decal->sequence_index, decal->sprite_index);
				decal_sprite_get_origin(definition, &next_origin, decal->sequence_index, (short)(decal->sprite_index + 1));
				decal->bitmap_index = (char)sprite->bitmap_index;
				decal->sprite_index++;
				decal->frames_remaining = (char)definition->animation_speed;
				vertex_count = decal->quad_count * 4;
				vertices = (struct decal_render_vertex *)rasterizer_decal_vertices_lock(decal_index, vertex_count * sizeof(struct decal_render_vertex));
				du = fast_ftol((real)floor((next_origin.x - origin.x) * 32768.0f));
				dv = fast_ftol((real)floor((next_origin.y - origin.y) * 32768.0f));
				match_assert(THIS_FILE, 371, du>=-0x7fff && du<=0x7fff);
				match_assert(THIS_FILE, 372, dv>=-0x7fff && dv<=0x7fff);

				for (vertex_index = 0; vertex_index < vertex_count; vertex_index++)
				{
					match_assert(THIS_FILE, 377, vertices[vertex_index].texcoord_u<=0x7fff);
					match_assert(THIS_FILE, 378, vertices[vertex_index].texcoord_v<=0x7fff);
					vertices[vertex_index].texcoord_u += (short)du;
					vertices[vertex_index].texcoord_v += (short)dv;
					match_assert(THIS_FILE, 381, vertices[vertex_index].texcoord_u<=0x7fff);
					match_assert(THIS_FILE, 382, vertices[vertex_index].texcoord_v<=0x7fff);
				}

				rasterizer_decal_vertices_unlock();
			}
		}
	}
	else if (decal->frames_remaining > 0)
	{
		decal->frames_remaining--;
	}
	else
	{
		match_assert(THIS_FILE, 402, decal->frames_remaining==NONE);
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

static long decal_insert(long vertices_index, short cluster_index, short layer, long next_decal_index, boolean permanent)
{
	long decal_index = datum_new_at_index(global_decal_data, vertices_index);

	match_assert(THIS_FILE, 465, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);
	match_assert(THIS_FILE, 466, layer>=0 && layer<NUMBER_OF_DECAL_LAYERS);

	if (decal_index != NONE)
	{
		struct decal_datum *decal = decal_get(decal_index);

		if (permanent)
		{
			decal->flags = FLAG(_decal_permanent_bit);
			decal_globals->permanent_count++;
		}
		else if (local_random() * 100 < 10 * UNSIGNED_SHORT_MAX)
		{
			decal->flags = FLAG(_decal_locked_bit);

			if (++decal_globals->locked_count > 512)
			{
				struct data_iterator iterator;
				short tries;
#ifdef DEBUG
				static boolean locked_count_warning_issued = FALSE;
#endif

				data_iterator_new(&iterator, global_decal_data);

				tries = 0;

				while (decal_globals->locked_count > 256)
				{
					struct decal_datum *other = (struct decal_datum *)data_iterator_next(&iterator);

					if (other)
					{
						if (TEST_FLAG(other->flags, _decal_locked_bit) && local_random() * 100 >= 41 * UNSIGNED_SHORT_MAX && other->cluster_index == NONE)
						{
							SET_FLAG(other->flags, _decal_locked_bit, FALSE);
							decal_globals->locked_count--;
						}
					}
					else
					{
						data_iterator_new(&iterator, global_decal_data);
					}

					if (++tries >= 100)
					{
						error(_error_silent, "### ERROR decals: failed to unlock decals during insert -- tell Bernie!!");

						return NONE;
					}
				}

#ifdef DEBUG
				if (decal_globals->locked_count < 0 && !locked_count_warning_issued)
				{
					error(_error_silent, "### ERROR decals: locked count is invalid (#%d) -- tell Bernie!!", decal_globals->locked_count);
					locked_count_warning_issued = TRUE;
				}
#endif
			}
		}
		else
		{
			decal->flags = 0;
		}

		if (next_decal_index != NONE)
		{
			struct decal_datum *next = decal_get(next_decal_index);

			match_assert(THIS_FILE, 542, next->cluster_index==cluster_index);

			if (next->prev_decal_index != NONE)
			{
				decal_get(next->prev_decal_index)->next_decal_index = decal_index;
			}
			else
			{
				decal_set_first_decal_index(cluster_index, layer, decal_index);
			}

			next->prev_decal_index = decal_index;
			decal->prev_decal_index = decal_index;
			decal->layer = layer;
			decal->next_decal_index = next_decal_index;
			decal->cluster_index = cluster_index;
		}
		else
		{
			decal_reinsert(decal_index, cluster_index, layer);
		}
	}
	else
	{
		error(_error_silent, "### ERROR failed to insert decal");
	}

	return decal_index;
}

void decals_reconnect_to_structure_bsp(void)
{
	match_assert(THIS_FILE, 619, global_decal_data);

	if (global_decal_data->valid)
	{
		long decal_index;
		long loop_count = 0;

		match_assert(THIS_FILE, 627, decal_globals);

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
			match_assert(THIS_FILE, 646, decal->cluster_index==NONE);
			match_assert(THIS_FILE, 647, decal->layer>=0 && decal->layer<NUMBER_OF_DECAL_LAYERS);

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
					match_assert(THIS_FILE, 668, decal_globals->first_disconnected_decal_index==decal_index);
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
	match_assert(THIS_FILE, 699, global_decal_data);

	if (global_decal_data->valid)
	{
		short cluster_index;

		match_assert(THIS_FILE, 705, decal_globals);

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
					match_assert(THIS_FILE, 732, decal->cluster_index==cluster_index);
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
	match_assert(THIS_FILE, 873, cluster_index>=0 && cluster_index<MAXIMUM_CLUSTERS_PER_STRUCTURE);

	if (global_decal_data->valid)
	{
		short layer;

		match_assert(THIS_FILE, 879, decal_globals);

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

				match_assert(THIS_FILE, 906, decal->cluster_index==cluster_index);

				if (TEST_FLAG(decal->flags, _decal_permanent_bit))
				{
					SET_FLAG(decal->flags, _decal_permanent_bit, FALSE);
					decal_globals->permanent_count--;
				}

				match_assert(THIS_FILE, 913, !TEST_FLAG(decal->flags, _decal_locked_bit));
				rasterizer_decal_vertices_delete(decal_index);
				decal_index = next_decal_index;
			}
		}

		match_assert(THIS_FILE, 922, decal_globals->permanent_count>=0);
	}
}

void decal_delete(long decal_index)
{
	static boolean locked_warning_issued = FALSE;
	static boolean permanent_warning_issued = FALSE;
	struct decal_datum *decal = decal_get(decal_index);

	match_assert(THIS_FILE, 933, decal);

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
		match_assert(THIS_FILE, 973, decal_globals->first_disconnected_decal_index==decal_index);
		decal_globals->first_disconnected_decal_index = decal->next_decal_index;
	}
	else
	{
		match_assert(THIS_FILE, 978, decal_get_first_decal_index(decal->cluster_index, decal->layer)==decal_index);
		decal_set_first_decal_index(decal->cluster_index, decal->layer, decal->next_decal_index);
	}

	datum_delete(global_decal_data, decal_index);
}

static void decal_projection_create(real_matrix4x3 const *basis, real_rectangle2d const *bounds, struct decal_projection *projection)
{
	real_point3d point;

	match_assert(THIS_FILE, 1026, basis);
	match_assert(THIS_FILE, 1027, projection);

	projection->basis = *basis;
	projection->bounds = *bounds;
	plane3d_from_point_and_normal(&projection->plane, &basis->position, &basis->up);
	projection->projection = projection_from_vector3d(&projection->plane.n);
	projection->projection_sign = projection_sign_from_vector3d(&projection->plane.n, projection->projection);

	point.x = bounds->x0 * basis->forward.i + bounds->y0 * basis->left.i + basis->position.x;
	point.y = bounds->x0 * basis->forward.j + bounds->y0 * basis->left.j + basis->position.y;
	point.z = bounds->x0 * basis->forward.k + bounds->y0 * basis->left.k + basis->position.z;
	project_point3d(&point, projection->projection, projection->projection_sign, &projection->points[0]);

	point.x = bounds->x1 * basis->forward.i + bounds->y0 * basis->left.i + basis->position.x;
	point.y = bounds->x1 * basis->forward.j + bounds->y0 * basis->left.j + basis->position.y;
	point.z = bounds->x1 * basis->forward.k + bounds->y0 * basis->left.k + basis->position.z;
	project_point3d(&point, projection->projection, projection->projection_sign, &projection->points[1]);

	point.x = bounds->x1 * basis->forward.i + bounds->y1 * basis->left.i + basis->position.x;
	point.y = bounds->x1 * basis->forward.j + bounds->y1 * basis->left.j + basis->position.y;
	point.z = bounds->x1 * basis->forward.k + bounds->y1 * basis->left.k + basis->position.z;
	project_point3d(&point, projection->projection, projection->projection_sign, &projection->points[2]);

	point.x = bounds->x0 * basis->forward.i + bounds->y1 * basis->left.i + basis->position.x;
	point.y = bounds->x0 * basis->forward.j + bounds->y1 * basis->left.j + basis->position.y;
	point.z = bounds->x0 * basis->forward.k + bounds->y1 * basis->left.k + basis->position.z;
	project_point3d(&point, projection->projection, projection->projection_sign, &projection->points[3]);

	projection->axis0.i = projection->points[1].x - projection->points[0].x;
	projection->axis0.j = projection->points[1].y - projection->points[0].y;
	projection->axis1.i = projection->points[3].x - projection->points[0].x;
	projection->axis1.j = projection->points[3].y - projection->points[0].y;
	projection->inverse_determinant = 1.0f / (projection->axis1.j * projection->axis0.i - projection->axis0.j * projection->axis1.i);
}

static void decal_clip_to_surface(struct decal_geometry *geometry, struct decal_projection const *projection, long surface_index, boolean wrap, real radius, short type, long *surface_queue, short *surface_queue_write_index, long *deviant_surface_list, short *deviant_surface_count)
{
	static real_point2d clip_points[2][MAXIMUM_DECAL_CLIP_VERTICES];

	match_assert(THIS_FILE, 1133, type>=0 && type<NUMBER_OF_DECAL_TYPES);

	if (surface_index != NONE)
	{
		struct collision_bsp *collision_bsp = global_collision_bsp_get();
		struct collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, struct collision_surface);
		real_plane3d plane;
		short queue_write_index;
		short deviant_count;
		real angle;

		match_assert(THIS_FILE, 1146, projection);
		match_assert(THIS_FILE, 1147, geometry);

		if (wrap)
		{
			match_assert(THIS_FILE, 1151, surface_queue);
			match_assert(THIS_FILE, 1152, surface_queue_write_index && *surface_queue_write_index>=0 && *surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
			match_assert(THIS_FILE, 1153, deviant_surface_list);
			match_assert(THIS_FILE, 1154, deviant_surface_count && *deviant_surface_count>=0 && *deviant_surface_count<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

			queue_write_index = *surface_queue_write_index;
			deviant_count = *deviant_surface_count;
		}

		bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface->plane_designator, &plane);
		angle = angle_between_normals3d(&plane.n, &projection->plane.n);

		if (wrap && DEGREES_TO_RADIANS(decal_wrap_parameters[type].wrap_angle) < angle)
		{
			long edge_index = surface->first_edge_index;

			do
			{
				struct collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, struct collision_edge);
				boolean reverse = edge->surface_indices[1] == surface_index;
				struct collision_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[!reverse], struct collision_vertex);

				if (queue_write_index < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
				{
					struct collision_vertex *other_vertex = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[reverse], struct collision_vertex);
					real_vector3d vector;

					vector_from_points3d(&vertex->point, &other_vertex->point, &vector);

					if (fast_vector_intersects_sphere(&vertex->point, &vector, &projection->basis.position, radius * decal_wrap_parameters[type].radius_scale))
					{
						long adjacent_surface_index = edge->surface_indices[!reverse];
						short queue_index;

						for (queue_index = 0; adjacent_surface_index != NONE && queue_index < queue_write_index; queue_index++)
						{
							if (surface_queue[queue_index] == adjacent_surface_index)
							{
								adjacent_surface_index = NONE;
							}
						}

						if (adjacent_surface_index != NONE)
						{
							surface_queue[queue_write_index++] = adjacent_surface_index;
						}
					}
				}

				edge_index = edge->edge_indices[reverse];
			}
			while (edge_index != surface->first_edge_index);

			if (angle <= DEGREES_TO_RADIANS(decal_wrap_parameters[type].deviant_angle) && deviant_count < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
			{
				deviant_surface_list[deviant_count++] = surface_index;
			}
		}
		else
		{
			real_point2d const *points = projection->points;
			short count = 4;
			long edge_index = surface->first_edge_index;
			unsigned long clip_flags = 0;
			short edge_iteration = 0;
			real_point2d point0;
			real_point2d point1;

			do
			{
				struct collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, struct collision_edge);
				boolean reverse = edge->surface_indices[1] == surface_index;
				struct collision_vertex *vertex = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[!reverse], struct collision_vertex);
				real_point2d *clipped_points = clip_points[edge_iteration & 1];
				real_plane2d line;
				boolean clipped;

				if (edge_iteration == 0)
				{
					project_point3d(&TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[reverse], struct collision_vertex)->point, projection->projection, projection->projection_sign, &point0);
				}

				project_point3d(&vertex->point, projection->projection, projection->projection_sign, &point1);

				if (plane2d_from_points(&line, &point1, &point0))
				{
					count = convex_polygon2d_clip_to_plane(count, points, &line, MAXIMUM_DECAL_CLIP_VERTICES, clipped_points, &clip_flags, &clipped, 0.0f);

					if (wrap && clipped && queue_write_index < MAXIMUM_DECAL_SURFACE_QUEUE_SIZE)
					{
						struct collision_vertex *other_vertex = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[reverse], struct collision_vertex);
						real_vector3d vector;

						vector_from_points3d(&vertex->point, &other_vertex->point, &vector);

						if (fast_vector_intersects_sphere(&vertex->point, &vector, &projection->basis.position, radius * decal_wrap_parameters[type].radius_scale))
						{
							long adjacent_surface_index = edge->surface_indices[!reverse];
							short queue_index;

							for (queue_index = 0; adjacent_surface_index != NONE && queue_index < queue_write_index; queue_index++)
							{
								if (surface_queue[queue_index] == adjacent_surface_index)
								{
									adjacent_surface_index = NONE;
								}
							}

							if (adjacent_surface_index != NONE)
							{
								surface_queue[queue_write_index++] = adjacent_surface_index;
							}
						}
					}
				}
				else
				{
					count = 0;
				}

				edge_iteration++;
				point0 = point1;
				points = clipped_points;
				edge_index = edge->edge_indices[reverse];
			}
			while (edge_index != surface->first_edge_index && count > 0);

			if (count >= 3 && count <= MAXIMUM_TOTAL_VERTICES_PER_DECAL - geometry->decal_vertex_count && !(surface->flags & 0xB))
			{
				short point_index;

				match_assert(THIS_FILE, 1351, geometry->decal_surface_count<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

				geometry->decal_surface_indices[geometry->decal_surface_count] = surface_index;
				geometry->decal_surface_vertex_counts[geometry->decal_surface_count] = count;
				geometry->decal_surface_count++;

				for (point_index = 0; point_index < count; point_index++)
				{
					struct decal_vertex_internal *decal_vertex = &geometry->decal_vertices[geometry->decal_vertex_count];
					real dx = points[point_index].x - projection->points[0].x;
					real dy = points[point_index].y - projection->points[0].y;

					decal_vertex->texcoord.x = (dx * projection->axis1.j - dy * projection->axis1.i) * projection->inverse_determinant;
					decal_vertex->texcoord.y = -((dx * projection->axis0.j - dy * projection->axis0.i) * projection->inverse_determinant);
					decal_vertex->clipped = (clip_flags & (1 << point_index)) != 0;
					project_point2d(&points[point_index], &plane, projection->projection, projection->projection_sign, &decal_vertex->position);

					if (!(clip_flags & (1 << point_index)))
					{
						point_from_line3d(&decal_vertex->position, &plane.n, rasterizer_debug_options.zoffset, &decal_vertex->position);
					}

					geometry->decal_vertex_count++;
				}
			}
		}

		if (wrap)
		{
			*surface_queue_write_index = queue_write_index;
			*deviant_surface_count = deviant_count;
		}
	}
}

__inline long decal_texcoord_to_short(real coordinate)
{
	return fast_ftol((real)floor(PIN(coordinate * 32768.0f, 0.0f, 32766.0f) + 0.5f));
}

void decal_new_from_media_collision(long definition_index, struct collision_result *collision, real_vector3d const *velocity, real radius_modifier, boolean permanent, short forced_sequence_index, struct decal_editor_geometry *editor_geometry)
{
	boolean chained = FALSE;
	real_matrix4x3 basis;
	short sequence_index;
	short sprite_index;
	real radius;

	match_assert(THIS_FILE, 1585, collision);
	match_assert(THIS_FILE, 1586, velocity);
	match_assert(THIS_FILE, 1587, decals_enabled);
	match_assert(THIS_FILE, 1589, !editor_geometry);

	while (definition_index != NONE)
	{
		struct decal_definition *definition = decal_definition_get(definition_index);
		struct bitmap_group *bitmap_group = bitmap_group_get(*(long *)&definition->shader[0xE4 - 0x94]);
		struct decal_projection projection;
		real_rectangle2d extent;
		real_rectangle2d sprite_bounds;
		short sprite_bitmap_index;
		long vertices_index;

		if (!chained)
		{
			real_vector3d tangent;
			real_vector3d binormal;
			real cosine;
			real sine;

			if (TEST_FLAG(definition->flags, _decal_definition_no_random_rotation_bit) && dot_product3d(velocity, &collision->plane.n) < -0.0001f)
			{
				cosine = -1.0f;
				sine = 0.0f;

				if (TEST_FLAG(definition->flags, _decal_definition_axis_aligned_bit))
				{
					real_vector3d axis;
					short projection = projection_from_vector3d(velocity);
					real sign = projection_sign_from_vector3d(velocity, projection) ? 1.0f : -1.0f;

					switch (projection)
					{
					case 0:
						axis.i = sign;
						axis.j = 0.0f;
						axis.k = 0.0f;
						break;

					case 1:
						axis.i = 0.0f;
						axis.j = sign;
						axis.k = 0.0f;
						break;

					case 2:
						axis.i = 0.0f;
						axis.j = 0.0f;
						axis.k = sign;
						break;

					default:
						match_vassert(THIS_FILE, 1628, FALSE, "### ERROR unsupported projection dimension");
						break;
					}

					if (dot_product3d(&collision->plane.n, velocity) > 0.0f)
					{
						add_vectors3d(&axis, &collision->plane.n, &axis);
					}
					else
					{
						subtract_vectors3d(&axis, &collision->plane.n, &axis);
					}

					normalize3d(&axis);
					cross_product3d(&collision->plane.n, &axis, &tangent);
				}
				else
				{
					cross_product3d(&collision->plane.n, velocity, &tangent);
				}
			}
			else
			{
				real angle = real_local_random_range(0.0f, 2.0f * _pi);

				cosine = (real)cos(angle);
				sine = (real)sin(angle);
				perpendicular3d(&collision->plane.n, &tangent);
			}

			cross_product3d(&collision->plane.n, &tangent, &binormal);
			normalize3d(&tangent);
			normalize3d(&binormal);

			basis.forward.i = binormal.i * cosine - tangent.i * sine;
			basis.forward.j = binormal.j * cosine - tangent.j * sine;
			basis.forward.k = binormal.k * cosine - tangent.k * sine;
			basis.left.i = binormal.i * sine + tangent.i * cosine;
			basis.left.j = binormal.j * sine + tangent.j * cosine;
			basis.left.k = binormal.k * sine + tangent.k * cosine;
			basis.up = collision->plane.n;
			basis.position = collision->point;

			sequence_index = forced_sequence_index;

			if (sequence_index == NONE)
			{
				sequence_index = local_random_range(0, (short)bitmap_group->sequences.count - 1);
			}

			if (radius_modifier == 0.0f)
			{
				radius_modifier = 1.0f;
			}

			radius = real_local_random_range(definition->radius_lower_bounds, definition->radius_upper_bounds) * radius_modifier;
			sprite_index = 0;
		}

		if (bitmap_group->type == _bitmap_group_type_sprites)
		{
			decal_sprite_get_bounds(definition, &sprite_bounds, sequence_index, sprite_index, radius, &extent);
			sprite_bitmap_index = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, struct bitmap_group_sequence)->sprites, sprite_index, struct bitmap_group_sprite)->bitmap_index;
		}
		else
		{
			extent.x0 = -radius;
			extent.x1 = radius;
			extent.y0 = -radius;
			extent.y1 = radius;
			sprite_bounds.x0 = 0.0f;
			sprite_bounds.x1 = 1.0f;
			sprite_bounds.y0 = 0.0f;
			sprite_bounds.y1 = 1.0f;
			sprite_bitmap_index = 0;
		}

		decal_projection_create(&basis, &extent, &projection);
		vertices_index = rasterizer_decal_vertices_new(4 * sizeof(struct decal_render_vertex));

		if (vertices_index != NONE)
		{
			long decal_index = decal_insert(vertices_index, collision->location.cluster_index, definition->layer, NONE, permanent);

			if (decal_index != NONE)
			{
				struct decal_datum *decal = decal_get(decal_index);
				struct decal_render_vertex *vertices = (struct decal_render_vertex *)rasterizer_decal_vertices_lock(vertices_index, 4 * sizeof(struct decal_render_vertex));

				if (vertices)
				{
					short vertex_index;
					real_rgb_color color;
					real alpha;

					for (vertex_index = 0; vertex_index < 4; vertex_index++)
					{
						real dx = projection.points[vertex_index].x - projection.points[0].x;
						real dy = projection.points[vertex_index].y - projection.points[0].y;
						real s = (dx * projection.axis1.j - dy * projection.axis1.i) * projection.inverse_determinant;
						real t = -((dx * projection.axis0.j - dy * projection.axis0.i) * projection.inverse_determinant);
						real texture_u = sprite_bounds.x0 + (sprite_bounds.x1 - sprite_bounds.x0) * s;
						real texture_v;
						long compressed_u;
						long compressed_v;
						real_point3d point;

						texture_u = PIN(texture_u, 0.0f, 1.0f);
						texture_v = sprite_bounds.y0 + (sprite_bounds.y1 - sprite_bounds.y0) * t;
						texture_v = PIN(texture_v, 0.0f, 1.0f);
						compressed_u = decal_texcoord_to_short(texture_u);
						compressed_v = decal_texcoord_to_short(texture_v);

						match_assert(THIS_FILE, 1837, (compressed_u&0x8000)==0);
						match_assert(THIS_FILE, 1838, (compressed_v&0x8000)==0);

						vertices[vertex_index].texcoord_u = (short)compressed_u;
						vertices[vertex_index].texcoord_v = (short)compressed_v;
						project_point2d(&projection.points[vertex_index], &collision->plane, projection.projection, projection.projection_sign, &point);
						point_from_line3d(&point, &collision->plane.n, rasterizer_debug_options.zoffset, &vertices[vertex_index].position);
					}

					rasterizer_decal_vertices_unlock();

					decal->position = collision->point;
					decal->creation_time = game_time_get();
					decal->sequence_index = (char)sequence_index;
					decal->bitmap_index = (char)sprite_bitmap_index;
					decal->frames_remaining = (char)definition->animation_speed;
					decal->sprite_index = 0;
					decal->lifetime = real_local_random_range(definition->lifetime_lower_bounds, definition->lifetime_upper_bounds);
					decal->decay_time = real_local_random_range(definition->decay_time_lower_bounds, definition->decay_time_upper_bounds);
					decal->definition_index = definition_index;
					decal->quad_count = 1;

					alpha = real_local_random_range(definition->intensity_lower_bounds, definition->intensity_upper_bounds);
					rgb_colors_interpolate(&color, (definition->flags >> _decal_definition_interpolate_color_in_hsv_bit) & 3, &definition->color_lower_bounds, &definition->color_upper_bounds, real_local_random());
					decal->color = real_a_rgb_color_to_pixel32(alpha, &color);
					decal->intensity = UNSIGNED_CHAR_MAX;
				}
				else
				{
					rasterizer_decal_vertices_delete(vertices_index);
					return;
				}
			}
			else
			{
				rasterizer_decal_vertices_delete(vertices_index);
				return;
			}
		}
		else
		{
			return;
		}

		chained = TEST_FLAG(definition->flags, _decal_definition_geometry_inherited_by_next_bit);
		definition_index = definition->next_decal_in_chain.index;
	}
}

void decal_new_from_collision(long definition_index, struct collision_result *collision, real_vector3d const *velocity, real radius_modifier, boolean permanent, short forced_sequence_index, struct decal_editor_geometry *editor_geometry)
{
	struct collision_bsp *collision_bsp = global_collision_bsp_get();
	boolean chained = FALSE;
	real_matrix4x3 basis;
	short sequence_index;
	real radius;

	match_assert(THIS_FILE, 1962, collision);
	match_assert(THIS_FILE, 1963, velocity);
	match_assert(THIS_FILE, 1964, decals_enabled);
	match_assert(THIS_FILE, 1966, !editor_geometry);

	while (definition_index != NONE)
	{
		struct decal_definition *definition = decal_definition_get(definition_index);
		struct bitmap_group *bitmap_group = bitmap_group_get(*(long *)&definition->shader[0xE4 - 0x94]);
		struct decal_projection projection;
		real_rectangle2d extent;
		real_rectangle2d sprite_bounds;
		real_rectangle3d normal_bounds;
		short sprite_bitmap_index;
		short sprite_index;
		long surface_queue[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
		long deviant_surface_list[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
		short surface_queue_read_index;
		short surface_queue_write_index;
		short deviant_surface_count;

		if (!chained)
		{
			real_vector3d tangent;
			real_vector3d binormal;
			real cosine;
			real sine;

			if (TEST_FLAG(definition->flags, _decal_definition_no_random_rotation_bit) && dot_product3d(velocity, &collision->plane.n) < -0.0001f)
			{
				cosine = -1.0f;
				sine = 0.0f;

				if (TEST_FLAG(definition->flags, _decal_definition_axis_aligned_bit))
				{
					real_vector3d axis;
					short projection = projection_from_vector3d(velocity);
					real sign = projection_sign_from_vector3d(velocity, projection) ? 1.0f : -1.0f;

					switch (projection)
					{
					case 0:
						axis.i = sign;
						axis.j = 0.0f;
						axis.k = 0.0f;
						break;

					case 1:
						axis.i = 0.0f;
						axis.j = sign;
						axis.k = 0.0f;
						break;

					case 2:
						axis.i = 0.0f;
						axis.j = 0.0f;
						axis.k = sign;
						break;

					default:
						match_vassert(THIS_FILE, 2050, FALSE, "### ERROR unsupported projection dimension");
						break;
					}

					if (dot_product3d(&collision->plane.n, velocity) > 0.0f)
					{
						add_vectors3d(&axis, &collision->plane.n, &axis);
					}
					else
					{
						subtract_vectors3d(&axis, &collision->plane.n, &axis);
					}

					normalize3d(&axis);
					cross_product3d(&collision->plane.n, &axis, &tangent);
					cross_product3d(&collision->plane.n, &tangent, &binormal);

					if (magnitude_squared3d(&tangent) < 0.0001f || magnitude_squared3d(&binormal) < 0.0001f)
					{
						real_vector3d projected;

						scale_vector3d(&collision->plane.n, -dot_product3d(&collision->plane.n, velocity), &projected);
						add_vectors3d(&projected, velocity, &projected);

						{
							short projection = projection_from_vector3d(&projected);
							real sign = projection_sign_from_vector3d(&projected, projection) ? 1.0f : -1.0f;

							switch (projection)
							{
							case 0:
								axis.i = sign;
								axis.j = 0.0f;
								axis.k = 0.0f;
								break;

							case 1:
								axis.i = 0.0f;
								axis.j = sign;
								axis.k = 0.0f;
								break;

							case 2:
								axis.i = 0.0f;
								axis.j = 0.0f;
								axis.k = sign;
								break;

							default:
								match_vassert(THIS_FILE, 2120, FALSE, "### ERROR unsupported projection dimension");
								break;
							}
						}

						if (dot_product3d(&collision->plane.n, &axis) > 0.0f)
						{
							add_vectors3d(&axis, &collision->plane.n, &axis);
						}
						else
						{
							subtract_vectors3d(&axis, &collision->plane.n, &axis);
						}

						normalize3d(&axis);
						cross_product3d(&collision->plane.n, &axis, &tangent);
					}
				}
				else
				{
					cross_product3d(&collision->plane.n, velocity, &tangent);
				}
			}
			else
			{
				real angle = real_local_random_range(0.0f, 2.0f * _pi);

				cosine = (real)cos(angle);
				sine = (real)sin(angle);
				perpendicular3d(&collision->plane.n, &tangent);
			}

			cross_product3d(&collision->plane.n, &tangent, &binormal);
			normalize3d(&tangent);
			normalize3d(&binormal);

			basis.forward.i = binormal.i * cosine - tangent.i * sine;
			basis.forward.j = binormal.j * cosine - tangent.j * sine;
			basis.forward.k = binormal.k * cosine - tangent.k * sine;
			basis.left.i = binormal.i * sine + tangent.i * cosine;
			basis.left.j = binormal.j * sine + tangent.j * cosine;
			basis.left.k = binormal.k * sine + tangent.k * cosine;
			basis.up = collision->plane.n;
			basis.position = collision->point;

			sequence_index = forced_sequence_index;

			if (sequence_index == NONE)
			{
				sequence_index = local_random_range(0, (short)bitmap_group->sequences.count - 1);
			}

			if (radius_modifier == 0.0f)
			{
				radius_modifier = 1.0f;
			}

			radius = real_local_random_range(definition->radius_lower_bounds, definition->radius_upper_bounds) * radius_modifier;
		}

		sprite_index = 0;

		if (bitmap_group->type == _bitmap_group_type_sprites)
		{
			sprite_bitmap_index = TAG_BLOCK_GET_ELEMENT(&TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, struct bitmap_group_sequence)->sprites, sprite_index, struct bitmap_group_sprite)->bitmap_index;
			decal_sprite_get_bounds(definition, &sprite_bounds, sequence_index, sprite_index, radius, &extent);
		}
		else
		{
			real aspect_ratio = 1.0f;

			sprite_bitmap_index = 0;

			if (TEST_FLAG(definition->flags, _decal_definition_preserve_aspect_bit))
			{
				struct bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, 0, struct bitmap_data);

				aspect_ratio = (real)bitmap->height / bitmap->width;
			}

			extent.x0 = -radius;
			extent.x1 = radius;
			extent.y0 = -(aspect_ratio * radius);
			extent.y1 = aspect_ratio * radius;
			sprite_bounds.x0 = 0.0f;
			sprite_bounds.x1 = 1.0f;
			sprite_bounds.y0 = 0.0f;
			sprite_bounds.y1 = 1.0f;
		}

		if (!permanent && !_texture_cache_bitmap_get_hardware_format(TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite_bitmap_index, struct bitmap_data), FALSE, TRUE))
		{
			return;
		}

		decal_projection_create(&basis, &extent, &projection);

		normal_bounds.x0 = normal_bounds.x1 = basis.up.i;
		normal_bounds.y0 = normal_bounds.y1 = basis.up.j;
		normal_bounds.z0 = normal_bounds.z1 = basis.up.k;

		decal_geometry.decal_surface_count = 0;
		decal_geometry.decal_vertex_count = 0;
		surface_queue[0] = collision->surface_index;
		surface_queue_write_index = 1;
		surface_queue_read_index = 0;
		deviant_surface_count = 0;

		do
		{
			match_assert(THIS_FILE, 2233, surface_queue_read_index<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
			match_assert(THIS_FILE, 2234, surface_queue_write_index<=MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);

			decal_clip_to_surface(&decal_geometry, &projection, surface_queue[surface_queue_read_index++], TRUE, radius, definition->type, surface_queue, &surface_queue_write_index, deviant_surface_list, &deviant_surface_count);
		}
		while (surface_queue_read_index < surface_queue_write_index);

		if (decal_wrap_parameters[definition->type].wrap_deviant_surfaces && deviant_surface_count > 0)
		{
			short remaining_count = deviant_surface_count;

			do
			{
				long deviant_surface_bunch[MAXIMUM_DECAL_SURFACE_QUEUE_SIZE];
				short deviant_surface_bunch_size = 0;
				short deviant_index;

				for (deviant_index = 0; !deviant_surface_bunch_size && deviant_index < deviant_surface_count; deviant_index++)
				{
					long surface_index = deviant_surface_list[deviant_index];

					if (surface_index != NONE)
					{
						struct collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, surface_index, struct collision_surface);
						real_plane3d plane;
						real_plane3d closest_plane;
						real_point3d closest_point0;
						real_point3d closest_point1;
						real closest_near_distance;
						real closest_far_distance;
						long closest_surface_index = NONE;
						real_vector3d edge_vector;
						short other_index;
						short bunch_index;

						bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, surface->plane_designator, &plane);

						match_assert(THIS_FILE, 2279, deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
						deviant_surface_bunch[deviant_surface_bunch_size++] = surface_index;
						deviant_surface_list[deviant_index] = NONE;

						for (other_index = deviant_index + 1; other_index < deviant_surface_count; other_index++)
						{
							long other_surface_index = deviant_surface_list[other_index];

							if (other_surface_index != NONE)
							{
								struct collision_surface *other_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, other_surface_index, struct collision_surface);
								real_plane3d other_plane;

								bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, other_surface->plane_designator, &other_plane);

								if (angle_between_normals3d(&plane.n, &other_plane.n) <= DEGREES_TO_RADIANS(decal_wrap_parameters[definition->type].wrap_angle))
								{
									match_assert(THIS_FILE, 2302, deviant_surface_bunch_size<MAXIMUM_DECAL_SURFACE_QUEUE_SIZE);
									deviant_surface_bunch[deviant_surface_bunch_size++] = other_surface_index;
									deviant_surface_list[other_index] = NONE;
								}
							}
						}

						for (bunch_index = 0; bunch_index < deviant_surface_bunch_size; bunch_index++)
						{
							long bunch_surface_index = deviant_surface_bunch[bunch_index];
							struct collision_surface *bunch_surface = TAG_BLOCK_GET_ELEMENT(&collision_bsp->surfaces, bunch_surface_index, struct collision_surface);
							long edge_index = bunch_surface->first_edge_index;

							do
							{
								struct collision_edge *edge = TAG_BLOCK_GET_ELEMENT(&collision_bsp->edges, edge_index, struct collision_edge);
								boolean reverse = edge->surface_indices[1] == bunch_surface_index;
								struct collision_vertex *vertex0 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[!reverse], struct collision_vertex);
								struct collision_vertex *vertex1 = TAG_BLOCK_GET_ELEMENT(&collision_bsp->vertices, edge->vertex_indices[reverse], struct collision_vertex);
								real near_distance = (real)fabs(plane3d_distance_to_point(&projection.plane, &vertex0->point));
								real far_distance = (real)fabs(plane3d_distance_to_point(&projection.plane, &vertex1->point));

								if (near_distance > far_distance)
								{
									real swap = near_distance;

									near_distance = far_distance;
									far_distance = swap;
								}

								if (closest_surface_index == NONE || (near_distance <= closest_near_distance && far_distance <= closest_far_distance))
								{
									bsp3d_get_plane_from_designator(&collision_bsp->bsp3d, bunch_surface->plane_designator, &closest_plane);
									closest_near_distance = near_distance;
									closest_far_distance = far_distance;
									closest_point0 = vertex0->point;
									closest_point1 = vertex1->point;
									closest_surface_index = bunch_surface_index;
								}

								edge_index = edge->edge_indices[reverse];
							}
							while (edge_index != bunch_surface->first_edge_index);
						}

						match_assert(THIS_FILE, 2373, closest_surface_index!=NONE);

						vector_from_points3d(&closest_point0, &closest_point1, &edge_vector);

						{
							struct decal_projection wrapped_projection;

							if (normalize3d(&edge_vector) > 0.0f)
							{
								real sign = 1.0f;
								real wrap_angle;
								real_matrix4x3 rotation;
								real_matrix4x3 wrapped_basis;
								real_point3d position;

								if (!(triple_product3d(&closest_plane.n, &projection.plane.n, &edge_vector) < 0.0f))
								{
									sign = -1.0f;
								}

								wrap_angle = angle_between_normals3d(&closest_plane.n, &projection.plane.n) * sign;
								matrix4x3_rotation_from_axis_and_angle(&rotation, &edge_vector, (real)sin(wrap_angle), (real)cos(wrap_angle));

								position.x = basis.position.x - closest_point0.x;
								position.y = basis.position.y - closest_point0.y;
								position.z = basis.position.z - closest_point0.z;
								matrix4x3_transform_point(&rotation, &position, &position);
								matrix4x3_transform_normal(&rotation, &basis.forward, &wrapped_basis.forward);
								matrix4x3_transform_normal(&rotation, &basis.left, &wrapped_basis.left);
								matrix4x3_transform_normal(&rotation, &basis.up, &wrapped_basis.up);

								wrapped_basis.scale = 1.0f;
								wrapped_basis.position.x = position.x + closest_point0.x;
								wrapped_basis.position.y = position.y + closest_point0.y;
								wrapped_basis.position.z = position.z + closest_point0.z;
								decal_projection_create(&wrapped_basis, &extent, &wrapped_projection);

								normal_bounds.x0 = MIN(normal_bounds.x0, wrapped_basis.up.i);
								normal_bounds.x1 = MAX(normal_bounds.x1, wrapped_basis.up.i);
								normal_bounds.y0 = MIN(normal_bounds.y0, wrapped_basis.up.j);
								normal_bounds.y1 = MAX(normal_bounds.y1, wrapped_basis.up.j);
								normal_bounds.z0 = MIN(normal_bounds.z0, wrapped_basis.up.k);
								normal_bounds.z1 = MAX(normal_bounds.z1, wrapped_basis.up.k);
							}
							else
							{
								error(_error_silent, "### ERROR: decals: failed to wrap decal around edge -- tell Bernie!!");
								wrapped_projection = projection;
							}

							for (bunch_index = 0; bunch_index < deviant_surface_bunch_size; bunch_index++)
							{
								decal_clip_to_surface(&decal_geometry, &wrapped_projection, deviant_surface_bunch[bunch_index], FALSE, radius, definition->type, NULL, NULL, NULL, NULL);
							}
						}
					}
				}

				remaining_count -= deviant_surface_bunch_size;
			}
			while (remaining_count > 0);
		}

		if (decal_geometry.decal_surface_count > 0 && decal_geometry.decal_vertex_count > 0)
		{
			real_vector3d offset = { 0.0f, 0.0f, 0.0f };
			short decal_quad_count = 0;
			short decal_surface_index;
			long vertices_size;
			long vertices_index;

			if (normal_bounds.x1 - normal_bounds.x0 <= 0.5f && normal_bounds.y1 - normal_bounds.y0 <= 0.5f && normal_bounds.z1 - normal_bounds.z0 <= 0.5f)
			{
				offset.i = normal_bounds.x0 + normal_bounds.x1;
				offset.j = normal_bounds.y0 + normal_bounds.y1;
				offset.k = normal_bounds.z0 + normal_bounds.z1;
				normalize3d(&offset);
				scale_vector3d(&offset, rasterizer_debug_options.zoffset, &offset);
			}

			for (decal_surface_index = 0; decal_surface_index < decal_geometry.decal_surface_count; decal_surface_index++)
			{
				match_assert(THIS_FILE, 2530, decal_geometry.decal_surface_vertex_counts[decal_surface_index]>=NUMBER_OF_VERTICES_PER_TRIANGLE);
				decal_quad_count += (decal_geometry.decal_surface_vertex_counts[decal_surface_index] - 1) / 2;
			}

			vertices_size = decal_quad_count * 4 * sizeof(struct decal_render_vertex);
			vertices_index = rasterizer_decal_vertices_new(vertices_size);

			if (vertices_index != NONE)
			{
				long decal_index = decal_insert(vertices_index, collision->location.cluster_index, definition->layer, NONE, permanent);

				if (decal_index != NONE)
				{
					struct decal_datum *decal = decal_get(decal_index);
					struct decal_render_vertex *vertices = (struct decal_render_vertex *)rasterizer_decal_vertices_lock(vertices_index, vertices_size);

					if (vertices)
					{
						struct decal_render_vertex surface_vertices[MAXIMUM_TOTAL_VERTICES_PER_DECAL];
						short vertex_index;
						short vertex_base = 0;
						short quad_index = 0;
						real_rgb_color color;
						real alpha;

						for (vertex_index = 0; vertex_index < decal_geometry.decal_vertex_count; vertex_index++)
						{
							struct decal_vertex_internal *decal_vertex = &decal_geometry.decal_vertices[vertex_index];
							real texture_u = sprite_bounds.x0 + (sprite_bounds.x1 - sprite_bounds.x0) * decal_vertex->texcoord.x;
							real texture_v;
							long u;
							long v;

							texture_u = PIN(texture_u, 0.0f, 1.0f);
							texture_v = sprite_bounds.y0 + (sprite_bounds.y1 - sprite_bounds.y0) * decal_vertex->texcoord.y;
							texture_v = PIN(texture_v, 0.0f, 1.0f);
							u = decal_texcoord_to_short(texture_u);
							v = decal_texcoord_to_short(texture_v);

							match_assert(THIS_FILE, 2576, (u&0x8000)==0 && (v&0x8000)==0);

							surface_vertices[vertex_index].texcoord_u = (short)u;
							surface_vertices[vertex_index].texcoord_v = (short)v;
							surface_vertices[vertex_index].position.x = offset.i + decal_vertex->position.x;
							surface_vertices[vertex_index].position.y = offset.j + decal_vertex->position.y;
							surface_vertices[vertex_index].position.z = offset.k + decal_vertex->position.z;
						}

						decal->position = collision->point;
						decal->creation_time = game_time_get();
						decal->bitmap_index = (char)sprite_bitmap_index;
						decal->sequence_index = (char)sequence_index;
						decal->frames_remaining = (char)definition->animation_speed;
						decal->sprite_index = 0;
						decal->lifetime = real_local_random_range(definition->lifetime_lower_bounds, definition->lifetime_upper_bounds);
						decal->decay_time = real_local_random_range(definition->decay_time_lower_bounds, definition->decay_time_upper_bounds);
						decal->definition_index = definition_index;
						decal->quad_count = decal_quad_count;

						alpha = real_local_random_range(definition->intensity_lower_bounds, definition->intensity_upper_bounds);
						rgb_colors_interpolate(&color, (definition->flags >> _decal_definition_interpolate_color_in_hsv_bit) & 3, &definition->color_lower_bounds, &definition->color_upper_bounds, real_local_random_range(0.0f, 1.0f));
						decal->color = real_a_rgb_color_to_pixel32(alpha, &color);
						decal->intensity = UNSIGNED_CHAR_MAX;

						for (decal_surface_index = 0; decal_surface_index < decal_geometry.decal_surface_count; decal_surface_index++)
						{
							short decal_surface_vertex_count = decal_geometry.decal_surface_vertex_counts[decal_surface_index];
							short decal_surface_vertex_index;

							match_assert(THIS_FILE, 2622, decal_surface_vertex_count>=NUMBER_OF_VERTICES_PER_TRIANGLE);

							for (decal_surface_vertex_index = 1; decal_surface_vertex_index + 1 < decal_surface_vertex_count; decal_surface_vertex_index += 2)
							{
								match_assert(THIS_FILE, 2626, decal_surface_vertex_index+1<decal_surface_vertex_count);

								vertices[0] = surface_vertices[vertex_base];
								vertices[1] = surface_vertices[vertex_base + decal_surface_vertex_index];
								vertices[2] = surface_vertices[vertex_base + decal_surface_vertex_index + 1];
								vertices[3] = surface_vertices[decal_surface_vertex_index + 2 < decal_surface_vertex_count ? vertex_base + decal_surface_vertex_index + 2 : vertex_base];
								vertices += 4;
								quad_index++;
							}

							vertex_base += decal_surface_vertex_count;
						}

						match_assert(THIS_FILE, 2642, quad_index==decal_quad_count);
						rasterizer_decal_vertices_unlock();
					}
					else
					{
						rasterizer_decal_vertices_delete(vertices_index);

						if (debug_decals)
						{
							error(_error_silent, "### WTF decals: failed to lock vertices");
						}

						return;
					}
				}
				else
				{
					rasterizer_decal_vertices_delete(vertices_index);

					if (debug_decals)
					{
						error(_error_silent, "### WTF decals: failed to insert decal (locked=%d, permanent=%d)", decal_globals->locked_count, decal_globals->permanent_count);
					}

					return;
				}
			}
			else
			{
				if (debug_decals)
				{
					error(_error_silent, "### WTF decals: failed to allocate vertices (locked=%d, permanent=%d)", decal_globals->locked_count, decal_globals->permanent_count);
				}

				return;
			}
		}
		else
		{
			return;
		}

		chained = TEST_FLAG(definition->flags, _decal_definition_geometry_inherited_by_next_bit);
		definition_index = definition->next_decal_in_chain.index;
	}
}

void decal_new(long definition_index, real_point3d const *origin, real_vector3d const *velocity, real radius_modifier, boolean permanent, short forced_sequence_index, struct decal_editor_geometry *editor_geometry)
{
	if (decals_enabled)
	{
		struct collision_result collision;

		global_current_collision_user = _collision_user_decals;

		if (collision_test_vector(0x80031, origin, velocity, NONE, &collision))
		{
			if (collision.type == _collision_result_media)
			{
				if (TEST_FLAG(decal_definition_get(definition_index)->flags, _decal_definition_water_effect_bit))
				{
					decal_new_from_media_collision(definition_index, &collision, velocity, radius_modifier, permanent, forced_sequence_index, editor_geometry);
				}
			}
			else if (collision.type == _collision_result_structure && !TEST_FLAG(decal_definition_get(definition_index)->flags, _decal_definition_water_effect_bit))
			{
				decal_new_from_collision(definition_index, &collision, velocity, radius_modifier, permanent, forced_sequence_index, editor_geometry);
			}
		}

		global_current_collision_user = _collision_user_unknown;
	}
}
