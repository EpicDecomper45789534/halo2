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
void flock_iterator_new(flock_iterator *iterator);
flock_datum *flock_iterator_next(flock_iterator *iterator);
void flock_boid_iterator_new(long flock_index, flock_boid_iterator *iterator);

/* ---------- tag definitions */

#ifdef TAG_BUILD

extern tag_block_definition scenario_trigger_volume_block;
extern tag_block_definition scenario_structure_bsp_reference_block;

static bool flock_definition_postprocess(long tag_index, void *element, bool for_editing);

static TAG_REFERENCE_DEFINITION(flock_definition_creature_reference, CREATURE_DEFINITION_TAG);

#endif

void flocks_initialize(void)
{
	flocks_data = data_new("flocks", k_maximum_flocks_per_map, sizeof(flock_datum), 0, THIS_FILE, 228, (c_allocation_base *)g_gamestate_allocation);
	match_assert(THIS_FILE, 229, flocks_data);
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
