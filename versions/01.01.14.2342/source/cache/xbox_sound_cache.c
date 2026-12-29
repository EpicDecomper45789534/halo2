/*
XBOX_SOUND_CACHE.C
*/

/* ---------- headers */

#include <stdio.h>
#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/errors.h"
#include "cache/cache_files_windows.h"
#include "cseries/cseries_windows.h"
#include "cache/physical_memory_map.h"
#include "cache/xbox_sound_cache.h"
#include "interface/terminal.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/lruv_cache.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\halo\\SOURCE\\cache\\xbox_sound_cache.c"

enum
{
	MAXIMUM_CACHED_SOUNDS = 0x200,

	SOUND_CACHE_PAGE_SIZE_BITS = 12,
	SOUND_CACHE_PAGE_COUNT = 0x400,

	SOUND_CACHE_STAB_INTERVAL_MILLISECONDS = 10000,

	SOUND_CACHE_DEBUG_PAGE_COUNT = 640,
	NUMBER_OF_PAGE_USAGE_BITS = 4
};

/* ---------- types */

struct cached_sound_datum
{
	short identifier;
	boolean available;
	boolean used;
	byte software_reference_count;
	byte hardware_reference_count;
	struct sound_permutation *sound;
};

/* ---------- prototypes */

static boolean sound_cache_locked_block_proc(long block_index);
static void sound_cache_delete_block_proc(long block_index);
static char const *cache_block_get_sound_permutation_name(long block_index);
static void sound_cache_start_loading_sound(struct sound_permutation *sound);
static void render_inverse_transform_screen_point(real_point2d const *screen_point, real_point3d *world_point, real_vector3d *view_vector);

void scenario_debug_to_file(FILE *file);

/* ---------- globals */

boolean debug_sound_cache;
short assertion_count;
boolean debug_sound_reference_counts;

static struct
{
	struct data_array *cache_sounds;
	void *base_address;
	struct lruv_cache *cache;
} xbox_sound_cache_globals;

/* ---------- public code */

void sound_cache_delete(
	void)
{
	data_dispose(xbox_sound_cache_globals.cache_sounds);
	lruv_delete(xbox_sound_cache_globals.cache);
	xbox_sound_cache_globals.base_address = NULL;

	return;
}

void sound_cache_open(
	void)
{
	data_make_valid(xbox_sound_cache_globals.cache_sounds);

	return;
}

void sound_cache_idle(
	void)
{
	lruv_idle(xbox_sound_cache_globals.cache);
	match_vassert(THIS_FILE, 148, assertion_count==0, "hardware sound reference count failure.");

	return;
}

void sound_cache_sound_new(
	long tag_index,
	struct sound_permutation *sound)
{
	match_assert(THIS_FILE, 158, sound->cache_base_address==NULL);

	sound->cache_block_index = NONE;
	sound->cache_base_address = NULL;
	sound->cache_tag_index = tag_index;

	return;
}

void sound_cache_sound_delete(
	struct sound_permutation *sound)
{
	if (sound->cache_block_index != NONE)
	{
		match_vassert(THIS_FILE, 173,
			!DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum)->software_reference_count,
			csprintf(temporary, "tried to delete sound %s(%s) from the cache while it was playing (soft).",
				tag_get_name(DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum)->sound->runtime_tag_index),
				DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum)->sound));
		match_vassert(THIS_FILE, 174,
			!DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum)->hardware_reference_count,
			csprintf(temporary, "tried to delete sound %s(%s) from the cache while it was playing (hard).",
				tag_get_name(DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum)->sound->runtime_tag_index),
				DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum)->sound));

		lruv_block_delete(xbox_sound_cache_globals.cache, sound->cache_block_index);
		sound->cache_block_index = NONE;
		sound->cache_base_address = NULL;
	}

	return;
}

void sound_cache_sound_finished(
	struct sound_permutation *sound)
{
	struct cached_sound_datum *cache_sound = DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum);

	if (debug_sound_reference_counts)
	{
		error(_error_silent, "--- finish %d %s", cache_sound->software_reference_count, cache_sound->sound);
	}

	match_assert(THIS_FILE, 263, cache_sound->software_reference_count);
	cache_sound->software_reference_count--;

	return;
}

void sound_cache_sound_hardware_lock(
	struct sound_permutation *sound)
{
	struct cached_sound_datum *cache_sound = DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum);

	if (cache_sound->hardware_reference_count < UNSIGNED_CHAR_MAX)
	{
		cache_sound->hardware_reference_count++;
	}
	else
	{
		assertion_count++;
	}

	return;
}

void sound_cache_sound_hardware_unlock(
	struct sound_permutation *sound)
{
	struct cached_sound_datum *cache_sound = DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum);

	if (cache_sound->hardware_reference_count)
	{
		cache_sound->hardware_reference_count--;
	}
	else
	{
		assertion_count++;
	}

	return;
}

void sound_cache_new(
	void)
{
	xbox_sound_cache_globals.cache_sounds = data_new("xbox sound", MAXIMUM_CACHED_SOUNDS, sizeof(struct cached_sound_datum));
	match_assert(THIS_FILE, 69, xbox_sound_cache_globals.cache_sounds);

	xbox_sound_cache_globals.cache = lruv_new("xbox sound cache", SOUND_CACHE_PAGE_COUNT, SOUND_CACHE_PAGE_SIZE_BITS,
		MAXIMUM_CACHED_SOUNDS, sound_cache_delete_block_proc, sound_cache_locked_block_proc);
	match_assert(THIS_FILE, 73, xbox_sound_cache_globals.cache);

	xbox_sound_cache_globals.base_address = physical_memory_get_sound_cache_base_address();
	match_assert(THIS_FILE, 76, xbox_sound_cache_globals.base_address);

	return;
}

void sound_cache_flush(
	void)
{
	struct data_iterator iterator;
	struct cached_sound_datum *cache_sound;

	data_iterator_new(&iterator, xbox_sound_cache_globals.cache_sounds);
	while ((cache_sound = (struct cached_sound_datum *)data_iterator_next(&iterator)) != NULL)
	{
		if (!cache_sound->software_reference_count && !cache_sound->hardware_reference_count)
		{
			sound_cache_sound_delete(cache_sound->sound);
		}
	}

	return;
}

void sound_cache_close(
	void)
{
	struct data_iterator iterator;
	struct cached_sound_datum *cache_sound;

	data_iterator_new(&iterator, xbox_sound_cache_globals.cache_sounds);
	while ((cache_sound = (struct cached_sound_datum *)data_iterator_next(&iterator)) != NULL)
	{
		sound_cache_sound_delete(cache_sound->sound);
	}
	data_make_invalid(xbox_sound_cache_globals.cache_sounds);

	return;
}

boolean _sound_cache_sound_request(
	struct sound_permutation *sound,
	boolean block,
	boolean load,
	boolean reference)
{
	boolean result = FALSE;

	match_assert(THIS_FILE, 194, load || !block);
	match_assert(THIS_FILE, 196, load || !reference);
	match_assert(THIS_FILE, 198, sound->cache_tag_index!=0);

	if (sound->cache_block_index == NONE && load)
	{
		sound_cache_start_loading_sound(sound);
	}

	if (sound->cache_block_index != NONE)
	{
		lruv_block_touch(xbox_sound_cache_globals.cache, sound->cache_block_index);

		do
		{
			struct cached_sound_datum *cache_sound = DATUM_GET(xbox_sound_cache_globals.cache_sounds, sound->cache_block_index, struct cached_sound_datum);

			if (cache_sound->available)
			{
				if (!cache_sound->used)
				{
					cache_sound->used = TRUE;
					cache_sound->software_reference_count = 0;
					cache_sound->hardware_reference_count = 0;
				}

				if (reference)
				{
					if (debug_sound_reference_counts)
					{
						error(_error_silent, "--- request %d %s", cache_sound->software_reference_count, cache_sound->sound);
					}

					match_assert(THIS_FILE, 236, cache_sound->software_reference_count<UNSIGNED_CHAR_MAX);
					cache_sound->software_reference_count++;
				}

				result = TRUE;
			}
			else
			{
				SwitchToThread();
			}
		} while (!result && block);
	}

	return result;
}

/* ---------- private code */

static boolean sound_cache_locked_block_proc(
	long block_index)
{
	struct cached_sound_datum *cache_sound = DATUM_GET(xbox_sound_cache_globals.cache_sounds, block_index, struct cached_sound_datum);

	return !cache_sound->available || cache_sound->software_reference_count || cache_sound->hardware_reference_count;
}

static void sound_cache_delete_block_proc(
	long block_index)
{
	struct cached_sound_datum *cache_sound = DATUM_GET(xbox_sound_cache_globals.cache_sounds, block_index, struct cached_sound_datum);

	match_vassert(THIS_FILE, 321, !cache_sound->software_reference_count && !cache_sound->hardware_reference_count,
		csprintf(temporary, "tried to delete sound %s(%s) from the cache while it was playing.",
			tag_get_name(cache_sound->sound->runtime_tag_index), cache_sound->sound));
	match_assert(THIS_FILE, 324, cache_sound->sound->cache_block_index==block_index);

	cache_sound->sound->cache_block_index = NONE;
	cache_sound->sound->cache_base_address = NULL;
	datum_delete(xbox_sound_cache_globals.cache_sounds, block_index);

	return;
}

static char const *cache_block_get_sound_permutation_name(
	long block_index)
{
	static char name[256];
	struct cached_sound_datum *cache_sound = DATUM_GET(xbox_sound_cache_globals.cache_sounds, block_index, struct cached_sound_datum);

	sprintf(name, "%s (%s)", tag_get_name(cache_sound->sound->runtime_tag_index), cache_sound->sound);

	return name;
}

static void sound_cache_start_loading_sound(
	struct sound_permutation *sound)
{
	long cache_block_index = lruv_block_new(xbox_sound_cache_globals.cache, sound->samples.size);

	if (cache_block_index != NONE)
	{
		byte *base_address = (byte *)xbox_sound_cache_globals.base_address
			+ lruv_block_get_address(xbox_sound_cache_globals.cache, cache_block_index);
		long new_cache_sound_index = datum_new_at_index(xbox_sound_cache_globals.cache_sounds, cache_block_index);
		struct cached_sound_datum *cache_sound = DATUM_GET(xbox_sound_cache_globals.cache_sounds, cache_block_index, struct cached_sound_datum);

		match_assert(THIS_FILE, 368, new_cache_sound_index==cache_block_index);

		sound->cache_block_index = cache_block_index;
		sound->cache_base_address = base_address;
		cache_sound->sound = sound;
		cache_file_read(sound->cache_tag_index, sound->samples.file_offset, sound->samples.size, base_address,
			&cache_sound->available, FALSE);
	}
	else
	{
		static unsigned long last_stab_time;

		if (system_milliseconds() - last_stab_time > SOUND_CACHE_STAB_INTERVAL_MILLISECONDS)
		{
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
			error(_error_silent, "SOUND CACHE BLOWN!!!! double-click \"GETSTABBED.BAT\" on your PC now!!!");
			terminal_printf(global_real_argb_purple, "!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
			lruv_debug_to_file("d:\\stabbed.txt", (char const *)sound, sound->samples.size,
				xbox_sound_cache_globals.cache, scenario_debug_to_file, cache_block_get_sound_permutation_name);
			last_stab_time = system_milliseconds();
		}
	}

	return;
}

static void render_inverse_transform_screen_point(
	real_point2d const *screen_point,
	real_point3d *world_point,
	real_vector3d *view_vector)
{
	real u = screen_point->x * (1.0f / 640);
	real v = 1.0f - screen_point->y * (1.0f / 480);
	real_vector3d u_axis;
	real_vector3d v_axis;
	real_point3d point;

	add_vectors3d((real_vector3d const *)&render.frustum.world_vertices[4], global_zero_vector3d, (real_vector3d *)world_point);
	vector_from_points3d(&render.frustum.world_vertices[0], &render.frustum.world_vertices[1], &u_axis);
	vector_from_points3d(&render.frustum.world_vertices[0], &render.frustum.world_vertices[2], &v_axis);
	point_from_line3d(&render.frustum.world_vertices[0], &u_axis, u, &point);
	point_from_line3d(&point, &v_axis, v, &point);
	vector_from_points3d(world_point, &point, view_vector);

	return;
}

void sound_cache_debug_render(
	void)
{
	if (debug_sound_cache)
	{
		real_argb_color const *colors[NUMBER_OF_PAGE_USAGE_BITS] =
		{
			global_real_argb_red,
			global_real_argb_green,
			global_real_argb_blue,
			global_real_argb_yellow
		};
		byte page_usage[SOUND_CACHE_PAGE_COUNT];
		long page_index;

		lruv_cache_get_page_usage(xbox_sound_cache_globals.cache, page_usage);
		for (page_index = 0; page_index < SOUND_CACHE_DEBUG_PAGE_COUNT; page_index++)
		{
			long row;

			for (row = 0; row < NUMBER_OF_PAGE_USAGE_BITS; row++)
			{
				if (page_usage[(short)page_index] & FLAG(row))
				{
					real_point2d screen_points[2];
					real_point3d world_points[2];
					short i;

					set_real_point2d(&screen_points[0], (real)(page_index % 640), (real)((page_index / 640 * NUMBER_OF_PAGE_USAGE_BITS + row) * 10));
					set_real_point2d(&screen_points[1], (real)(page_index % 640), (real)(((page_index / 640 * NUMBER_OF_PAGE_USAGE_BITS + row) * 10) + 10));

					for (i = 0; i < 2; i++)
					{
						real_vector3d view_vector;

						render_inverse_transform_screen_point(&screen_points[i], &world_points[i], &view_vector);
						point_from_line3d(&world_points[i], &view_vector, (render.camera.z_near + 0.001f) / dot_product3d(&view_vector, &render.camera.forward), &world_points[i]);
					}
					render_debug_line(TRUE, &world_points[0], &world_points[1], colors[row]);
				}
			}
		}
	}

	return;
}
