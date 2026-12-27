#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_creatures.h"
#include "ai/ai_flocks.h"
#include "ai/ai_scenario_definitions.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/players.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "render/render_debug.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\ai_flocks.cpp"

enum
{
	k_maximum_flocks_per_map = 10,
	k_flock_danger_duration_seconds = 3,
	k_flock_inactive_erase_seconds = 3
};

/* ---------- macros */

#define FLOCK_GET(flock_index) (DATUM_GET(flocks_data, (flock_index), flock_datum))
#define BOID_STATE_GET(creature_index, creature_ptr) \
	(((creature_ptr)->creature.ai_state_type == _ai_creature_state_flock) \
		? (::boid_state *)OBJECT_HEADER_BLOCK_GET((creature_index), (creature_ptr), &(creature_ptr)->creature.ai_state_storage) \
		: NULL)

/* ---------- types */

struct boid_state
{
	long flock_index;
	short sink_index;
	long next_boid_index;
	bool erase;
	bool moving;
	bool active;
	short inactive_ticks;
	short danger_ticks;
	long danger_object;
	s_perlin_state perlin;
};

struct flock_iterator
{
	c_data_iterator<flock_datum> iterator;
	long index;
};

struct flock_boid_iterator
{
	long next_boid_index;
	long boid_index;
};

/* ---------- prototypes */

void flock_update(long flock_index);
bool flock_remove_creature(long flock_index, long creature_index);
void flock_iterator_new(flock_iterator *iterator);
flock_datum *flock_iterator_next(flock_iterator *iterator);
void flock_boid_iterator_new(long flock_index, flock_boid_iterator *iterator);
creature_datum *flock_boid_iterator_next(flock_boid_iterator *iterator);

/* ---------- globals */

s_data_array *flocks_data;

static real const k_max_accumulation = 3.0f;
static real debug_flock_radius_scale = 1.0f;

/* ---------- code */

void flocks_initialize(void)
{
	flocks_data = data_new("flocks", k_maximum_flocks_per_map, sizeof(flock_datum), 0, THIS_FILE, 228, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 229, flocks_data);
}

void flocks_dispose_from_old_map(void)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		flock_boid_iterator boid_iterator;
		creature_datum *creature;
		flock_boid_iterator_new(iterator.index, &boid_iterator);
		while ((creature = flock_boid_iterator_next(&boid_iterator)) != NULL)
		{
			struct boid_state *boid_state = BOID_STATE_GET(boid_iterator.boid_index, creature);
			if (boid_state != NULL)
			{
				boid_state->flock_index = NONE;
			}
			object_delete(boid_iterator.boid_index);
		}
	}
	data_make_invalid(flocks_data);
}

void flocks_dispose_from_old_structure_bsp(void)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		flock_boid_iterator boid_iterator;
		creature_datum *creature;
		flock_boid_iterator_new(iterator.index, &boid_iterator);
		while ((creature = flock_boid_iterator_next(&boid_iterator)) != NULL)
		{
			struct boid_state *boid_state = BOID_STATE_GET(boid_iterator.boid_index, creature);
			if (boid_state != NULL)
			{
				boid_state->flock_index = NONE;
			}
			object_delete(boid_iterator.boid_index);
		}
		datum_delete(flocks_data, iterator.index);
	}
}

bool flock_remove_creature(long flock_index, long creature_index)
{
	bool result = false;
	flock_datum *flock = FLOCK_GET(flock_index);
	long *current_index = &flock->first_boid_index;
	while (*current_index != NONE)
	{
		creature_datum *creature = creature_get(*current_index);
		struct boid_state *boid_state = BOID_STATE_GET(*current_index, creature);
		match_assert(THIS_FILE, 560, boid_state);
		if (*current_index == creature_index)
		{
			*current_index = boid_state->next_boid_index;
			boid_state->flock_index = NONE;
			flock->boid_count--;
			result = true;
			break;
		}
		current_index = &boid_state->next_boid_index;
	}
	return result;
}

void flock_handle_creature_death(long creature_index, long damage_owner_object_index, short damage_category)
{
	creature_datum *creature = creature_get(creature_index);
	struct boid_state *boid_state = BOID_STATE_GET(creature_index, creature);
	if (boid_state != NULL && boid_state->flock_index != NONE)
	{
		long flock_index = boid_state->flock_index;
		real_point3d position;
		object_get_origin(creature_index, &position);
		if (flock_remove_creature(flock_index, creature_index))
		{
			flock_datum *flock = FLOCK_GET(flock_index);
			if (flock->danger_ticks <= 0)
			{
				flock->danger_ticks = (short)game_seconds_to_ticks_round(k_flock_danger_duration_seconds);
				flock->danger_point = position;
				flock->danger_scale = 1.0f;
			}
		}
	}
}

void flock_handle_creature_delete(long creature_index)
{
	creature_datum *creature = creature_get(creature_index);
	struct boid_state *boid_state = BOID_STATE_GET(creature_index, creature);
	if (boid_state != NULL && boid_state->flock_index != NONE)
	{
		flock_remove_creature(boid_state->flock_index, creature_index);
	}
}

void flock_delete(long flock_index)
{
	flock_boid_iterator iterator;
	creature_datum *creature;
	flock_boid_iterator_new(flock_index, &iterator);
	while ((creature = flock_boid_iterator_next(&iterator)) != NULL)
	{
		struct boid_state *boid_state = BOID_STATE_GET(iterator.boid_index, creature);
		if (boid_state != NULL)
		{
			boid_state->flock_index = NONE;
		}
		object_delete(iterator.boid_index);
	}
	datum_delete(flocks_data, flock_index);
}

void flocks_update(void)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		flock_update(iterator.index);
	}
}

void flock_iterator_new(flock_iterator *iterator)
{
	if (ai_globals->ai_initialized_for_map)
	{
		iterator->iterator.begin(flocks_data);
	}
}

flock_datum *flock_iterator_next(flock_iterator *iterator)
{
	flock_datum *flock = NULL;
	if (ai_globals->ai_initialized_for_map)
	{
		if (iterator->iterator.next())
		{
			flock = iterator->iterator.get_datum();
		}
		iterator->index = iterator->iterator.get_index();
	}
	return flock;
}

void flock_boid_iterator_new(long flock_index, flock_boid_iterator *iterator)
{
	flock_datum *flock = FLOCK_GET(flock_index);
	iterator->boid_index = NONE;
	iterator->next_boid_index = flock->first_boid_index;
}

creature_datum *flock_boid_iterator_next(flock_boid_iterator *iterator)
{
	creature_datum *creature = NULL;
	iterator->boid_index = iterator->next_boid_index;
	if (iterator->next_boid_index != NONE)
	{
		struct boid_state *boid_state = NULL;
		creature = creature_get(iterator->next_boid_index);
		boid_state = BOID_STATE_GET(iterator->next_boid_index, creature);
		if (boid_state != NULL)
		{
			iterator->next_boid_index = boid_state->next_boid_index;
		}
		else
		{
			iterator->next_boid_index = NONE;
		}
	}
	return creature;
}

void perlin_state_reset(s_perlin_state *perlin)
{
	perlin->random_offset_ticks = 0;
	perlin->random_offset_total_ticks = NONE;
	perlin->previous_random_offset = *global_origin3d;
}

void perlin_state_update(s_perlin_state *perlin, real offset_scale, real offset_period_min, real offset_period_max, bool ground_based, real_point3d *offset_ref)
{
	real t;
	real deltax;
	real deltay;
	real deltaz;

	match_assert(THIS_FILE, 1521, offset_ref);

	perlin->random_offset_ticks++;
	if (perlin->random_offset_ticks > perlin->random_offset_total_ticks)
	{
		perlin->previous_random_offset = perlin->random_offset;
		perlin->random_offset.x = _real_random_range(get_random_seed_address(), "flocking-random-offset-x", THIS_FILE, 1530, -offset_scale, offset_scale);
		perlin->random_offset.y = _real_random_range(get_random_seed_address(), "flocking-random-offset-y", THIS_FILE, 1531, -offset_scale, offset_scale);
		if (ground_based)
		{
			perlin->random_offset.z = 0.0f;
		}
		else
		{
			perlin->random_offset.z = _real_random_range(get_random_seed_address(), "flocking-random-offset-z", THIS_FILE, 1533, -offset_scale, offset_scale);
		}
		real offset_period = _real_random_range(get_random_seed_address(), "flocking-random-offset-period", THIS_FILE, 1535, offset_period_min, offset_period_max);
		perlin->random_offset_total_ticks = (short)_tmpl_FLOOR(game_seconds_to_ticks_round(offset_period), 1L);
		perlin->random_offset_ticks = 0;
	}

	if (perlin->random_offset_total_ticks > 0)
	{
		t = (cosine(_pi * ((real)perlin->random_offset_ticks / (real)perlin->random_offset_total_ticks)) * 0.5f) + 0.5f;
	}
	else
	{
		t = 0.0f;
	}

	deltax = perlin->random_offset.x - perlin->previous_random_offset.x;
	deltay = perlin->random_offset.y - perlin->previous_random_offset.y;
	offset_ref->x = perlin->previous_random_offset.x + deltax * (1.0f - t);
	offset_ref->y = perlin->previous_random_offset.y + deltay * (1.0f - t);
	if (ground_based)
	{
		offset_ref->z = 0.0f;
	}
	else
	{
		deltaz = perlin->random_offset.z - perlin->previous_random_offset.z;
		offset_ref->z = perlin->previous_random_offset.z + deltaz * (1.0f - t);
	}
}

void debug_render_flocks(void)
{
	flock_iterator iterator;
	flock_datum *flock;
	flock_iterator_new(&iterator);
	while ((flock = flock_iterator_next(&iterator)) != NULL)
	{
		real_point3d mean_position = *global_origin3d;
		{
			short boid_count = 0;
			flock_boid_iterator boid_iterator;
			creature_datum *creature;

			flock_boid_iterator_new(iterator.index, &boid_iterator);
			while ((creature = flock_boid_iterator_next(&boid_iterator)) != NULL)
			{
				struct boid_state *boid_state = BOID_STATE_GET(boid_iterator.boid_index, creature);
				if (boid_state != NULL)
				{
					real_point3d *position = &creature->object.bounding_sphere_center;
					real radius = debug_flock_radius_scale * creature->object.bounding_sphere_radius;
					render_debug_sphere(true, position, radius, global_real_argb_yellow);
					render_debug_vector(true, position, (real_vector3d const *)&boid_state->perlin.random_offset, radius, global_real_argb_red);
					add_vectors3d((real_vector3d const *)position, (real_vector3d const *)&mean_position, (real_vector3d *)&mean_position);
					boid_count++;
				}
			}

			if (boid_count > 0)
			{
				scale_vector3d((real_vector3d const *)&mean_position, 1.0f / (real)boid_count, (real_vector3d *)&mean_position);
				flock_boid_iterator_new(iterator.index, &boid_iterator);
				while ((creature = flock_boid_iterator_next(&boid_iterator)) != NULL)
				{
					struct boid_state *boid_state = BOID_STATE_GET(boid_iterator.boid_index, creature);
					if (boid_state != NULL)
					{
						real_point3d *center = &creature->object.bounding_sphere_center;
						render_debug_line(true, center, &mean_position, global_real_argb_yellow);
					}
				}
			}
		}
	}
}
